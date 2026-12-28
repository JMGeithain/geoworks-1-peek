; SPDX-License-Identifier: Apache-2.0
; info.inc - Dialog "Info ueber Peek", uebernommen aus BeispielApp 2.4 /
; Sokoban: ein echter GenSummons aus tools/postbuild.pl mit einer Ansicht
; fester Groesse, die hier bemalt wird. Schliessen mit OK, Enter oder ESC.

; Datei > Info ueber Peek
menu_info:
 ENTER_M
 mov byte [v_info],1
 mov ax,MSG_INITIATE
 call info_send
 LEAVE_M

; OK: der Dialog schliesst sich selbst, nur das Merkzeichen loeschen
info_ok:
 mov byte [cs:v_info],0
 retf

info_dismiss:
 mov byte [v_info],0
 mov ax,MSG_DISMISS
info_send:
 push bp
 push ax
 mov bx,UI_RES
 KCALL 150                        ; GeodeGetResourceHandle
 pop ax
 mov si,O_INFODLG
 mov di,0x80c0
 KCALL 169                        ; ObjMessage (call)
 push cs
 pop ds                           ; ObjMessage aendert DS
 pop bp
 cld
 ret

; CX = Fenster der Info-Ansicht
info_exposed:
 push word [v_gs]
 mov di,cx
 KCALL 211                        ; GrCreateState
 mov [v_gs],di
 KCALL 446                        ; GrBeginUpdate
 cld
 mov di,[v_gs]
 KCALL 440                        ; GrGetWinBounds
 cld
 sub cx,ax
 inc cx
 mov [i_w],cx
 mov al,C_FACE
 call set_area
 xor ax,ax
 xor bx,bx
 mov dx,1000
 call rect
 mov al,0
 call set_text
 mov si,info_lines
.l:
 mov ax,[si]                      ; Punktgroesse, 0 = Ende
 or ax,ax
 jz .logo
 call info_font
 mov bx,[si+2]
 push si
 mov si,[si+4]
 call center
 pop si
 add si,6
 jmp .l
.logo:
 mov ax,[i_w]
 sub ax,72
 sar ax,1
 mov bx,74
 mov si,logo_bmp
 mov di,[v_gs]
 xor cx,cx
 xor dx,dx
 KCALL 326                        ; GrDrawBitmap
 mov di,[v_gs]
 KCALL 447                        ; GrEndUpdate
 KCALL 212                        ; GrDestroyState
 cld
 pop word [v_gs]
 ret
info_lines:
 dw 18,8,s_i_name, 12,34,s_i_what, 12,52,s_i_ver
 dw 12,156,s_i_copy, 12,174,s_i_auth, 10,198,s_i_orig, 10,214,s_i_lic, 0

; AX = Punktgroesse 10, 12 oder 18: Schrift und Breitentabelle
info_font:
 mov word [i_wt],bw10
 cmp ax,12
 jb .s
 mov word [i_wt],bw12
 je .s
 mov word [i_wt],bw18
.s:
 SAVE_ALL
 mov dx,ax
 mov cx,0x0202
 xor ah,ah
 mov di,[v_gs]
 KCALL 366                        ; GrSetFont
 REST_ALL
 ret
; SI = Text mittig in Zeile BX
center:
 push si
 xor dx,dx
 xor ah,ah
.w:
 lodsb
 or al,al
 jz .e
 sub al,0x20
 jb .w
 mov di,ax
 add di,[i_wt]
 mov al,[di]
 add dx,ax
 jmp .w
.e:
 pop si
 mov ax,[i_w]
 sub ax,dx
 sar ax,1
 jmp text
