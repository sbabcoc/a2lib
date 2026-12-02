/*
** DOS 3.3 file layer tests (DESIGN.md section 5).
**
** Run from a DOS 3.3 disk with a writable disk in the default drive.
** Output fits a 40x24 screen: one line per group with its pass count,
** failed checks indented beneath it (at most MAX_SHOWN in total), and a
** summary. Lines stay under 40 characters, since a full 40-character line
** makes the Apple II wrap and insert a blank line. The screen text is
** meant to be compared by an emulator test fixture (DESIGN.md section 8).
*/

#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <apple2.h>
#include <conio.h>
#include <sys/stat.h>
#include <dirent.h>             /* a2lib's DOS 3.3 dirent.h (-I include) */
#include "dos33_filetype.h"     /* DOS33_T_* (-I include) */

/* Failure lines shown: 24 rows less the BRUN line, the title, 13 groups,
** the overflow line, the summary and the prompt after exit. */
#define MAX_SHOWN   6
#define MAX_GROUP   14          /* Most checks in one group */
#define MAX_FDS     8           /* cc65's fdtab entries (filedes.inc) */

/* __oserror values (DESIGN.md 5.6): DOS 3.3's own error numbers, then
** the library's codes for conditions DOS 3.3 has no number for */
#define DOSERR_NOTFOUND 0x06
#define DOSERR_SYNTAX   0x0B
#define DOSERR_NOBUFS   0x0C
#define LIBERR_EXISTS   0x10
#define LIBERR_OPEN     0x11
#define LIBERR_POSITION 0x13

static unsigned char passed, total;         /* All groups */
static unsigned char gpassed, gtotal;       /* Current group */
static const char* gfailed[MAX_GROUP];      /* Current group's failures */
static unsigned char ngfailed;
static unsigned char shown, hidden;         /* Failure lines */

static void check (const char* what, int ok)
{
    ++gtotal;
    if (ok) {
        ++gpassed;
    } else if (ngfailed < MAX_GROUP) {
        gfailed[ngfailed++] = what;
    }
}

/* Print the group's line and its failures, then start a new group */
static void group (const char* name)
{
    unsigned char i;

    printf ("%-32s%2u/%u\n", name, gpassed, gtotal);
    for (i = 0; i < ngfailed; ++i) {
        if (shown < MAX_SHOWN) {
            printf ("  FAIL %s\n", gfailed[i]);
            ++shown;
        } else {
            ++hidden;
        }
    }
    passed += gpassed;
    total += gtotal;
    gpassed = gtotal = ngfailed = 0;
}

static unsigned char buf[64];

/* T files: every byte $00-$7F round-trips, including $00, \n and \r */
static void text_roundtrip (void)
{
    static const unsigned char data[] = { 'A', '\n', 'B', '\r', 0, 'C', 0x7F };
    int fd;
    int n;

    _filetype = DOS33_T_TXT;
    fd = open ("T.TEST", O_WRONLY | O_CREAT | O_TRUNC);
    check ("T create", fd >= 0);
    n = write (fd, data, sizeof (data));
    check ("T write", n == sizeof (data));
    check ("T close", close (fd) == 0);

    fd = open ("T.TEST", O_RDONLY);
    check ("T reopen", fd >= 0);
    n = read (fd, buf, sizeof (buf));
    check ("T read length", n == sizeof (data));
    check ("T read bytes", n == sizeof (data) && memcmp (buf, data, n) == 0);
    check ("T read at end", read (fd, buf, sizeof (buf)) == 0);
    close (fd);
}

/* T files: 8-bit data is rejected, and nothing is written */
static void text_reject (void)
{
    static const unsigned char bad[] = { 'O', 'K', 0x80 };
    int fd;

    _filetype = DOS33_T_TXT;
    fd = open ("T.REJECT", O_WRONLY | O_CREAT | O_TRUNC);
    errno = 0;
    check ("T reject 8-bit", write (fd, bad, sizeof (bad)) == -1 && errno == EINVAL);
    close (fd);

    fd = open ("T.REJECT", O_RDONLY);
    check ("T reject wrote nothing", read (fd, buf, sizeof (buf)) == 0);
    close (fd);
}

/* T files: O_APPEND writes at the end; O_TRUNC empties */
static void text_append_truncate (void)
{
    int fd;
    int n;

    _filetype = DOS33_T_TXT;
    fd = open ("T.APPEND", O_WRONLY | O_CREAT | O_TRUNC);
    write (fd, "ONE", 3);
    close (fd);
    fd = open ("T.APPEND", O_WRONLY | O_APPEND);
    write (fd, "TWO", 3);
    close (fd);

    fd = open ("T.APPEND", O_RDONLY);
    n = read (fd, buf, sizeof (buf));
    check ("T append", n == 6 && memcmp (buf, "ONETWO", 6) == 0);
    close (fd);

    fd = open ("T.APPEND", O_WRONLY | O_TRUNC);
    write (fd, "X", 1);
    close (fd);
    fd = open ("T.APPEND", O_RDONLY);
    n = read (fd, buf, sizeof (buf));
    check ("T truncate", n == 1 && buf[0] == 'X');
    close (fd);
}

/* B files: header hidden; load address from _auxtype; exact length */
static void binary_header (void)
{
    static const unsigned char data[] = { 0x00, 0x80, 0xFF, 0x0A, 0x0D };
    int fd;
    int n;

    _filetype = DOS33_T_BIN;
    _auxtype = 0x2000;
    fd = open ("B.TEST", O_WRONLY | O_CREAT | O_TRUNC);
    check ("B create", fd >= 0);
    check ("B write", write (fd, data, sizeof (data)) == sizeof (data));
    check ("B close", close (fd) == 0);

    fd = open ("B.TEST", O_RDONLY);
    n = read (fd, buf, sizeof (buf));
    check ("B exact length", n == sizeof (data));
    check ("B bytes unchanged", n == sizeof (data) && memcmp (buf, data, n) == 0);
    close (fd);

    /* Append extends the recorded length */
    fd = open ("B.TEST", O_WRONLY | O_APPEND);
    write (fd, "Z", 1);
    close (fd);
    fd = open ("B.TEST", O_RDONLY);
    n = read (fd, buf, sizeof (buf));
    check ("B append", n == sizeof (data) + 1 && buf[sizeof (data)] == 'Z');
    close (fd);
}

/* open() flags and names */
static void open_flags_names (void)
{
    int fd;

    errno = 0;
    check ("missing file", open ("NO.SUCH.FILE", O_RDONLY) == -1 && errno == ENOENT
                           && _oserror == DOSERR_NOTFOUND);

    errno = 0;
    fd = open ("T.TEST", O_WRONLY | O_CREAT | O_EXCL);
    check ("O_EXCL existing", fd == -1 && errno == EEXIST && _oserror == LIBERR_EXISTS);

    errno = 0;
    check ("name must start with a letter", open ("1ABC", O_RDONLY) == -1 && errno == EINVAL
                                            && _oserror == DOSERR_SYNTAX);
    check ("DOS 3.3 messages", strcmp (_stroserror (DOSERR_NOTFOUND), "File not found") == 0
                               && strcmp (_stroserror (LIBERR_EXISTS), "File exists") == 0);
    errno = 0;
    check ("bad slot", open ("/9/2/T.TEST", O_RDONLY) == -1 && errno == EINVAL);
    errno = 0;
    check ("slash in a name", open ("T/X", O_RDONLY) == -1 && errno == EINVAL);

    fd = open ("t.test", O_RDONLY);
    check ("names are case-insensitive", fd >= 0);
    close (fd);

    /* DOS 3.3 lists "new" A files, but nothing shows the File Manager
    ** creates them (DESIGN.md 5.4) */
    _filetype = DOS33_T_NEWA;
    errno = 0;
    check ("type DOS can't create", open ("X.NEWA", O_WRONLY | O_CREAT) == -1
                                    && errno == EINVAL);

    /* O_CREAT only matters when the file doesn't exist (POSIX): an
    ** existing file opens, whatever _filetype says */
    fd = open ("T.TEST", O_RDONLY | O_CREAT);
    check ("O_CREAT existing, any type", fd >= 0);
    close (fd);
}

/* Write a file of the current _filetype with the given contents */
static void make_file (const char* name, const void* data, unsigned len)
{
    int fd = open (name, O_WRONLY | O_CREAT | O_TRUNC);

    write (fd, data, len);
    close (fd);
}

void __fastcall__ mon_cout (char c);    /* cswcout.s: sets the high bit */

/* Send a DOS command through the monitor's COUT: CR (to state 0),
** Ctrl-D, the command, CR. A DOS error here would end the program, so
** callers make sure the command can't fail. The CRs move the cursor down
** over blank lines; it goes back, so the screen keeps its rows for the
** results (MAX_SHOWN). */
static void dos_cmd (const char* s)
{
    unsigned char x = wherex ();
    unsigned char y = wherey ();

    mon_cout (0x0D);
    mon_cout (0x04);
    while (*s) {
        mon_cout (*s++);
    }
    mon_cout (0x0D);
    gotoxy (x, y);
}

/* Read one byte at the current position; -1 at the end */
static int byte_at (int fd)
{
    unsigned char c;

    return read (fd, &c, 1) == 1 ? c : -1;
}

/* lseek (DESIGN.md 5.7) */
static void seek_tests (void)
{
    static const unsigned char bdata[] = { 1, 2, 3, 4, 5 };
    int fd;

    /* T files: each whence; any position; 16-bit limit */
    _filetype = DOS33_T_TXT;
    make_file ("T.SEEK", "ABCDEFG", 7);
    fd = open ("T.SEEK", O_RDWR);
    check ("T seek end", lseek (fd, 0, SEEK_END) == 7);
    check ("T seek set", lseek (fd, 2, SEEK_SET) == 2 && byte_at (fd) == 'C');
    check ("T seek cur", lseek (fd, -1, SEEK_CUR) == 2 && byte_at (fd) == 'C');
    check ("T seek past end", lseek (fd, 10, SEEK_SET) == 10);
    errno = 0;
    check ("negative position", lseek (fd, -1, SEEK_SET) == -1 && errno == EINVAL);
    errno = 0;
    check ("16-bit limit", lseek (fd, 0x10000L, SEEK_SET) == -1 && errno == EINVAL);
    lseek (fd, 1, SEEK_SET);
    write (fd, "X", 1);
    lseek (fd, 0, SEEK_SET);
    check ("T overwrite", read (fd, buf, sizeof (buf)) == 7
                          && memcmp (buf, "AXCDEFG", 7) == 0);
    close (fd);

    /* T files: records of a random-access file (DESIGN.md 5.2) */
    fd = open ("T.RECORDS", O_RDWR | O_CREAT | O_TRUNC);
    write (fd, "R0", 2);
    lseek (fd, 10, SEEK_SET);
    write (fd, "R1", 2);
    lseek (fd, 10, SEEK_SET);
    check ("T record read", read (fd, buf, sizeof (buf)) == 2
                            && memcmp (buf, "R1", 2) == 0);
    close (fd);

    /* B files: not past the recorded length */
    _filetype = DOS33_T_BIN;
    make_file ("B.SEEK", bdata, sizeof (bdata));
    fd = open ("B.SEEK", O_RDONLY);
    check ("B seek", lseek (fd, 3, SEEK_SET) == 3 && byte_at (fd) == 4);
    errno = 0;
    check ("B past end", lseek (fd, 6, SEEK_SET) == -1 && errno == ESPIPE
                         && _oserror == LIBERR_POSITION);
    close (fd);
}

/* Paths and the current directory (DESIGN.md 5.5). The test disk is in
** slot 6, drive 2, the current directory after BRUN ...,D2; the DOS 3.3
** System Master in drive 1 has no T.TEST. */
static int cwd_is (const char* want)
{
    static char buf[16];

    return getcwd (buf, sizeof (buf)) != NULL && strcmp (buf, want) == 0;
}

static void paths (void)
{
    int fd;
    DIR* d;

    fd = open ("/6/2/T.TEST", O_RDONLY);
    check ("absolute path", fd >= 0);
    close (fd);
    fd = open ("2/T.TEST", O_RDONLY);
    check ("drive path", fd >= 0);
    close (fd);
    fd = open ("./T.TEST", O_RDONLY);
    check ("./ path", fd >= 0);
    close (fd);
    errno = 0;
    check ("bad drive, no name", open ("/6/3/T.TEST", O_RDONLY) == -1 && errno == EINVAL
                                 && open ("/6/2", O_RDONLY) == -1 && errno == EINVAL);
    check ("getcwd", cwd_is ("/6/2"));

    /* chdir moves where plain names are found; set it back either way */
    errno = 0;
    check ("chdir to drive 1", chdir ("1") == 0 && cwd_is ("/6/1")
                               && open ("T.TEST", O_RDONLY) == -1 && errno == ENOENT);
    check ("chdir back", chdir ("/6/2/") == 0 && cwd_is ("/6/2"));
    errno = 0;
    check ("chdir not a directory", chdir ("/6") == -1 && errno == EINVAL
                                    && chdir ("/") == -1 && cwd_is ("/6/2"));

    /* The File Manager takes commas in names; only "/" separates */
    _filetype = DOS33_T_TXT;
    make_file ("A,B", "X", 1);
    fd = open ("A,B", O_RDONLY);
    check ("comma in a name", fd >= 0 && close (fd) == 0 && remove ("A,B") == 0);

    d = opendir ("2");
    check ("opendir drive", d != NULL);
    if (d) {
        closedir (d);
    }
}

/* remove and rename (DESIGN.md 5.5) */
static void remove_rename (void)
{
    int fd;

    _filetype = DOS33_T_TXT;
    make_file ("T.GONE", "X", 1);
    check ("remove", remove ("T.GONE") == 0
                     && open ("T.GONE", O_RDONLY) == -1 && errno == ENOENT);
    errno = 0;
    check ("remove missing", remove ("T.GONE") == -1 && errno == ENOENT);

    remove ("T.NEW");           /* Left over from an earlier run */
    make_file ("T.OLD", "X", 1);
    check ("rename", rename ("T.OLD", "T.NEW") == 0);
    fd = open ("T.NEW", O_RDONLY);
    check ("renamed file", fd >= 0 && open ("T.OLD", O_RDONLY) == -1);
    close (fd);
    errno = 0;
    check ("rename onto existing", rename ("T.TEST", "T.NEW") == -1 && errno == EEXIST
                                   && _oserror == LIBERR_EXISTS);
    /* A file renamed to its own name is left as it is (POSIX) */
    check ("rename to own name", rename ("T.TEST", "T.TEST") == 0
                                 && close (open ("T.TEST", O_RDONLY)) == 0);
    errno = 0;
    check ("rename to another drive", rename ("T.NEW", "1/T.X") == -1 && errno == EINVAL);
    errno = 0;
    check ("rename missing", rename ("T.OLD", "T.Y") == -1 && errno == ENOENT);

    /* An open file can't be removed or renamed (EINVAL, as under ProDOS);
    ** other files can */
    remove ("T.OPEN2");         /* Left over from an earlier run */
    make_file ("T.OPEN", "X", 1);
    fd = open ("T.OPEN", O_RDONLY);
    errno = 0;
    check ("remove open file", fd >= 0 && remove ("T.OPEN") == -1 && errno == EINVAL
                               && rename ("T.OPEN", "T.OPEN2") == -1 && errno == EINVAL
                               && _oserror == LIBERR_OPEN);
    check ("others while one is open", remove ("T.NEW") == 0);
    close (fd);
    check ("remove after close", remove ("T.OPEN") == 0);

    /* A locked file can't be removed or renamed (EACCES, DESIGN.md 5.6).
    ** DOS's LOCK and UNLOCK commands set it up and clean up; T.LCK must
    ** exist for each, since a DOS error would end the program. */
    remove ("T.LCK2");          /* Left over from an earlier run */
    close (open ("T.LCK", O_RDONLY | O_CREAT));
    dos_cmd ("UNLOCK T.LCK");
    dos_cmd ("LOCK T.LCK");
    errno = 0;
    check ("remove locked", remove ("T.LCK") == -1 && errno == EACCES);
    errno = 0;
    fd = rename ("T.LCK", "T.LCK2");
    check ("rename locked fails", fd == -1);
    check ("rename locked EACCES", errno == EACCES);
    if (fd == 0) {
        rename ("T.LCK2", "T.LCK");     /* So UNLOCK finds it */
    }
    dos_cmd ("UNLOCK T.LCK");
    remove ("T.LCK");
}

/* stat (DESIGN.md 5.8) */
static void stat_tests (void)
{
    static struct stat st;

    check ("stat T", stat ("T.TEST", &st) == 0);
    check ("stat T fields", st.st_mode == S_IFREG && st.st_type == DOS33_T_TXT
                            && st.st_access == 0);
    check ("stat T size", st.st_size == 7);
    check ("stat B", stat ("B.TEST", &st) == 0 && st.st_type == DOS33_T_BIN);
    check ("stat B load address", st.st_auxtype == 0x2000);
    check ("stat B size", st.st_size == 6);

    /* A library function never sets errno to 0 (ISO C 7.5) */
    errno = EEXIST;
    check ("stat keeps errno", stat ("T.TEST", &st) == 0 && errno == EEXIST);

    /* R and S: "Beneath Apple DOS" ch. 6 gives the File Manager's codes
    ** for them swapped; OPEN in fact stores and returns the catalog's
    ** (DESIGN.md 4.4). An R file must be R in stat and in readdir. */
    _filetype = DOS33_T_REL;
    make_file ("R.TEST", "X", 1);
    check ("stat R type", stat ("R.TEST", &st) == 0 && st.st_type == DOS33_T_REL);
    errno = 0;
    check ("stat missing", stat ("NO.SUCH.FILE", &st) == -1 && errno == ENOENT);
}

/* Directories (DESIGN.md 5.9) */
static void dir_tests (void)
{
    static struct stat st;
    static char first[31];
    DIR* d;
    struct dirent* e;
    unsigned char entries = 0, found_t = 0, found_b = 0, found_r = 0, gone = 0;
    unsigned t_blocks = 0;

    d = opendir ("");
    check ("opendir", d != NULL);
    if (d == NULL) {
        return;
    }
    while ((e = readdir (d)) != NULL) {
        if (entries++ == 0) {
            strcpy (first, e->d_name);
        }
        if (strcmp (e->d_name, "T.TEST") == 0) {
            found_t = e->d_type == DOS33_T_TXT
                      && e->d_access == 0 && e->d_sectors > 0
                      && e->d_blocks == (e->d_sectors + 1) / 2;
            t_blocks = e->d_blocks;
        } else if (strcmp (e->d_name, "B.TEST") == 0) {
            found_b = e->d_type == DOS33_T_BIN;
        } else if (strcmp (e->d_name, "R.TEST") == 0) {
            found_r = e->d_type == DOS33_T_REL;
        } else if (strcmp (e->d_name, "T.GONE") == 0) {
            gone = 1;
        }
    }
    check ("readdir T entry", found_t);
    check ("readdir B entry", found_b);
    check ("readdir R entry", found_r);
    check ("removed file not listed", !gone);
    rewinddir (d);
    e = readdir (d);
    check ("rewinddir", e != NULL && strcmp (e->d_name, first) == 0);
    check ("closedir", closedir (d) == 0);

    d = opendir ("/6/2");
    check ("opendir path", d != NULL);
    if (d) {
        closedir (d);
    }
    errno = 0;
    check ("opendir bad location", opendir ("X") == NULL && errno == EINVAL);
    check ("stat blocks = d_blocks", stat ("T.TEST", &st) == 0
                                     && t_blocks > 0 && st.st_blocks == t_blocks);
}

/* Interrupts (DESIGN.md section 6), simulated by test/irqtest.s */
unsigned char irq_lc (void);
unsigned char irq_rom (void);
#define IRQ_HANDLED 0x01
#define IRQ_BANKING 0x02
#define IRQ_REGS    0x04

static void irq_tests (void)
{
    unsigned char r;

    r = irq_lc ();
    check ("LC RAM path handled", r & IRQ_HANDLED);
    check ("LC RAM path banking", r & IRQ_BANKING);
    check ("LC RAM path registers", r & IRQ_REGS);
    r = irq_rom ();
    check ("ROM path handled", r & IRQ_HANDLED);
    check ("ROM path banking", r & IRQ_BANKING);
    check ("ROM path registers", r & IRQ_REGS);
}

/* DOS's file buffers ("Beneath Apple DOS" ch. 6): the word at $9D00
** points at the first one's name field, whose first byte is 0 while the
** buffer is free; the word at +$24 points at the next one's, or is 0.
** Returns how many there are (MAXFILES), and sets *used. */
static unsigned char dos_buffers (unsigned char* used)
{
    const unsigned char* p = *(const unsigned char* const*) 0x9D00;
    unsigned char n = 0;

    *used = 0;
    while (p != NULL) {
        ++n;
        if (*p != 0) {
            ++*used;
        }
        p = *(const unsigned char* const*) (p + 0x24);
    }
    return n;
}

/* Open files use DOS's buffers: at most MAXFILES at once (DESIGN.md 4.4) */
static void buffers (void)
{
    static char name[] = "T.BUF0";
    int fd[MAX_FDS];
    unsigned char n, m, used, i, ok;

    n = dos_buffers (&used);
    check ("DOS buffers free", n != 0 && used == 0);

    /* No more than fdtab has room for: MAX_FDS less stdin, stdout, stderr */
    m = n < MAX_FDS - 3 ? n : MAX_FDS - 3;
    _filetype = DOS33_T_TXT;
    ok = 1;
    for (i = 0; i < m; ++i) {
        name[5] = '1' + i;
        fd[i] = open (name, O_WRONLY | O_CREAT | O_TRUNC);
        ok &= fd[i] >= 0;
    }
    check ("open uses a buffer each", ok && dos_buffers (&used) == n
                                      && used == m);
    if (m == n) {
        check ("open with none free", open ("T.BUFX", O_WRONLY | O_CREAT) == -1
                                      && errno == ENOMEM
                                      && _oserror == DOSERR_NOBUFS);
        name[5] = '1';
        check ("remove with none free", remove (name) == -1
                                        && errno == ENOMEM);
    }
    for (i = 0; i < m; ++i) {
        close (fd[i]);
    }
    check ("close frees them", dos_buffers (&used) == n && used == 0);
    ok = 1;
    for (i = 0; i < m; ++i) {
        name[5] = '1' + i;
        ok &= remove (name) == 0;
    }
    check ("remove", ok && open ("T.BUFX", O_RDONLY) == -1
                        && errno == ENOENT);
}

/* stdio on top of the POSIX layer */
void cout_count_start (void);           /* coutcount.s */
unsigned cout_count_stop (void);

/* write() to the console sends exactly the count through COUT; stock
** write.s's loop made it 256 more for a nonzero multiple of 256 */
static unsigned console_write (unsigned count)
{
    static char text[512];
    int n;
    unsigned sent;

    memset (text, 'X', count);
    cout_count_start ();
    n = write (STDOUT_FILENO, text, count);
    sent = cout_count_stop ();
    return n == (int) count ? sent : 0;
}

static void stdio_layer (void)
{
    FILE* f;

    _filetype = DOS33_T_TXT;
    f = fopen ("T.STDIO", "w");
    check ("fopen w", f != NULL);
    if (f) {
        fprintf (f, "LINE %d\n", 42);
        fclose (f);
    }

    f = fopen ("T.STDIO", "r");
    check ("fopen r", f != NULL);
    check ("fgets", f != NULL
                    && fgets ((char*) buf, sizeof (buf), f) != NULL
                    && strcmp ((char*) buf, "LINE 42\n") == 0);
    if (f) {
        fclose (f);
    }

    check ("console write 255, 257", console_write (255) == 255
                                     && console_write (257) == 257);
    check ("console write 256, 512", console_write (256) == 256
                                     && console_write (512) == 512);
}

int main (void)
{
    /* After a DOS command such as BRUN, the cursor can still be at the end
    ** of the command line; start on a new line so the title doesn't wrap. */
    if (wherex () != 0) {
        putchar ('\n');
    }
    printf ("A2LIB DOS 3.3 FILE TESTS\n");
    text_roundtrip ();          group ("T FILE ROUND TRIP");
    text_reject ();             group ("T FILE 8-BIT REJECTION");
    text_append_truncate ();    group ("T FILE APPEND, TRUNCATE");
    binary_header ();           group ("B FILE HEADER");
    open_flags_names ();        group ("OPEN FLAGS, NAMES");
    stdio_layer ();             group ("STDIO");
    seek_tests ();              group ("LSEEK");
    remove_rename ();           group ("REMOVE, RENAME");
    paths ();                   group ("PATHS");
    stat_tests ();              group ("STAT");
    dir_tests ();               group ("DIRECTORY");
    irq_tests ();               group ("INTERRUPTS");
    buffers ();                 group ("DOS BUFFERS");
    if (hidden) {
        printf ("  (%u MORE FAILURES)\n", hidden);
    }
    if (passed == total) {
        printf ("ALL %u PASSED\n", total);
    } else {
        printf ("%u OF %u FAILED\n", total - passed, total);
    }
    return 0;
}
