;
; The Videx VideoTerm's firmware entry points, registers and screen memory,
; from firmware 2.4's ROM (CRC32 4DDBE669, identical in code to BBE3BB28) and
; ReplicApple2Plus's hardware reference. The card must be in slot 3. For
; details, see section 3.4 of DESIGN.
;

        .include        "machine.inc"

VT_SLOT         = 3
VT_ROM          := SLOT_ROM + VT_SLOT * SLOT_ROM_LEN    ; $C300
VT_IO           := SLOT_IO + VT_SLOT * SLOT_IO_LEN      ; $C0B0

; The card's firmware page: Pascal 1.1 signature and entry points
VT_ID0          := VT_ROM + $05 ; Holds VT_SIG0
VT_ID1          := VT_ROM + $07 ; Holds VT_SIG1
VT_ID2          := VT_ROM + $0B ; Holds VT_SIG2
VT_ID3          := VT_ROM + $0C ; Holds VT_SIG3
VT_SIG0         = $38           ; Pascal 1.1 firmware signature
VT_SIG1         = $18
VT_SIG2         = $01           ; Pascal 1.1 firmware
VT_SIG3         = $82           ; An 80-column card: the VideoTerm
VT_INIT         := VT_ROM + $11 ; Pascal INIT: JMP $C800
VT_WRITE        := VT_ROM + $1C ; Pascal WRITE: JSR $C9A7, character in A

; Firmware variables, in the card's screen holes
VT_BASEL        := SCRNHOLE0 + VT_SLOT  ; VRAM address of the cursor's line
VT_BASEH        := SCRNHOLE1 + VT_SLOT  ; ... (low, then high)
VT_CHORZ        := SCRNHOLE2 + VT_SLOT  ; Cursor column (80 = wrap pending)
VT_CVERT        := SCRNHOLE3 + VT_SLOT  ; Cursor row
VT_POFF         := SCRNHOLE6 + VT_SLOT  ; Power-on marker ($30 in bits 3-7
                                        ; = set up)

; Firmware control codes (vt_write)
VT_CLEAR        = $0C           ; Clear the screen and home the cursor
VT_GOTOXY       = $1E           ; Move the cursor: then column and row, each
VT_XY_BIAS      = 32            ; ... plus VT_XY_BIAS

; The card's device-select addresses
VT_CRTCREG      := VT_IO + 0    ; CRTC register index; a read of VT_CRTCREG +
                                ; VT_PAGE_STRIDE * n selects VRAM page n into
                                ; the window
VT_CRTCDATA     := VT_IO + 1    ; CRTC register data
VT_WINDOW       := $CC00        ; The VRAM window, $CC00-$CDFF
VT_WINDOW_LEN   = $200
VT_PAGES        = 4             ; VRAM pages, each VT_WINDOW_LEN bytes
VT_PAGE_STRIDE  = 4
VT_AN0OFF       := $C058        ; Annunciator 0: 40-column display
CLRROM          := $CFFF        ; Turns off all cards' $C800 ROMs

; CRTC R10 (cursor start and mode): bits 6-5 = 01 hidden, 11 blinking
R10_HIDDEN      = $20
R10_BLINK       = $E0           ; The firmware's own setting

VT_COLS         = 80
VT_ROWS         = 24

; The card
        .global         vt_active        ; Bit 7: the card is in use
        .global         vt_write         ; Write a character
        .global         vt_goto          ; Move the cursor
        .global         vt_r10           ; Set the cursor's mode
        .global         vt_screen        ; A screen code as the card shows it

; cc65's uppercasemask, which its output ANDs each character with: its
; default, $DF, forces uppercase
UCMASK_KEEP     = $FF           ; Keep lowercase

; Output hooks, for the VideoTerm and Soft-70
        .global         a2_savehooks     ; Keep CSW and DOS's true hook
        .global         a2_hookout       ; Install an output routine
        .global         a2_unhookout     ; Put the kept hooks back
