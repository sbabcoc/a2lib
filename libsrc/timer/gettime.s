;
; Scott Babcock, 2026-11-13
;
; clock_gettime() from the software clock. DOS 3.3 has no clock: the time is
; the offset clock_settime() sets, 0 until then, plus the seconds the
; cooperative timer has counted, so before the clock is set it gives the
; up-time. For details, see section 6.3 of DESIGN.
;

        .import         incsp1, return0, umul16x16r32
        .import         clk_offset

        .include        "time.inc"
        .include        "zeropage.inc"
        .include        "timer.inc"

NSEC_PER_MS     = 1000000
NSEC_SHIFT      = 6             ; NSEC_PER_MS is NSEC_FACTOR << NSEC_SHIFT, so
NSEC_FACTOR     = NSEC_PER_MS >> NSEC_SHIFT ; a 16x16 multiply can take it
        .assert NSEC_FACTOR << NSEC_SHIFT = NSEC_PER_MS, error
        .assert NSEC_FACTOR < $10000, error

; Shared storage
tp              = ptr2          ; struct timespec*: the caller's time

;-----------------------------------------------------------------------------
; Read the software clock. Before clock_settime, the time is the up-time.
;
; Signature:    int __fastcall__ clock_gettime (clockid_t clk_id, struct
;               timespec* tp)
; Overrides:    cc65's clock_gettime()
; Input:        C stack       clockid_t ignored: CLOCK_REALTIME is the only
;                                       clock
;               X:A           struct timespec*
;                                       where to store the time
; Output:       *tp           struct timespec
;                                       tv_sec: t_sec + clk_offset; tv_nsec:
;                                       t_rem * NSEC_PER_MS
;               X:A           int       0
; Changes:      Y; tp; ptr1, ptr3 and sreg (cc65's umul16x16r32). Pops
;               clk_id.

_clock_gettime:
        sta     tp
        stx     tp+1
        jsr     incsp1          ; Drop clk_id

        ; tv_sec = t_sec + clk_offset (the loop test leaves C alone)
        .assert timespec::tv_sec = 0, error
        ldy     #$00
        clc
:       lda     t_sec,y
        adc     clk_offset,y
        sta     (tp),y
        iny
        tya
        eor     #.sizeof(timespec::tv_sec)
        bne     :-

        ; tv_nsec = t_rem * NSEC_FACTOR << NSEC_SHIFT
        lda     t_rem
        sta     ptr1
        lda     t_rem+1
        sta     ptr1+1
        lda     #<NSEC_FACTOR
        ldx     #>NSEC_FACTOR
        jsr     umul16x16r32    ; Product in ptr1:sreg
        ldx     #NSEC_SHIFT
:       asl     ptr1
        rol     ptr1+1
        rol     sreg
        rol     sreg+1
        dex
        bne     :-
        .assert .sizeof(timespec::tv_nsec) = 4, error
        ldy     #timespec::tv_nsec
        lda     ptr1
        sta     (tp),y
        iny
        lda     ptr1+1
        sta     (tp),y
        iny
        lda     sreg
        sta     (tp),y
        iny
        lda     sreg+1
        sta     (tp),y
        jmp     return0
