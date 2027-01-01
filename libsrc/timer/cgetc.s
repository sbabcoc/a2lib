;
; Kevin Ruland
; Scott Babcock, 2026-11-12
;
; cgetc() for the timer library. It is cc65's cgetc(), except that its wait
; loop ticks the cooperative timer each time it increments RNDH. The library's
; selector links it, so that cgets() and cscanf() get it too.
;
; If open_apple key is pressed then the high-bit of the key is set.
;
; For details, see section 6.3 of DESIGN.
;

        .export         _cgetc

        .ifndef __APPLE2ENH__
        .import         machinetype
        .endif
        .import         cursor, putchardirect

        .include        "zeropage.inc"
        .include        "apple2.inc"
        .include        "timer.inc"

; Shared storage
oldchar         = tmp3          ; byte: the character the cursor covers
                                ; (cc65's putchardirect saves it there)

;-----------------------------------------------------------------------------
; Wait for a key. Shows a caret while waiting if the cursor is on, and ticks
; the timer.
;
; Signature:    char cgetc ()
; Overrides:    cc65's cgetc()
; Input:        cursor        byte      nonzero: show the caret
; Output:       X:A           char      the key, with the high bit set if Open
;                                       Apple is down on a IIe or later
; Changes:      Y; oldchar (putchardirect); RNDL and RNDH; KBDSTRB,
;               cleared; what a2_tick changes.

_cgetc:
        ; Cursor on ?
        lda     cursor
        beq     :+

        ; Show caret.
        .ifndef __APPLE2ENH__
        lda     #' ' | SCR_FLASH ; Blank, flashing
        bit     machinetype
        bpl     put_caret
        .endif

        lda     #DEL | HI_BIT   ; A checkerboard, as a normal screen code
put_caret:
        jsr     putchardirect   ; Saves old character in oldchar

        ; Wait for keyboard strobe.
:       inc     RNDL            ; Increment random counter low
        bne     :+
        inc     RNDH            ; Increment random counter high
        jsr     a2_tickhook     ; One tick
:       lda     KBD
        bpl     :--             ; If < 128, no key pressed

        ; Cursor on ?
        ldy     cursor
        beq     :+

        ; Restore old character.
        pha
        lda     oldchar
        jsr     putchardirect
        pla

        ; At this time, the high bit of the key pressed is set.
:       bit     KBDSTRB         ; Clear keyboard strobe

        .ifndef __APPLE2ENH__
        bit     machinetype     ; Apple //e or more recent?
        bpl     clear
        .endif
        bit     BUTN0           ; Check if OpenApple is down
        bmi     done

clear:  and     #<~HI_BIT       ; If not down, then clear high bit
done:   ldx     #>$0000
        rts
