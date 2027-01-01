; SPDX-License-Identifier: Apache-2.0
; Copyright 2026 Johannes Moeller, Syhra
;
; Peek fuer GeoWorks 1.* - Prozess- und Speicherbetrachter
; Idee, Aufteilung und Begriffe nach "Peek" fuer PC/GEOS Ensemble von
; Daniel Nesbitt (dnesbitt142, Apache-2.0). Der Code ist neu geschrieben,
; weil GeoWorks 1 weder die ExtUI-Bibliothek noch SysGetInfo kennt.
;
; Aufbau der Quelle:
;   peek.nasm    Programmstart, Meldungen, Menue, Maus, Tastatur, Uhr
;   system.inc   liest die Handle-Tabelle des Kernels (nur lesen!)
;   pages.inc    macht aus den Zahlen die Zeilen der einzelnen Seiten
;   draw.inc     zeichnet Kopfbereich, Tabelle und Heap-Diagramm
;   info.inc     Dialog "Info ueber Peek"
;   texts.inc    alle Texte (aus texts_de.txt / texts_en.txt)
;   data.inc     Variablen und Puffer
;
; Das Fenster hat zwei Ansichten (GenView):
;   oben   Kopfbereich mit Summen, Karteireitern und Spaltentiteln.
;          Er gehoert einem eigenen Vis-Objekt (Methoden vis_*).
;   unten  Tabelle mit Bildlaufleiste. Ihre Meldungen gehen an den Prozess.
;
; DS zeigt in allen eigenen Routinen auf das Codesegment, denn dort liegen
; auch die Variablen (data.inc). Die Methoden stellen DS am Ende zurueck.

%include "ensemble12.inc"
%include "lang.inc"

%define PROCESS_CLASS 0x40        ; Prozessklasse in DGROUP (SDK)
%define VIS_CLASS     0x100       ; eigene Vis-Klasse in DGROUP (postbuild.pl)
%define UI_RES        3           ; Ressource mit den Oberflaechen-Objekten
%define APP_RES       4           ; Ressource mit dem Anwendungsobjekt
%define VIS_RES       11          ; Ressource mit dem Vis-Objekt
%define VIS_CHUNK     0x22
%define O_LIST        0x2a        ; Chunk der Tabellen-Ansicht (postbuild.pl)
%define O_INFODLG     0xac        ; Chunk des Info-Dialogs (postbuild.pl)

; Meldungen von GEOS
%define MSG_QUIT      0x001a      ; an das Anwendungsobjekt: bitte beenden
%define MSG_EXPOSED   0x0049
%define MSG_KBD       0x007b
%define MSG_SELECT    0x00c3
%define MSG_VIS_DRAW  0x2071
%define MSG_VIS_GS    0x2063      ; Grafikzustand eines Vis-Objekts holen
%define MSG_INITIATE  0x4197      ; Dialog oeffnen
%define MSG_DISMISS   0x419a      ; Dialog schliessen
%define MSG_SCROLL    0x4207      ; Ansicht um CX, DX Punkte weiterrollen (ermittelt
                                  ; in 1.28; am Dokumentrand haelt sie selbst an)
%define MSG_DOCSIZE   0x421f      ; Dokumentgroesse der Ansicht CX x DX
; eigene Meldungen (Menues, Knoepfe, Uhr)
%define MSG_INFO      0x0c03
%define MSG_INFO_OK   0x0c04
%define MSG_BQUIT     0x0c10
%define MSG_BMORE     0x0c11
%define MSG_BLIST     0x0c12
%define MSG_REFRESH   0x0c13
%define MSG_PAUSE     0x0c14
%define MSG_TIMER     0x0c30

; Masse
%define WIN_W    560              ; Breite des Inhalts
%define HEAD_H   87               ; Hoehe des Kopfbereichs (auch build.sh)
%define ROW_H    14               ; Hoehe einer Zeile = Schritt der Leiste
%define TICKS    120              ; Uhr: alle 2 Sekunden (60 Ticks = 1 s)

; Seiten
%define P_APP  0                  ; Anwendungen
%define P_PROC 1                  ; Prozesse
%define P_HEAP 2                  ; ganzer Heap als Diagramm
%define P_GEN  3                  ; ab hier: Weitere Informationen
%define P_MEM  4
%define P_THR  5
%define P_DEP  6
%define P_BLK  7
%define P_MAP  8

G1_METHOD 0x0a01, app_open
G1_METHOD 0x0a03, app_close
G1_METHOD 0x0004, meta_attach
G1_METHOD 0x0057, view_closed
G1_METHOD MSG_EXPOSED, view_exposed
G1_METHOD MSG_KBD, kbd_char
G1_METHOD MSG_SELECT, list_select
G1_METHOD MSG_INFO, menu_info
G1_METHOD MSG_INFO_OK, info_ok
G1_METHOD MSG_BQUIT, m_quit
G1_METHOD MSG_BMORE, m_more
G1_METHOD MSG_BLIST, m_list
G1_METHOD MSG_REFRESH, m_refresh
G1_METHOD MSG_PAUSE, m_pause
G1_METHOD MSG_TIMER, m_timer

; Tabelle der Vis-Klasse; tools/postbuild.pl baut daraus die Klasse
vis_class_table:
 db 'G1VISCLS'
 dw 3
 dw MSG_VIS_DRAW,MSG_KBD,MSG_SELECT
 dw vis_draw,vis_kbd,vis_select

; Ausgabe in den Textpuffer: immer ausdruecklich ins Codesegment, egal
; worauf ES gerade zeigt (sonst koennte man Kernel-Daten ueberschreiben)
%macro OUTB 0
 mov [cs:di],al
 inc di
%endmacro
%macro OUTW 0
 mov [cs:di],ax
 inc di
 inc di
%endmacro

; ENTER_M/LEAVE_M: Anfang und Ende jeder Methode. DS zeigt danach auf das
; Codesegment, die Register des Aufrufers liegen auf dem Stapel.
%macro ENTER_M 0
 push ds
 push es
 push si
 push di
 push bp
 push cs
 pop ds
 cld
%endmacro
%macro LEAVE_M 0
 pop bp
 pop di
 pop si
 pop es
 pop ds
 retf
%endmacro

; ================================================================ Start, Ende
app_open:
 push ds
 push es
 push es
 pop ds
 mov di,PROCESS_CLASS
 KCALL 489                        ; ObjCallSuperNoLock
 pop es
 pop ds
 ENTER_M
 KCALL 149                        ; GeodeGetProcessHandle -> BX
 mov [v_self],bx
 call sys_init                    ; Handle-Tabelle suchen
 call snapshot
 call page_setup
 call timer_on
 LEAVE_M

app_close:
 ENTER_M
 call timer_off
 mov word [v_win],0
 mov byte [v_head],0
 xor cx,cx                        ; kein Zustandsblock
 LEAVE_M

meta_attach:
 mov di,PROCESS_CLASS
 KCALL 489
 retf

; Die Uhr schickt dem Prozess alle TICKS die Meldung MSG_TIMER.
timer_on:
 cmp word [v_timer],0
 jne .r
 mov al,6                         ; Meldung, fortlaufend
 mov bx,[v_self]
 xor si,si
 mov cx,TICKS                     ; bis zum ersten Mal
 mov dx,MSG_TIMER
 mov di,TICKS                     ; danach alle
 KCALL 182                        ; TimerStart -> BX Handle, AX Kennung
 mov [v_timer],bx
 mov [v_timerid],ax
.r:
 ret
timer_off:
 xor bx,bx
 xchg bx,[v_timer]
 or bx,bx
 jz .r
 mov ax,[v_timerid]
 KCALL 183                        ; TimerStop
.r:
 ret

m_timer:
 ENTER_M
 cmp word [v_win],0               ; Fenster zu oder Symbol: nichts tun
 je .r
 mov byte [v_fit],0               ; refit ist spaetestens jetzt fertig
 call doc_size
 cmp byte [v_pause],0
 jne .r
 call refresh
.r:
 LEAVE_M

; Neu messen und nur das neu zeichnen, was sich geaendert hat
refresh:
 call snapshot
 call page_setup
 call doc_size
 call head_update
 call list_update
 ret

; ================================================================ Menues, Knoepfe
m_refresh:
 ENTER_M
 call refresh
 call refit
 LEAVE_M

m_pause:
 ENTER_M
 xor byte [v_pause],1
 mov word [v_msg],0
 cmp byte [v_pause],0
 je .go
 mov word [v_msg],s_paused
.go:
 call refresh
 LEAVE_M

m_more:
 ENTER_M
 call open_details
 LEAVE_M

m_list:
 ENTER_M
 call close_details
 LEAVE_M

m_quit:
 ENTER_M
 call ask_quit
 LEAVE_M

; Weitere Informationen zur ausgewaehlten Zeile zeigen
open_details:
 mov word [v_msg],0
 call sel_rec                     ; BX = Datensatz der Auswahl
 jc .none
 cmp byte [v_page],P_GEN
 jae .r
 mov al,P_GEN
 jmp goto_page
.none:
 mov word [v_msg],s_nosel2
 mov word [v_msgarg],0
 jmp head_update
.r:
 ret

close_details:
 mov word [v_msg],0
 cmp byte [v_page],P_GEN
 jb .r
 mov al,[v_mainpage]
 jmp goto_page
.r:
 ret

; AL = neue Seite
goto_page:
 cmp al,P_GEN
 jae .det
 mov [v_mainpage],al
.det:
 mov [v_page],al
 mov word [v_msg],0
 mov word [v_brow],0xffff
 call clear_sums                  ; alles gilt als geaendert
 call snapshot                    ; Listen der Seite fuellen
 call page_setup
 cmp word [v_win],0
 je .r
 mov dx,[v_orgy]                  ; neue Seite beginnt oben
 neg dx
 jz .top
 call list_scroll
.top:
 call doc_size
 call head_all
 call list_all
.r:
 ret

; ================================================================ Beenden
; Fragt nach und schickt dem Anwendungsobjekt des Programms MSG_META_QUIT,
; also dasselbe wie "Verlassen" in dessen Menue. Das Programm darf noch
; nach ungesicherten Dokumenten fragen.
ask_quit:
 call sel_rec
 jnc .have
 mov word [v_msg],s_nosel2
 mov word [v_msgarg],0
 jmp .show
.have:
 call quit_class                  ; AX = 0 geht, 1 System, 2 Peek selbst
 cmp ax,2
 jne .n1
 mov word [v_msg],s_noself
 mov word [v_msgarg],0
 jmp .show
.n1:
 call copy_name                   ; Name -> v_argname
 or ax,ax
 jz .ask
 mov word [v_msg],s_noquit
 mov word [v_msgarg],v_argname
.show:
 jmp head_update
.ask:
 push word [bx+G_H]
 push word [bx+G_SER]
 call timer_off                   ; waehrend der Frage keine Uhr-Meldungen
 push ds
 mov ax,0x0300                    ; Fragezeichen, Ja / Nein / Abbruch
 mov di,cs
 mov bp,s_ask
 mov cx,cs
 mov dx,v_argname                 ; ersetzt das Zeichen 01h im Text
 xor bx,bx
 xor si,si
 LC 0,149                         ; UserStandardDialog -> AX 1 = Ja
 pop ds
 cld
 pop dx                           ; Seriennummer
 pop cx                           ; Handle
 push ax
 push cx
 push dx
 call timer_on
 pop dx
 pop cx
 pop ax
 cmp ax,1
 jne .r
 ; Waehrend der Frage kann sich alles geaendert haben: neu messen und
 ; nur weitermachen, wenn es noch dasselbe Programm ist.
 push cx
 push dx
 call snapshot
 pop dx
 pop ax
 call find_owner                  ; AX = Handle -> BX = Datensatz
 jc .gone
 cmp [bx+G_SER],dx
 jne .gone
 call quit_class
 or ax,ax
 jnz .gone
 mov es,[bx+G_CORE]
 mov si,[es:0x46]                 ; Anwendungsobjekt: Chunk, Handle
 mov bx,[es:0x48]
 mov ax,MSG_QUIT
 xor cx,cx
 xor dx,dx
 xor bp,bp
 xor di,di                        ; nur in die Warteschlange stellen
 KCALL 169                        ; ObjMessage
 push cs
 pop ds                           ; ObjMessage aendert DS
 cld
 mov word [v_msg],s_asked
 mov word [v_msgarg],v_argname
 jmp head_update
.gone:
 mov word [v_msg],s_gone
 mov word [v_msgarg],0
 jmp head_update
.r:
 ret

; BX = Datensatz -> AX = 0 darf beendet werden, 1 Systembestandteil, 2 Peek
; Beendet werden nur Anwendungen mit gueltigem Anwendungsobjekt. GeoManager,
; Startbildschirm (welcome), Oberflaeche und Druckspooler bleiben geschuetzt.
quit_class:
 push cx
 push si
 push di
 push es
 mov ax,[bx+G_H]
 cmp ax,[v_self]
 mov ax,2
 je .r
 mov ax,1
 cmp word [bx+G_TYPE],1           ; GEODE_TYPE_APPLICATION
 jne .r
 test word [bx+G_ATTR],0x8000     ; GA_PROCESS
 jz .r
 push cs
 pop es
 mov si,crit_names
.l:
 cmp byte [si],0
 je .notcrit
 push si
 lea di,[bx+G_NAME]
 mov cx,8
 repe cmpsb
 pop si
 je .r
 add si,8
 jmp .l
.notcrit:
 mov es,[bx+G_CORE]
 cmp word [es:0x46],0             ; Anwendungsobjekt vorhanden?
 je .r
 mov si,[es:0x48]
 call valid_handle
 jc .r
 mov es,[v_kseg]
 mov cx,[es:si+8]                 ; gehoert es diesem Programm?
 cmp cx,[bx+G_H]
 jne .r
 xor ax,ax
.r:
 pop es
 pop di
 pop si
 pop cx
 ret
crit_names: db 'desktop welcome spool   ui      ',0

; ================================================================ Tabelle (Prozess)
; Ein Fenster geht zu, CX = welches. Auch das Bild im Info-Dialog meldet sich
; hier; dann bleibt die Tabelle natuerlich offen.
view_closed:
 cmp cx,[cs:v_win]
 jne .info
 mov word [cs:v_win],0
.info:
 mov di,PROCESS_CLASS
 KCALL 489
 retf

; Zwei Ansichten melden sich hier: die Tabelle und das Bild im Info-Dialog.
view_exposed:
 ENTER_M
 cmp byte [v_info],0
 je .list
 cmp cx,[v_win]
 je .list
 call info_exposed
 jmp .r
.list:
 mov [v_win],cx
 mov di,cx
 KCALL 211                        ; GrCreateState
 mov [v_gs],di
 KCALL 446                        ; GrBeginUpdate
 call win_bounds
 mov byte [v_force],1
 call paint_list
 mov byte [v_force],0
 mov di,[v_gs]
 KCALL 447                        ; GrEndUpdate
 KCALL 212                        ; GrDestroyState
 cld
 mov byte [v_fit],0               ; neue Groesse steht fest
 call doc_size
.r:
 LEAVE_M

; Klick in die Tabelle: CX = x, DX = y
list_select:
 ENTER_M
 cmp byte [v_info],0
 jne .r
 mov word [v_msg],0
 mov al,[v_page]
 cmp al,P_HEAP
 je .map
 cmp al,P_MAP
 je .map
 cmp al,P_GEN
 jae .r
 mov ax,dx
 or ax,ax
 js .r
 xor dx,dx
 mov bx,ROW_H
 div bx
 cmp ax,[v_nrows]
 jae .r
 call dbl_click                   ; zweimal kurz auf dieselbe Zeile
 pushf
 call select_row
 popf
 jnc .r
 call open_details
 jmp .r
.map:
 call map_click
.r:
 mov ax,0x8000                    ; Klick ist verarbeitet
 LEAVE_M

; AX = Zeile. CF = 1, wenn es der zweite Klick innerhalb 1/2 Sekunde ist
dbl_click:
 push ax
 push bx
 push ax
 KCALL 186                        ; TimerGetCount -> BX:AX in 1/60 s
 mov bx,ax
 xchg ax,[v_clkt]
 sub bx,ax
 pop ax
 xchg ax,[v_clkr]
 cmp ax,[v_clkr]
 jne .no
 cmp bx,30
 ja .no
 mov word [v_clkr],0xffff
 stc
 jmp .r
.no:
 clc
.r:
 pop bx
 pop ax
 ret

; AX = Zeile auswaehlen
select_row:
 call row_rec                     ; BX = Datensatz der Zeile
 mov ax,[bx+G_H]
 mov [v_sel],ax
 mov ax,[bx+G_SER]
 mov [v_selser],ax
 call head_update
 jmp list_update

; ================================================================ Tastatur
; Kopfbereich und Tabelle benutzen dieselben Tasten.
kbd_char:
 ENTER_M
 call key
 jc .super
 LEAVE_M
.super:
 pop bp
 pop di
 pop si
 pop es
 pop ds
 mov ax,MSG_KBD
 mov di,PROCESS_CLASS
 KCALL 489                        ; die Ansicht rollt, Menuetasten usw.
 retf

vis_kbd:
 ENTER_M
 call key
 jc .super
 mov ax,0x8000
 LEAVE_M
.super:
 pop bp
 pop di
 pop si
 pop es
 pop ds
 mov ax,MSG_KBD
 mov di,VIS_CLASS
 KCALL 489
 retf

; CX = Zeichen (CH = Zeichensatz), DL = Zustand. CF = 1: nicht verwendet.
; CX, DX und BP muessen dabei erhalten bleiben.
key:
 cmp byte [v_info],0
 je .noinfo
 test dl,0x81
 jnz .pass
 cmp cl,0x1b
 jne .pass
 call info_dismiss
 clc
 ret
.noinfo:
 test dl,0x81                     ; Loslassen, Umschalttasten
 jnz .pass
 cmp cl,0x1b
 je .esc
 cmp cl,0x0d
 je .enter
 cmp cl,0x09
 je .tab
 test ch,ch                       ; Steuertasten haben CH <> 0
 jz .pass
 cmp cl,0x90
 je .up
 cmp cl,0x91
 je .down
 cmp cl,0x92
 je .tab
 cmp cl,0x93
 je .tabl
 cmp cl,0x9a                      ; Entf
 je .del
 cmp cl,0x84                      ; F5
 je .f5
 mov bx,-32000
 cmp cl,0x94                      ; Pos1
 je .scr
 neg bx
 cmp cl,0x95                      ; Ende
 je .scr
 mov bx,[v_winh]
 sub bx,ROW_H
 cmp cl,0x97                      ; Bild ab
 je .scr
 cmp cl,0x96                      ; Bild auf
 jne .pass
 neg bx
.scr:                             ; BX = Punkte (DX bleibt fuer .pass heil)
 mov dx,bx
 call list_scroll
 jmp .used
.pass:
 stc
 ret
.esc:
 cmp byte [v_page],P_GEN
 jb .pass
 call close_details
 jmp .used
.enter:
 cmp byte [v_page],P_GEN
 jae .pass
 call open_details
 jmp .used
.del:
 call ask_quit
 jmp .used
.f5:
 call refresh
.used:
 clc
 ret
.tab:
 mov bl,1
 jmp .turn
.tabl:
 mov bl,-1
.turn:                            ; naechster / voriger Reiter, im Kreis
 mov al,[v_page]
 cmp al,P_GEN
 jae .t2
 add al,bl
 jns .t1
 mov al,P_HEAP
.t1:
 cmp al,P_GEN
 jb .go
 mov al,P_APP
 jmp .go
.t2:
 add al,bl
 cmp al,P_GEN
 jae .t3
 mov al,P_MAP
.t3:
 cmp al,P_MAP
 jbe .go
 mov al,P_GEN
.go:
 call goto_page
 jmp .used
.up:
 mov ax,-1
 jmp .move
.down:
 mov ax,1
.move:
 cmp byte [v_page],P_HEAP         ; Seiten ohne Auswahl: eine Zeile rollen
 jb .list
 mov bx,ROW_H
 imul bx
 mov bx,ax
 jmp .scr
.list:
 cmp word [v_nrows],0
 je .used
 mov bx,ax
 call sel_row                     ; AX = Zeile der Auswahl
 jnc .m1
 xor ax,ax                        ; noch keine: erste Zeile
 jmp .m2
.m1:
 add ax,bx
 js .used
 cmp ax,[v_nrows]
 jae .used
.m2:
 push ax
 mov word [v_msg],0
 call select_row
 pop ax
 call make_visible
 jmp .used

; AX = Zeile: rollt die Tabelle so weit, bis die Zeile zu sehen ist
make_visible:
 cmp word [v_win],0
 je .r
 mov bx,ROW_H
 mul bx
 mov dx,ax
 sub dx,[v_orgy]
 jl list_scroll                   ; darueber: Zeile an den oberen Rand
 add dx,ROW_H
 sub dx,[v_winh]
 jg list_scroll                   ; darunter: an den unteren Rand
.r:
 ret
; Tabelle um DX Punkte rollen (negativ = nach oben)
list_scroll:
 cmp word [v_win],0
 je .r
 push bp
 push dx
 mov bx,UI_RES
 KCALL 150                        ; GeodeGetResourceHandle
 pop dx
 mov si,O_LIST
 xor cx,cx
 xor bp,bp
 xor di,di
 mov ax,MSG_SCROLL
 KCALL 169                        ; ObjMessage
 push cs
 pop ds                           ; ObjMessage aendert DS
 pop bp
 cld
.r:
 ret

; ================================================================ Kopfbereich (Vis-Objekt)
vis_draw:
 ENTER_M
 mov byte [v_head],1
 mov [v_gs],bp
 call paint_head
 mov di,[v_gs]                    ; Breite geaendert: Fenster wurde
 KCALL 440                        ; vergroessert oder verkleinert
 cld
 cmp cx,[v_headw]
 je .r
 mov [v_headw],cx
 call refit
.r:
 LEAVE_M

vis_select:
 ENTER_M
 call head_click
 mov ax,0x8000
 LEAVE_M

; Klick im Kopfbereich (CX, DX): Reiter oder Spaltentitel
head_click:
 cmp dx,TAB_Y
 jb .r
 cmp dx,TITLE_Y
 jae .title
 mov ax,cx
 xor dx,dx
 or ax,ax
 js .r
 mov bx,TAB_W
 div bx
 mov bl,3
 cmp byte [v_page],P_GEN
 jb .n
 mov bl,6
.n:
 cmp al,bl
 jae .r
 cmp byte [v_page],P_GEN
 jb .go
 add al,P_GEN
.go:
 cmp al,[v_page]
 je .r
 jmp goto_page
.title:
 cmp byte [v_page],P_HEAP         ; sortiert werden nur die Listen
 jae .r
 ; Spalte suchen: v_colx = linke Grenzen der sechs Spalten
 mov bx,5
.c:
 mov si,bx
 shl si,1
 cmp cx,[main_left+si]
 jge .hit
 dec bx
 jnz .c
.hit:
 cmp bl,[v_sort]
 jne .new
 xor byte [v_sortd],1             ; gleiche Spalte: Richtung wechseln
 jmp .do
.new:
 mov [v_sort],bl
 mov byte [v_sortd],0
 cmp bl,3
 jb .do
 mov byte [v_sortd],1             ; Zahlen zuerst absteigend
.do:
 call page_setup
 call head_all
 jmp list_update
.r:
 ret

%include "system.inc"
%include "pages.inc"
%include "draw.inc"
%include "info.inc"
%include "berkwidth.inc"
%include "logo.inc"
%include "texts.inc"
%include "data.inc"
G1_FINISH
