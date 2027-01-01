;
; Scott Babcock, 2026-11-20
;
; The tick hook, which the wait loops of cgetc() and kbhit() call each time
; they increment RNDH, and a2_tickon, which says whether the cooperative timer
; is in use. The hook just returns unless the timer is linked, in which case
; the timer's constructor points it at a2_tick. This module is in the timer
; library and in each display library, so that their wait loops can call the
; hook whether or not the timer is linked. For details, see section 6.3 of
; DESIGN.
;

        .include        "timer.inc"

        .data

;-----------------------------------------------------------------------------
; The tick hook: the wait loops of cgetc, kbhit and the display libraries'
; cgetc JSR here each time they increment RNDH. Returns at once until
; the timer's constructor points it at a2_tick.
;
; Changes:      Nothing, until the timer is linked; then what a2_tick
;               changes.

a2_tickhook:
        jmp     tickrts         ; Target set by the timer's constructor
a2_tickhook_target = a2_tickhook + 1 ; The JMP's target
a2_tickon:
        .byte   $00             ; Bit 7: the timer is in use

        .code

;-----------------------------------------------------------------------------
; a2_tickhook's target while the timer isn't in use.
;
; Changes:      Nothing.

tickrts:
        rts
