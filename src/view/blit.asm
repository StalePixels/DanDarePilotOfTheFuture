; Blocks of 8 x 8 pixels to a picture of Layer 2 at 256 bytes a row.

SECTION BANK_17

PUBLIC _blit_copy
PUBLIC _blit_over
PUBLIC _blit_letter

; void blit_copy(const uint8_t *from, uint8_t *to) __z88dk_callee
; {
;     uint8_t y, x;
;     for (y = 8; y; --y, to += 248)
;         for (x = 8; x; --x)
;             *to++ = *from++;
; }
; Keeps IX and IY.
_blit_copy:
    pop bc
    pop hl
    pop de
    push bc
    ld a,8
copy_row:
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    add de,248
    dec a
    jr nz,copy_row
    ret

; void blit_over(const uint8_t *from, uint8_t *to) __z88dk_callee
; {
;     the same, and a 0 in `from` leaves the byte that is there
; }
; Keeps IX and IY.
_blit_over:
    pop bc
    pop hl
    pop de
    push bc
    ld bc,64
    xor a
over_row:
    ldix
    ldix
    ldix
    ldix
    ldix
    ldix
    ldix
    ldix
    add de,248
    inc c
    dec c
    jr nz,over_row
    ret

; void blit_letter(const uint8_t *bits, uint8_t *to, const uint8_t *ink, uint8_t paper) __z88dk_callee
; {
;     uint8_t y, x, b;
;     for (y = 8; y; --y, to += 248, ++ink)
;         for (b = *bits++, x = 8; x; --x, b <<= 1)
;             if (b & 128) *to++ = *ink;
;             else if (paper) *to++ = paper;
;             else ++to;
; }
; Keeps IX and IY.
_blit_letter:
    pop hl
    ld (letter_back + 1),hl
    pop hl                      ; bits
    pop de                      ; to
    exx
    pop hl                      ; ink
    exx
    dec sp
    pop af                      ; paper in A
    ld (letter_paper + 1),a
    push ix
    ld ixl,8
letter_row:
    ld c,(hl)
    inc hl
    exx
    ld a,(hl)
    inc hl
    exx
    ld (letter_ink + 1),a
    ld b,8
letter_dot:
    sla c
letter_ink:
    ld a,0
    jr c,letter_put
letter_paper:
    ld a,0
    or a
    jr z,letter_next
letter_put:
    ld (de),a
letter_next:
    inc de
    djnz letter_dot
    add de,248
    dec ixl
    jr nz,letter_row
    pop ix
letter_back:
    jp 0
