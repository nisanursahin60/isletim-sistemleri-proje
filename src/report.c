#include "report.h"
#include "tasks.h"

#include <signal.h>
#include <stdio.h>
#include <string.h>

/* Tablo sutunlari ve genislikleri (karakter olarak) */
enum { C_ID, C_OP, C_PID, C_INPUT, C_RESULT, C_TIME, C_STATUS, NCOL };
static const int   WIDTH[NCOL] = { 2, 20, 6, 16, 21, 9, 22 };
static const char *TITLE[NCOL] = { "#", "İşlem", "PID", "Girdi", "Sonuç",
                                   "Süre(ms)", "Sonlanma durumu" };

/* UTF-8 metindeki karakter sayisi (ı, ş, × gibi harfler 2 bayttir) */
static int utf8_len(const char *s)
{
    int n = 0;
    for (; *s; s++)
        if (((unsigned char)*s & 0xC0) != 0x80)
            n++;
    return n;
}

/* Hucreyi yazar, Turkce karakterlere ragmen sutunu hizali tutar */
static void cell(const char *s, int width, int right_align)
{
    int pad = width - utf8_len(s);
    if (pad < 0) pad = 0;
    printf("| ");
    if (right_align) printf("%*s", pad, "");
    fputs(s, stdout);
    if (!right_align) printf("%*s", pad, "");
    putchar(' ');
}

static void separator(void)
{
    for (int i = 0; i < NCOL; i++) {
        putchar('+');
        for (int k = 0; k < WIDTH[i] + 2; k++)
            putchar('-');
    }
    puts("+");
}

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

static void status_str(const ChildInfo *c, char *buf, size_t len)
{
    if (!c->reaped)
        snprintf(buf, len, "takip edilemedi");
    else if (c->exited && c->exit_code == 0)
        snprintf(buf, len, "#%d exit(0) başarılı", c->term_order);
    else if (c->exited)
        snprintf(buf, len, "#%d exit(%d) hatalı", c->term_order, c->exit_code);
    else if (c->signaled)
        snprintf(buf, len, "#%d Sinyal %d %s", c->term_order,
                 c->term_signal, sig_name(c->term_signal));
    else
        snprintf(buf, len, "#%d bilinmiyor", c->term_order);
}

void report_print(const ChildInfo *children, int count, double total_ms)
{
    int ok = 0, failed = 0, crashed = 0;
    double sum_ms = 0.0;

    printf("\n%54s\n", "GÖREV RAPORU");
    separator();
    for (int i = 0; i < NCOL; i++)
        cell(TITLE[i], WIDTH[i], 0);
    puts("|");
    separator();

    for (int i = 0; i < count; i++) {
        const ChildInfo *c = &children[i];
        char id[8], pid[16], input[64], time[24], status[64];

        snprintf(id, sizeof(id), "%d", i + 1);
        snprintf(pid, sizeof(pid), "%d", (int)c->pid);
        task_input(c->task_id, input, sizeof(input));
        status_str(c, status, sizeof(status));
        if (c->got_result) {
            snprintf(time, sizeof(time), "%.2f", c->result.elapsed_ms);
            sum_ms += c->result.elapsed_ms;
        } else {
            snprintf(time, sizeof(time), "-");
        }

        cell(id,                                         WIDTH[C_ID],     1);
        cell(task_name(c->task_id),                      WIDTH[C_OP],     0);
        cell(pid,                                        WIDTH[C_PID],    1);
        cell(input,                                      WIDTH[C_INPUT],  0);
        cell(c->got_result ? c->result.result : "(sonuç gelmedi)",
                                                         WIDTH[C_RESULT], 0);
        cell(time,                                       WIDTH[C_TIME],   1);
        cell(status,                                     WIDTH[C_STATUS], 0);
        puts("|");

        if (c->signaled)                                   crashed++;
        else if (c->got_result && c->result.success &&
                 c->exited && c->exit_code == 0)           ok++;
        else                                               failed++;
    }
    separator();

    printf("\nÖZET\n");
    printf("  Toplam child        : %d\n", count);
    printf("  Başarılı            : %d\n", ok);
    printf("  Hatalı çıkış        : %d\n", failed);
    printf("  Sinyalle sonlanan   : %d\n", crashed);
    printf("  Görev süreleri top. : %.2f ms (sırayla çalışsaydı)\n", sum_ms);
    printf("  Gerçek geçen süre   : %.2f ms (paralel)\n", total_ms);
}
