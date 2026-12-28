#!/usr/bin/perl
use strict;
use warnings;
use lib (($ENV{SDK} || "../pcgeos-1-sdk-v2") . "/tools/lib");
use PCGEOS::Geos1::Format qw(from_bytes);
use PCGEOS::Geos1::Writer qw(build_geode);
use PCGEOS::Ensemble12::Objects qw(object_block text_moniker SAME_BLOCK);
use File::Basename qw(dirname);

my ($in, $out, $icon_dir, $w, $h, $lang) = @ARGV;
die "usage: postbuild.pl input.geo output.geo icon_dir width height [de|en]\n" unless $h;
$lang //= 'de';
# Texte der Menues und Dialoge (GEOS-Zeichensatz: \x9f ue, \xa7 sz). Die Zahl
# hinter manchen Texten ist die Stelle des unterstrichenen Buchstabens.
my %T = $lang eq 'en' ? (
    opt=>'Options', refresh=>'Refresh Now', pause=>'Pause / Continue',
    quitb=>'Quit...', more=>'More Information', list=>'Back to List',
    help=>'Help', helpitem=>'Peek Help', up=>'Page Up', down=>'Page Down',
    close=>'Close', info=>'About Peek',
) : (
    opt=>'Optionen', refresh=>'Jetzt aktualisieren', pause=>'Anhalten / Fortsetzen',
    quitb=>'Beenden...', more=>'Weitere Informationen', list=>"Zur\x9fck zur Liste",
    help=>'Hilfe', helpitem=>'Hilfe zu Peek', up=>'Seite hoch', down=>'Seite runter',
    close=>"Schlie\xa7en", info=>"Info \x9fber Peek",
);
# Hoehe des Kopfbereichs (HEAD_H in app/peek.nasm) und der Info-Ansicht
my $head_h=87;
my ($info_w,$info_h)=(330,236);
sub slurp { open my $f, '<:raw', $_[0] or die "$_[0]: $!"; local $/; <$f> }
sub set16 { my ($r,$at,$v)=@_; substr($$r,$at,2)=pack('v',$v) }
sub base {
    my ($ord,%o)=@_;
    pack('v14',0x3000,$ord,0,8,0,0,@{$o{sibling}//[0,0]},
      @{$o{child}//[0,0]},$o{moniker}//0,$o{accel}//0,$o{hints}//0,$o{states}//0xc000)
}
sub moniker { my ($text,$mn)=@_; pack('vvCC',1,0,0,$mn//0xff).$text."\0" }

my $g = from_bytes(slurp($in), $in);
my @res = map {{ data=>$_->{data}, flags=>$_->{flags},
    relocations=>[map {[$_->{info},$_->{extra},$_->{offset}]} @{$_->{relocations}}] }}
    @{$g->{resources}};
die "expected the 5 ensemble12 resources\n" unless @res == 5;

my $nm = ord(substr($res[1]{data},0x46,1));
die "process methods overlap the application data\n" if 0x52+6*$nm > 0x100;
my $code = $res[2]{data};
my $vt = index($code,'G1VISCLS');
die "G1VISCLS table missing\n" if $vt < 0;
my $vn = unpack('v',substr($code,$vt+8,2));
my @vm = unpack("v$vn",substr($code,$vt+10,2*$vn));
my @vh = unpack("v$vn",substr($code,$vt+10+2*$vn,2*$vn));
my $vis_class = 0x100;
{
    my $dg = $res[1]{data};
    die "DGROUP must be 256 bytes\n" unless length($dg)==0x100;
    my $cls=pack('v9',0xa3,0xa3,4,$vn,0x56,0,0,0,0x0300).pack("v$vn",@vm);
    my @rel=([0x11,0,$vis_class],[0x12,0,$vis_class+2]);
    for my $i (0..$vn-1) {
        push @rel,[0x22,0,$vis_class+length($cls)+2];
        $cls.=pack('vv',$vh[$i],2);
    }
    $cls.="\0" x ((16-length($cls)%16)%16);
    $res[1]{data}=$dg.$cls;
    push @{$res[1]{relocations}},@rel;
    substr($res[1]{data},0x14,2)=pack('v',length($res[1]{data}));
}

my ($primary_h,$title_h,$view_h,$app_h)=(0x24,0x26,0x28,0x24);
my $vis_res=11; # resources 5 through 10 are the six app icon monikers
my $primary=base(88,sibling=>[$app_h|1,0x1004],child=>[$view_h,SAME_BLOCK],moniker=>$title_h)."\0" x 5;
set16(\$primary,0x1c,0x22); set16(\$primary,0x1e,0x80);
my $mkview=sub {
    my ($sib,$vw,$vh)=@_;
    $vw//=$w; $vh//=$h;
    my $v=base(75,sibling=>$sib); $v.="\0" x (71-length($v));
    my %f=(0x20=>1,0x24=>1,0x2a=>15,0x2e=>0x8000,0x32=>$vw,0x34=>$vh,
      0x36=>$vw,0x38=>$vh,0x3a=>10,0x3c=>10,0x3e=>20,0x40=>15,0x44=>0x1000);
    set16(\$v,$_,$f{$_}) for keys %f;
    substr($v,0x46,1)=pack('C',1);
    return $v;
};
my $check=object_block(3,{
    $primary_h=>[$primary,3],
    $title_h=>[text_moniker($g->{long_name}),2],
    $view_h=>[$mkview->([$primary_h|1,SAME_BLOCK]),7]
},6);
die "interface block differs from the SDK output\n" unless $check eq $res[3]{data};

# ---------------------------------------------------------------- Oberflaeche
# Chunk-Nummern: feste, die das Programm kennt (O_LIST, O_INFODLG in
# app/peek.nasm), alle uebrigen der Reihe nach.
my %fixed=(list=>0x2a, dlg=>0xac, cel=>0x8a, pel=>0x8e);
my %id=%fixed; my $next=0x2c; my %taken=map {($_=>1)} values %fixed;
sub id { my $n=shift; return $id{$n} if $id{$n};
    $next+=2 while $taken{$next}; $id{$n}=$next; $taken{$next}=1; return $next }
my %chunks;
my $proc=[0,0x1000];                       # Meldungen an den Prozess
# Ein Menuepunkt oder Knopf: Name, Text, unterstrichene Stelle, Meldung,
# naechster Bruder, Tastenkuerzel
sub trigger {
    my ($n,$text,$mn,$msg,$sib,$accel)=@_;
    $chunks{id($n)}=[base(68,sibling=>$sib,moniker=>id("$n.m"),accel=>$accel//0,states=>0xc004).pack('vvv',@$proc,$msg),7];
    $chunks{id("$n.m")}=[moniker($text,$mn),2];
}
sub sib { [id($_[0]),SAME_BLOCK] }         # naechster Bruder
sub up  { [($_[0]=~/^\d+$/ ? $_[0] : id($_[0]))|1,SAME_BLOCK] }  # letzter: zurueck zum Elternteil

# Kopfbereich: feste Hoehe, waechst nur in der Breite; Ausgabe = Vis-Objekt
my $head=$mkview->(sib('list'),$w,$head_h);
set16(\$head,0x42,0x22); set16(\$head,0x44,0x1000|$vis_res);
set16(\$head,0x36,10000); set16(\$head,0x18,id('head.h'));
$chunks{id('head.h')}=[pack('v2',0x4015,4),2];
# Tabelle: senkrechte Bildlaufleiste, Schritt = Zeilenhoehe 14, Ausgabe =
# Prozess (wie Token Deleter); waechst in beide Richtungen
my $list=$mkview->(sib('file'),$w,$h);
set16(\$list,0x2e,0x8010); set16(\$list,0x30,0x8000);
set16(\$list,0x36,10000); set16(\$list,0x38,10000);
set16(\$list,0x3a,14); set16(\$list,0x3c,14);
set16(\$list,0x18,id('list.h'));
$chunks{$id{list}}=[$list,7];
$chunks{id('list.h')}=[pack('v4',0x4015,4,0x4014,4),2];

# Menue Datei: Hinweis 0x4047 macht es zum Dateimenue der Oberflaeche, die
# Titel und "Verlassen" selbst dazusetzt
$chunks{id('file')}=[base(80,sibling=>sib('opt'),child=>sib('info'),hints=>id('file.h')).pack('C',2),3];
$chunks{id('file.h')}=[pack('v8',0x4005,4,0x4047,4,0x4006,4,0x4007,4),2];
trigger('info',$T{info},0,0x0c03,sib('grp'));
# Menue Optionen
$chunks{id('opt')}=[base(80,sibling=>sib('hm'),child=>sib('refresh'),moniker=>id('opt.m'),hints=>id('opt.h')).pack('C',2),3];
$chunks{id('opt.m')}=[moniker($T{opt},0),2];
$chunks{id('opt.h')}=[pack('vv',0x4005,4),2];
trigger('refresh',$T{refresh},0,0x0c13,sib('pause'));
trigger('pause',$T{pause},0,0x0c14,up('opt'));
# Knopfleiste unter der Tabelle
$chunks{id('tb')}=[base(80,sibling=>up($primary_h),child=>sib('quitb'),hints=>id('tb.h')).pack('C',2),3];
$chunks{id('tb.h')}=[pack('vv',0x402b,4),2];
trigger('quitb',$T{quitb},0xff,0x0c10,sib('more'));
trigger('more',$T{more},0xff,0x0c11,sib('back'));
trigger('back',$T{list},0xff,0x0c12,up('tb'));

# Hilfemenue und Hilfefenster wie in GeoZeit: GenTextDisplay mit Zeichen- und
# Absatzformaten aus tools/gen_helptext.py. Die Laeufe verweisen auf die
# Chunks 0x8a und 0x8e, deshalb liegen diese beiden fest.
my $help_dir=dirname($out);
$chunks{id('hm')}=[base(80,sibling=>sib('tb'),child=>sib('ht'),moniker=>id('hm.m'),hints=>id('hm.h')).pack('C',2),3];
$chunks{id('hm.m')}=[moniker($T{help},0),2];
$chunks{id('hm.h')}=[pack('vv',0x4005,4),2];
$chunks{id('ht')}=[base(80,sibling=>up('hm'),child=>sib('text'),moniker=>id('ht.m'),hints=>id('ht.h')).pack('C',0x42),3];
$chunks{id('ht.m')}=[moniker($T{helpitem},0),2];
$chunks{id('ht.h')}=[pack('v8',0x4041,0x10,0x10c7,0x1081,0,0,0x8300,0x8300),2];
$chunks{id('text')}=[base(85,sibling=>sib('hbar'),hints=>id('text.h')).pack('v10',id('txt'),id('crun'),id('prun'),0,0,0x00c2,0xffff,0,0x01c0,16).pack('CC',0x22,0xc2),3];
$chunks{id('text.h')}=[pack('v4',0x4200,8,0x600f,0),2];
$chunks{id($_)}=[slurp("$help_dir/help_$_.bin"),2] for qw(txt crun cel prun pel);
$chunks{id('hbar')}=[base(80,sibling=>up('ht'),child=>sib('hup'),hints=>id('hbar.h')).pack('C',0x82),3];
$chunks{id('hbar.h')}=[pack('vv',0x4042,4),2];
$chunks{id('hup')}=[base(68,sibling=>sib('hdn'),moniker=>id('hup.m')).pack('vvv',id('text'),SAME_BLOCK,0x226b),3];
$chunks{id('hup.m')}=[moniker($T{up},0xff),2];
$chunks{id('hdn')}=[base(68,sibling=>sib('hcl'),moniker=>id('hdn.m')).pack('vvv',id('text'),SAME_BLOCK,0x226c),3];
$chunks{id('hdn.m')}=[moniker($T{down},0xff),2];
# 0xFE im Text kennzeichnet den Abbruchknopf, 0x0F1B ist die ESC-Taste
$chunks{id('hcl')}=[base(68,sibling=>up('hbar'),moniker=>id('hcl.m'),accel=>0x0f1b,states=>0xc080).pack('vvv',0,0,0),3];
$chunks{id('hcl.m')}=[moniker($T{close},0xfe),2];

# Info-Dialog (BeispielApp 2.4): GenSummons in einer unsichtbaren Gruppe
$chunks{id('grp')}=[base(80,sibling=>up('file'),child=>sib('dlg')).pack('C',0x0c),3];
$chunks{$id{dlg}}=[base(84,sibling=>up('grp'),child=>sib('iview'),moniker=>id('dlg.m'),hints=>id('dlg.h')).pack('C12',0x62,(0)x10,0x80),3];
$chunks{id('dlg.m')}=[moniker($T{info},0xff),2];
$chunks{id('dlg.h')}=[pack('v4',0x401d,4,0x402a,4),2];
$chunks{id('iview')}=[$mkview->(sib('ibar'),$info_w,$info_h),7];
$chunks{id('ibar')}=[base(80,sibling=>up('dlg'),child=>sib('iok'),hints=>id('ibar.h')).pack('C',0x02),3];
$chunks{id('ibar.h')}=[pack('vv',0x4042,4),2];
$chunks{id('iok')}=[base(68,sibling=>up('ibar'),moniker=>id('iok.m'),accel=>0x0f1b,hints=>id('iok.h'),states=>0xc080).pack('vvv',@$proc,0x0c04),7];
$chunks{id('iok.m')}=[moniker('OK',0xfe),2];
$chunks{id('iok.h')}=[pack('vv',0x4003,4),2];

# Hauptfenster: Startgroesse passend zum Inhalt (Fensterhinweis 0x4041)
set16(\$primary,0x18,id('primary.h'));
$chunks{id('primary.h')}=[pack('v4',0x4041,8,7,2),2];
$chunks{$primary_h}=[$primary,3];
$chunks{$title_h}=[text_moniker($g->{long_name}),2];
$chunks{$view_h}=[$head,7];
my ($last_chunk)=sort {$b<=>$a} keys %chunks;
my $chunk_count=($last_chunk+2-0x20)/2;
$chunk_count++ if $chunk_count%2;
$res[3]{data}=object_block(3,\%chunks,$chunk_count);

# Application icon monikers from tools/build_icon.py.
my $token=pack('H*',substr($g->{token_hex},0,8));
my $app=pack('v14',0x3000,71,0,8,0,0,0,0,0x24,0x1003,0x2a,0,0,0x4000);
$app.="\0" x (198-length($app));
set16(\$app,28,0x28); substr($app,30,4)=$token; substr($app,197,1)=pack('C',0x80);
my @icon_types=([5,0x20c6],[6,0x20c1],[7,0x10c6],[8,0x10c1],[9,0x20e1],[10,0x10e1]);
my $icon_list=pack('vvv',0x1081,0x26,0x4000);
$icon_list.=pack('vvv',$_->[1],0x22,0x1000|$_->[0]) for @icon_types;
$res[4]{data}=object_block(4,{
    0x24=>[$app,3], 0x26=>[text_moniker($g->{long_name}),2],
    0x28=>[pack('v4',0x24,0x1003,0,0),2], 0x2a=>[$icon_list,2]
},6);
for my $it (@icon_types) {
    my ($resid)=@$it;
    my $blk=object_block($resid,{0x22=>[slurp("$icon_dir/mon_$resid.bin"),2]},2);
    substr($blk,4,2)=pack('v',0xc000);
    push @res,{data=>$blk,flags=>0x1c7a,relocations=>[[0x23,0,0]]};
}

my $inst=pack('H*','01600000060000000000f3018f01d878f000000000000000000000000000000000020000000000000046000d1000000000000000000000000000aa00a900000000000000ac00ab00000000000000b200b100000000000000b400b300');
my $at=index($inst,pack('vv',0x46,0x100d));
die "view link not found in the Vis instance\n" if $at<0;
substr($inst,$at,4)=pack('vv',0x28,0x1003);
# Grenzen des Vis-Objekts: breit genug fuer jeden Bildschirm, aber nur so hoch
# wie der Kopfbereich - hoeher macht die Oberflaeche die Ansicht dann nicht
substr($inst,10,4)=pack('vv',3999,$head_h-1);
my $vis=object_block($vis_res,{0x22=>[$inst,3]},2);
my $fp=unpack('v',substr($vis,0x20,2));
substr($vis,$fp+1,1)=pack('C',3);
push @res,{data=>$vis,flags=>0x41a,relocations=>[[0x23,0,0]]};

my $new=build_geode(
    name=>$g->{name}, extension=>$g->{extension}, long_name=>$g->{long_name},
    token=>pack('H*',substr($g->{token_hex},0,8)), attributes=>$g->{attributes},
    file_type=>1, release=>[1,0,0,0], protocol=>$g->{protocol},
    kernel_protocol=>$g->{kernel_protocol}, udata_size=>4096, resources=>\@res,
    imports=>[map {{name=>$_->{name},attributes=>$_->{attributes},protocol=>$_->{protocol}}} @{$g->{imports}}],
    process_class=>[1,0x40], application_object=>[4,0x24], exports=>[[1,$vis_class]]
);
open my $f,'>:raw',$out or die "$out: $!";
print $f $new->{raw}; close $f;
printf "%s: %d bytes, %d resources, Vis input class and application icon installed\n",$out,length($new->{raw}),scalar @res;

