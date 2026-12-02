; planar.asm: the hot loops of sending a frame to the EGA (plat_dos.c), written by hand.
;
; A frame is in the EGA's own format (gfx.h): a 32-bit word is 8 pixels, its byte p their
; bits in plane p. plat_present compares the frame with the one the page last showed, and
; writes only the plane bytes that differ. Each plane has a list of writes, an entry
; (offset << 8) | byte, so that the card's map mask (which planes a write goes to) is set
; four times a frame, not four times a word.
;
; Watcom's flat model, its register calling convention: the #pragma aux lines in
; plat_dos.c say which registers each routine takes and changes. The direction flag is
; clear, as Watcom's code keeps it.

        .386
        .model  flat

        .data
        extrn   _plat_write_end:dword  ; unsigned *plat_write_end[4]: each plane's list's end

        .code

; emit: one word of the frame to write, its value in eax, the planes that differ in ebx
; (a byte of 0 means that plane's the same), its offset in video memory in ecx. Each plane
; that differs gets an entry on its list. Changes eax, ebx, ecx.
emit    proc near
        push    edi
        shl     ecx, 8
        test    bl, bl
        jz      short plane1
        mov     cl, al
        mov     edi, _plat_write_end
        mov     [edi], ecx
        add     _plat_write_end, 4
plane1:
        test    bh, bh
        jz      short plane2
        mov     cl, ah
        mov     edi, _plat_write_end+4
        mov     [edi], ecx
        add     _plat_write_end+4, 4
plane2:
        shr     eax, 16
        shr     ebx, 16
        test    bl, bl
        jz      short plane3
        mov     cl, al
        mov     edi, _plat_write_end+8
        mov     [edi], ecx
        add     _plat_write_end+8, 4
plane3:
        test    bh, bh
        jz      short emitted
        mov     cl, ah
        mov     edi, _plat_write_end+12
        mov     [edi], ecx
        add     _plat_write_end+12, 4
emitted:
        pop     edi
        ret
emit    endp

; scan: words compared, from esi (the frame's) and edi (the old frame's), ecx of them (at
; least 1), the first at offset edx in video memory; each that differs is emitted, its
; planes that differ. repe cmpsd finds them: on a 386, 9 clocks a word.
; Changes eax, ebx, ecx, esi, edi.
scan    proc near
        push    ebp
        mov     ebp, esi                ; the first word, to count from
scan_more:
        repe    cmpsd                   ; esi and edi past the first that differs, or the end
        je      short scan_done         ; the last compared the same: none differs
        mov     eax, [esi-4]            ; the word now
        mov     ebx, eax
        xor     ebx, [edi-4]            ; the planes that differ
        push    ecx
        push    edi
        mov     ecx, esi
        sub     ecx, ebp
        shr     ecx, 2
        lea     ecx, [edx+ecx-1]        ; its offset in video memory
        shl     ecx, 8                  ; emitted here, as emit does, without the call
        test    bl, bl
        jz      short scan_plane1
        mov     cl, al
        mov     edi, _plat_write_end
        mov     [edi], ecx
        add     _plat_write_end, 4
scan_plane1:
        test    bh, bh
        jz      short scan_plane2
        mov     cl, ah
        mov     edi, _plat_write_end+4
        mov     [edi], ecx
        add     _plat_write_end+4, 4
scan_plane2:
        shr     eax, 16
        shr     ebx, 16
        test    bl, bl
        jz      short scan_plane3
        mov     cl, al
        mov     edi, _plat_write_end+8
        mov     [edi], ecx
        add     _plat_write_end+8, 4
scan_plane3:
        test    bh, bh
        jz      short scan_emitted
        mov     cl, ah
        mov     edi, _plat_write_end+12
        mov     [edi], ecx
        add     _plat_write_end+12, 4
scan_emitted:
        pop     edi
        pop     ecx
        test    ecx, ecx
        jnz     short scan_more
scan_done:
        pop     ebp
        ret
scan    endp

; compare_runs(runs in esi, how many in ecx): each run is 16 bytes,
;   +0  the frame's first word of the run
;   +4  the old frame's word where that was (the same part of the world), or 0: write the
;       run's words whatever they are (new to the screen)
;   +8  the first word's offset in video memory
;   +12 how many words (at least 1)
; Changes eax, ebx, ecx, edx, esi, edi.
        public  compare_runs
compare_runs proc near
        push    ebp
        test    ecx, ecx
        jz      short runs_done
        mov     ebp, esi                ; the run
        push    ecx                     ; [esp]: runs left
next_run:
        mov     esi, [ebp]
        mov     edi, [ebp+4]
        mov     edx, [ebp+8]
        mov     ecx, [ebp+12]
        test    edi, edi
        jz      short forced
        call    scan
        jmp     short run_done
forced:
        mov     eax, [esi]
        mov     ebx, -1                 ; all four planes
        push    ecx
        mov     ecx, edx
        call    emit
        pop     ecx
        add     esi, 4
        inc     edx
        dec     ecx
        jnz     short forced
run_done:
        add     ebp, 16
        dec     dword ptr [esp]
        jnz     short next_run
        pop     ecx
runs_done:
        pop     ebp
        ret
compare_runs endp

; compare_marked(job in ebx): lines of the frame compared with the old one, by groups of 8
; words with any of them marked (a word not marked is the same in both, so comparing it
; does no harm, and comparing 8 costs less than finding which). The job (plat_dos.c's
; Compare), which it changes as it goes:
;   +0  the frame's first line          +12 that line's marks (screen.h's LineMarks)
;   +4  the old frame's word for its    +16 how many lines (at least 1)
;       word 0 (the same part of the    +20 a: words from a
;       world)                          +24 b: to b - 1 (outside them: not compared)
;   +8  its word 0's offset in video memory
; Changes eax, ebx, ecx, edx, esi, edi.
JOB_NOW         equ     0
JOB_OLD         equ     4
JOB_AT          equ     8
JOB_MARKS       equ     12
JOB_LINES       equ     16
JOB_A           equ     20
JOB_B           equ     24
LINE_BYTES      equ     256             ; gfx.h's FRAME_WORDS words of 4 bytes
VRAM_LINE       equ     42              ; plat_dos.c's WIDE

        public  compare_marked
compare_marked proc near
        push    ebp
        mov     ebp, ebx
next_line:
        mov     ebx, [ebp+JOB_MARKS]
        mov     eax, [ebx]              ; words 0 to 31
        xor     edx, edx
        call    groups
        mov     ebx, [ebp+JOB_MARKS]
        mov     eax, [ebx+4]            ; words 32 to 40
        mov     edx, 32
        call    groups
        add     dword ptr [ebp+JOB_NOW], LINE_BYTES
        add     dword ptr [ebp+JOB_OLD], LINE_BYTES
        add     dword ptr [ebp+JOB_AT], VRAM_LINE
        add     dword ptr [ebp+JOB_MARKS], 8
        dec     dword ptr [ebp+JOB_LINES]
        jnz     short next_line
        pop     ebp
        ret
compare_marked endp

; groups: a half line's marks in eax, its first word in edx; the job in ebp. Groups of 8
; words next to each other, any of each marked, are compared as one run.
groups  proc near
        test    eax, eax
        jz      short groups_done
one_group:
        test    al, al
        jnz     short run_start
        shr     eax, 8
        add     edx, 8
        test    eax, eax
        jnz     short one_group
        ret
run_start:
        mov     ecx, edx                ; the run's first word
run_more:
        shr     eax, 8                  ; and on while the next group has any
        add     edx, 8
        test    al, al
        jnz     short run_more
        push    eax
        push    edx                     ; the word after the run
        cmp     ecx, [ebp+JOB_A]        ; the run: words ecx to edx - 1, not before a ...
        jge     short group_from
        mov     ecx, [ebp+JOB_A]
group_from:
        mov     esi, edx
        cmp     esi, [ebp+JOB_B]        ; ... nor from b
        jle     short group_to
        mov     esi, [ebp+JOB_B]
group_to:
        sub     esi, ecx                ; how many
        jle     short group_none
        mov     edx, [ebp+JOB_AT]
        add     edx, ecx                ; the first's offset in video memory
        mov     edi, [ebp+JOB_OLD]
        lea     edi, [edi+ecx*4]
        mov     eax, [ebp+JOB_NOW]
        lea     eax, [eax+ecx*4]
        mov     ecx, esi
        mov     esi, eax
        call    scan
group_none:
        pop     edx
        pop     eax
        test    eax, eax
        jnz     short one_group
groups_done:
        ret
groups  endp

; restore_marked(job in ebx): words of the frame put back from the sheet, by groups of 8
; with any of them marked (a word not marked is the sheet's already: copying it too does no
; harm, and copying 8 costs less than finding which). The job (sheet.c's Restore), which
; it changes as it goes:
;   +0  the frame's first line          +12 how many lines (at least 1)
;   +4  the sheet's word for its word 0 +16 the sheet's line, in bytes
;   +8  that line's marks               +20 the words it may copy: 0 to this - 1
; Changes eax, ebx, ecx, edx, esi, edi.
R_FRAME         equ     0
R_SHEET         equ     4
R_MARKS         equ     8
R_LINES         equ     12
R_STRIDE        equ     16
R_SHOWN         equ     20

        public  restore_marked
restore_marked proc near
        push    ebp
        mov     ebp, ebx
restore_line:
        mov     ebx, [ebp+R_MARKS]
        mov     eax, [ebx]              ; words 0 to 31
        xor     edx, edx
        call    copy_groups
        mov     ebx, [ebp+R_MARKS]
        mov     eax, [ebx+4]            ; words 32 to 40
        mov     edx, 32
        call    copy_groups
        add     dword ptr [ebp+R_FRAME], LINE_BYTES
        mov     eax, [ebp+R_STRIDE]
        add     [ebp+R_SHEET], eax
        add     dword ptr [ebp+R_MARKS], 8
        dec     dword ptr [ebp+R_LINES]
        jnz     short restore_line
        pop     ebp
        ret
restore_marked endp

; copy_groups: a half line's marks in eax, its first word in edx; the job in ebp. Groups
; next to each other, any of each marked, are copied as one run.
copy_groups proc near
        test    eax, eax
        jz      short copied
copy_one:
        test    al, al
        jnz     short copy_start
        shr     eax, 8
        add     edx, 8
        test    eax, eax
        jnz     short copy_one
        ret
copy_start:
        mov     ecx, edx                ; the run's first word
copy_more:
        shr     eax, 8
        add     edx, 8
        test    al, al
        jnz     short copy_more
        mov     esi, edx                ; its end, but not past the words it may copy
        cmp     esi, [ebp+R_SHOWN]
        jle     short copy_end
        mov     esi, [ebp+R_SHOWN]
copy_end:
        push    ecx
        sub     esi, ecx
        jle     short copy_none
        mov     edi, [ebp+R_FRAME]
        lea     edi, [edi+ecx*4]
        mov     ecx, esi
        mov     esi, [ebp+R_SHEET]
        push    edi
        mov     edi, [esp+4]            ; the first word again, for the sheet's address
        lea     esi, [esi+edi*4]
        pop     edi
        rep     movsd
copy_none:
        pop     ecx
        test    eax, eax
        jnz     short copy_one
copied:
        ret
copy_groups endp

; send_plane(frame in esi, video memory in edi, the plane's shift in ecx): one plane of a
; whole frame: SCREEN_H lines of 41 bytes, each its byte of the frame's word. The map mask
; is set already. Changes eax, ebx, ecx, edx, esi, edi.
        public  send_plane
send_plane proc near
        mov     ebx, 200                ; lines
plane_line:
        mov     edx, 41                 ; words that can be on the screen
plane_word:
        mov     eax, [esi]
        shr     eax, cl
        mov     [edi], al
        add     esi, 4
        inc     edi
        dec     edx
        jnz     short plane_word
        add     esi, LINE_BYTES - 41 * 4
        add     edi, VRAM_LINE - 41
        dec     ebx
        jnz     short plane_line
        ret
send_plane endp

; send_writes(list in esi, how many in ecx): each entry's byte to its offset in video
; memory (at 0A0000h), in whichever planes the map mask has. Changes eax, ecx, edx, esi.
        public  send_writes
send_writes proc near
        test    ecx, ecx
        jz      short sent
send_next:
        mov     eax, [esi]
        mov     edx, eax
        shr     edx, 8
        mov     [edx+0A0000h], al
        add     esi, 4
        dec     ecx
        jnz     short send_next
sent:
        ret
send_writes endp

        end
