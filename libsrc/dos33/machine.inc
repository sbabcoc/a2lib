;
; Apple II and DOS 3.3 addresses and values the library uses, beside cc65's
; apple2.inc, which its modules also include. The File Manager's definitions
; include it, so every file module has them.
;

.ifndef MACHINE_INC
MACHINE_INC = 1

; Slot I/O. Slot n (1-7) has SLOT_IO_LEN device-select addresses at
; SLOT_IO + n * SLOT_IO_LEN, and a firmware page at
; SLOT_ROM + n * SLOT_ROM_LEN. Slot 0's device-select addresses are the
; language card's soft switches.
SLOT_IO         := $C080        ; Slot 0's device-select addresses
SLOT_IO_LEN     = 16
SLOT_ROM        := $C000        ; Slot n's firmware page: $Cn00
SLOT_ROM_LEN    = $100

; Screen holes: text-page bytes the display doesn't show. Slot n's firmware
; has eight, at SCRNHOLE0 + n through SCRNHOLE7 + n.
SCRNHOLE0       := $0478
SCRNHOLE1       := $04F8
SCRNHOLE2       := $0578
SCRNHOLE3       := $05F8
SCRNHOLE4       := $0678
SCRNHOLE5       := $06F8
SCRNHOLE6       := $0778
SCRNHOLE7       := $07F8

; Language card soft switches ("Apple II Reference Manual"), each named for
; what it does to reads and to writes. cc65 runs with bank 2 enabled for
; reading; the File Manager, RWTS and the monitor need ROM. A switch that
; write-enables RAM must be read twice. These take the place of
; apple2.inc's ROMIN and LCBANK2, whose names don't say that both
; write-enable RAM.
LC_BANK2_RO     := SLOT_IO + 0  ; Read bank 2 RAM; RAM write-protected
LC_ROM_WRAM     := SLOT_IO + 1  ; Read ROM; write bank 2 RAM (read twice)
LC_ROM_RO       := SLOT_IO + 2  ; Read ROM; RAM write-protected
LC_BANK2_RW     := SLOT_IO + 3  ; Read and write bank 2 RAM (read twice)

; Monitor and DOS entry points
MON_COUT        := $FDED        ; COUT: through CSW, so through DOS's intercept
MON_RDKEY       := $FD0C        ; RDKEY: through KSW, so through DOS's intercept
DOS_CONNECT     := $03EA        ; Reconnect DOS's I/O intercepts (page 3 vector)

; The I/O hooks, and 48K DOS 3.3's copies of the true ones it calls
CSWL            := $36          ; CSW, the Monitor's character output
                                ; switch: COUT jumps through it
KSWL            := $38          ; KSW, the keyboard input switch: RDKEY
                                ; jumps through it
DOS_CSW         := $AA53        ; 48K DOS 3.3: saved true output hook
DOS_KSW         := $AA55        ; 48K DOS 3.3: saved true input hook
DOS_OUTPUT_INTERCEPT := $9D04   ; 48K DOS 3.3: address of its output
                                ; intercept, which CSW holds while DOS is
                                ; connected
DOS_INPUT_INTERCEPT  := $9D02   ; 48K DOS 3.3: address of its input
                                ; intercept, which KSW holds likewise

; Applesoft's pointers for BLTU2, the block move crt0 copies the LC
; segment with
HIGHDS          := $94          ; One past the destination's last byte
HIGHTR          := $96          ; One past the source's last byte
LOWTR           := $9B          ; The source's first byte
CURLIN_DIRECT   = $FF           ; CURLIN+1 while BASIC runs a typed command

; Pages exec() uses after the C library has shut down
STACK_PAGE      := $0100        ; Hardware stack page: exec()'s saved cmdline
STACK_EMPTY     = $FF           ; S for an empty stack: next push to $01FF
BASIC_BUF       := $0200        ; GETLN's buffer: where DOS collects a command

; A flag byte: on when bit 7 is set, tested with BIT, which copies bit 7 into
; N for BMI and BPL
FLAG_ON         = $80
        .assert FLAG_ON = $80, error

; Line ends as C writes them: '\n' and '\r'
LF              = $0A           ; Line feed
CR              = $0D           ; Carriage return

; Characters as the monitor and DOS use them: high bit set
HI_BIT          = $80           ; Set on keys, normal screen characters and
                                ; DOS's text; and #<~HI_BIT gives plain ASCII
HI_CTRL_D       = $84           ; Starts a DOS command in output
HI_BS           = $88           ; Backspace
HI_LF           = $8A           ; Line feed
HI_CR           = $8D           ; Carriage return
HI_SPACE        = $A0           ; Space; DOS pads names with it
SCR_FLASH       = $40           ; Screen codes $40-$7F flash
SCR_LOWER       = $40           ; IIe lowercase screen codes ($E0-$FF) have it
DEL             = $7F           ; A checkerboard in the IIe's character set

.endif
