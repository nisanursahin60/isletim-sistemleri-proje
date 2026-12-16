#include "report.h"
#include "tasks.h"

#include <stdio.h>
#include <signal.h>
#include <string.h>

#define LINE "+----+-----------------+--------+------------------------------------------+-----------+------------------------+"

static const char *sig_name(int sig)
{
    switch (sig) {
    case SIGSEGV: return "SIGSEGV";
    case SIGABRT: return "SIGABRT";
    case SIGKILL: return "SIGKILL";
    case SIGTERM: return "SIGTERM";
    case SIGFPE:  return "SIGFPE";
    case SIGINT:  return "SIGINT";
    default:      return "?";
    }
}

static void term_str(const ChildInfo *c, char *buf, size_t len)
{
    if (!c->reaped)
        snprintf(buf, len, "takip edilemedi");
    else if (c->exited)
        snprintf(buf, len, "#%d exit(%d)", c->term_order, c->exit_code);
    else if (c->signaled)
        snprintf(buf, len, "#%d sinyal %d %s", c->term_order,
                 c->term_signal, sig_name(c->term_signal));
    else
        snprintf(buf, len, "#%d bilinmiyor", c->term_order);
}

void report_print(const ChildInfo *children, int count, double total_ms)
{
    int ok = 0, failed = 0, crashed = 0;
    double sum_ms = 0.0;

    printf("\n================================ GOREV RAPORU ================================\n");
    printf("%s\n", LINE);
    printf("| %-2s | %-15s | %-6s | %-40s | %-9s | %-22s |\n",
           "#", "Gorev", "PID", "Sonuc", "Sure(ms)", "Sonlanma");
    printf("%s\n", LINE);

    for (int i = 0; i < count; i++) {
        const ChildInfo *c = &children[i];
        char term[64];
        term_str(c, term, sizeof(term));

        if (c->got_result) {
            printf("| %-2d | %-15s | %-6d | %-40.40s | %9.2f | %-22s |\n",
                   i + 1, c->result.task_name, (int)c->pid,
                   c->result.result, c->result.elapsed_ms, term);
            sum_ms += c->result.elapsed_ms;
        } else {
            printf("| %-2d | %-15s | %-6d | %-40s | %9s | %-22s |\n",
                   i + 1, TASKS[c->task_id].name, (int)c->pid,
                   "(sonuc yok)", "-", term);
        }

        if (c->signaled)                                   crashed++;
        else if (c->got_result && c->result.success &&
                 c->exited && c->exit_code == 0)           ok++;
        else                                               failed++;
    }
    printf("%s\n", LINE);

    printf("\nOZET\n");
    printf("  Toplam child       : %d\n", count);
    printf("  Basarili           : %d\n", ok);
    printf("  Hatali cikis       : %d\n", failed);
    printf("  Sinyal ile sonlanan: %d\n", crashed);
    printf("  Gorev sureleri top.: %.2f ms (seri calissaydi)\n", sum_ms);
    printf("  Gercek gecen sure  : %.2f ms (paralel)\n", total_ms);
    printf("==============================================================================\n");
}
