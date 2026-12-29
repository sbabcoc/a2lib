;
; void __fastcall__ mon_cout (char c);
; unsigned csw (void);          Current output hook ($36)
; unsigned dos_csw (void);      DOS 3.3's saved true output hook ($AA53)
;
; For the tests (cswtest.c; bloadprobe.c and filetest.c, which send DOS
; commands with it): write a character through the monitor's COUT
; ($FDED), which goes through CSW, unlike cc65's own console output.
;

        .export         _mon_cout, _csw, _dos_csw

        .include        "machine.inc"

        .segment        "LOWCODE"

_mon_cout:
        ora     #HI_BIT
        bit     LC_ROM_RO
        jsr     MON_COUT
        bit     LC_BANK2_RO     ; cc65's state
        rts

        .code

_csw:   lda     CSWL
        ldx     CSWL+1
        rts

_dos_csw:
        lda     DOS_CSW
        ldx     DOS_CSW+1
        rts
