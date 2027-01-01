;
; The cooperative timer's shared definitions: the tick length, the timer
; slots' flags, and the symbols that the timer, the software clock and the
; display libraries share. The input hooks the timer replaces are in
; machine.inc. For details, see section 6.3 of DESIGN.
;

        .include        "machine.inc"

; Tick length. A tick is one increment of RNDH by a 15-cycle wait loop:
; 3,844 cycles, plus the time spent in the tick routine itself (counted for
; its common path), 3,934.6 cycles in all. At the II+'s average CPU clock of
; 1,020,484 Hz (NTSC), that is 3.855620 ms, which the timer takes as
; TICK_INT_PART + TICK_FRAC_NUMER / TICK_FRAC_DENOM ms. The Bresenham-style
; error term in a2_tick distributes the fraction.
TICK_INT_PART   = 3             ; Whole milliseconds per tick
TICK_FRAC_NUMER = 160           ; The fraction of a millisecond: numerator
TICK_FRAC_DENOM = 187           ; and denominator
TICK_SCALED     = TICK_INT_PART * TICK_FRAC_DENOM + TICK_FRAC_NUMER
                                ; The tick, in 1/TICK_FRAC_DENOM ms

; Ticks for a given number of milliseconds, rounded (for constants)
.define MS_TICKS(ms) ((ms) * TICK_FRAC_DENOM + TICK_SCALED / 2) / TICK_SCALED

NSLOT           = 4             ; Timer slots
TIMER_NONE      = $FF           ; No slot (C: A2_TIMER_NONE)
CLOCK_UNSET     = $FFFFFFFF     ; a2_clock_age: never set (C: A2_CLOCK_UNSET)

; Slot flags
TF_ALLOC        = $80           ; Slot in use
TF_ACTIVE       = $40           ; Counting down
TF_PERIODIC     = $20           ; Restarts when it expires
TF_DUE          = $01           ; Expired, callback not yet run

; tmr_per, a2_timer_arm's last argument: nonzero for a periodic timer
TMR_PERIODIC    = 1
TMR_ONESHOT     = 0

MS_PER_SEC      = 1000          ; t_rem counts milliseconds up to it

; The tick
        .global         a2_tickhook      ; JSR here from a wait loop
        .global         a2_tickon        ; Bit 7: the timer is in use
        .global         a2_tick          ; One tick

; Timers that leave the zero page alone
        .global         a2_timer_arm     ; Start a timer
        .global         a2_timer_restart ; Restart a timer
        .global         tmr_ticks        ; a2_timer_arm's interval in ticks
        .global         tmr_fn           ; a2_timer_arm's callback
        .global         tmr_per          ; a2_timer_arm's periodic flag

; The clocks
        .global         t_ms             ; Milliseconds since startup
        .global         t_rem            ; Milliseconds into the second
        .global         t_sec            ; Seconds since startup
        .global         t_sec60          ; t_sec modulo 60
