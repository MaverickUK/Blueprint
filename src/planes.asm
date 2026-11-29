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
; And first_diff, below, which compares two frames.
;
; fb: that many pixels (a multiple of 8); planes: 4 x 8,000 bytes, one after another, edi
; pointing at the first byte to write in plane 0; pairs: 4,096 longs. So it can do a whole
; frame, or a strip of one. Changes eax, ecx, edx, esi, edi (see the #pragma aux in
; plat_dos.c).

        .386
        .model  flat
        .code
        public  to_planes

to_planes proc near
        add     ecx, esi
        push    ecx                     ; where the pixels end
next:
        mov     eax, [esi]              ; pixels 0-3, pixel 0 in the low byte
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
        mov     [edi], dl
        mov     [edi+8000], dh
        shr     edx, 16
        mov     [edi+16000], dl
        mov     [edi+24000], dh
        add     esi, 8
        inc     edi
        cmp     esi, [esp]
        jb      next
        pop     ecx
        ret
to_planes endp

; first_diff(a in esi, b in edi, n in ecx): eax is the index of the first of n 32-bit
; words at a and b that differ, or n if none do. plat_present uses it to find what changed
; since a page was last drawn. One instruction does the comparing: repe cmpsd compares a
; word of each and steps on, while they're the same and ecx counts down. On a 386 that's
; 9 clocks a word, where a loop in C takes over 20. Changes ecx, esi and edi.
        public  first_diff

first_diff proc near
        mov     eax, ecx
        jecxz   same                    ; nothing to compare
        cld                             ; forwards (it always is: but be sure)
        repe    cmpsd
        je      same                    ; ran out with the last pair equal: all the same
        sub     eax, ecx                ; stopped after the pair that differs
        dec     eax
same:
        ret
first_diff endp

        end
