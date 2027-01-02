;
; Scott Babcock, 2026-11-13
;
; The cooperative timer: milliseconds since startup, a wait of one tick, and
; timers whose callbacks run when they expire. Linked only when a program uses
; it, the software clock, or Soft-70's position gauge and cursor.
;
; Time advances only while the program waits in the library: the 15-cycle wait
; loops of cgetc(), kbhit(), a2_idle() and the input routine here, which takes
; the place of the monitor's, tick it each time they increment RNDH. Callbacks
; run inside those loops, never during other library code. The C runtime's
; zero page and the monitor's cursor are saved around them, and no callback
; starts while another runs.
;
; Each timer has an entry in a table of MAX_TIMERS, and its handle is the
; entry's number.
;
; Soft-70 starts and restarts timers through an interface that leaves the zero
; page alone, since it runs inside cputc(). Everything the constructor sets is
; in DATA, as the startup code clears BSS after the constructors run. For
; details, see section 6.3 of DESIGN.
;

        .export         _a2_millis, _a2_idle, _a2_timer_start, _a2_timer_stop
        .constructor    timerinit
        .destructor     timerdone
        .import         umul8x16r24, udiv32by16r16, popax

        .include        "zeropage.inc"
        .include        "apple2.inc"
        .include        "timer.inc"
        .include        "machine.inc"

        .assert c_sp + 2 = sreg, lderror, "c_sp isn't the 2 bytes before sreg"
        .assert sreg + CALLBACK_ZP_LEN = regbank, lderror, "C zero page not contiguous"

        .segment        "ONCE"

;-----------------------------------------------------------------------------
; The module constructor: point a2_tickhook at a2_tick, set a2_tickon, and
; install keyin as the input routine: as DOS's true input routine when DOS's
; intercept is in KSW, else in KSW itself.
;
; Input:        KSWL          word      the input hook
;               DOS_KSW       word      DOS's saved true input hook
; Output:       a2_tickhook_target
;                             word      a2_tick
;               a2_tickon     byte      FLAG_ON
;               savek         word      KSW, as at entry
;               savedos       word      DOS_KSW, as at entry
;               input_behind_dos
;                             byte      FLAG_ON if keyin went behind DOS's
;                                       input intercept
; Changes:      A; KSWL or DOS_KSW.

timerinit:
        lda     #<a2_tick
        sta     a2_tickhook_target
        lda     #>a2_tick
        sta     a2_tickhook_target+1
        lda     #FLAG_ON
        sta     a2_tickon

        ; Input through the replacement KSW routine. Keep the hooks to
        ; restore at exit.
        lda     KSWL
        sta     savek
        lda     KSWL+1
        sta     savek+1
        lda     DOS_KSW
        sta     savedos
        lda     DOS_KSW+1
        sta     savedos+1

        ; Under DOS 3.3 with DOS's keyboard intercept in KSW, become DOS's
        ; true input routine instead: on every character through its
        ; intercepts, DOS copies the true handlers into KSW and CSW and
        ; reinstalls its intercepts on the way out ("Beneath Apple DOS"
        ; ch. 8, $9ED1 and $A851), which would drop a routine stored in KSW
        ; directly. DOS restores the registers before calling the true
        ; routine, so it still gets A and Y as RDKEY passes them.
        lda     KSWL
        cmp     DOS_INPUT_INTERCEPT
        bne     direct
        lda     KSWL+1
        cmp     DOS_INPUT_INTERCEPT+1
        bne     direct
        lda     #<keyin
        sta     DOS_KSW
        lda     #>keyin
        sta     DOS_KSW+1
        lda     #FLAG_ON
        sta     input_behind_dos
        rts

direct: lda     #<keyin
        sta     KSWL
        lda     #>keyin
        sta     KSWL+1
        rts

        .code

;-----------------------------------------------------------------------------
; The module destructor: put back the input hooks timerinit replaced,
; including a DOS_KSW that DOS's reconnect routine copied keyin into.
;
; Input:        input_behind_dos
;                             byte      bit 7: keyin is behind DOS's input
;                                       intercept
;               savek         word      KSW, as at entry
;               savedos       word      DOS_KSW, as at entry
; Changes:      A and flags; KSWL and DOS_KSW.

timerdone:
        bit     input_behind_dos
        bpl     :+
        lda     savedos
        sta     DOS_KSW
        lda     savedos+1
        sta     DOS_KSW+1
        rts

:       lda     savek
        sta     KSWL
        lda     savek+1
        sta     KSWL+1

        ; DOS's reconnect routine may have moved our hook into its saved
        ; true input hook; put that back too
        lda     DOS_KSW
        cmp     #<keyin
        bne     :+
        lda     DOS_KSW+1
        cmp     #>keyin
        bne     :+
        lda     savedos
        sta     DOS_KSW
        lda     savedos+1
        sta     DOS_KSW+1
:       rts

;-----------------------------------------------------------------------------
; One tick: advance the clocks, count down the active timers, and run the due
; timers' callbacks unless a callback is already running. Called through
; a2_tickhook from the wait loops, with LC bank 2 enabled for reading.
;
; Input:        t_err         byte      milliseconds not yet in t_ms
;               entry_flags   byte[4]   each entry's TF_* flags
; Output:       t_ms          long      milliseconds since startup
;               t_rem         word      milliseconds into the current second
;               t_sec         long      seconds since startup
;               t_sec60       byte      t_sec modulo 60
; Changes:      A, X and Y; the entries' counts and flags, active_timers and
;               timers_due. CH, CV, BASL, BASH and INVFLG, and the C zero
;               page from sreg to tmp4, are saved before callbacks and
;               restored after (dispatch).

a2_tick:
        ; Milliseconds this tick: MS_PER_TICK_WHOLE, plus 1 when t_err +
        ; MS_PER_TICK_MOD reaches a whole millisecond (Bresenham)
        ldx     #MS_PER_TICK_WHOLE
        lda     t_err
        cmp     #MS_PER_TICK_DENOM - MS_PER_TICK_MOD
        bcc     @nocarry
        sbc     #MS_PER_TICK_DENOM - MS_PER_TICK_MOD ; C set
        inx
        bne     @err                    ; Branch always
@nocarry:
        adc     #MS_PER_TICK_MOD ; C clear
@err:   sta     t_err

        ; t_ms += X
        txa
        clc
        adc     t_ms
        sta     t_ms
        bcc     :+
        inc     t_ms+1
        bne     :+
        inc     t_ms+2
        bne     :+
        inc     t_ms+3

        ; t_rem += X; carry whole seconds into t_sec and t_sec60
:       txa
        clc
        adc     t_rem
        sta     t_rem
        bcc     :+
        inc     t_rem+1
:       lda     t_rem+1
        cmp     #>MS_PER_SEC
        bcc     countdown
        lda     t_rem
        cmp     #<MS_PER_SEC
        bcc     countdown
        sbc     #<MS_PER_SEC    ; At most 1003: the high byte becomes 0
        sta     t_rem
        lda     #$00
        sta     t_rem+1
        inc     t_sec
        bne     :+
        inc     t_sec+1
        bne     :+
        inc     t_sec+2
        bne     :+
        inc     t_sec+3
:       ldx     t_sec60
        inx
        cpx     #60
        bcc     :+
        ldx     #$00
:       stx     t_sec60

        ; Count down the active timers
countdown:
        lda     active_timers
        beq     check
        ldx     #MAX_TIMERS-1
countdown_loop:
        lda     entry_flags,x
        and     #TF_ACTIVE
        beq     countdown_next
        lda     entry_left_lo,x
        bne     :+
        dec     entry_left_hi,x
:       dec     entry_left_lo,x
        bne     countdown_next
        lda     entry_left_hi,x
        bne     countdown_next

        ; Expired: due; periodic ones restart, one-shots stop counting
        lda     entry_flags,x
        ora     #TF_DUE
        sta     entry_flags,x
        and     #TF_PERIODIC
        beq     @oneshot
        lda     entry_interval_lo,x
        sta     entry_left_lo,x
        lda     entry_interval_hi,x
        sta     entry_left_hi,x
        jmp     @due
@oneshot:
        lda     entry_flags,x
        and     #<~TF_ACTIVE
        sta     entry_flags,x
        dec     active_timers
@due:   lda     #FLAG_ON
        sta     timers_due
countdown_next:
        dex
        bpl     countdown_loop

check:  bit     timers_due
        bpl     done
        bit     in_callback
        bpl     dispatch
done:   rts

;-----------------------------------------------------------------------------
; Run the callbacks of the due timers, freeing each due one-shot's entry.
;
; Input:        entry_flags   byte[4]   TF_DUE marks a due timer
;               entry_callback_lo, entry_callback_hi
;                             byte[4]   each entry's callback, low and high
;                                       bytes
; Output:       timers_due    byte      0
; Changes:      A, X and Y; entry_flags, callback_target and dispatch_entry;
;               what the callbacks change. CH, CV, BASL, BASH and INVFLG,
;               and the C zero page from sreg to tmp4, are saved before
;               callbacks and restored after. in_callback is FLAG_ON while
;               they run.

dispatch:
        lda     #FLAG_ON
        sta     in_callback
        ldx     #CALLBACK_ZP_LEN-1
:       lda     sreg,x
        sta     saved_c_zp,x
        dex
        bpl     :-
        lda     CH
        sta     savech
        lda     CV
        sta     savecv
        lda     BASL
        sta     savebas
        lda     BASH
        sta     savebas+1
        lda     INVFLG
        sta     saveinv

        lda     #$00
        sta     timers_due
        ldx     #$00
dispatch_loop:
        lda     entry_flags,x
        and     #TF_DUE
        beq     dispatch_next
        lda     entry_flags,x
        and     #TF_PERIODIC
        bne     @periodic
        lda     #$00            ; One-shot: free the entry
        beq     @flag           ; Branch always
@periodic:
        lda     entry_flags,x
        and     #<~TF_DUE
@flag:  sta     entry_flags,x
        lda     entry_callback_lo,x
        sta     callback_target
        lda     entry_callback_hi,x
        sta     callback_target+1
        stx     dispatch_entry
        jsr     callback_jmp
        ldx     dispatch_entry
dispatch_next:
        inx
        cpx     #MAX_TIMERS
        bne     dispatch_loop

        lda     saveinv
        sta     INVFLG
        lda     savebas+1
        sta     BASH
        lda     savebas
        sta     BASL
        lda     savecv
        sta     CV
        lda     savech
        sta     CH
        ldx     #CALLBACK_ZP_LEN-1
:       lda     saved_c_zp,x
        sta     sreg,x
        dex
        bpl     :-
        lda     #$00
        sta     in_callback
        rts

;-----------------------------------------------------------------------------
; The milliseconds since startup.
;
; Signature:    unsigned long a2_millis ()
; Input:        t_ms          long      milliseconds since startup
; Output:       sreg:X:A      long      t_ms
; Changes:      Flags. Y is unchanged.

_a2_millis:
        lda     t_ms+3
        sta     sreg+1
        lda     t_ms+2
        sta     sreg
        ldx     t_ms+1
        lda     t_ms
        rts

;-----------------------------------------------------------------------------
; Wait one tick, with the same 15-cycle loop as cgetc, leaving keys alone.
;
; Signature:    void a2_idle ()
; Changes:      A, X and Y; RNDL and RNDH; what a2_tick changes.
; Note:         The BIT KBD, whose result is unused, keeps the loop at cgetc's
;               timing.

_a2_idle:
@wait:  inc     RNDL
        bne     @key
        inc     RNDH
        jmp     a2_tick
@key:   bit     KBD
        jmp     @wait

;-----------------------------------------------------------------------------
; Start a timer. Converts ms to ticks, rounded and at least one, and falls
; into a2_timer_arm.
;
; Signature:    unsigned char __fastcall__ a2_timer_start (unsigned ms, void
;               (*fn) (), unsigned char periodic)
; Input:        C stack       unsigned  interval in milliseconds
;               C stack       void (*)()
;                                       callback
;               A             unsigned char
;                                       nonzero to restart it each time it
;                                       expires
; Output:       X:A           unsigned char
;                                       the handle (the entry's number),
;                                       or A2_NO_TIMER ($FF) if no entry
;                                       is free
; Changes:      Y; tmr_ticks, tmr_fn, tmr_per; ptr1-ptr3 and sreg (cc65's
;               umul8x16r24 and udiv32by16r16). Pops ms and fn.

_a2_timer_start:
        sta     tmr_per
        jsr     popax           ; fn
        sta     tmr_fn
        stx     tmr_fn+1
        jsr     popax           ; ms

        ; ticks = ms / (ms per tick), rounded:
        ; (ms * MS_PER_TICK_DENOM + MS_PER_TICK_NUMER / 2) / MS_PER_TICK_NUMER
        ldy     #MS_PER_TICK_DENOM
        sty     ptr1
        jsr     umul8x16r24     ; 24-bit product in ptr1:sreg
        clc
        lda     ptr1
        adc     #<(MS_PER_TICK_NUMER / 2)
        sta     ptr1
        lda     ptr1+1
        adc     #>(MS_PER_TICK_NUMER / 2)
        sta     ptr1+1
        lda     sreg
        adc     #0
        sta     ptr2
        lda     #0
        sta     ptr2+1
        lda     #<MS_PER_TICK_NUMER
        ldx     #>MS_PER_TICK_NUMER
        jsr     udiv32by16r16   ; Quotient in X:A

        ; At least one tick
        sta     tmr_ticks
        stx     tmr_ticks+1
        txa
        ora     tmr_ticks
        bne     a2_timer_arm
        inc     tmr_ticks
        ; Fall through

;-----------------------------------------------------------------------------
; Start a timer, for Soft-70's model, which must leave the C zero page alone:
; find a free entry and fill it.
;
; Input:        tmr_ticks     word      the interval in ticks, at least 1
;               tmr_fn        void (*)()
;                                       the callback
;               tmr_per       byte      nonzero: periodic
; Output:       A             byte      the handle (the entry's number), or
;                                       NO_TIMER if no entry is free
;               X             byte      0
; Changes:      Flags; the entry and active_timers. Leaves the zero page
;               alone.

a2_timer_arm:
        ldx     #$00
:       lda     entry_flags,x
        beq     found
        inx
        cpx     #MAX_TIMERS
        bne     :-
        lda     #NO_TIMER
        ldx     #$00
        rts
found:  lda     tmr_ticks
        sta     entry_interval_lo,x
        sta     entry_left_lo,x
        lda     tmr_ticks+1
        sta     entry_interval_hi,x
        sta     entry_left_hi,x
        lda     tmr_fn
        sta     entry_callback_lo,x
        lda     tmr_fn+1
        sta     entry_callback_hi,x
        lda     tmr_per
        beq     :+
        lda     #TF_PERIODIC
:       ora     #TF_ALLOC | TF_ACTIVE
        sta     entry_flags,x
        inc     active_timers
        txa
        ldx     #$00
        rts

;-----------------------------------------------------------------------------
; Restart a timer from its full interval, for Soft-70's model.
;
; Prepare:      a2_timer_arm
; Input:        X             byte      the handle (the entry's number)
; Changes:      A and flags; the entry, and active_timers if it wasn't
;               counting. X and Y are unchanged.

a2_timer_restart:
        lda     entry_interval_lo,x
        sta     entry_left_lo,x
        lda     entry_interval_hi,x
        sta     entry_left_hi,x
        lda     entry_flags,x
        and     #TF_ACTIVE
        bne     :+
        inc     active_timers
:       lda     entry_flags,x
        ora     #TF_ACTIVE
        and     #<~TF_DUE
        sta     entry_flags,x
        rts

;-----------------------------------------------------------------------------
; Stop a timer and free its entry. A handle that isn't an entry's number, such
; as A2_NO_TIMER, is ignored.
;
; Signature:    void __fastcall__ a2_timer_stop (unsigned char handle)
; Prepare:      a2_timer_start()
; Input:        A             unsigned char
;                                       timer handle
; Changes:      A, X and flags; the entry, and active_timers if it was
;               counting.

_a2_timer_stop:
        cmp     #MAX_TIMERS
        bcs     @done
        tax
        lda     entry_flags,x
        and     #TF_ACTIVE
        beq     @free
        dec     active_timers
@free:  lda     #$00
        sta     entry_flags,x
@done:  rts

; ------------------------------------------------------------------------

        .segment        "LOWCODE"       ; keyin runs with ROM enabled

;-----------------------------------------------------------------------------
; The input routine, as the Autostart ROM's KEYIN ($FD1B) but ticking while it
; waits. Entered from RDKEY, or from DOS's intercept, with ROM enabled.
;
; Input:        A             char      the character under the cursor
;               Y             byte      CH
;               BASL          byte*     the cursor's line
; Output:       A             char      the key, with the high bit set
; Changes:      Flags; RNDL and RNDH; the cursor's character, put back;
;               KBDSTRB, cleared; what a2_tick changes, but X and Y are
;               unchanged (kswtick).

keyin:
@wait:  inc     RNDL
        bne     @key
        inc     RNDH
        jsr     kswtick
@key:   bit     KBD
        bpl     @wait
        sta     (BASL),y
        lda     KBD
        bit     KBDSTRB
        rts

;-----------------------------------------------------------------------------
; Run a2_tick from keyin with cc65's banking, LC bank 2 for reading, so
; callbacks run as the program does; then ROM again.
;
; Changes:      What a2_tick changes, but A, X and Y are unchanged.

kswtick:
        pha
        txa
        pha
        tya
        pha
        bit     LC_BANK2_RO
        jsr     a2_tick
        bit     LC_ROM_RO
        pla
        tay
        pla
        tax
        pla
        rts

; ------------------------------------------------------------------------

        .data

t_ms:           .dword  0       ; Milliseconds since startup
t_err:          .byte   0       ; Milliseconds not yet in t_ms, in
                                ; 1/MS_PER_TICK_DENOM ms (less than one ms)
t_rem:          .word   0       ; Milliseconds into the current second
t_sec:          .dword  0       ; Seconds since startup
t_sec60:        .byte   0       ; t_sec modulo 60

active_timers:  .byte   0       ; Timers counting down (entries with
                                ; TF_ACTIVE); 0 lets a2_tick skip the
                                ; countdown
timers_due:     .byte   0       ; FLAG_ON while any entry has TF_DUE, until
                                ; dispatch runs their callbacks
in_callback:    .byte   0       ; FLAG_ON while dispatch runs callbacks, so
                                ; none starts inside another

; The timer entries, as parallel tables rather than an array of structures:
; the entry's number, in X, indexes every table directly, with no multiply.
; Words are split into low and high tables for the same reason.
entry_flags:       .res MAX_TIMERS, 0 ; TF_* flags
entry_left_lo:     .res MAX_TIMERS, 0 ; Ticks left until due
entry_left_hi:     .res MAX_TIMERS, 0
entry_interval_lo: .res MAX_TIMERS, 0 ; Full interval in ticks, for restarts
entry_interval_hi: .res MAX_TIMERS, 0
entry_callback_lo: .res MAX_TIMERS, 0 ; Callback address
entry_callback_hi: .res MAX_TIMERS, 0

tmr_ticks:      .word   0       ; a2_timer_arm's arguments: ticks,
tmr_fn:         .word   0       ; the callback,
tmr_per:        .byte   0       ; and nonzero for periodic

callback_jmp:   jmp     $0000   ; To the callback, stored by dispatch (an
                                ; indirect JMP could hit the NMOS JMP
                                ; ($xxFF) bug)
callback_target = callback_jmp + 1 ; The JMP's target
dispatch_entry: .byte   0       ; Entry whose callback dispatch is running
saved_c_zp:     .res    CALLBACK_ZP_LEN, 0 ; The C zero page, during callbacks
savech:         .byte   0
savecv:         .byte   0
savebas:        .word   0
saveinv:        .byte   0

savek:          .word   0       ; KSW and DOS's saved KSW at startup
savedos:        .word   0
input_behind_dos:               ; Bit 7: keyin is behind DOS's input
        .byte   0               ; intercept (in DOS_KSW), not in KSW

