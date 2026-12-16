/*
 * calc_worker.c
 * fork + pipe ile hesaplamayi izole bir Child Process'te calistirir.
 */

#include "calc_worker.h"

#include <errno.h>
#include <signal.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static int write_all(int fd, const void *buf, size_t len)
{
    const char *p = buf;
    while (len > 0) {
        ssize_t n = write(fd, p, len);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        p   += n;
        len -= (size_t)n;
    }
    return 0;
}

static ssize_t read_all(int fd, void *buf, size_t len)
{
    char  *p = buf;
    size_t total = 0;
    while (total < len) {
        ssize_t n = read(fd, p + total, len - total);
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (n == 0) break;      /* EOF */
        total += (size_t)n;
    }
    return (ssize_t)total;
}

/* Child'in govdesi. Asla geri donmez. */
static void child_main(int job_id, int op, double a, double b,
                       CrashMode crash, int write_fd)
{
    /* Child, Parent'in sinyal ayarlarini miras alir; varsayilana dondur. */
    signal(SIGTERM, SIG_DFL);
    signal(SIGSEGV, SIG_DFL);

    if (crash == CRASH_SEGV)
        raise(SIGSEGV);         /* Mesaj gondermeden coker */

    CalcResult r;
    memset(&r, 0, sizeof(r));
    r.job_id = job_id;
    r.pid    = getpid();
    r.op     = op;
    r.a      = a;
    r.b      = b;

    double t0 = now_ms();
    int rc = calc_compute(op, a, b, r.text, sizeof(r.text));
    r.elapsed_ms = now_ms() - t0;
    r.ok = (rc == 0);

    if (write_all(write_fd, &r, sizeof(r)) < 0)
        _exit(2);
    close(write_fd);

    /* Hesaplama hatasi -> cikis kodu 1 (Parent bunu "hatali cikis" gorur) */
    _exit(rc == 0 ? 0 : 1);
}

int calc_spawn(int job_id, int op, double a, double b, CrashMode crash,
               pid_t *out_pid, int *out_fd)
{
    int fds[2];
    if (pipe(fds) < 0)
        return -1;

    pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        return -1;
    }

    if (pid == 0) {
        /* ---- CHILD ---- */
        close(fds[0]);
        child_main(job_id, op, a, b, crash, fds[1]);
        _exit(0);   /* ulasilmaz */
    }

    /* ---- PARENT ---- */
    close(fds[1]);
    *out_pid = pid;
    *out_fd  = fds[0];
    return 0;
}

int calc_read_result(int fd, CalcResult *out)
{
    memset(out, 0, sizeof(*out));
    ssize_t n = read_all(fd, out, sizeof(*out));
    return n == (ssize_t)sizeof(*out);
}
