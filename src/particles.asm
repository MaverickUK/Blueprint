; particles.asm: the particles' commonest step and drawing, written by hand (particle.c).
;
; Most particles, most ticks, need nothing but arithmetic: alive, in flight, and moving
; into no solid tile. move_particles steps those, and stops at the first that needs more:
; one dying, resting, hitting a wall or lighting gas, which can draw random numbers or
; change the world. particle.c's C code steps that one, and calls it again from the next:
; so the particles are still taken strictly in order, and the game plays the same as the
; host build, which has only the C (make dosshots and the tours check it).
;
; The numbers that make particles behave as they do aren't here: gravity, drag and which
; kinds light gas come from particle.c's ptypes[] through the tables below, filled by
; particles_clear. What is here is where things are in memory: the Particle and Cell
; structs and the size of the map, as equs. particle.c checks those against the C as it
; compiles: change a struct, and the build stops there until this file is changed to match.
;
; Watcom's flat model; the #pragma aux in particle.c says which registers it takes and
; changes.

        .386
        .model  flat

        .data
        extrn   _world:byte             ; Cell world[MAX_MAP_H][MAX_MAP_W]
        extrn   _world_w:dword
        extrn   _world_h:dword
        extrn   _world_solid_at:byte    ; world.h: 1 for each tile that's solid, rows of 256
        extrn   _particle_gravity:dword ; for each kind: ptypes[] gravity, drag
        extrn   _particle_drag:dword
        extrn   _particle_drag_at:dword ; for each kind: its table, at v = 0 (shorts)
        extrn   _particle_lights:byte   ; 1 for each kind that lights gas it passes through
        extrn   _particle_ignite:dword  ; world.h's GAS_IGNITE
        extrn   _particle_stops:byte    ; 1 for each kind that stops dead at a wall

; screen.h's marks: each line's are 16 bits, bit k for its words 4k to 4k + 3
block_bit       dw      1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768

        .code
        extrn   particle_hit_fire_:near ; particle.c: what a fire particle does to a wall
        extrn   world_ignite_:near      ; world.c

; particle.c's Particle (checked there):
P_X             equ     0
P_Y             equ     4
P_VX            equ     8
P_VY            equ     12
P_LIFE          equ     16              ; a short
P_TYPE          equ     18              ; bytes
P_RESTING       equ     20
P_SIZE          equ     24
; world.h's Cell and the map (checked in particle.c):
CELL_SIZE       equ     7
CELL_MAT        equ     0
CELL_GAS        equ     3
MAP_W           equ     160             ; MAX_MAP_W: a row of world[] is MAP_W cells
TILE_SHIFT      equ     11              ; fixed point (8 bits) and 8-pixel tiles: >> 11
DRAG_LIMIT      equ     2048            ; particle.c: the drag tables' speeds, either side of 0
SOLID_ROW       equ     256             ; world.h's world_solid_at: a row's bytes
SOLID_ROWS      equ     64              ; ... and its rows (MAX_MAP_H); off the map is 1

; In the loop: esi the particle, edi the end; on the stack, the step's results until
; they're kept: [esp] its life, [esp+4] vx, [esp+8] vy, [esp+12] x, [esp+16] y.
LIFE            equ     0
VX              equ     4
VY              equ     8
NEWX            equ     12
NEWY            equ     16

; CELL_AT x, y: eax the address of world[y][x] (x, y registers, not eax): 1120 y + 7 x.
CELL_AT macro   xr, yr
        lea     eax, [yr*8]
        sub     eax, yr                 ; 7 y
        lea     eax, [eax+eax*4]        ; 35 y
        shl     eax, 5                  ; 1120 y: MAP_W cells of 7 bytes
        add     eax, xr
        lea     eax, [eax+xr*2]
        lea     eax, [eax+xr*4]         ; + 7 x
        add     eax, offset _world
        endm

; move_particles(first in esi, end in edi): returns in eax the first particle from first
; that the C code must step (or end), having stepped all those before it.
; Changes eax, ebx, ecx, edx, esi.
        public  move_particles
move_particles proc near
        push    ebp
        sub     esp, 20
next_particle:
        cmp     esi, edi
        jae     stop
        movsx   eax, word ptr [esi+P_LIFE]
        dec     eax
        jle     stop                    ; dying: the C code
        mov     [esp+LIFE], eax
        cmp     byte ptr [esi+P_RESTING], 0
        jne     resting
        movzx   ebx, byte ptr [esi+P_TYPE]
        ; vx * drag / 256 and (vy + gravity) * drag / 256, rounded towards 0 as C divides:
        ; from the kind's table (particle.c's, made with C's own divide) where the speed is
        ; in it, as nearly all are; else multiplied, a negative product having 255 added
        ; first (sar rounds down). An imul is up to 38 clocks on a 386, two a particle a tick.
        mov     ebp, _particle_drag_at[ebx*4]
        mov     ecx, [esi+P_VX]
        lea     eax, [ecx+DRAG_LIMIT]
        cmp     eax, 2 * DRAG_LIMIT
        jae     short vx_multiply
        movsx   ecx, word ptr [ebp+ecx*2]
        jmp     short vx_dragged
vx_multiply:
        imul    ecx, _particle_drag[ebx*4]
        mov     eax, ecx
        sar     eax, 31
        and     eax, 255
        add     ecx, eax
        sar     ecx, 8
vx_dragged:
        mov     [esp+VX], ecx
        mov     edx, [esi+P_VY]
        add     edx, _particle_gravity[ebx*4]
        lea     eax, [edx+DRAG_LIMIT]
        cmp     eax, 2 * DRAG_LIMIT
        jae     short vy_multiply
        movsx   edx, word ptr [ebp+edx*2]
        jmp     short vy_dragged
vy_multiply:
        imul    edx, _particle_drag[ebx*4]
        mov     eax, edx
        sar     eax, 31
        and     eax, 255
        add     edx, eax
        sar     edx, 8
vy_dragged:
        mov     [esp+VY], edx
        ; across: into the tile at (x + vx, y)? (Off the map is solid, as world.h's
        ; WORLD_SOLID_PX has it.)
        add     ecx, [esi+P_X]
        mov     [esp+NEWX], ecx
        sar     ecx, TILE_SHIFT         ; its column
        mov     edx, [esi+P_Y]
        sar     edx, TILE_SHIFT         ; its row
        cmp     ecx, SOLID_ROW          ; unsigned: a negative one is off the map too
        jae     short across_wall
        cmp     edx, SOLID_ROWS
        jae     short across_wall
        mov     eax, edx
        shl     eax, 8
        cmp     byte ptr _world_solid_at[eax+ecx], 0
        je      short across_open
across_wall:
        ; a wall: a kind that bounces or settles is the C code's. One that stops dead
        ; (smoke, fire) stops across, as particle.c's hit_wall has it; fire first tries to
        ; light the tile, with a random number, as the C does. From here this particle is
        ; this code's: it mustn't go back to the C, which would do it all again.
        cmp     byte ptr _particle_stops[ebx], 0
        je      stop
        cmp     byte ptr _particle_lights[ebx], 0
        je      short across_stopped
        pushad
        mov     eax, ecx
        call    particle_hit_fire_      ; (eax, edx): the tile
        popad
across_stopped:
        mov     dword ptr [esp+VX], 0
        mov     eax, [esi+P_X]
        mov     [esp+NEWX], eax         ; it stays where it was, across
        jmp     short down
across_open:
        ; down: into the tile at (x, y + vy)? If it moved across into an open tile in the
        ; same row, that's the tile just found open.
        mov     ebp, [esi+P_Y]
        add     ebp, [esp+VY]
        sar     ebp, TILE_SHIFT
        cmp     ebp, edx
        je      short down_open
down:
        mov     ecx, [esp+NEWX]
        sar     ecx, TILE_SHIFT
        mov     edx, [esi+P_Y]
        add     edx, [esp+VY]
        sar     edx, TILE_SHIFT
        cmp     ecx, SOLID_ROW
        jae     short down_wall
        cmp     edx, SOLID_ROWS
        jae     short down_wall
        mov     eax, edx
        shl     eax, 8
        cmp     byte ptr _world_solid_at[eax+ecx], 0
        je      short down_open
down_wall:
        cmp     byte ptr _particle_stops[ebx], 0
        je      stop                    ; (nothing done yet that the C would do again)
        cmp     byte ptr _particle_lights[ebx], 0
        je      short down_stopped
        pushad
        mov     eax, ecx
        call    particle_hit_fire_
        popad
down_stopped:
        mov     dword ptr [esp+VY], 0
        mov     eax, [esi+P_Y]
        mov     [esp+NEWY], eax         ; it stays where it was, down
        jmp     short light_gas
down_open:
        mov     eax, [esi+P_Y]
        add     eax, [esp+VY]
        mov     [esp+NEWY], eax
light_gas:
        ; a kind that lights gas, in gas dense enough (the tile it's in now): lit, as
        ; particle.c's update_one does. (Its test: inside the map's border.)
        cmp     byte ptr _particle_lights[ebx], 0
        je      short kept
        mov     ecx, [esp+NEWX]
        sar     ecx, TILE_SHIFT
        mov     edx, [esp+NEWY]
        sar     edx, TILE_SHIFT
        cmp     ecx, 0
        jle     short kept
        cmp     edx, 0
        jle     short kept
        cmp     ecx, _world_w
        jge     short kept
        cmp     edx, _world_h
        jge     short kept
        CELL_AT ecx, edx
        movzx   eax, byte ptr [eax+CELL_GAS]
        cmp     eax, _particle_ignite
        jl      short kept
        pushad
        mov     eax, ecx
        call    world_ignite_           ; (eax, edx): the tile
        popad
kept:
        mov     eax, [esp+LIFE]
        mov     [esi+P_LIFE], ax
        mov     eax, [esp+VX]
        mov     [esi+P_VX], eax
        mov     eax, [esp+VY]
        mov     [esi+P_VY], eax
        mov     eax, [esp+NEWX]
        mov     [esi+P_X], eax
        mov     eax, [esp+NEWY]
        mov     [esi+P_Y], eax
        add     esi, P_SIZE
        jmp     next_particle
resting:
        test    eax, 7                  ; every eighth tick it looks for its floor: the C code
        jz      short stop
        mov     [esi+P_LIFE], ax
        add     esi, P_SIZE
        jmp     next_particle
stop:
        mov     eax, esi
        add     esp, 20
        pop     ebp
        ret
move_particles endp


        ; ---- Drawing ----
;
; draw_particles(first in esi, end in edi, view in ebx): draws the particles from first
; that it can, and returns in eax the first it can't (or end), for particle.c's C to draw:
; one whose look is LOOK_OWN, or at the screen's edge (where its pixels need clipping).
; Each is drawn as particle.c's draw_one would, from its look in particle.c's table: the
; same pixels, in the same order, so the picture is the same.
; Changes eax, ecx, edx, esi.
P_COLOUR        equ     19
P_ODD           equ     21
V_FRAME         equ     0               ; particle.c's ParticleView
V_MARKS         equ     4
V_INK           equ     8
V_LOOKS         equ     12
V_CAMX          equ     16
V_CAMY          equ     20
V_PAN           equ     24
V_HALF          equ     28
LOOK_SHAPE      equ     0               ; particle.c's PLook, 8 bytes
LOOK_YOUNG      equ     1
LOOK_YOUNG_COLOUR equ   2
LOOK_OLD_COLOUR equ     3
LOOK_TALL       equ     4
LOOK_OWN        equ     0
LOOK_CROSS      equ     2
LOOK_COLUMN     equ     3
OWN_COLOUR      equ     255
FRAME_LINE      equ     256             ; gfx.h: a frame's line, FRAME_WORDS words of 4 bytes
; In the loop: esi the particle, ebp the view; for its pixels, eax the mask, ebx the ink,
; edi the word, edx its line's marks (screen.h: 2 bytes a line, a bit for each 4 words). Locals: [esp] the word's index on its line, [esp+4] its look, [esp+8] its mask;
; above them the end (the pushed edi).
IDX             equ     0
LOOKP           equ     4
MASKP           equ     8
END_AT          equ     12

; a pixel: the ink into the word where the mask has it, and the word marked drawn on
PUT_PIXEL macro
        mov     ecx, [edi]
        xor     ecx, ebx
        and     ecx, eax
        xor     [edi], ecx
        mov     ecx, [esp+IDX]
        shr     ecx, 2
        mov     cx, block_bit[ecx*2]
        or      [edx], cx
        endm

        public  draw_particles
draw_particles proc near
        push    ebp
        push    ebx
        push    edi
        mov     ebp, ebx                ; the view
        sub     esp, 12
draw_next:
        cmp     esi, [esp+END_AT]
        jae     draw_stop
        cmp     dword ptr [ebp+V_HALF], 0
        je      every_one
        cmp     byte ptr [esi+P_ODD], 0
        jne     draw_skip               ; every other one only: not this one
every_one:
        mov     eax, [esi+P_X]
        sar     eax, 8
        sub     eax, [ebp+V_CAMX]       ; sx
        cmp     eax, 320
        jae     draw_skip               ; off the screen (unsigned: off its left too)
        mov     edx, [esi+P_Y]
        sar     edx, 8
        sub     edx, [ebp+V_CAMY]       ; sy
        cmp     edx, 200
        jae     draw_skip
        lea     ecx, [eax-1]            ; a pixel to spare all round? if not, the C
        cmp     ecx, 318
        jae     draw_stop
        lea     ecx, [edx-1]
        cmp     ecx, 198
        jae     draw_stop
        movzx   ecx, byte ptr [esi+P_TYPE]
        mov     ebx, [ebp+V_LOOKS]
        lea     ebx, [ebx+ecx*8]        ; its look
        cmp     byte ptr [ebx+LOOK_SHAPE], LOOK_OWN
        je      draw_stop               ; drawn by the C
        mov     [esp+LOOKP], ebx
        movzx   ecx, byte ptr [ebx+LOOK_YOUNG]   ; its colour: young or old
        movsx   edi, word ptr [esi+P_LIFE]
        cmp     edi, ecx
        jle     old_colour
        movzx   ecx, byte ptr [ebx+LOOK_YOUNG_COLOUR]
        jmp     have_colour
old_colour:
        movzx   ecx, byte ptr [ebx+LOOK_OLD_COLOUR]
have_colour:
        cmp     ecx, OWN_COLOUR
        jne     ink_of
        movzx   ecx, byte ptr [esi+P_COLOUR]
ink_of:
        mov     ebx, [ebp+V_INK]
        mov     ebx, [ebx+ecx*4]        ; the ink
        add     eax, [ebp+V_PAN]        ; the frame's pixel across: sx + the panning
        mov     ecx, eax
        shr     ecx, 3
        mov     [esp+IDX], ecx          ; its word on the line
        mov     edi, edx
        shl     edi, 8                  ; sy lines down
        add     edi, [ebp+V_FRAME]
        lea     edi, [edi+ecx*4]        ; its word
        add     edx, edx
        add     edx, [ebp+V_MARKS]      ; its line's marks
        mov     ecx, eax
        and     ecx, 7
        mov     eax, 80808080h
        shr     eax, cl                 ; its mask
        mov     ecx, [esp+LOOKP]
        cmp     byte ptr [ecx+LOOK_SHAPE], LOOK_CROSS
        je      cross
        PUT_PIXEL                       ; a point, or a column: the point
        mov     ecx, [esp+LOOKP]
        cmp     byte ptr [ecx+LOOK_SHAPE], LOOK_COLUMN
        jne     drawn
        movzx   ecx, byte ptr [ecx+LOOK_TALL]
        cmp     word ptr [esi+P_LIFE], cx
        jle     drawn
        sub     edi, FRAME_LINE         ; and the pixel above it
        sub     edx, 2
        PUT_PIXEL
        jmp     drawn
cross:                                  ; the four round it
        sub     edi, FRAME_LINE         ; up
        sub     edx, 2
        PUT_PIXEL
        add     edi, 2 * FRAME_LINE     ; down
        add     edx, 4
        PUT_PIXEL
        sub     edi, FRAME_LINE
        sub     edx, 2
        mov     [esp+MASKP], eax
        cmp     eax, 80808080h          ; left: in the word before, if this is its first
        jne     left_here
        sub     edi, 4
        dec     dword ptr [esp+IDX]
        mov     eax, 01010101h
        PUT_PIXEL
        add     edi, 4
        inc     dword ptr [esp+IDX]
        jmp     right
left_here:
        shl     eax, 1
        PUT_PIXEL
right:
        mov     eax, [esp+MASKP]
        cmp     eax, 01010101h          ; right: in the word after, if this is its last
        jne     right_here
        add     edi, 4
        inc     dword ptr [esp+IDX]
        mov     eax, 80808080h
        PUT_PIXEL
        jmp     drawn
right_here:
        shr     eax, 1
        PUT_PIXEL
drawn:
draw_skip:
        add     esi, P_SIZE
        jmp     draw_next
draw_stop:
        mov     eax, esi
        add     esp, 12
        pop     edi
        pop     ebx
        pop     ebp
        ret
draw_particles endp

        end
