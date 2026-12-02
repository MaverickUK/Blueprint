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
        extrn   _paper_planes:dword
        extrn   _canvas:dword
        extrn   _damage_runs:byte
        extrn   _live_mirror:dword
        extrn   _live_tails:dword
        extrn   _particle_gravity:dword
        extrn   _particle_drag:dword
        extrn   _particle_step:dword
        extrn   _particle_solid:byte
        extrn   _world:byte
        extrn   _world_w:dword
        extrn   _world_h:dword
        extrn   _live_dirty:word
        extrn   _live_colors:dword
        extrn   _stamp_marks:word
        extrn   _particle_rows:dword
        .code
        extrn   world_ignite_:near
        extrn   particle_trapped_fire_:near
        public  to_planes

to_planes proc near
        push    ebp
        mov     ebp, ecx                ; pixels left in the strip
next:
        mov     eax, [esi]              ; pixels 0-3, pixel 0 in the low byte
        cmp     eax, 01010101h          ; four pixels of blueprint paper (colour 1)
        jne     mixed
        cmp     dword ptr [esi+4], eax  ; eight paper pixels: one value for all of them
        jne     mixed
        mov     edx, _paper_planes      ; eight pixels of paper, as its four plane bytes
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
; ---- The particles, drawn (particle.c's planar_particles) ----
;
; draw_particles(first in esi, view in ebx) draws particles into the plane words (live.h's
; canvas) and marks the lines' damage, from first until one it leaves to the C code, and
; returns that one's address in eax. It leaves: the end mark (a particle of type 7, which
; the caller puts after the last one), a chunk (drawn as a box), and a particle on the
; screen's outermost pixels (whose stamp has to be clipped). Everything else, which is
; nearly all of them, is drawn here: there are hundreds a frame, and through a C loop that
; called a stamp for each, a particle cost a 486DLC about 350 clocks.
;
; The view (particle.c's ParticleView): +0 the camera's x less its panning (so a particle's
; x less this is its column in the plane words); +4 the panning plus 1; +8 the camera's y
; plus 1; +12 not 0 on the frames a fading chip isn't drawn; +16 not 0 to draw only every
; other particle (the "half" setting).
;
; In the loop: esi the particle, ebp where to go for the next one (so the stamps, which end
; the work on a particle, are shared by the two ways of stepping), [esp] to [esp+12] the
; view. For a stamp: edi the plane word the particle's pixel is in, ecx that line's damage
; word, dx the damage bits, ebx the ink where the stamp takes one, eax its work.

PARTICLE_SIZE   equ     24              ; particle.c's Particle
P_X             equ     0
P_Y             equ     4
P_LIFE          equ     16
P_TYPE          equ     18
P_COLOUR        equ     19
P_ODD           equ     21
MARKS_ROW       equ     656             ; particle.c's stamp_marks: 328 words for each reach

        public  draw_particles
draw_particles proc near
        push    ebp
        sub     esp, 16
        mov     eax, [ebx]
        mov     [esp], eax
        mov     eax, [ebx+4]
        mov     [esp+4], eax
        mov     eax, [ebx+8]
        mov     [esp+8], eax
        mov     eax, [ebx+12]
        mov     [esp+12], eax
        mov     ebp, offset every_particle
        cmp     dword ptr [ebx+16], 0
        je      short first_particle
        mov     ebp, offset every_other
first_particle:
        sub     esi, PARTICLE_SIZE
        jmp     ebp

every_other:
        add     esi, PARTICLE_SIZE
        cmp     byte ptr [esi+P_ODD], 0
        jne     every_other
        movzx   eax, byte ptr [esi+P_TYPE]
        jmp     dword ptr type_table[eax*4]
every_particle:
        add     esi, PARTICLE_SIZE
        movzx   eax, byte ptr [esi+P_TYPE]
        jmp     dword ptr type_table[eax*4]

; Where the particle is: edx its column in the plane words, edi its plane word, ecx its
; line's damage word, eax its pixel in the word (0 the leftmost). One on the screen's
; outermost pixels, or off it, doesn't come back from here.
locate  macro
        mov     edx, [esi+P_X]
        sar     edx, 8
        sub     edx, [esp]
        mov     eax, edx
        sub     eax, [esp+4]            ; x - 1
        cmp     eax, 318
        jae     outside
        mov     eax, [esi+P_Y]
        sar     eax, 8
        sub     eax, [esp+8]            ; y - 1
        cmp     eax, 198
        jae     outside_y
        mov     edi, _particle_rows[eax*4]
        lea     ecx, _live_dirty[eax*2+2]
        mov     eax, edx
        shr     eax, 3
        lea     edi, [edi+eax*4]
        mov     eax, edx
        and     eax, 7
        endm

own_ink macro
        movzx   ebx, byte ptr [esi+P_COLOUR]
        mov     ebx, _live_colors[ebx*4]
        endm

smoke:  locate
        mov     dx, _stamp_marks[edx*2+2*MARKS_ROW]
        cmp     word ptr [esi+P_LIFE], 25
        jg      short smoke_new
        jmp     dword ptr stamp_table[eax*4+1*32]
smoke_new:
        jmp     dword ptr stamp_table[eax*4+0*32]

fire:   locate
        mov     dx, _stamp_marks[edx*2]
        movsx   ebx, word ptr [esi+P_LIFE]
        cmp     ebx, 14
        jg      short fire_new
        cmp     ebx, 10
        jg      short fire_old
        jmp     dword ptr stamp_table[eax*4+4*32]
fire_new:
        jmp     dword ptr stamp_table[eax*4+2*32]
fire_old:
        jmp     dword ptr stamp_table[eax*4+3*32]

debris: cmp     word ptr [esi+P_LIFE], 30
        jge     short debris_shown
        cmp     dword ptr [esp+12], 0   ; fading: it flickers
        je      short debris_shown
        jmp     ebp
debris_shown:
        locate
        mov     dx, _stamp_marks[edx*2+1*MARKS_ROW]
        own_ink
        jmp     dword ptr stamp_table[eax*4+7*32]

shell:  locate
        mov     dx, _stamp_marks[edx*2+1*MARKS_ROW]
        own_ink
        jmp     dword ptr stamp_table[eax*4+6*32]

spark:  locate
        mov     dx, _stamp_marks[edx*2]
        cmp     word ptr [esi+P_LIFE], 8
        jg      short point
        jmp     dword ptr stamp_table[eax*4+4*32]   ; dying: red

blood:  locate
        mov     dx, _stamp_marks[edx*2]
point:  own_ink
        jmp     dword ptr stamp_table[eax*4+5*32]

; eax is x - 1 (outside) or y - 1 (outside_y), and not inside. On the outermost pixels (x 0
; or 319, y 0 or 199) it's the C code's; further out, it isn't drawn.
outside:
        cmp     eax, -1
        je      short leave_it
        cmp     eax, 318
        je      short leave_it
        jmp     ebp
outside_y:
        cmp     eax, -1
        je      short leave_it
        cmp     eax, 198
        je      short leave_it
        jmp     ebp
leave_it:
        mov     eax, esi
        add     esp, 16
        pop     ebp
        ret
draw_particles endp

        align 4
type_table label dword                  ; particle.h's P_ types, and 7 for the end mark
        dd offset spark, offset blood, offset debris, offset smoke
        dd offset fire, offset shell, offset leave_it, offset leave_it
stamp_table label dword                 ; eight shapes, each at eight places in a plane word
        dd offset smoke_cyan0, offset smoke_cyan1, offset smoke_cyan2, offset smoke_cyan3, offset smoke_cyan4, offset smoke_cyan5, offset smoke_cyan6, offset smoke_cyan7
        dd offset smoke_blue0, offset smoke_blue1, offset smoke_blue2, offset smoke_blue3, offset smoke_blue4, offset smoke_blue5, offset smoke_blue6, offset smoke_blue7
        dd offset fire_yellow0, offset fire_yellow1, offset fire_yellow2, offset fire_yellow3, offset fire_yellow4, offset fire_yellow5, offset fire_yellow6, offset fire_yellow7
        dd offset fire_red0, offset fire_red1, offset fire_red2, offset fire_red3, offset fire_red4, offset fire_red5, offset fire_red6, offset fire_red7
        dd offset red_point0, offset red_point1, offset red_point2, offset red_point3, offset red_point4, offset red_point5, offset red_point6, offset red_point7
        dd offset colour_point0, offset colour_point1, offset colour_point2, offset colour_point3, offset colour_point4, offset colour_point5, offset colour_point6, offset colour_point7
        dd offset colour_pair0, offset colour_pair1, offset colour_pair2, offset colour_pair3, offset colour_pair4, offset colour_pair5, offset colour_pair6, offset colour_pair7
        dd offset colour_square0, offset colour_square1, offset colour_square2, offset colour_square3, offset colour_square4, offset colour_square5, offset colour_square6, offset colour_square7

; The fixed inks below are colours as live.h's plane_code has them: light cyan 00FF0000h,
; light blue 0000FF00h, yellow FFFF0000h, light red FF000000h.
; Bits are one plane byte; the same mask applies in all four planes. An ink of 1 is the
; particle's own, in ebx: (word xor ink) and not mask, xor ink, is the word with the ink
; where the mask is. Other inks are the four plane bytes of a fixed colour.
paint_word macro displacement,bits,ink
        if bits ne 0
        mov eax,[edi+displacement]
        if ink eq 1
        xor eax,ebx
        and eax,not (bits*01010101h)
        xor eax,ebx
        else
        and eax,not (bits*01010101h)
        or eax,((bits*01010101h) and ink)
        endif
        mov [edi+displacement],eax
        endif
endm
; Shape numbers: dot, vertical fire, horizontal pair, square and smoke cross.
particle_stamp macro entry_name,kind,centre,leftbyte,middle,rightbyte,ink
entry_name:
        if (kind eq 1) or (kind eq 4)
        paint_word -168,centre,ink
        or word ptr [ecx-2],dx
        endif
        paint_word -4,leftbyte,ink
        paint_word 0,middle,ink
        paint_word 4,rightbyte,ink
        or word ptr [ecx],dx
        if kind eq 3
        paint_word 168,middle,ink
        paint_word 172,rightbyte,ink
        or word ptr [ecx+2],dx
        endif
        if kind eq 4
        paint_word 168,centre,ink
        or word ptr [ecx+2],dx
        endif
        jmp ebp
endm
        particle_stamp smoke_cyan0,04h,080h,01h,040h,00h,000FF0000h
        particle_stamp smoke_cyan1,04h,040h,00h,0A0h,00h,000FF0000h
        particle_stamp smoke_cyan2,04h,020h,00h,050h,00h,000FF0000h
        particle_stamp smoke_cyan3,04h,010h,00h,028h,00h,000FF0000h
        particle_stamp smoke_cyan4,04h,08h,00h,014h,00h,000FF0000h
        particle_stamp smoke_cyan5,04h,04h,00h,0Ah,00h,000FF0000h
        particle_stamp smoke_cyan6,04h,02h,00h,05h,00h,000FF0000h
        particle_stamp smoke_cyan7,04h,01h,00h,02h,080h,000FF0000h
        particle_stamp smoke_blue0,04h,080h,01h,040h,00h,00000FF00h
        particle_stamp smoke_blue1,04h,040h,00h,0A0h,00h,00000FF00h
        particle_stamp smoke_blue2,04h,020h,00h,050h,00h,00000FF00h
        particle_stamp smoke_blue3,04h,010h,00h,028h,00h,00000FF00h
        particle_stamp smoke_blue4,04h,08h,00h,014h,00h,00000FF00h
        particle_stamp smoke_blue5,04h,04h,00h,0Ah,00h,00000FF00h
        particle_stamp smoke_blue6,04h,02h,00h,05h,00h,00000FF00h
        particle_stamp smoke_blue7,04h,01h,00h,02h,080h,00000FF00h
        particle_stamp fire_yellow0,01h,080h,00h,080h,00h,0FFFF0000h
        particle_stamp fire_yellow1,01h,040h,00h,040h,00h,0FFFF0000h
        particle_stamp fire_yellow2,01h,020h,00h,020h,00h,0FFFF0000h
        particle_stamp fire_yellow3,01h,010h,00h,010h,00h,0FFFF0000h
        particle_stamp fire_yellow4,01h,08h,00h,08h,00h,0FFFF0000h
        particle_stamp fire_yellow5,01h,04h,00h,04h,00h,0FFFF0000h
        particle_stamp fire_yellow6,01h,02h,00h,02h,00h,0FFFF0000h
        particle_stamp fire_yellow7,01h,01h,00h,01h,00h,0FFFF0000h
        particle_stamp fire_red0,01h,080h,00h,080h,00h,0FF000000h
        particle_stamp fire_red1,01h,040h,00h,040h,00h,0FF000000h
        particle_stamp fire_red2,01h,020h,00h,020h,00h,0FF000000h
        particle_stamp fire_red3,01h,010h,00h,010h,00h,0FF000000h
        particle_stamp fire_red4,01h,08h,00h,08h,00h,0FF000000h
        particle_stamp fire_red5,01h,04h,00h,04h,00h,0FF000000h
        particle_stamp fire_red6,01h,02h,00h,02h,00h,0FF000000h
        particle_stamp fire_red7,01h,01h,00h,01h,00h,0FF000000h
        particle_stamp red_point0,00h,080h,00h,080h,00h,0FF000000h
        particle_stamp red_point1,00h,040h,00h,040h,00h,0FF000000h
        particle_stamp red_point2,00h,020h,00h,020h,00h,0FF000000h
        particle_stamp red_point3,00h,010h,00h,010h,00h,0FF000000h
        particle_stamp red_point4,00h,08h,00h,08h,00h,0FF000000h
        particle_stamp red_point5,00h,04h,00h,04h,00h,0FF000000h
        particle_stamp red_point6,00h,02h,00h,02h,00h,0FF000000h
        particle_stamp red_point7,00h,01h,00h,01h,00h,0FF000000h
        particle_stamp colour_point0,00h,080h,00h,080h,00h,01h
        particle_stamp colour_point1,00h,040h,00h,040h,00h,01h
        particle_stamp colour_point2,00h,020h,00h,020h,00h,01h
        particle_stamp colour_point3,00h,010h,00h,010h,00h,01h
        particle_stamp colour_point4,00h,08h,00h,08h,00h,01h
        particle_stamp colour_point5,00h,04h,00h,04h,00h,01h
        particle_stamp colour_point6,00h,02h,00h,02h,00h,01h
        particle_stamp colour_point7,00h,01h,00h,01h,00h,01h
        particle_stamp colour_pair0,02h,080h,00h,0C0h,00h,01h
        particle_stamp colour_pair1,02h,040h,00h,060h,00h,01h
        particle_stamp colour_pair2,02h,020h,00h,030h,00h,01h
        particle_stamp colour_pair3,02h,010h,00h,018h,00h,01h
        particle_stamp colour_pair4,02h,08h,00h,0Ch,00h,01h
        particle_stamp colour_pair5,02h,04h,00h,06h,00h,01h
        particle_stamp colour_pair6,02h,02h,00h,03h,00h,01h
        particle_stamp colour_pair7,02h,01h,00h,01h,080h,01h
        particle_stamp colour_square0,03h,080h,00h,0C0h,00h,01h
        particle_stamp colour_square1,03h,040h,00h,060h,00h,01h
        particle_stamp colour_square2,03h,020h,00h,030h,00h,01h
        particle_stamp colour_square3,03h,010h,00h,018h,00h,01h
        particle_stamp colour_square4,03h,08h,00h,0Ch,00h,01h
        particle_stamp colour_square5,03h,04h,00h,06h,00h,01h
        particle_stamp colour_square6,03h,02h,00h,03h,00h,01h
        particle_stamp colour_square7,03h,01h,00h,01h,080h,01h
; ---- The particles, moved (particle.c's particles_update) ----
;
; update_particles(first in esi, where to say how it was left in ebx) steps particles on a
; tick, from first, for as long as they're ones that need nothing but arithmetic:
;   - one at rest: every eighth tick of its life, it looks whether its floor is still there;
;   - a wisp of smoke or fire that has stopped inside a solid tile: it stays (the fire tries
;     to light the tile, which is the C code's particle_trapped_fire);
;   - one in flight whose step crosses into no solid tile: gravity, drag from the type's
;     table, the new place; and fire lights gas it passes through (world_ignite).
; It returns the first particle that's something else, in eax, with [ebx] saying how:
;   0  it's about to die (its life is 1 or less), or it's the end mark, a particle with a
;      life of 1 that the caller puts after the last one: nothing has been done to it;
;   1  its life has been counted down, and nothing else: it hits a wall, or it's faster
;      than the drag tables go. particle.c's update_one moves it.
; The C code deals with that one and calls again from the next: so the particles are still
; taken strictly in order, which matters because some of them draw random numbers.
;
; A particle here cost a 486DLC about 300 clocks through the C loop and its call to
; update_one; most of them, most of the time, are one of the three cases above.

P_VX            equ     8
P_VY            equ     12
P_RESTING       equ     20
T_SMOKE         equ     3               ; particle.h's P_SMOKE, P_FIRE, P_BLOOD
T_FIRE          equ     4
T_BLOOD         equ     1
DRAG_LIMIT      equ     2048            ; particle.c: the drag tables' reach either side of 0
WORLD_ROW       equ     1120            ; world.h: MAX_MAP_W cells of 7 bytes
CELL_GAS        equ     3
GAS_IGNITE      equ     6

        public  update_particles
update_particles proc near
        push    ebp
        push    ebx
        sub     esi, PARTICLE_SIZE
moved:
        add     esi, PARTICLE_SIZE
        movsx   eax, word ptr [esi+P_LIFE]
        cmp     eax, 1
        jle     dying
        dec     eax
        mov     [esi+P_LIFE], ax
        cmp     byte ptr [esi+P_RESTING], 0
        jne     at_rest
        movzx   ebx, byte ptr [esi+P_TYPE]
        mov     ecx, [esi+P_VX]
        mov     edx, [esi+P_VY]
        mov     eax, ecx
        or      eax, edx
        jnz     short flying
        cmp     ebx, T_SMOKE
        je      stopped
        cmp     ebx, T_FIRE
        je      stopped
flying:                                 ; ebx its type, ecx and edx its velocity
        add     edx, _particle_gravity[ebx*4]
        lea     eax, [ecx+DRAG_LIMIT]
        cmp     eax, 2*DRAG_LIMIT
        jae     not_simple
        lea     eax, [edx+DRAG_LIMIT]
        cmp     eax, 2*DRAG_LIMIT
        jae     not_simple
        mov     eax, _particle_drag[ebx*4]
        movsx   ecx, word ptr [eax+ecx*2]       ; the velocity after drag
        movsx   edx, word ptr [eax+edx*2]
        mov     edi, [esi+P_X]
        add     edi, ecx                ; where it would be, across
        mov     eax, edi
        sar     eax, 11                 ; that tile's column
        cmp     eax, 256
        jae     not_simple
        mov     ebp, [esi+P_Y]
        mov     ebx, ebp
        sar     ebx, 11                 ; the row it's in
        cmp     ebx, 64
        jae     not_simple
        shl     ebx, 8
        cmp     byte ptr _particle_solid[ebx+eax], 0
        jne     not_simple
        mov     ebx, ebp
        add     ebp, edx                ; where it would be, down
        xor     ebx, ebp
        cmp     ebx, 2048               ; still in the same row of tiles?
        jb      short open_air
        mov     ebx, ebp
        sar     ebx, 11
        cmp     ebx, 64
        jae     not_simple
        shl     ebx, 8
        cmp     byte ptr _particle_solid[ebx+eax], 0
        jne     not_simple
open_air:
        mov     [esi+P_X], edi
        mov     [esi+P_Y], ebp
        mov     [esi+P_VX], ecx
        mov     [esi+P_VY], edx
        cmp     byte ptr [esi+P_TYPE], T_FIRE
        jne     moved
        sar     ebp, 11                 ; fire lights the gas in the tile it's now in
        test    eax, eax
        jle     moved
        test    ebp, ebp
        jle     moved
        cmp     eax, _world_w
        jge     moved
        cmp     ebp, _world_h
        jge     moved
        imul    ebx, ebp, WORLD_ROW
        lea     edx, [eax*8]
        sub     edx, eax
        cmp     byte ptr _world[ebx+edx+CELL_GAS], GAS_IGNITE
        jb      moved
        mov     edx, ebp
        call    world_ignite_           ; (column in eax, row in edx)
        jmp     moved

not_simple:
        mov     eax, esi
        pop     ebx
        mov     dword ptr [ebx], 1
        pop     ebp
        ret

stopped:                                ; smoke or fire with no velocity: ebx its type
        mov     eax, [esi+P_X]
        mov     edx, [esi+P_Y]
        mov     ecx, _particle_step[ebx*4]      ; how far gravity alone would take it
        add     ecx, edx
        xor     ecx, edx
        cmp     ecx, 2048               ; out of its row of tiles: it moves
        jae     short not_stuck
        sar     eax, 11
        cmp     eax, 256
        jae     short not_stuck
        sar     edx, 11
        cmp     edx, 64
        jae     short not_stuck
        mov     ecx, edx
        shl     ecx, 8
        cmp     byte ptr _particle_solid[ecx+eax], 0
        je      short not_stuck
        cmp     ebx, T_FIRE             ; inside a solid tile: it stays there
        jne     moved
        call    particle_trapped_fire_  ; (column in eax, row in edx)
        jmp     moved
not_stuck:
        xor     ecx, ecx
        xor     edx, edx
        jmp     flying

at_rest:                                ; eax its life: every eighth tick, is its floor there?
        test    al, 7
        jnz     moved
        mov     eax, [esi+P_X]
        sar     eax, 11
        cmp     eax, 256
        jae     moved
        mov     edx, [esi+P_Y]
        sar     edx, 8
        inc     edx                     ; the pixel under it
        sar     edx, 3
        cmp     edx, 64
        jae     moved
        shl     edx, 8
        cmp     byte ptr _particle_solid[edx+eax], 0
        jne     moved
        cmp     byte ptr [esi+P_TYPE], T_BLOOD  ; blood stays where it stuck
        je      moved
        mov     byte ptr [esi+P_RESTING], 0
        jmp     moved

dying:
        mov     eax, esi
        pop     ebx
        mov     dword ptr [ebx], 0
        pop     ebp
        ret
update_particles endp
; ---- The damaged lines (live.c's live_begin, plat_dos.c's live_present) ----
;
; A line's damage is a mask of 11 bits, each four plane words (live.h); damage_runs has,
; for each mask, its runs of words as (first, end) byte pairs, ended by a pair of zeros, 16
; bytes a mask. Both passes below visit the 200 lines and, on a damaged one, its runs.

LINES           equ     200
LINE_BYTES      equ     168             ; live.h's STRIDE plane words

; restore_rows(the paper under the screen's top left word in esi, bytes from one line of
; paper to the next in edx, plane words shown on a line in ecx): the damaged runs of each
; line of the canvas copied back from the paper.
        public  restore_rows
restore_rows proc near
        push    ebp
        push    ebx
        push    ecx                     ; [esp]: words shown (40, or 41 when panned)
        mov     ebp, offset _canvas
        xor     ebx, ebx
restore_line:
        movzx   eax, word ptr _live_dirty[ebx]
        test    eax, eax
        jz      short restore_next
        shl     eax, 4
        add     eax, offset _damage_runs
restore_run:
        movzx   ecx, byte ptr [eax+1]   ; the run's end
        movzx   edi, byte ptr [eax]     ; its first word
        cmp     ecx, [esp]
        jbe     short restore_some
        mov     ecx, [esp]
restore_some:
        sub     ecx, edi
        jbe     short restore_next      ; the end of the list (or all past the screen's edge)
        push    esi
        lea     esi, [esi+edi*4]
        lea     edi, [ebp+edi*4]
        rep     movsd
        pop     esi
        add     eax, 2
        jmp     restore_run
restore_next:
        add     esi, edx
        add     ebp, LINE_BYTES
        add     ebx, 2
        cmp     ebx, 2*LINES
        jb      restore_line
        pop     ecx
        pop     ebx
        pop     ebp
        ret
restore_rows endp

; Compares ecx plane words at esi (the canvas) with those at edi (the page's mirror: what
; video memory holds, as plane words, at 4 bytes for each byte of a plane's address). Each
; word that differs is copied to the mirror, and each of its four plane bytes that differs
; is added to that plane's list (plat_dos.c's live_tails) as a record of one word: the
; byte's address in the plane, times 256, plus the byte. Uses eax, ebx, edx, ebp.
compare_run macro
        local   scan, plane1, plane2, plane3, more, same
scan:   repe    cmpsd
        je      same
        mov     eax, [esi-4]            ; the canvas's word
        mov     edx, [edi-4]
        mov     [edi-4], eax
        xor     edx, eax                ; the bits that differ, a byte a plane
        lea     ebx, [edi-4]
        sub     ebx, offset _live_mirror
        shl     ebx, 6                  ; the address, in bits 8 up
        test    dl, dl
        jz      short plane1
        mov     ebp, _live_tails
        mov     bl, al
        mov     [ebp], ebx
        add     ebp, 4
        mov     _live_tails, ebp
plane1: test    dh, dh
        jz      short plane2
        mov     ebp, _live_tails+4
        mov     bl, ah
        mov     [ebp], ebx
        add     ebp, 4
        mov     _live_tails+4, ebp
plane2: shr     edx, 16
        jz      short more
        shr     eax, 16
        test    dl, dl
        jz      short plane3
        mov     ebp, _live_tails+8
        mov     bl, al
        mov     [ebp], ebx
        add     ebp, 4
        mov     _live_tails+8, ebp
plane3: test    dh, dh
        jz      short more
        mov     ebp, _live_tails+12
        mov     bl, ah
        mov     [ebp], ebx
        add     ebp, 4
        mov     _live_tails+12, ebp
more:   test    ecx, ecx
        jnz     scan
same:
        endm

; compare_words(canvas words in esi, their mirror in edi, how many in ecx): one run.
        public  compare_words
compare_words proc near
        push    ebp
        compare_run
        pop     ebp
        ret
compare_words endp

; compare_rows(the page's damage when it was last drawn in esi, the mirror of the word at
; the screen's top left in edi, plane words shown on a line in ecx): on every line damaged
; then or now, each run of the damage compared with the mirror. The camera hasn't moved
; since the page was drawn, so the canvas and the mirror line up word for word.
;   [esp] words shown; +4 the old damage; +8 the mirror less the canvas; +12 the line's
;   canvas; +16 twice the line's number; +20 the line's next run
        public  compare_rows
compare_rows proc near
        push    ebp
        sub     esp, 24
        mov     [esp], ecx
        mov     [esp+4], esi
        sub     edi, offset _canvas
        mov     [esp+8], edi
        mov     ebp, offset _canvas
        xor     ebx, ebx
compare_line:
        mov     eax, [esp+4]
        mov     dx, [eax+ebx]
        or      dx, word ptr _live_dirty[ebx]
        jnz     short compare_damaged
compare_next:
        add     ebp, LINE_BYTES
        add     ebx, 2
        cmp     ebx, 2*LINES
        jb      compare_line
        add     esp, 24
        pop     ebp
        ret
compare_damaged:
        movzx   edx, dx
        shl     edx, 4
        add     edx, offset _damage_runs
        mov     [esp+12], ebp
        mov     [esp+16], ebx
        mov     [esp+20], edx
compare_a_run:
        mov     eax, [esp+20]
        movzx   ecx, byte ptr [eax+1]
        movzx   edx, byte ptr [eax]
        add     eax, 2
        mov     [esp+20], eax
        cmp     ecx, [esp]
        jbe     short compare_some
        mov     ecx, [esp]
compare_some:
        sub     ecx, edx
        jbe     compare_done
        mov     esi, [esp+12]
        lea     esi, [esi+edx*4]
        mov     edi, [esp+8]
        add     edi, esi
        compare_run
        jmp     compare_a_run
compare_done:
        mov     ebp, [esp+12]
        mov     ebx, [esp+16]
        jmp     compare_next
compare_rows endp
        end
