; SPDX-License-Identifier: Apache-2.0
; draw.inc - alles, was zeichnet. v_gs haelt den Grafikzustand; die kleinen
; Routinen am Anfang erhalten alle Register.

; Aufteilung des Kopfbereichs
SUM_Y   equ 3                     ; Summenzeilen: Speicher, Handles (+16)
MSG_Y   equ 36                    ; Hinweiszeile
TAB_Y   equ 52                    ; Karteireiter
TITLE_Y equ 70                    ; Spaltentitel
TAB_W   equ 92
BAR_X   equ 70                    ; Balken der Summenzeilen
BAR_W   equ 128
MAP_X   equ 40                    ; Heap-Diagramm: 512 Punkte = 32 KB

; Farben (GEOS-Farbnummern)
C_PAPER equ 15
C_FACE  equ 7
C_DARK  equ 8
C_FIX   equ 1                     ; fest
C_MOV   equ 9                     ; beweglich
C_SELF  equ 4                     ; Auswahl, fest
C_SELM  equ 14                    ; Auswahl, beweglich
C_MARK  equ 1                     ; ausgewaehlte Zeile

%macro SAVE_ALL 0
 push ax
 push bx
 push cx
 push dx
 push si
 push di
 push bp
 push ds
 push es
%endmacro
%macro REST_ALL 0
 pop es
 pop ds
 pop bp
 pop di
 pop si
 pop dx
 pop cx
 pop bx
 pop ax
 cld
%endmacro

; AL = Farbe, AX..DX = Rechteck folgt in rect
set_area:
 SAVE_ALL
 mov di,[v_gs]
 xor ah,ah
 KCALL 355                        ; GrSetAreaColor
 REST_ALL
 ret
; AX, BX, CX, DX = links, oben, rechts, unten
rect:
 SAVE_ALL
 mov di,[v_gs]
 KCALL 336                        ; GrFillRect
 REST_ALL
 ret
set_text:                         ; AL = Textfarbe
 SAVE_ALL
 mov di,[v_gs]
 xor ah,ah
 KCALL 359                        ; GrSetTextColor
 REST_ALL
 ret
font10:                           ; Berkeley 10 Punkt, passt zu bw10
 SAVE_ALL
 mov di,[v_gs]
 mov cx,0x0202
 mov dx,10
 xor ah,ah
 KCALL 366                        ; GrSetFont
 REST_ALL
 ret
; SI = Text mit 0, AX = x, BX = y
text:
 cmp byte [si],0
 je .r
 SAVE_ALL
 mov di,[v_gs]
 xor cx,cx
 KCALL 330                        ; GrDrawText
 REST_ALL
.r:
 ret
; SI = Text -> DX = Breite in Punkten
text_w:
 push ax
 push bx
 push si
 xor dx,dx
 xor ah,ah
.l:
 lodsb
 or al,al
 jz .r
 sub al,0x20
 jb .l
 mov bx,ax
 mov al,[bw10+bx]
 add dx,ax
 jmp .l
.r:
 pop si
 pop bx
 pop ax
 ret
; SI = Text, AX = rechter Rand, BX = y
text_r:
 push ax
 push dx
 call text_w
 sub ax,dx
 call text
 pop dx
 pop ax
 ret

; ================================================================ Kopfbereich
; Zeichnen ausserhalb von MSG_VIS_DRAW: Grafikzustand vom Vis-Objekt holen.
; CF = 1, wenn das Fenster nicht offen ist
head_begin:
 cmp byte [v_head],0
 je .no
 push bp
 mov bx,VIS_RES
 KCALL 150                        ; GeodeGetResourceHandle
 mov si,VIS_CHUNK
 mov ax,MSG_VIS_GS
 mov di,0x8080
 KCALL 169                        ; ObjMessage -> BP = Grafikzustand
 push cs
 pop ds                           ; ObjMessage aendert DS
 cld
 mov [v_gs],bp
 or bp,bp
 pop bp
 jz .no
 clc
 ret
.no:
 stc
 ret
head_end:
 mov di,[v_gs]
 KCALL 212                        ; GrDestroyState
 cld
 ret

head_all:                         ; ganz neu
 call head_begin
 jc .r
 call paint_head
 call head_end
.r:
 ret
; nur Summen und Hinweiszeile, und nur wenn sie sich geaendert haben
head_update:
 push cs
 pop es
 mov si,sums
 mov di,sums_old
 mov cx,HEAD_CMP/2
 repe cmpsw
 je .r
 call head_begin
 jc .r
 call font10
 call paint_sums
 call paint_msg
 call head_end
.r:
 ret

paint_head:
 mov al,C_FACE
 call set_area
 xor ax,ax
 xor bx,bx
 mov cx,2500                      ; auch bei ganz grossem Fenster
 mov dx,HEAD_H
 call rect
 call font10
 mov al,0
 call set_text
 mov ax,8
 mov bx,SUM_Y
 mov si,s_mem
 call text
 add bx,16
 mov si,s_hnd
 call text
 call paint_sums
 call paint_msg
 call paint_tabs
 jmp paint_titles

; Balken und Zahlen fuer Speicher und Handles
paint_sums:
 push cs
 pop es
 mov si,sums                      ; Stand merken fuer head_update
 mov di,sums_old
 mov cx,HEAD_CMP/2
 rep movsw
 mov al,C_FACE
 call set_area
 mov ax,BAR_X
 mov bx,SUM_Y-1
 mov cx,WIN_W
 mov dx,SUM_Y+30
 call rect
 mov al,0
 call set_text
 cmp word [v_kseg],0
 jne .ok
 mov ax,BAR_X
 mov bx,SUM_Y
 mov si,s_unsup
 jmp text
.ok:
 ; Speicher
 mov ax,[sums+S_USED]
 mov cx,ax
 add cx,[sums+S_FREE]             ; CX = gesamt
 mov dx,[sums+S_FIX]
 mov bx,SUM_Y
 call bar
 mov di,cbuf
 call .kb
 mov si,s_t_of
 call put_str
 mov ax,cx
 call .kb
 mov si,s_t_kbused
 call put_str
 mov ax,[sums+S_FIX]
 call .kb
 mov si,s_t_kbfix
 call put_str
 mov ax,[sums+S_FREE]
 call .kb
 mov si,s_t_kbfree
 call put_str
 mov byte [cs:di],0
 mov si,cbuf
 mov ax,BAR_X+BAR_W+12
 mov bx,SUM_Y
 call text
 ; Handles
 mov ax,[v_last]
 sub ax,[v_first]
 mov cl,4
 shr ax,cl
 mov cx,ax                        ; CX = alle Plaetze
 mov ax,[sums+S_HUSED]
 xor dx,dx
 mov bx,SUM_Y+16
 call bar
 mov di,cbuf
 call put_dec
 mov si,s_t_of
 call put_str
 mov ax,cx
 call put_dec
 mov si,s_t_used
 call put_str
 mov ax,cx
 sub ax,[sums+S_HUSED]
 call put_dec
 mov si,s_t_free
 call put_str
 mov byte [cs:di],0
 mov si,cbuf
 mov ax,BAR_X+BAR_W+12
 mov bx,SUM_Y+16
 jmp text
.kb:                              ; Absaetze -> ganze KB
 push cx
 mov cl,6
 shr ax,cl
 pop cx
 jmp put_dec

; Balken: AX = belegt, CX = gesamt, DX = davon fest, BX = y
bar:
 push ax
 push cx
 push dx
 push si
 mov si,cx
 call .scale
 mov [bar_u],ax
 mov ax,dx
 call .scale
 mov [bar_f],ax
 mov al,C_DARK
 call set_area
 mov ax,BAR_X
 mov cx,BAR_X+BAR_W
 mov dx,bx
 add dx,11
 call rect
 mov al,C_PAPER
 call set_area
 inc ax
 mov ax,BAR_X+1
 dec cx
 inc bx
 dec dx
 call rect
 mov al,C_MOV
 call set_area
 mov ax,BAR_X+1
 mov cx,ax
 add cx,[bar_u]
 call rect
 cmp word [bar_f],0
 je .r
 mov al,C_FIX
 call set_area
 mov ax,BAR_X+1
 mov cx,ax
 add cx,[bar_f]
 call rect
.r:
 dec bx
 pop si
 pop dx
 pop cx
 pop ax
 ret
.scale:                           ; AX * (BAR_W-2) / SI
 push dx
 push bx
 mov bx,BAR_W-2
 mul bx
 or si,si
 jz .z
 cmp dx,si
 jae .z
 div si
 jmp .sr
.z:
 xor ax,ax
.sr:
 pop bx
 pop dx
 ret

; Hinweiszeile: Meldung, Auswahl oder Kurzanleitung
paint_msg:
 mov al,C_FACE
 call set_area
 xor ax,ax
 mov bx,MSG_Y-1
 mov cx,WIN_W
 mov dx,TAB_Y-2
 call rect
 mov al,0
 call set_text
 push cs
 pop es
 mov di,cbuf
 mov si,[v_msg]
 or si,si
 jz .sel
 call put_str
 mov si,[v_msgarg]
 or si,si
 jz .out
 call put_str
 jmp .out
.sel:
 cmp byte [v_pause],0
 je .s0
 mov si,s_paused
 call put_str
 jmp .out
.s0:
 call sel_rec
 jnc .s1
 mov si,s_nosel
 cmp byte [v_page],P_GEN
 jb .s2
 mov si,s_gone
.s2:
 call put_str
 jmp .out
.s1:
 mov si,s_sel
 cmp byte [v_page],P_GEN
 jb .s3
 mov si,s_more
.s3:
 call put_str
 lea si,[bx+G_NAME]
 call put_name
 mov ax,' ('
 OUTW
 mov ax,[bx+G_H]
 call put_hex
 mov al,')'
 OUTB
.out:
 mov byte [cs:di],0
 mov ax,8
 mov bx,MSG_Y
 mov si,cbuf
 jmp text

tabs_main: dw s_tab_app,s_tab_proc,s_tab_heap,0
tabs_det:  dw s_tab_gen,s_tab_mem,s_tab_thr,s_tab_dep,s_tab_blk,s_tab_map,0

; Karteireiter; der gewaehlte ist weiss und unten offen
paint_tabs:
 mov si,tabs_main
 mov dl,[v_page]
 cmp dl,P_GEN
 jb .go
 mov si,tabs_det
 sub dl,P_GEN
.go:
 mov [tab_sel],dl
 mov byte [tab_i],0
 mov word [tab_x],4
.l:
 cmp word [si],0
 je .r
 mov al,C_DARK                    ; Rahmen
 call set_area
 mov ax,[tab_x]
 mov bx,TAB_Y
 mov cx,ax
 add cx,TAB_W-4
 mov dx,TITLE_Y
 call rect
 mov al,C_FACE
 mov dl,[tab_i]
 cmp dl,[tab_sel]
 jne .c
 mov al,C_PAPER
.c:
 call set_area
 mov ax,[tab_x]
 inc ax
 mov bx,TAB_Y+1
 mov cx,ax
 add cx,TAB_W-6
 mov dx,TITLE_Y
 call rect
 push si
 mov si,[si]                      ; Beschriftung in die Mitte
 call text_w
 mov ax,TAB_W-4
 sub ax,dx
 sar ax,1
 add ax,[tab_x]
 mov bx,TAB_Y+3
 call text
 pop si
 inc si
 inc si
 inc byte [tab_i]
 add word [tab_x],TAB_W
 jmp .l
.r:
 ret

; Spaltentitel oder Legende des Diagramms
paint_titles:
 mov al,C_DARK
 call set_area
 xor ax,ax
 mov bx,TITLE_Y
 mov cx,2500
 mov dx,HEAD_H
 call rect
 mov al,15
 call set_text
 mov bl,[v_page]
 xor bh,bh
 shl bx,1
 mov si,[page_cols+bx]
 or si,si
 jz .map
 mov byte [tab_i],0
.l:
 mov ax,[si]
 cmp ax,0xffff
 je .r
 push si
 mov cx,[si+2]
 mov si,[si+4]
 mov bx,TITLE_Y+3
 call text_w
 jcxz .left
 sub ax,dx
.left:
 call text
 add ax,dx                        ; hinter dem Titel: Pfeil der Sortierung
 cmp byte [v_page],P_HEAP
 jae .n
 mov dl,[tab_i]
 cmp dl,[v_sort]
 jne .n
 call arrow
.n:
 pop si
 inc byte [tab_i]
 add si,6
 jmp .l
.r:
 mov al,0
 jmp set_text
.map:
 mov si,.leg
 mov ax,MAP_X
.m:
 cmp word [si],0
 je .r
 push ax
 mov al,[si+2]
 call set_area
 pop ax
 mov bx,TITLE_Y+4
 mov cx,ax
 add cx,14
 mov dx,TITLE_Y+13
 call rect
 cmp byte [si+2],C_SELM           ; Auswahl: links rot = fest
 jne .one
 push ax
 mov al,C_SELF
 call set_area
 pop ax
 sub cx,7
 call rect
.one:
 add ax,20
 push si
 mov si,[si]
 mov bx,TITLE_Y+3
 call text
 call text_w
 pop si
 add ax,dx
 add ax,22
 add si,4
 jmp .m
.leg: dw s_legend,7, s_lg_fix,C_FIX, s_lg_mov,C_MOV, s_lg_sel,C_SELM, s_lg_free,15, 0
; kleines Dreieck rechts von AX: nach oben aufsteigend, nach unten absteigend
arrow:
 push si
 mov si,ax
 add si,5
 mov al,15
 call set_area
 xor di,di                        ; DI = Zeile 0..3
.l:
 mov ax,3
 sub ax,di                        ; Einzug der Zeile
 cmp byte [v_sortd],0
 je .up
 mov ax,di
.up:
 mov cx,si
 add cx,8
 sub cx,ax
 add ax,si
 mov bx,TITLE_Y+6
 add bx,di
 mov dx,bx
 inc dx
 call rect
 inc di
 cmp di,4
 jb .l
 pop si
 ret

; ================================================================ Tabelle
; sichtbaren Bereich der Ansicht merken
win_bounds:
 mov di,[v_gs]
 KCALL 440                        ; GrGetWinBounds
 cld
 mov [v_orgx],ax
 mov [v_orgy],bx
 sub dx,bx
 inc dx
 mov [v_winh],dx
 mov [v_right],cx
 ret

; Der Ansicht sagen, wie hoch die Seite ist (nur bei Aenderung).
; Die Oberflaeche macht eine Ansicht nie hoeher als ihr Dokument. Deshalb
; ist das Dokument mindestens so hoch wie das Fenster, und wenn das Fenster
; groesser geworden sein kann, wird mit refit kurz ein sehr hohes gemeldet:
; die Ansicht waechst, soweit Platz ist, danach gilt wieder das richtige Mass.
refit:
 cmp word [v_win],0
 je doc_ret
 mov byte [v_fit],1
 mov ax,3000
 jmp doc_send
doc_size:
 cmp word [v_win],0
 je doc_ret
 cmp byte [v_fit],0
 jne doc_ret
 mov ax,[v_nrows]
 mov bx,ROW_H
 mul bx
 cmp ax,[v_winh]
 jae .h
 mov ax,[v_winh]
.h:
 cmp ax,[v_doch]
 je doc_ret
doc_send:
 mov [v_doch],ax
 mov dx,ax
 push bp
 push dx
 mov bx,UI_RES
 KCALL 150                        ; GeodeGetResourceHandle
 pop dx
 mov cx,2500
 mov si,O_LIST
 xor bp,bp
 mov ax,MSG_DOCSIZE
 xor di,di
 KCALL 169                        ; ObjMessage (Warteschlange)
 push cs
 pop ds                           ; ObjMessage aendert DS
 pop bp
 cld
doc_ret:
 ret

clear_sums:                       ; Pruefsummen: alle Zeilen neu zeichnen
 push cs
 pop es
 mov di,rowsum
 mov cx,MAXL
 xor ax,ax
 rep stosw
 ret

list_all:
 mov byte [v_force],1
 call list_update
 mov byte [v_force],0
 ret
list_update:
 mov di,[v_win]
 or di,di
 jz .r
 KCALL 211                        ; GrCreateState
 mov [v_gs],di
 cld
 call win_bounds
 call paint_list
 mov di,[v_gs]
 KCALL 212                        ; GrDestroyState
 cld
.r:
 ret

; Sichtbare Zeilen zeichnen. v_force = 1: alle, sonst nur geaenderte
paint_list:
 call font10
 mov al,[v_page]
 cmp al,P_HEAP
 je .map
 cmp al,P_MAP
 je .map
 call sel_row                     ; Zeile der Auswahl
 jnc .s
 mov ax,0xffff
.s:
 cmp byte [v_page],P_GEN
 jb .s1
 mov ax,0xffff
.s1:
 mov [v_srow],ax
 mov ax,[v_orgy]
 or ax,ax
 jns .o
 xor ax,ax
.o:
 xor dx,dx
 mov bx,ROW_H
 div bx
.l:                               ; AX = Zeile
 mov cx,ax
 push ax
 mov ax,ROW_H
 mul cx
 mov [v_rowy],ax
 pop ax
 mov bx,[v_orgy]
 add bx,[v_winh]
 cmp [v_rowy],bx
 jge .done
 cmp ax,[v_nrows]
 jae .rest
 push ax
 call paint_row
 pop ax
 inc ax
 jmp .l
.rest:                            ; darunter leer
 call blank_rest
.done:
 ret
.map:
 call paint_map
 mov ax,20*ROW_H
 mov [v_rowy],ax
 mov ax,20
 jmp blank_rest

; Flaeche unter der letzten Zeile (v_rowy) weiss; AX = Zahl der Zeilen
blank_rest:
 cmp byte [v_force],0
 jne .do
 cmp ax,[v_brow]
 je .r
.do:
 mov [v_brow],ax
 mov bx,[v_rowy]
 mov dx,[v_orgy]
 add dx,[v_winh]
 cmp bx,dx
 jge .r
 mov al,C_PAPER
 call set_area
 mov ax,[v_orgx]
 mov cx,[v_right]
 inc cx
 call rect
 cmp word [v_brow],0              ; gar keine Zeile
 jne .r
 mov al,C_DARK
 call set_text
 mov si,s_none
 mov ax,8
 inc bx
 call text
.r:
 ret

; AX = Zeile, v_rowy = oberer Rand
paint_row:
 mov [v_row],ax
 call fmt_row
 ; Pruefsumme ueber Text und Auswahl
 mov si,cbuf
 mov cx,[v_cend]
 sub cx,si
 mov dx,0x5a5a
 xor ah,ah
.c:
 lodsb
 rol dx,1
 add dx,ax
 loop .c
 mov ax,[v_row]
 cmp ax,[v_srow]
 jne .c1
 xor dx,0x8421
.c1:
 mov bx,ax
 shl bx,1
 cmp byte [v_force],0
 jne .draw
 cmp [rowsum+bx],dx
 jne .draw
 ret
.draw:
 mov [rowsum+bx],dx
 mov al,C_PAPER
 mov dl,0
 mov bx,[v_row]
 cmp bx,[v_srow]
 jne .col
 mov al,C_MARK
 mov dl,15
.col:
 call set_area
 mov al,dl
 call set_text
 mov ax,[v_orgx]
 mov bx,[v_rowy]
 mov cx,[v_right]
 inc cx
 mov dx,bx
 add dx,ROW_H
 call rect
 ; Spalten
 mov bl,[v_page]
 xor bh,bh
 shl bx,1
 mov bp,[page_cols+bx]
 mov si,cbuf
.t:
 cmp si,[v_cend]
 jae .r
 mov ax,[cs:bp]
 cmp ax,0xffff
 je .r
 mov bx,[v_rowy]
 inc bx
 cmp word [cs:bp+2],0
 je .left
 call text_r
 jmp .n
.left:
 call text
.n:
 lodsb                            ; hinter die 0
 or al,al
 jnz .n
 add bp,6
 jmp .t
.r:
 ret

; ================================================================ Heap-Diagramm
; 20 Streifen zu je 32 KB (2048 Absaetze), ein Punkt = 64 Byte.
; Zuerst wird je Streifen eine Pruefsumme gebildet; gezeichnet werden nur
; Streifen, in denen sich etwas getan hat. So flackert das Bild nicht.
paint_map:
 push cs
 pop es
 xor ax,ax
 mov di,mapsum
 mov cx,20
 rep stosw
 mov word [map_lo],0xffff
 mov word [map_pass],map_sum
 call map_blocks
 ; veraenderte Streifen loeschen und beschriften
 xor bx,bx
.l:
 mov byte [mapdo+bx],0
 mov si,bx
 shl si,1
 mov ax,[mapsum+si]
 cmp byte [v_force],0
 jne .d
 cmp ax,[rowsum+si]
 je .n
.d:
 mov [rowsum+si],ax
 mov byte [mapdo+bx],1
 call map_strip
.n:
 inc bx
 cmp bx,20
 jb .l
 mov word [map_pass],map_draw
 jmp map_blocks

; Streifen BX: weiss, links das Segment, vor dem Heap grau
map_strip:
 push bx
 mov al,C_PAPER
 call set_area
 mov ax,ROW_H
 mul bx
 mov [v_rowy],ax
 mov si,bx
 mov bx,ax
 mov ax,[v_orgx]
 mov cx,[v_right]
 inc cx
 mov dx,bx
 add dx,ROW_H
 call rect
 mov al,0
 call set_text
 mov ax,si                        ; Segment = Streifen * 800h
 mov cl,11
 shl ax,cl
 mov di,cbuf
 call put_hex
 mov byte [cs:di],0
 push si
 mov si,cbuf
 mov ax,6
 mov bx,[v_rowy]
 inc bx
 call text
 pop si
 mov ax,si
 shl ax,cl
 mov cx,[map_lo]                  ; tiefster Block im Heap
 sub cx,ax
 jbe .r
 mov dx,cx
 mov cl,2
 shr dx,cl
 cmp dx,512
 jbe .w
 mov dx,512
.w:
 mov al,C_FACE
 call set_area
 mov ax,MAP_X
 mov cx,ax
 add cx,dx
 mov bx,[v_rowy]
 inc bx
 mov dx,bx
 add dx,ROW_H-2
 call rect
.r:
 pop bx
 ret

; alle Bloecke des Heaps: map_pass wird je Streifen gerufen mit
; AX = Anfang, DX = Ende im Streifen (0..2048), BX = Streifen, CL = Farbe
map_blocks:
 mov si,[v_first]
.h:
 mov es,[v_kseg]
 mov ax,[es:si]
 or ax,ax
 jz .n
 cmp ax,0xa000
 jae .n
 mov dx,[es:si+2]
 or dx,dx
 jz .n
 add dx,ax                        ; DX = Ende
 cmp ax,[map_lo]
 jae .lo
 mov [map_lo],ax
.lo:
 mov cl,C_PAPER                   ; frei
 push ax
 cmp word [es:si+8],0
 je .col
 call owner_of
 mov cl,C_MOV
 cmp ax,[v_sel]
 jne .c1
 mov cl,C_SELM
.c1:
 test byte [es:si+10],F_FIX
 jz .col
 cmp cl,C_SELM
 mov cl,C_FIX
 jne .col
 mov cl,C_SELF
.col:
 pop ax
.s:                               ; in Streifen zerlegen
 push cx
 mov bx,ax
 mov cl,11
 shr bx,cl
 pop cx
 cmp bx,20
 jae .n
 push dx
 push ax
 push cx
 mov di,bx                        ; DI = Anfang des Streifens
 mov cl,11
 shl di,cl
 pop cx
 sub ax,di
 sub dx,di
 cmp dx,2048
 jbe .in
 mov dx,2048
.in:
 push di
 push si
 push cx
 call [map_pass]
 pop cx
 pop si
 pop di
 pop ax
 pop dx
 mov ax,di
 add ax,2048
 cmp ax,dx
 jb .s
.n:
 add si,16
 cmp si,[v_last]
 jb .h
 ret
map_sum:                          ; Pruefsumme, unabhaengig von der Reihenfolge
 shl bx,1
 mov di,ax
 rol di,1
 rol di,1
 rol di,1
 xor di,dx
 xor ch,ch
 add di,cx
 push ax
 mov ax,di
 mov di,0x6255
 push dx
 mul di
 xor ax,dx
 pop dx
 add [mapsum+bx],ax
 pop ax
 ret
map_draw:
 cmp byte [mapdo+bx],0
 je .r
 mov di,bx
 push ax
 mov al,cl
 call set_area
 pop ax
 cmp cl,C_PAPER                   ; frei ist schon weiss
 je .r
 mov cl,2
 shr ax,cl
 shr dx,cl
 add ax,MAP_X
 add dx,MAP_X
 mov cx,dx
 mov bx,cx
 sub bx,ax
 dec cx                           ; GrFillRect zeichnet den Rand mit
 cmp bx,4                         ; schmale Luecke zwischen den Bloecken
 jb .thin
 dec cx
.thin:
 cmp cx,ax
 ja .w
 mov cx,ax
 inc cx
.w:
 push ax
 mov ax,ROW_H
 mul di
 mov bx,ax
 inc bx
 pop ax
 mov dx,bx
 add dx,ROW_H-2
 call rect
.r:
 ret

; Klick ins Diagramm: Block suchen, Besitzer auswaehlen, Angaben zeigen
map_click:
 sub cx,MAP_X
 jb .out
 cmp cx,512
 jae .out
 shl cx,1
 shl cx,1
 mov ax,dx
 or ax,ax
 js .out
 xor dx,dx
 mov bx,ROW_H
 div bx
 cmp ax,20
 jae .out
 mov bx,cx
 mov cl,11
 shl ax,cl
 add bx,ax                        ; BX = Segment unter dem Mauszeiger
 mov es,[v_kseg]
 mov si,[v_first]
.l:
 mov ax,[es:si]
 or ax,ax
 jz .n
 cmp ax,0xa000
 jae .n
 cmp bx,ax
 jb .n
 add ax,[es:si+2]
 cmp bx,ax
 jb .hit
.n:
 add si,16
 cmp si,[v_last]
 jb .l
.out:
 ret
.hit:
 mov dx,[es:si+2]
 push cs
 pop es
 mov di,v_mbuf
 cmp byte [v_page],P_HEAP
 jne .txt
 push si
 mov es,[v_kseg]
 call owner_of
 push cs
 pop es
 call find_owner
 jc .nosel
 mov ax,[bx+G_H]
 mov [v_sel],ax
 mov ax,[bx+G_SER]
 mov [v_selser],ax
.nosel:
 pop si
.txt:                             ; "Handle 1234: 12,3 KB, beweglich, Besitzer x"
 push si
 mov si,s_c_handle
 call put_str
 pop si
 mov al,' '
 OUTB
 mov ax,si
 call put_hex
 mov ax,': '
 OUTW
 mov ax,dx
 call put_kb
 mov ax,', '
 OUTW
 mov es,[v_kseg]
 mov bx,[es:si+8]
 mov dl,[es:si+10]
 call owner_of
 push cs
 pop es
 mov si,s_lg_free
 or bx,bx
 jz .free
 mov si,s_p_fix
 test dl,F_FIX
 jnz .f1
 mov si,s_p_mov
.f1:
 call put_str
 mov si,s_own
 call put_str
 call put_owner
 jmp .e
.free:
 call put_str
.e:
 mov byte [cs:di],0
 mov word [v_msg],v_mbuf
 mov word [v_msgarg],0
 inc word [v_msgn]
 call head_update
 jmp list_update
