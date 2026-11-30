; planes.asm: turns the frame buffer (a byte a pixel) into the EGA's four planes. It is
; plat_present's inner loop, and the hottest code in the game, so it's written by hand:
; Watcom's version of the same C ran out of registers and spilled to the stack.
;
; The method is make_pairs' in plat_dos.c: read 4 pixels as a 32-bit word; each half is
; two pixels, an index into pairs[]; the entries for the four pairs of 8 pixels, shifted
; right by 0, 2, 4 and 6, ORed together, are one byte of each plane.
;
;   to_planes(fb in esi, planes in edi, pairs in ebx, pixels in ecx)
;
; fb: that many pixels (a multiple of 8); planes: 4 x 8,400 bytes, one after another, edi
; pointing at the first byte to write in plane 0; pairs: 4,096 longs. So it can do a whole
; frame, or a strip of one. Changes eax, ecx, edx, esi, edi (see the #pragma aux in
; plat_dos.c).

PLANE_STRIDE    equ     8400            ; planes[] in plat_dos.c: 42 bytes a line x 200

        .386
        .model  flat
        .code
        public  to_planes

to_planes proc near
        push    ebp
        mov     ebp, ecx                ; pixels left in the strip
next:
        mov     eax, [esi]              ; pixels 0-3, pixel 0 in the low byte
        cmp     eax, 01010101h          ; four pixels of blueprint paper (colour 1)
        jne     mixed
        cmp     dword ptr [esi+4], eax  ; eight paper pixels: just plane 0 is set
        jne     mixed
        mov     edx, 0ffh
        jmp     store_planes
mixed:
        movzx   ecx, ax                 ; pixels 0 and 1
        shr     eax, 16                 ; pixels 2 and 3
        mov     edx, [ebx+ecx*4]
        mov     eax, [ebx+eax*4]
        shr     eax, 2
        or      edx, eax
        mov     eax, [esi+4]            ; pixels 4-7
        movzx   ecx, ax
        shr     eax, 16
        mov     ecx, [ebx+ecx*4]
        mov     eax, [ebx+eax*4]
        shr     ecx, 4
        shr     eax, 6
        or      edx, ecx
        or      edx, eax                ; the four plane bytes, plane 0 lowest
store_planes:
        mov     [edi], dl
        mov     [edi+PLANE_STRIDE], dh
        shr     edx, 16
        mov     [edi+PLANE_STRIDE*2], dl
        mov     [edi+PLANE_STRIDE*3], dh
        add     esi, 8
        inc     edi
        sub     ebp, 8
        jnz     next
        pop     ebp
        ret
to_planes endp

; compare_cells(fb in esi, old in edi, flags in ebx, out in edx): for each of the screen's
; 40 x 25 cells of 8 x 8 pixels, from its flag: 0, out is 0; 2, out is 1; 1, out is 1 if
; the cell differs between fb and old, else 0. old is the old frame where the same part of
; the world was, so it may be offset from fb (the camera moved); a flag of 1 is only given
; where that's inside the old frame. Each cell is 16 compares written out, no loop: a mov
; and a cmp of 32 bits, about 13 clocks a word on a 386. Watcom's C for it ran out of
; registers. Most cells aren't flagged at all, so the flags are looked at four at a time
; first (a row is 40, so groups of four start at every fourth cell): four 0s are four 0s
; out, in one step. Changes eax, ebx, ecx, edx, esi, edi.
        public  compare_cells

compare_cells proc near
        push    ebp
        mov     ebp, 25                 ; rows of cells
cells_row:
        push    esi
        push    edi
        mov     ecx, 40                 ; cells along a row
cells_next:
        test    ecx, 3
        jnz     one_cell                ; not at the start of a group of four
        cmp     dword ptr [ebx], 0
        jne     one_cell
        mov     dword ptr [edx], 0      ; four cells not to be sent
        add     esi, 32
        add     edi, 32
        add     ebx, 4
        add     edx, 4
        sub     ecx, 4
        jnz     cells_next
        jmp     cells_row_end
one_cell:
        mov     al, [ebx]
        cmp     al, 1
        jb      same                    ; 0: not to be sent
        ja      differs                 ; 2: sent, whatever it holds
        mov     eax, [esi]
        cmp     eax, [edi]
        jne     differs
        mov     eax, [esi+4]
        cmp     eax, [edi+4]
        jne     differs
        mov     eax, [esi+320]
        cmp     eax, [edi+320]
        jne     differs
        mov     eax, [esi+324]
        cmp     eax, [edi+324]
        jne     differs
        mov     eax, [esi+640]
        cmp     eax, [edi+640]
        jne     differs
        mov     eax, [esi+644]
        cmp     eax, [edi+644]
        jne     differs
        mov     eax, [esi+960]
        cmp     eax, [edi+960]
        jne     differs
        mov     eax, [esi+964]
        cmp     eax, [edi+964]
        jne     differs
        mov     eax, [esi+1280]
        cmp     eax, [edi+1280]
        jne     differs
        mov     eax, [esi+1284]
        cmp     eax, [edi+1284]
        jne     differs
        mov     eax, [esi+1600]
        cmp     eax, [edi+1600]
        jne     differs
        mov     eax, [esi+1604]
        cmp     eax, [edi+1604]
        jne     differs
        mov     eax, [esi+1920]
        cmp     eax, [edi+1920]
        jne     differs
        mov     eax, [esi+1924]
        cmp     eax, [edi+1924]
        jne     differs
        mov     eax, [esi+2240]
        cmp     eax, [edi+2240]
        jne     differs
        mov     eax, [esi+2244]
        cmp     eax, [edi+2244]
        jne     differs
same:
        mov     byte ptr [edx], 0
        jmp     cells_step
differs:
        mov     byte ptr [edx], 1
cells_step:
        add     esi, 8
        add     edi, 8
        inc     ebx
        inc     edx
        dec     ecx
        jnz     cells_next
cells_row_end:
        pop     edi
        pop     esi
        add     esi, 2560               ; 8 lines of 320 on
        add     edi, 2560
        dec     ebp
        jnz     cells_row
        pop     ebp
        ret
compare_cells endp


        end
