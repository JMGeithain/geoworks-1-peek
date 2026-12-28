; SPDX-License-Identifier: Apache-2.0
; pages.inc - welche Zeilen hat eine Seite und was steht darin?
;
; page_setup fuellt v_nrows (Zahl der Zeilen) und bei den Listen order[]
; (sortierte Datensaetze). fmt_row schreibt eine Zeile nach cbuf: die Texte
; der Spalten hintereinander, jeder mit 0 abgeschlossen. Wo die Spalten
; stehen, sagt die Spaltentabelle der Seite (page_cols).

; Spaltentabelle: x, Ausrichtung (0 links, 1 rechtsbuendig an x), Titel
cols_main:
 dw 8,0,s_c_id, 56,0,s_c_name, 160,0,s_c_stat
 dw 326,1,s_c_ram, 436,1,s_c_fix, 540,1,s_c_hnd, 0xffff
main_left: dw 0,48,152,250,334,450      ; linke Grenzen fuer den Mausklick
cols_kv:
 dw 8,0,s_c_item, 250,0,s_c_val, 0xffff
cols_thr:
 dw 8,0,s_c_handle, 142,1,s_c_cur, 212,1,s_c_base, 292,1,s_c_cpu
 dw 320,0,s_c_queue, 440,0,s_c_stack, 0xffff
cols_dep:
 dw 8,0,s_c_id, 56,0,s_c_name, 160,0,s_c_kind, 262,0,s_c_prot
 dw 340,0,s_c_dir, 0xffff
cols_blk:
 dw 8,0,s_c_handle, 120,1,s_c_size, 136,0,s_c_loc, 224,0,s_c_adr
 dw 284,0,s_c_cont, 380,0,s_c_prop, 552,1,s_c_lock, 0xffff

page_cols: dw cols_main,cols_main,0,cols_kv,cols_kv,cols_thr,cols_dep,cols_blk,0
page_fmt:  dw fmt_main,fmt_main,0,fmt_gen,fmt_mem,fmt_thr,fmt_dep,fmt_blk,0

; ================================================================ Zeilenzahl, Sortierung
page_setup:
 mov bl,[v_page]
 xor bh,bh
 shl bx,1
 jmp [ps_tab+bx]
ps_tab: dw ps_list,ps_list,ps_map,ps_gen,ps_mem,ps_n,ps_dep,ps_n,ps_map

ps_map:                           ; 20 Streifen zu 32 KB = 640 KB
 mov word [v_nrows],20
 ret
ps_gen:
 mov ax,GEN_ROWS
 jmp ps_if
ps_mem:
 mov ax,MEM_ROWS
ps_if:
 call sel_rec
 jnc .ok
 xor ax,ax                        ; Programm laeuft nicht mehr
.ok:
 mov [v_nrows],ax
 ret
ps_n:
 mov ax,[v_nl]
 mov [v_nrows],ax
 ret

; Abhaengigkeiten: erst was die Geode benutzt, dann wer sie benutzt.
; lst[] = Segment des anderen Kernblocks, Eintraege ab v_ndep = "wird benutzt"
ps_dep:
 mov word [v_nl],0
 mov word [v_ndep],0
 call sel_rec
 jc ps_n
 mov ax,[bx+G_CORE]
 or ax,ax
 jz ps_n
 call valid_core
 jc ps_n
 mov dx,ax                        ; DX = Segment der Auswahl
 mov es,ax
 mov cx,[es:0x34]
 mov si,[es:0x36]
 jcxz .used
 cmp cx,64
 ja .used
.l:
 mov ax,[es:si]
 inc si
 inc si
 call dep_add
 loop .l
.used:
 mov ax,[v_nl]
 mov [v_ndep],ax
 mov bx,geodes
 mov cx,[v_ng]
.g:
 mov ax,[bx+G_CORE]
 call valid_core
 jc .gn
 push cx
 mov es,ax
 mov cx,[es:0x34]
 mov si,[es:0x36]
 jcxz .g2
 cmp cx,64
 ja .g2
.g1:
 cmp [es:si],dx
 je .hit
 inc si
 inc si
 loop .g1
 jmp .g2
.hit:
 call dep_add
.g2:
 pop cx
.gn:
 add bx,G_SIZE
 loop .g
 jmp ps_n
dep_add:                          ; AX = Segment eines Kernblocks
 push bx
 call valid_core
 jc .r
 mov bx,[v_nl]
 cmp bx,MAXL
 jae .r
 inc word [v_nl]
 shl bx,1
 mov [lst+bx],ax
.r:
 pop bx
 ret

; Listen "Anwendungen" und "Prozesse"
ps_list:
 mov bx,geodes
 mov cx,[v_ng]
 xor di,di
 jcxz .e
.l:
 cmp byte [v_page],P_APP
 jne .take
 cmp word [bx+G_TYPE],1
 jne .n
.take:
 ; einfuegen: von hinten nach vorn verschieben, bis die Stelle passt
 mov si,di
.i:
 or si,si
 jz .put
 push bx
 push si
 mov ax,[order-2+si]
 xchg ax,bx                       ; AX = neu, BX = Vorgaenger
 call before                      ; CF = 1: AX gehoert vor BX
 pop si
 mov ax,bx
 pop bx
 jnc .put
 mov [order+si],ax
 dec si
 dec si
 jmp .i
.put:
 mov [order+si],bx
 inc di
 inc di
.n:
 add bx,G_SIZE
 loop .l
.e:
 shr di,1
 mov [v_nrows],di
 ret

; AX, BX = Datensaetze: CF = 1, wenn AX vor BX gehoert (nach v_sort/v_sortd)
before:
 push ax
 push cx
 push di
 push es
 cmp byte [v_sortd],0
 je .asc
 xchg ax,bx
 push bx
 call .cmp
 pop bx
 xchg ax,bx
 jmp .r
.asc:
 push bx
 call .cmp
 pop bx
.r:
 pop es
 pop di
 pop cx
 pop ax
 ret
.cmp:                             ; CF = 1, wenn AX kleiner als BX
 mov si,ax
 mov cl,[v_sort]
 cmp cl,1
 je .name
 cmp cl,2
 je .stat
 xor ch,ch
 mov di,cx
 shl di,1
 mov di,[.off+di]
 mov cx,[bx+di]
 push bx
 mov bx,di
 cmp [bx+si],cx
 pop bx
 ret
.off: dw G_H,0,0,G_RAM,G_FIX,G_HND
.name:
 push cs
 pop es
 push si
 lea di,[bx+G_NAME]
 lea si,[si+G_NAME]
 mov cx,8
.nl:
 mov al,[si]                      ; ohne Unterschied gross/klein
 mov ah,[di]
 or ax,0x2020
 cmp al,ah
 jne .nr
 inc si
 inc di
 loop .nl
 clc
.nr:
 pop si
 ret
.stat:                            ; erst Anwendungen, dann aktiv vor wartend
 mov cx,[si+G_TYPE]
 cmp cx,[bx+G_TYPE]
 jne .sr
 mov cx,[bx+G_CPU]
 cmp cx,[si+G_CPU]
.sr:
 ret

; AX = Zeile -> BX = Datensatz
row_rec:
 mov bx,ax
 shl bx,1
 mov bx,[order+bx]
 ret

; BX = Datensatz der Auswahl, CF = 1 wenn keine oder nicht mehr da. AX bleibt
sel_rec:
 push ax
 mov ax,[v_sel]
 or ax,ax
 jz .no
 call find_owner
 jc .no
 mov ax,[v_selser]
 cmp ax,[bx+G_SER]
 jne .no
 pop ax
 clc
 ret
.no:
 pop ax
 stc
 ret
; AX = Zeile der Auswahl, CF = 1 wenn nicht in der Liste. BX bleibt
sel_row:
 push bx
 push cx
 call sel_rec
 jc .no
 xor ax,ax
 mov cx,[v_nrows]
 jcxz .no
 push si
 mov si,order
.l:
 cmp [si],bx
 je .hit
 inc si
 inc si
 inc ax
 loop .l
 pop si
.no:
 stc
 jmp .r
.hit:
 pop si
 clc
.r:
 pop cx
 pop bx
 ret

; ================================================================ Texte zusammensetzen
; Alle put_* haengen an cbuf an (DI = Schreibzeiger, ES = CS)
put_str:                          ; SI = Text mit 0
 push ax
.l:
 lodsb
 or al,al
 jz .r
 OUTB
 jmp .l
.r:
 pop ax
 ret
; naechste Spalte
put_end:
 mov byte [cs:di],0
 inc di
 ret
put_dec:                          ; AX vorzeichenlos dezimal
 push ax
 push bx
 push cx
 push dx
 mov bx,10
 xor cx,cx
.d:
 xor dx,dx
 div bx
 push dx
 inc cx
 or ax,ax
 jnz .d
.o:
 pop ax
 add al,'0'
 OUTB
 loop .o
 pop dx
 pop cx
 pop bx
 pop ax
 ret
put_hex:                          ; AX vierstellig hexadezimal
 push ax
 push cx
 push dx
 mov dx,ax
 mov ch,4
.l:
 mov cl,4
 rol dx,cl
 mov al,dl
 and al,15
 add al,'0'
 cmp al,'9'
 jbe .o
 add al,7
.o:
 OUTB
 dec ch
 jnz .l
 pop dx
 pop cx
 pop ax
 ret
; AX = Absaetze zu 16 Byte -> "12,3 KB"
put_kb:
 push ax
 push bx
 push cx
 push dx
 push si
 mov dx,ax
 mov cl,6
 shr ax,cl
 call put_dec
 mov al,DEC_SEP
 OUTB
 mov ax,dx
 and ax,63
 mov bx,10
 mul bx
 mov cl,6
 shr ax,cl
 add al,'0'
 OUTB
 mov si,s_kb
 call put_str
 pop si
 pop dx
 pop cx
 pop bx
 pop ax
 ret
%ifdef LANG_EN
DEC_SEP equ '.'
%else
DEC_SEP equ ','
%endif
; SI = 8 Zeichen, Leerzeichen am Ende weglassen
put_name:
 push ax
 push cx
 push dx
 mov cx,8
 mov dx,di
.l:
 lodsb
 cmp al,' '
 jae .c
 mov al,' '
.c:
 OUTB
 cmp al,' '
 je .n
 mov dx,di
.n:
 loop .l
 mov di,dx
 pop dx
 pop cx
 pop ax
 ret
; BX = Datensatz: Name nach v_argname
copy_name:
 push ax
 push si
 push di
 push es
 push cs
 pop es
 mov di,v_argname
 lea si,[bx+G_NAME]
 call put_name
 mov byte [cs:di],0
 pop es
 pop di
 pop si
 pop ax
 ret
; AX = Handle einer Geode: ihr Name oder die Nummer
put_owner:
 push bx
 push si
 call find_owner
 jc .hex
 lea si,[bx+G_NAME]
 call put_name
 jmp .r
.hex:
 call put_hex
.r:
 pop si
 pop bx
 ret
put_yesno:                        ; ZF = 1: Nein
 mov si,s_yes
 jnz .r
 mov si,s_no
.r:
 jmp put_str
; AX = Art einer Geode
put_type:
 push bx
 mov bx,ax
 cmp bx,3
 jbe .k
 xor bx,bx
.k:
 shl bx,1
 mov si,[.t+bx]
 pop bx
 jmp put_str
.t: dw s_st_kern,s_st_app,s_st_lib,s_st_drv

; ================================================================ Zeilen
; AX = Zeile: cbuf fuellen
fmt_row:
 push es
 push cs
 pop es
 mov di,cbuf
 mov bl,[v_page]
 xor bh,bh
 shl bx,1
 call [page_fmt+bx]
 mov [v_cend],di
 pop es
 ret

fmt_main:
 call row_rec
 mov ax,[bx+G_H]
 call put_hex
 call put_end
 lea si,[bx+G_NAME]
 call put_name
 call put_end
 call put_state
 call put_end
 mov ax,[bx+G_RAM]
 call put_kb
 call put_end
 mov ax,[bx+G_FIX]
 call put_kb
 call put_end
 mov ax,[bx+G_HND]
 call put_dec
 jmp put_end
; Status: Anwendungen und Bibliotheken mit eigenem Thread aktiv/wartet
put_state:
 cmp word [bx+G_THR],0
 je .kind
 cmp word [bx+G_TYPE],1
 jne .kind
 mov si,s_st_act
 cmp word [bx+G_CPU],0
 jne .p
 mov si,s_st_wait
.p:
 jmp put_str
.kind:
 mov ax,[bx+G_TYPE]
 jmp put_type

; Seiten mit Eintrag/Wert: Tabelle aus Beschriftung und Routine. Die
; Routine bekommt BX = Datensatz, ES = CS, v_core = Segment (0 = Kernel)
gen_tab:
 dw s_o_name,g_name, s_o_token,g_token, s_o_id,g_id, s_o_kind,g_kind
 dw s_o_proc,g_proc, s_o_act,g_act, s_o_ver,g_ver, s_o_prot,g_prot
 dw s_o_parent,g_parent, s_o_ref,g_ref, s_o_res,g_res, s_o_libs,g_libs
 dw s_o_exp,g_exp, s_o_quit,g_quit
GEN_ROWS equ ($-gen_tab)/4
mem_tab:
 dw s_m_ram,G_RAM, s_m_fix,G_FIX, s_m_lock,G_LOCK, s_m_swap,G_SWAP
 dw s_m_disc,G_DISC, s_m_peak,G_PEAK, s_m_min,G_MIN
MEM_KB equ ($-mem_tab)/4          ; bis hier KB, danach einfache Zahlen
 dw s_m_blk,G_BLK, s_m_hnd,G_HND, s_m_file,G_FILE, s_m_thr,G_THR
MEM_ROWS equ ($-mem_tab)/4

fmt_gen:
 shl ax,1
 shl ax,1
 mov bp,ax
 mov si,[cs:gen_tab+bp]
 call put_str
 call put_end
 call sel_rec
 jc .r
 push es
 mov ax,[bx+G_CORE]
 call valid_core
 jnc .c
 xor ax,ax
.c:
 mov [v_core],ax
 call [cs:gen_tab+2+bp]
 pop es
.r:
 jmp put_end
; Wort AX = [Kernblock + SI], CF = 1 beim Kernel (hat keinen Kernblock)
core_word:
 push es
 mov ax,[v_core]
 or ax,ax
 jz .no
 mov es,ax
 mov ax,[es:si]
 pop es
 clc
 ret
.no:
 pop es
 mov byte [cs:di],'-'
 inc di
 stc
 ret
g_name:
 lea si,[bx+G_NAME]
 call put_name
 mov si,0x1c
 call core_word                   ; Erweiterung: 4 Zeichen
 jc .r
 mov byte [cs:di],'.'
 inc di
 OUTW
 mov si,0x1e
 call core_word
 OUTW
.r:
 ret
g_token:
 mov si,0x20
 call core_word
 jc .r
 mov dx,ax
 mov si,0x22
 call core_word
 mov cx,ax
 or ax,dx
 jnz .t
 mov byte [cs:di],'-'                ; Treiber haben oft keines
 inc di
 ret
.t:
 mov al,'"'
 OUTB
 mov ax,dx
 call .two
 mov ax,cx
 call .two
 mov al,'"'
 OUTB
 mov al,','
 OUTB
 mov si,0x24
 call core_word
 jmp put_dec
.two:
 call .one
 mov al,ah
.one:
 cmp al,' '
 jae .o
 mov al,'?'
.o:
 OUTB
.r:
 ret
g_id:
 mov ax,[bx+G_H]
 jmp put_hex
g_kind:
 mov ax,[bx+G_TYPE]
 jmp put_type
g_proc:
 cmp word [bx+G_THR],0
 jmp put_yesno
g_act:
 mov si,s_st_act
 cmp word [bx+G_CPU],0
 jne .p
 mov si,s_st_wait
.p:
 jmp put_str
g_ver:
 mov si,6
 mov cx,4
.l:
 call core_word
 jc .r
 call put_dec
 inc si
 inc si
 mov al,'.'
 OUTB
 loop .l
 dec di
.r:
 ret
g_prot:
 mov si,0x0e
 call core_word
 jc .r
 call put_dec
 mov al,'.'
 OUTB
 mov si,0x10
 call core_word
 call put_dec
.r:
 ret
g_parent:
 mov si,0x42
 call core_word
 jc .r
 jmp put_owner
.r:
 ret
g_ref:
 mov si,0x26
 jmp g_num
g_res:
 mov si,0x38
 jmp g_num
g_libs:
 mov si,0x34
 jmp g_num
g_exp:
 mov si,0x32
g_num:
 call core_word
 jc .r
 jmp put_dec
.r:
 ret
g_quit:
 call quit_class
 mov si,s_q_ok
 cmp ax,1
 jb .p
 mov si,s_q_sys
 je .p
 mov si,s_q_self
.p:
 jmp put_str

fmt_mem:
 mov dx,ax
 shl ax,1
 shl ax,1
 mov bp,ax
 mov si,[cs:mem_tab+bp]
 call put_str
 call put_end
 call sel_rec
 jc .r
 mov si,[cs:mem_tab+2+bp]
 mov ax,[bx+si]
 cmp dx,MEM_KB
 jae .n
 call put_kb
 jmp put_end
.n:
 call put_dec
.r:
 jmp put_end

; AX = Zeile -> SI = Eintrag aus lst[]
lst_get:
 mov si,ax
 shl si,1
 mov si,[lst+si]
 ret

; Thread SI in der Handle-Tabelle
fmt_thr:
 call lst_get
 push ds
 mov ds,[v_kseg]
 mov ax,si
 call put_hex
 call .end
 mov al,[si]
 xor ah,ah
 call put_dec
 call .end
 mov al,[si+10]
 xor ah,ah
 call put_dec
 call .end
 mov al,[si+11]
 xor ah,ah
 call put_dec
 call .end
 mov ax,[si+14]
 or ax,ax
 jnz .q
 mov al,'-'
 OUTB
 jmp .q2
.q:
 call put_hex
.q2:
 call .end
 mov ax,[si+4]
 call put_hex
 mov al,':'
 OUTB
 mov ax,[si+2]
 call put_hex
 call .end
 pop ds
 ret
.end:
 xor al,al
 OUTB
 ret

fmt_dep:
 mov dx,ax
 call lst_get
 mov ax,si
 call valid_core
 jc .r
 push es
 mov es,ax
 mov ax,[es:0]
 pop es
 call put_hex
 call put_end
 call find_owner
 jc .r
 push si
 lea si,[bx+G_NAME]
 call put_name
 call put_end
 mov ax,[bx+G_TYPE]
 call put_type
 pop ax
 mov [v_core],ax
 call put_end
 push dx
 call g_prot
 pop dx
 call put_end
 mov si,s_d_uses
 cmp dx,[v_ndep]
 jb .d
 mov si,s_d_used
.d:
 call put_str
 jmp put_end
.r:
 mov byte [cs:di],0
 ret

; Speicherblock SI
fmt_blk:
 call lst_get
 mov es,[v_kseg]
 mov ax,[es:si]
 mov [b_addr],ax
 mov ax,[es:si+2]
 mov [b_size],ax
 mov ax,[es:si+4]
 mov [b_drv],ax
 mov ax,[es:si+6]
 mov [b_swid],ax
 mov ax,[es:si+8]
 mov [b_own],ax
 mov ax,[es:si+10]
 mov [b_flg],ax                   ; Flags und Sperrzaehler
 mov [b_h],si
 push cs
 pop es
 mov ax,si
 call put_hex
 call put_end
 mov ax,[b_size]
 cmp ax,4096                      ; Byte, solange es in ein Wort passt
 jae .kb
 mov cl,4
 shl ax,cl
 call put_dec
 mov si,s_byte
 call put_str
 jmp .s
.kb:
 call put_kb
.s:
 call put_end
 ; Ort
 mov si,s_l_ram
 cmp word [b_addr],0
 jne .l1
 mov si,s_l_disc
 test byte [b_flg],F_DISC
 jnz .l1
 call put_tier
 jmp .l2
.l1:
 call put_str
.l2:
 call put_end
 ; Segment; bei ausgelagerten Bloecken bleibt es leer
 mov ax,[b_addr]
 or ax,ax
 jz .a
 call put_hex
.a:
 call put_end
 call put_content
 call put_end
 ; Eigenschaften
 mov si,s_p_fix
 test byte [b_flg],F_FIX
 jnz .p1
 mov si,s_p_mov
.p1:
 call put_str
 test byte [b_flg],F_DISCARDABLE
 jz .p2
 mov si,s_p_disc
 call put_str
.p2:
 call put_end
 mov al,[b_flg+1]
 xor ah,ah
 call put_dec
 jmp put_end

; Name des Swap-Treibers: b_drv zeigt auf dessen Eintrag im Kernel
; (Geschwindigkeit, Offset, Segment). Das Segment gehoert dem Treiber.
put_tier:
 mov si,[b_drv]
 or si,si
 jz .no
 cmp si,[v_first]
 jae .no
 push es
 mov es,[v_kseg]
 mov ax,[es:si+4]
 mov cx,[v_tseg]
 cmp ax,cx
 je .hit                          ; wie beim letzten Mal
 mov si,[v_first]
.l:
 cmp [es:si],ax
 je .f
 add si,16
 cmp si,[v_last]
 jb .l
 pop es
.no:
 mov si,s_l_swap
 jmp put_str
.f:
 mov [v_tseg],ax
 mov ax,[es:si+8]
 mov [v_town],ax
.hit:
 pop es
 mov ax,[v_town]
 push di
 call put_owner
 pop si
.up:                              ; "disk" -> "DISK"
 cmp si,di
 jae .r
 and byte [si],0xdf
 inc si
 jmp .up
.r:
 ret

; Was steckt in dem Block?
put_content:
 mov si,[b_h]
 mov ax,[b_own]
 cmp si,ax
 je .core
 cmp ax,[v_sel]
 jne .vm                          ; Besitzer ist eine VM-Datei
 call sel_rec
 jc .data
 mov ax,[bx+G_CORE]
 call valid_core
 jc .data
 push es
 mov es,ax
 mov cx,[es:0x38]                 ; Ressourcen der Geode
 mov bx,[es:0x3a]
 xor dx,dx
 jcxz .nres
 cmp cx,512
 ja .nres
.l:
 cmp [es:bx],si
 je .res
 inc bx
 inc bx
 inc dx
 loop .l
.nres:
 pop es
.data:
 mov si,s_b_data
 test byte [b_flg],F_LMEM
 jz .p
 mov si,s_b_lmem
.p:
 jmp put_str
.core:
 mov si,s_b_core
 jmp put_str
.vm:
 mov si,s_b_vm
 jmp put_str
.res:
 pop es
 mov si,s_b_res
 call put_str
 mov ax,dx
 jmp put_dec
