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
VT_ID0          := VT_ROM + $05 ; $38
VT_ID1          := VT_ROM + $07 ; $18
VT_ID2          := VT_ROM + $0B ; $01 (Pascal 1.1 firmware)
VT_ID3          := VT_ROM + $0C ; $82 (80-column card, VideoTerm)
VT_INIT         := VT_ROM + $11 ; Pascal INIT: JMP $C800
VT_WRITE        := VT_ROM + $1C ; Pascal WRITE: JSR $C9A7, character in A

; Firmware variables (screen holes, slot 3)
VT_BASEL        := $047B        ; VRAM address of the cursor's line (low)
VT_BASEH        := $04FB        ; ... (high)
VT_CHORZ        := $057B        ; Cursor column (80 = wrap pending)
VT_CVERT        := $05FB        ; Cursor row
VT_POFF         := $077B        ; Power-on marker ($30 in bits 3-7 = set up)

; Firmware control codes (vt_write)
VT_CLEAR        = $0C           ; Clear the screen and home the cursor
VT_GOTOXY       = $1E           ; Move the cursor: then column and row, each
VT_XY_BIAS      = 32            ; ... plus VT_XY_BIAS

; The card's device-select addresses
VT_CRTCREG      := VT_IO + 0    ; CRTC register index; read VT_CRTCREG + 4 * n
                                ; selects VRAM page n into $CC00-$CDFF
VT_CRTCDATA     := VT_IO + 1    ; CRTC register data
VT_WINDOW       := $CC00        ; 512-byte VRAM window
VT_AN0OFF       := $C058        ; Annunciator 0: 40-column display
CLRROM          := $CFFF        ; Turns off all cards' $C800 ROMs

; CRTC R10 (cursor start and mode): bits 6-5 = 01 hidden, 11 blinking
R10_HIDDEN      = $20
R10_BLINK       = $E0           ; The firmware's own setting

VT_COLS         = 80
VT_ROWS         = 24

; Monitor and DOS
CSWL            := $36          ; Output hook
DOS_CSW         := $AA53        ; 48K DOS 3.3: saved true output hook
DOS_VINT        := $9D04        ; 48K DOS 3.3: address of its video intercept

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
