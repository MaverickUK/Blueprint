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
        mov     [edi+PLANE_STRIDE], dh
        shr     edx, 16
        mov     [edi+PLANE_STRIDE*2], dl
        mov     [edi+PLANE_STRIDE*3], dh
        add     esi, 8
        inc     edi
        cmp     esi, [esp]
        jb      next
        pop     ecx
        ret
to_planes endp


        end
