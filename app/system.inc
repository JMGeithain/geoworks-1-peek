; SPDX-License-Identifier: Apache-2.0
; system.inc - liest Handle-Tabelle und Kernbloecke des GEOS-1-Kernels.
; Es wird nirgends etwas in Kernel-Daten geschrieben.
;
; Aufbau eines Handles in GeoWorks 1.* (16 Byte, ermittelt an 1.28):
;   Speicherblock              sonst: Byte 1 = Art (F0h..FFh)
;   +0 Segment, 0 = nicht da     F3 frei          F4 Warteschlange
;   +2 Groesse in 16-Byte-Abs.   F5 Laufwerk      F6 Uhr
;   +4/+6 voriger/naechster      FA gesicherter Block
;   +8 Besitzer, 0 = freier      FC VM-Datei (+8 Datei-Handle)
;      Bereich im Heap           FD Datei        FE Thread
;   +A Flags, +B Sperrzaehler    +8 Besitzer (ausser F3, F5, FC)
; Ausgelagert: +4 = Eintrag des Swap-Treibers, +6 = dessen Kennung.
; Flags: 80 fest, 40 teilbar, 20 verwerfbar, 10 auslagerbar, 08 LMem,
;        02 verworfen, 01 ausgelagert.
; Thread: +0 aktuelle Prioritaet, +2 SP, +4 SS, +A Basisprioritaet,
;         +B CPU-Wert, +E Warteschlange.
;
; Kernblock einer Geode: +0 eigenes Handle, +2 Attribute, +4 Art,
;   +6 Version (4 Worte), +E Protokoll (2), +12 Seriennummer, +14 Name (8),
;   +1C Erweiterung (4), +20 Token (4), +24 Hersteller, +26 Referenzen,
;   +32 Exporte, +34/+36 Bibliotheken Anzahl/Tabelle (Segmente),
;   +38/+3A Ressourcen Anzahl/Handle-Tabelle, +42 Handle des Elternteils,
;   +46/+48 Anwendungsobjekt (nur Prozesse).

KERNEL_H  equ 0x10             ; der Kernel als Besitzer
F_FIX   equ 0x80
F_DISCARDABLE  equ 0x20
F_LMEM  equ 0x08
F_DISC  equ 0x02
F_SWAP  equ 0x01

; Datensatz je Geode
G_H     equ 0                  ; Handle des Kernblocks = ID
G_SER   equ 2
G_ATTR  equ 4
G_TYPE  equ 6                  ; 1 Anwendung, 2 Bibliothek, 3 Treiber, 0 Kernel
G_NAME  equ 8                  ; 8 Zeichen, mit Leerzeichen gefuellt
G_RAM   equ 16                 ; alles in Absaetzen zu 16 Byte
G_FIX   equ 18
G_LOCK  equ 20
G_SWAP  equ 22
G_DISC  equ 24
G_HND   equ 26
G_FILE  equ 28
G_THR   equ 30
G_CPU   equ 32
G_PEAK  equ 34
G_MIN   equ 36
G_CORE  equ 38                 ; Segment des Kernblocks
G_BLK   equ 40
G_SIZE  equ 42
MAXG    equ 80
MAXL    equ 400                ; Zeilen der Seiten Threads/Bloecke/...

; Kernel-Datensegment und Grenzen der Handle-Tabelle suchen.
; MemFree (Kernel 2) prueft jedes Handle so:
;   test bl,0Fh / jne / cmp bx,ANFANG / jb / cmp bx,[ENDE]
; Daraus lassen sich ANFANG und die Adresse von ENDE fuer jede Ausgabe des
; Kernels ablesen. Das Datensegment K erkennt man daran, dass K:0 = 10h,
; K:2 = 10h, K:4 = K ist und K:[eigenes DGROUP-Handle] unser DGROUP nennt.
sys_init:
 mov word [v_kseg],0
 mov ax,[cs:kref+1]               ; vom Lader eingesetzte Adresse von MemFree
 mov es,[cs:kref+3]
 mov di,ax
 mov cx,96
.f:
 cmp word [es:di],0xc3f6
 jne .fn
 cmp word [es:di+2],0x750f
 jne .fn
 cmp word [es:di+5],0xfb81
 jne .fn
 cmp word [es:di+11],0x1e3b
 je .found
.fn:
 inc di
 loop .f
 ret
.found:
 mov ax,[es:di+7]
 mov [v_first],ax
 mov ax,[es:di+13]
 mov [v_lastp],ax
 mov ax,es                        ; ab hier aufwaerts suchen
 mov si,[ss:0]                    ; Handle unseres DGROUP
 mov cx,0x4000
.k:
 mov es,ax
 cmp [es:4],ax
 jne .kn
 cmp word [es:0],KERNEL_H
 jne .kn
 cmp word [es:2],KERNEL_H
 jne .kn
 mov dx,ss
 cmp [es:si],dx
 je .ok
.kn:
 inc ax
 loop .k
 ret
.ok:
 mov [v_kseg],ax
 mov si,[v_lastp]
 mov ax,[es:si]
 mov [v_last],ax
 ret
; wird nie ausgefuehrt, liefert nur die Adresse von MemFree
kref:
 KCALL 2

; SI = Handle: CF = 0, wenn es in der Tabelle liegt
valid_handle:
 test si,15
 jnz .no
 cmp si,[v_first]
 jb .no
 cmp si,[v_last]
 jae .no
 clc
 ret
.no:
 stc
 ret

; AX = Segment eines Kernblocks: CF = 0, wenn es wirklich einer ist
valid_core:
 push si
 push es
 or ax,ax
 jz .no
 cmp ax,0xf000
 jae .no
 mov es,ax
 mov si,[es:0]
 call valid_handle
 jc .no
 mov es,[v_kseg]
 cmp [es:si],ax
 jne .no
 cmp [es:si+8],si
 jne .no
 clc
 jmp .r
.no:
 stc
.r:
 pop es
 pop si
 ret

; ES:SI = Handle -> AX = Geode, der es gehoert (0 = unbekannt oder frei)
owner_of:
 mov al,[es:si+1]
 cmp al,0xf0
 jb .mem
 cmp al,0xf3
 je .none
 cmp al,0xf5
 je .none
 cmp al,0xfc
 je .vm
 cmp al,0xf7                      ; F7..F9 Ereignisse: kein Besitzer
 jb .dir
 cmp al,0xfa
 jb .none
.dir:
 mov ax,[es:si+8]
 ret
.vm:
 push si
.vm2:
 mov si,[es:si+8]                 ; VM-Datei -> Datei -> Besitzer
 call valid_handle
 jc .vno
 cmp byte [es:si+1],0xfd
 jne .vno
 mov ax,[es:si+8]
 pop si
 ret
.vno:
 pop si
.none:
 xor ax,ax
 ret
.mem:
 mov ax,[es:si+8]
 push si
 mov si,ax
 call valid_handle
 jc .m1
 cmp byte [es:si+1],0xfc          ; Block einer VM-Datei
 je .vm2
.m1:
 pop si
 ret

; AX = Besitzer -> BX = Datensatz, CF = 1 wenn unbekannt.
; Kleine Streutabelle (128 Worte), damit auch ein XT schnell genug ist.
find_owner:
 push cx
 mov bx,ax
 mov cl,3
 shr bx,cl
.p:
 and bx,254
 mov cx,[hash+bx]
 jcxz .no
 xchg bx,cx
 cmp [bx+G_H],ax
 je .yes
 xchg bx,cx
 inc bx
 inc bx
 jmp .p
.yes:
 pop cx
 clc
 ret
.no:
 pop cx
 stc
 ret
; BX = Datensatz in die Streutabelle eintragen
hash_put:
 push si
 push cx
 mov si,[bx+G_H]
 mov cl,3
 shr si,cl
.p:
 and si,254
 cmp word [hash+si],0
 je .put
 inc si
 inc si
 jmp .p
.put:
 mov [hash+si],bx
 pop cx
 pop si
 ret

; ================================================================ Messung
snapshot:
 cmp word [v_kseg],0
 jne .go
 ret
.go:
 push cs
 pop es
 ; Hoechst- und Tiefstwerte der letzten Messung aufheben
 mov si,geodes
 mov di,oldg
 mov cx,[v_ng]
 mov [v_nold],cx
 jcxz .nold
.o:
 mov ax,[si+G_H]
 stosw
 mov ax,[si+G_SER]
 stosw
 mov ax,[si+G_PEAK]
 stosw
 mov ax,[si+G_MIN]
 stosw
 add si,G_SIZE
 loop .o
.nold:
 xor ax,ax
 mov di,hash
 mov cx,128
 rep stosw
 mov di,geodes
 mov cx,G_SIZE*MAXG/2
 rep stosw
 mov di,sums                      ; Summen
 mov cx,6
 rep stosw
 mov [v_ng],ax
 mov [v_nl],ax
 ; Datensatz 0 = Kernel
 mov bx,geodes
 mov word [bx+G_H],KERNEL_H
 mov si,s_kernel
 lea di,[bx+G_NAME]
 mov ax,'  '
 mov [di],ax
 mov [di+2],ax
 mov [di+4],ax
 mov [di+6],ax
.kn:
 lodsb
 or al,al
 jz .kd
 OUTB
 jmp .kn
.kd:
 call hash_put
 inc word [v_ng]
 add bx,G_SIZE
 ; 1. Durchgang: Geoden. Ein Kernblock gehoert sich selbst.
 mov es,[v_kseg]
 mov si,[v_first]
.c:
 cmp [es:si+8],si
 jne .cn
 mov ax,[es:si]
 call valid_core
 jc .cn
 cmp word [v_ng],MAXG
 jae .cn
 call read_core
 call hash_put
 inc word [v_ng]
 add bx,G_SIZE
.cn:
 add si,16
 cmp si,[v_last]
 jb .c
 ; 2. Durchgang: jedes Handle seinem Besitzer zurechnen
 mov si,[v_first]
.h:
 call account
 add si,16
 cmp si,[v_last]
 jb .h
 ; Hoechst- und Tiefstwerte
 mov si,geodes
 mov cx,[v_ng]
.p:
 call peak
 add si,G_SIZE
 loop .p
 ret

; ES:SI = Handle, AX = Segment des Kernblocks, BX = neuer Datensatz
read_core:
 push si
 push di
 push cx
 push es
 mov [bx+G_H],si
 mov [bx+G_CORE],ax
 pushf
 cli                              ; kurz: Block darf nicht verschwinden
 mov es,ax
 mov ax,[es:2]
 mov [bx+G_ATTR],ax
 mov ax,[es:4]
 mov [bx+G_TYPE],ax
 mov ax,[es:0x12]
 mov [bx+G_SER],ax
 mov si,0x14
 lea di,[bx+G_NAME]
 mov cx,4
.l:
 mov ax,[es:si]
 mov [di],ax
 inc si
 inc si
 inc di
 inc di
 loop .l
 popf
 pop es
 pop cx
 pop di
 pop si
 ret

; ES:SI = Handle
account:
 mov ax,[es:si]
 cmp ah,0xf0
 jae .other
 or ax,ax
 jz .away
 ; Block im Hauptspeicher
 mov dx,[es:si+2]                 ; DX = Groesse
 inc word [sums+S_HUSED]
 cmp word [es:si+8],0
 jne .used
 add [sums+S_FREE],dx             ; freier Bereich im Heap
 ret
.used:
 add [sums+S_USED],dx
 test byte [es:si+10],F_FIX
 jz .u1
 add [sums+S_FIX],dx
.u1:
 call owner_of
 call find_owner
 jc .r
 inc word [bx+G_HND]
 inc word [bx+G_BLK]
 add [bx+G_RAM],dx
 test byte [es:si+10],F_FIX
 jz .u2
 add [bx+G_FIX],dx
.u2:
 cmp byte [es:si+11],0
 je .list
 add [bx+G_LOCK],dx
.list:
 mov al,P_BLK
 jmp note
.away:                            ; ausgelagert, verworfen oder unbenutzt
 cmp word [es:si+8],0
 je .r
 inc word [sums+S_HUSED]
 mov dx,[es:si+2]
 call owner_of
 call find_owner
 jc .r
 inc word [bx+G_HND]
 test byte [es:si+10],F_DISC
 jnz .disc
 add [bx+G_SWAP],dx
 jmp .list
.disc:
 add [bx+G_DISC],dx
 jmp .list
.other:
 cmp ah,0xf3
 je .r
 inc word [sums+S_HUSED]
 call owner_of
 or ax,ax
 jz .r
 call find_owner
 jc .r
 inc word [bx+G_HND]
 mov al,[es:si+1]
 cmp al,0xfd
 jne .o1
 inc word [bx+G_FILE]
 ret
.o1:
 cmp al,0xfe
 jne .r
 inc word [bx+G_THR]
 mov al,[es:si+11]
 xor ah,ah
 add [bx+G_CPU],ax
 mov al,P_THR
 jmp note
.r:
 ret
; Handle SI fuer die Seite AL vormerken, wenn sie gerade gezeigt wird und
; BX die ausgewaehlte Geode ist
note:
 cmp al,[v_page]
 jne .r
 mov ax,[bx+G_H]
 cmp ax,[v_sel]
 jne .r
 mov bx,[v_nl]
 cmp bx,MAXL
 jae .r
 inc word [v_nl]
 shl bx,1
 mov [lst+bx],si
.r:
 ret

; SI = Datensatz: Hoechst- und Tiefstwert fortschreiben
peak:
 push cx
 push di
 mov ax,[si+G_RAM]
 mov [si+G_PEAK],ax
 mov [si+G_MIN],ax
 mov di,oldg
 mov cx,[v_nold]
 jcxz .r
.l:
 mov dx,[di]
 cmp dx,[si+G_H]
 jne .n
 mov dx,[di+2]
 cmp dx,[si+G_SER]
 jne .r
 mov dx,[di+4]
 cmp dx,ax
 jbe .a
 mov [si+G_PEAK],dx
.a:
 mov dx,[di+6]
 cmp dx,ax
 jae .r
 mov [si+G_MIN],dx
 jmp .r
.n:
 add di,8
 loop .l
.r:
 pop di
 pop cx
 ret
