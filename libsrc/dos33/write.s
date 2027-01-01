;
; Oliver Schmidt, 12.01.2005
; Scott Babcock, 2026-11-12
;
; write() for files and the console: cc65's write() without its ProDOS
; O_APPEND path, since the file code moves a file opened with O_APPEND to its
; end. For details, see section 4.2 of DESIGN.
;

        .export         _write
        .import         rwprolog, rwcommon, rwepilog, rw_count
        .import         COUT
        .ifndef __APPLE2ENH__
        .import         uppercasemask
        .endif

        .include        "zeropage.inc"
        .include        "errno.inc"
        .include        "fcntl.inc"
        .include        "mli.inc"       ; ProDOS's READ_CALL and WRITE_CALL,
                                        ; the codes stock read() passes
        .include        "filedes.inc"

; Shared storage
buf             = ptr1          ; byte*: the bytes, from rwprolog
count           = ptr2          ; unsigned: the byte count, from rwprolog

;-----------------------------------------------------------------------------
; Write to a file or the console. The console gets each byte through COUT,
; '\n' as CR, uppercase on a II+ (uppercasemask).
;
; Signature:    int __fastcall__ write (int fd, const void* buf, unsigned
;               count)
; Overrides:    cc65's write()
; Prepare:      open(), for a file; the console's descriptors (0-2) are open
;               from the start
; Input:        C stack       int       file descriptor, open for writing
;               C stack       void*     the bytes
;               X:A           unsigned  byte count
; Output:       X:A           int       the number of bytes written, or -1
;               errno         int       if -1: EBADF, EINVAL (fd not open for
;                                       writing), or as rwfile sets it
;               __oserror     byte      0, or as rwfile sets it
; Changes:      Y; buf and count; for a file, as rwfile. Pops fd and buf.

_write:
        ; Get parameters: buf and count
        jsr     rwprolog
        bcs     errno
        tax                     ; Save REF_NUM

        ; Check for write access
        lda     fdtab + FD::FLAGS,y
        and     #O_WRONLY
        beq     einval

        ; Check for device: REF_NUM is REF_CONSOLE, bit 7 set
        txa
        bmi     device

        ; Do write
        lda     fdtab + FD::REF_NUM,y
        ldy     #WRITE_CALL
        jmp     rwcommon

        ; Save count for epilog
device: ldx     count
        lda     count+1
        stx     rw_count
        sta     rw_count+1

        ; Fix count to ease counting down
        inc     count+1
        inx

        ldy     #$00
        beq     check_loop      ; check if we have anything to write
next:   ; Get char from buf
        lda     (buf),y

        ; Replace '\n' with '\r'
        cmp     #$0A
        bne     :+
        lda     #$0D

        ; Set hi bit and write to device
:       ora     #$80
        .ifndef __APPLE2ENH__
        cmp     #$E0            ; Test for lowercase
        bcc     output
        and     uppercasemask
        .endif
output: jsr     COUT            ; Preserves X and Y

        ; Increment pointer
        iny
        bne     check_loop
        inc     buf+1

        ; Decrement count
check_loop:
        dex
        bne     next
        dec     count+1
        bne     next

        ; Return success
done:   lda     #$00
        jmp     rwepilog

        ; Load errno code
einval: lda     #EINVAL

        ; Set __errno
errno:  jmp     ___directerrno

