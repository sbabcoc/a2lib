;
; The cooperative timer's shared definitions: the tick length, the timer
; entries' flags, and the symbols that the timer, the software clock and the
; display libraries share. The input hooks the timer replaces are in
; machine.inc. For details, see section 6.3 of DESIGN.
;

        .include        "machine.inc"

; Tick length. A tick is one increment of RNDH by a 15-cycle wait loop:
; 3,844 cycles, plus the time spent in the tick routine itself (counted for
; its common path), 3,934.6 cycles in all. At the II+'s average CPU clock of
; 1,020,484 Hz (NTSC), that is 3.855620 ms, which the timer takes as
; MS_PER_TICK_NUMER / MS_PER_TICK_DENOM = 721/187 ms. Each tick, a2_tick adds
; the whole milliseconds to t_ms and the rest, in 1/MS_PER_TICK_DENOM ms, to
; t_err, carrying a millisecond whenever t_err reaches a whole one.
MS_PER_TICK_NUMER = 721         ; Milliseconds per tick: this over
MS_PER_TICK_DENOM = 187         ; this
MS_PER_TICK_WHOLE = MS_PER_TICK_NUMER / MS_PER_TICK_DENOM ; Whole ms (3)
MS_PER_TICK_MOD   = MS_PER_TICK_NUMER .mod MS_PER_TICK_DENOM ; The rest (160)
        .assert MS_PER_TICK_DENOM < $100, error ; t_err is a byte

; Ticks for a given number of milliseconds, rounded (for constants)
.define MS_TICKS(ms) ((ms) * MS_PER_TICK_DENOM + MS_PER_TICK_NUMER / 2) / MS_PER_TICK_NUMER

MAX_TIMERS      = 4             ; Timers that can run at once: one entry each
NO_TIMER        = $FF           ; Not a timer handle (C: A2_NO_TIMER):
                                ; a2_timer_start's result when all
                                ; MAX_TIMERS entries are in use, and a
                                ; handle variable holding no timer
CLOCK_UNSET     = $FFFFFFFF     ; a2_clock_age: never set (C: A2_CLOCK_UNSET)

; Timer entry flags
TF_ALLOC        = $80           ; Entry in use
TF_ACTIVE       = $40           ; Counting down
TF_PERIODIC     = $20           ; Restarts when it expires
TF_DUE          = $01           ; Expired, callback not yet run

; tmr_per, a2_timer_arm's last argument: nonzero for a periodic timer
TMR_PERIODIC    = 1
TMR_ONESHOT     = 0

; The C runtime's zero page that a callback may change and dispatch saves
; around it: sreg, regsave, ptr1-ptr4 and tmp1-tmp4, contiguous from sreg.
; That is everything cc65 saves (zpsavespace) except c_sp, the 2 bytes
; before sreg, which a callback, being C, leaves as it found it. A .define,
; so that only the modules that use it need zeropage.inc; the unary + keeps
; ca65 from reading the parentheses as a parameter list.
.define CALLBACK_ZP_LEN +(zpsavespace - 2)

MS_PER_SEC      = 1000          ; t_rem counts milliseconds up to it

; The tick
        .global         a2_tickhook      ; JSR here from a wait loop
        .global         a2_tickhook_target ; Its JMP's target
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
