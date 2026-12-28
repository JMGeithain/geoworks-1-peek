; SPDX-License-Identifier: Apache-2.0
; data.inc - Variablen und Puffer (liegen im Codesegment, DS = CS)

v_self:    dw 0                   ; eigenes Prozess-Handle
v_kseg:    dw 0                   ; Datensegment des Kernels, 0 = unbekannt
v_first:   dw 0                   ; erstes Handle
v_last:    dw 0                   ; Ende der Handle-Tabelle
v_lastp:   dw 0                   ; Adresse der Kernel-Variablen dafuer
v_timer:   dw 0
v_timerid: dw 0
v_win:     dw 0                   ; Fenster der Tabelle, 0 = zu
v_gs:      dw 0                   ; Grafikzustand beim Zeichnen
v_orgx:    dw 0                   ; sichtbarer Bereich der Tabelle
v_orgy:    dw 0
v_right:   dw 0
v_winh:    dw 0
v_doch:    dw 0                   ; zuletzt gemeldete Hoehe
v_nrows:   dw 0
v_row:     dw 0
v_rowy:    dw 0
v_srow:    dw 0xffff              ; Zeile der Auswahl
v_brow:    dw 0xffff
v_cend:    dw 0
v_clkt:    dw 0                   ; Doppelklick: Zeit und Zeile
v_clkr:    dw 0xffff
v_ng:      dw 0                   ; Zahl der Geoden
v_nold:    dw 0
v_nl:      dw 0                   ; Eintraege in lst
v_ndep:    dw 0
v_core:    dw 0
v_tseg:    dw 0                   ; zuletzt gesuchter Swap-Treiber
v_town:    dw 0
v_head:    db 0                   ; Kopfbereich schon gezeichnet
v_info:    db 0                   ; Info-Dialog offen
v_force:   db 0
v_mainpage: db P_APP
v_sort:    db 1                   ; Spalte 0..5, zuerst nach Name
v_sortd:   db 0                   ; 1 = absteigend
v_fit:     db 0                   ; 1 = Ansicht darf gerade wachsen (refit)
v_headw:   dw 0                   ; letzte Breite des Kopfbereichs
i_w:       dw 0
i_wt:      dw 0
bar_u:     dw 0
bar_f:     dw 0
tab_x:     dw 0
tab_i:     db 0
tab_sel:   db 0
b_h:       dw 0                   ; Speicherblock der aktuellen Zeile
b_addr:    dw 0
b_size:    dw 0
b_drv:     dw 0
b_swid:    dw 0
b_own:     dw 0
b_flg:     dw 0
map_lo:    dw 0
map_pass:  dw 0

; Alles von sums bis HEAD_CMP bestimmt, was im Kopfbereich steht; aendert
; sich nichts davon, wird er nicht neu gezeichnet.
S_HUSED equ 0                     ; Handles belegt
S_USED  equ 2                     ; Absaetze belegt
S_FREE  equ 4
S_FIX   equ 6
sums:      times 6 dw 0
v_msg:     dw 0                   ; Hinweis und Zusatztext, 0 = keiner
v_msgarg:  dw 0
v_msgn:    dw 0
v_sel:     dw 0                   ; Auswahl: Handle und Seriennummer
v_selser:  dw 0
v_page:    db P_APP
v_pause:   db 0
HEAD_CMP equ $-sums
sums_old:  times HEAD_CMP db 0

v_argname: times 10 db 0
v_mbuf:    times 80 db 0
cbuf:      times 256 db 0
mapsum:    times 20 dw 0
mapdo:     times 20 db 0
hash:      times 128 dw 0
order:     times MAXG dw 0
rowsum:    times MAXL dw 0
lst:       times MAXL dw 0
oldg:      times MAXG*4 dw 0
geodes:    times MAXG*G_SIZE db 0
