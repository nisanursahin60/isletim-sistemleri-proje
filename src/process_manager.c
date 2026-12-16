#include "process_manager.h"
#include "tasks.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

/* Kısmi yazmalara karşı döngülü write */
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

/* Kısmi okumalara karşı döngülü read. Dönüş: okunan bayt (EOF'ta eksik olabilir) */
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
        if (n == 0) break;          /* EOF: yazan uç kapandı */
        total += (size_t)n;
    }
    return (ssize_t)total;
}

/* Child process gövdesi: görevi çalıştır, sonucu pipe'a yaz, çık. */
static void run_child(int task_id, int write_fd, int should_crash)
{
    TaskResult r;
    memset(&r, 0, sizeof(r));
    r.task_id = task_id;
    r.pid     = getpid();
    snprintf(r.task_name, TASK_NAME_LEN, "%s", task_name(task_id));

    if (should_crash) {
        fprintf(stderr, "  [Child %d] '%s' kasıtlı olarak çökertiliyor (SIGSEGV)...\n",
                (int)r.pid, r.task_name);
        raise(SIGSEGV);
    }

    double t0 = now_ms();
    int rc = task_run(task_id, &r);
    r.elapsed_ms = now_ms() - t0;
    r.success    = (rc == 0);

    if (write_all(write_fd, &r, sizeof(r)) < 0) {
        perror("child write");
        _exit(2);
    }
    close(write_fd);

    /* _exit: parent'tan kopyalanan stdio tamponları tekrar boşaltılmasın */
    _exit(rc == 0 ? 0 : 1);
}

int pm_spawn_children(ChildInfo *children, int count, int crash_task)
{
    for (int i = 0; i < count; i++) {
        memset(&children[i], 0, sizeof(ChildInfo));
        children[i].task_id = i;
        children[i].read_fd = -1;

        int fds[2];
        if (pipe(fds) < 0) {
            perror("pipe");
            return -1;
        }

        fflush(stdout);             /* fork öncesi tamponu boşalt */
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            close(fds[0]);
            close(fds[1]);
            return -1;
        }

        if (pid == 0) {
            /* --- CHILD --- */
            close(fds[0]);          /* okuma ucu kullanılmaz */
            /* Önceki child'lara ait, miras alınan okuma uçlarını kapat */
            for (int k = 0; k < i; k++)
                if (children[k].read_fd >= 0)
                    close(children[k].read_fd);
            run_child(i, fds[1], i == crash_task);
            _exit(0); /* buraya ulaşılmaz */
        }

        /* --- PARENT --- */
        close(fds[1]);              /* yazma ucu child'da */
        children[i].pid     = pid;
        children[i].read_fd = fds[0];
        char input[64];
        task_input(i, input, sizeof(input));
        printf("[Parent] Child oluşturuldu -> PID %-6d #%-2d %s  %s\n",
               (int)pid, i + 1, task_name(i), input);
    }
    return count;
}

void pm_collect_results(ChildInfo *children, int count)
{
    for (int i = 0; i < count; i++) {
        ChildInfo *c = &children[i];
        if (c->read_fd < 0) continue;

        ssize_t n = read_all(c->read_fd, &c->result, sizeof(TaskResult));
        if (n == (ssize_t)sizeof(TaskResult)) {
            c->got_result = 1;
            printf("[Parent] Pipe'tan sonuç alındı <- PID %-6d #%-2d %s\n",
                   (int)c->pid, i + 1, c->result.result);
        } else {
            c->got_result = 0;
            printf("[Parent] PID %-6d #%-2d pipe'tan sonuç GELMEDİ (okunan %zd bayt)\n",
                   (int)c->pid, i + 1, n);
        }
        close(c->read_fd);
        c->read_fd = -1;
    }
}

void pm_wait_children(ChildInfo *children, int count)
{
    int remaining = count;
    int order = 0;

    while (remaining > 0) {
        int status;
        pid_t pid = waitpid(-1, &status, 0);
        if (pid < 0) {
            if (errno == EINTR) continue;
            if (errno == ECHILD) break;
            perror("waitpid");
            break;
        }

        for (int i = 0; i < count; i++) {
            ChildInfo *c = &children[i];
            if (c->pid != pid) continue;

            c->reaped     = 1;
            c->term_order = ++order;
            if (WIFEXITED(status)) {
                c->exited    = 1;
                c->exit_code = WEXITSTATUS(status);
                printf("[Parent] PID %-6d sonlandı: normal çıkış, kod=%d\n",
                       (int)pid, c->exit_code);
            } else if (WIFSIGNALED(status)) {
                c->signaled    = 1;
                c->term_signal = WTERMSIG(status);
                printf("[Parent] PID %-6d sonlandı: SİNYAL %d (%s)\n",
                       (int)pid, c->term_signal, strsignal(c->term_signal));
            }
            remaining--;
            break;
        }
    }
}
