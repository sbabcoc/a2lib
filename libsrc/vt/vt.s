;
; Scott Babcock, 2026-11-12
;
; The Videx VideoTerm display: finding the card, setting it up, and the
; firmware calls the conio routines use. While the card is in use, vt_active's
; bit 7 is set, and the library's conio routines drive the card in place of
; the stock 40-column screen. The output hook routines serve this display and
; Soft-70's model: only one is in use, so they share them and the hooks they
; save.
;
; At startup, the card is initialized with its cursor hidden, since conio
; shows it only while waiting for a key, and lowercase allowed. At exit, the
; output hooks and the display mode are put back. Everything the constructor
; sets is in DATA, as the startup code clears BSS after the constructors run.
;
; Every module of the display libraries imports vt_active, so this module is
; linked whenever one of them is. It requires the library's selector: without
; it, the link fails, instead of printf() writing to the stock screen without
; a word. For details, see sections 2 and 3.4 of DESIGN.
;

        .constructor    vtinit
        .destructor     vtdone
        .import         uppercasemask
        .forceimport    a2lib_display_needs_selector_object

        .macpack        longbranch

        .include        "vt.inc"

        .segment        "ONCE"

;-----------------------------------------------------------------------------
; The module constructor: if the VideoTerm's signature is in slot 3,
; initialize the card, hide its cursor (conio shows it only while waiting for
; a key), allow lowercase, and hook COUT to vt_write.
;
; Input:        CSWL          word      the output hook
;               DOS_CSW       word      DOS's saved true output hook
; Output:       vt_active     byte      FLAG_ON if the card is in use
;               prior80       byte      FLAG_ON if output already went to the
;                                       card
; Changes:      A, X and Y; the card's state; VT_POFF; uppercasemask; the
;               output hooks (a2_hookout). Turns off the cards' $C800 ROMs.

vtinit:
        ; The VideoTerm's Pascal 1.1 signature in slot 3
        bit     CLRROM
        lda     VT_ID0
        cmp     #VT_SIG0
        jne     none
        lda     VT_ID1
        cmp     #VT_SIG1
        jne     none
        lda     VT_ID2
        cmp     #VT_SIG2
        jne     none
        lda     VT_ID3
        cmp     #VT_SIG3
        jne     none

        ; Was output already going to the card (PR#3 before the program)?
        ; Either CSW points into its slot ROM, or DOS's intercept is in CSW
        ; and DOS's saved true hook does.
        lda     CSWL+1
        cmp     #>VT_ID0
        beq     was80
        lda     DOS_CSW+1
        cmp     #>VT_ID0
        bne     :+
was80:  lda     #FLAG_ON
        sta     prior80

        ; Keep the hooks to restore at exit
:       jsr     a2_savehooks

        ; Full INIT: clear the power-on marker, which about one power-on in
        ; 32 leaves set, making INIT skip the CRTC setup
        lda     #$00
        sta     VT_POFF
        bit     CLRROM
        ldx     #>VT_ID0        ; Pascal 1.1: X = $Cn, Y = $n0
        ldy     #$30
        jsr     VT_INIT

        ; Hide the cursor, as on the stock 40-column screen
        lda     #R10_HIDDEN
        jsr     vt_r10

        ; The card displays lowercase
        lda     #UCMASK_KEEP
        sta     uppercasemask

        ; COUT to the card
        lda     #<vt_write
        ldx     #>vt_write
        jsr     a2_hookout

        lda     #FLAG_ON
        sta     vt_active
none:   bit     CLRROM          ; Release the card's $C800 space
        rts

;-----------------------------------------------------------------------------
; Keep CSW and DOS's saved true output hook, for a2_unhookout to restore at
; exit.
;
; Input:        CSWL          word      the output hook
;               DOS_CSW       word      DOS's saved true output hook
; Output:       savecsw       word      CSWL
;               savedos       word      DOS_CSW
; Changes:      A and flags. X and Y are unchanged.

a2_savehooks:
        lda     CSWL
        sta     savecsw
        lda     CSWL+1
        sta     savecsw+1
        lda     DOS_CSW
        sta     savedos
        lda     DOS_CSW+1
        sta     savedos+1
        rts

;-----------------------------------------------------------------------------
; Install a routine as the output hook. Under DOS 3.3 with DOS's video
; intercept in CSW, it becomes DOS's true output routine instead: on every
; character through its intercepts (stdio input included), DOS copies the true
; handlers into CSW and KSW and reinstalls its intercepts on the way out
; ("Beneath Apple DOS" ch. 8, $9ED1 and $A851), which drops a routine stored
; in CSW directly. For details, see section 3.5 of DESIGN.
;
; Prepare:      a2_savehooks
; Input:        X:A           void (*)()
;                                       the routine
; Output:       hooked        word      the routine
;               output_behind_dos
;                             byte      FLAG_ON if it went behind DOS's
;                                       output intercept
; Changes:      Y and flags; CSWL or DOS_CSW. A and X are unchanged.

a2_hookout:
        sta     hooked
        stx     hooked+1
        ldy     CSWL
        cpy     DOS_OUTPUT_INTERCEPT
        bne     direct
        ldy     CSWL+1
        cpy     DOS_OUTPUT_INTERCEPT+1
        bne     direct
        sta     DOS_CSW
        stx     DOS_CSW+1
        lda     #FLAG_ON
        sta     output_behind_dos
        rts
direct: sta     CSWL
        stx     CSWL+1
        rts

        .code

;-----------------------------------------------------------------------------
; Put back the hooks a2_savehooks kept: DOS's saved true hook if a2_hookout
; installed the routine there; otherwise CSW, and DOS's saved hook too if
; DOS's reconnect routine ($A851) moved the routine into it.
;
; Prepare:      a2_savehooks, then a2_hookout
; Input:        output_behind_dos
;                             byte      bit 7: installed behind DOS's output
;                                       intercept
;               savecsw       word      CSW, as kept
;               savedos       word      DOS_CSW, as kept
;               hooked        word      the routine installed
; Changes:      A and flags; CSWL and DOS_CSW. X and Y are unchanged.

a2_unhookout:
        bit     output_behind_dos
        bpl     :+
        lda     savedos
        sta     DOS_CSW
        lda     savedos+1
        sta     DOS_CSW+1
        rts
:       lda     savecsw
        sta     CSWL
        lda     savecsw+1
        sta     CSWL+1
        lda     DOS_CSW
        cmp     hooked
        bne     :+
        lda     DOS_CSW+1
        cmp     hooked+1
        bne     :+
        lda     savedos
        sta     DOS_CSW
        lda     savedos+1
        sta     DOS_CSW+1
:       rts

;-----------------------------------------------------------------------------
; The module destructor: put back the output hooks, and the 40-column display,
; or the card's blinking cursor if output went to the card before the program.
;
; Input:        vt_active     byte      bit 7: the card is in use
;               prior80       byte      bit 7: output went to the card before
; Changes:      A, X and flags; the output hooks; the display mode or the
;               card's R10.

vtdone:
        bit     vt_active
        bpl     done
        jsr     a2_unhookout

        ; Back to 40 columns, unless output went to the card before
mode:   bit     prior80
        bmi     :+
        sta     VT_AN0OFF
        rts
:       lda     #R10_BLINK      ; Cursor back on for BASIC
        jmp     vt_r10
done:   rts

;-----------------------------------------------------------------------------
; Set the CRTC's R10, the cursor's start line and mode.
;
; Input:        A             byte      the value: R10_HIDDEN, R10_BLINK
; Output:       X             byte      10
; Changes:      Flags. A and Y are unchanged.

vt_r10: ldx     #10
        stx     VT_CRTCREG
        sta     VT_CRTCDATA
        rts

;-----------------------------------------------------------------------------
; Move the card's cursor, with the firmware's VT_GOTOXY.
;
; Input:        X             byte      the column, 0-79
;               A             byte      the row, 0-23
; Changes:      A and flags; the cursor. X and Y are unchanged.

vt_goto:
        pha
        txa
        pha
        lda     #VT_GOTOXY
        jsr     vt_write
        pla                     ; Column
        clc
        adc     #VT_XY_BIAS
        jsr     vt_write
        pla                     ; Row
        clc
        adc     #VT_XY_BIAS
        jmp     vt_write

;-----------------------------------------------------------------------------
; Convert an Apple screen code to the character the card shows for it: bit 7
; clear, and controls as @, A-Z, [ \ ] ^ _.
;
; Input:        A             byte      the screen code
; Output:       A             char      the character
; Changes:      Flags. X and Y are unchanged.

vt_screen:
        eor     #HI_BIT
        and     #<~HI_BIT
        cmp     #' '
        bcs     :+
        ora     #'@'            ; Controls as their letters: Ctrl-A is 'A'
:       rts

        .segment        "LOWCODE"

;-----------------------------------------------------------------------------
; Write a character through the firmware's Pascal 1.1 WRITE entry. Also the
; COUT hook, so it keeps every register. Called with ROM switched in (as the
; COUT hook) or LC RAM enabled (from conio); the firmware uses neither.
;
; Input:        A             char      the character
; Changes:      Flags; the screen and the cursor. A, X and Y are unchanged.
;               Turns off other cards' $C800 ROMs.

vt_write:
        pha
        txa
        pha
        tya
        pha
        tsx
        lda     $0103,x         ; The character
        bit     CLRROM          ; Other cards' $C800 ROMs off
        ldx     #>VT_ID0        ; Pascal 1.1: X = $Cn, Y = $n0
        ldy     #$30
        jsr     VT_WRITE
        pla
        tay
        pla
        tax
        pla
        rts

        .data

vt_active:      .byte   $00     ; Bit 7: the card is in use
prior80:        .byte   $00     ; Bit 7: output went to the card before
output_behind_dos:              ; Bit 7: the routine is behind DOS's output
        .byte   $00             ; intercept (in DOS_CSW), not in CSW
savecsw:        .word   $0000
savedos:        .word   $0000
hooked:         .word   $0000   ; The routine a2_hookout installed
