/*
 * calc_test.c
 * Arayuz olmadan hesap makinesi cekirdegini test eder:
 * her islem icin bir child olusturur, sonucu pipe'tan okur, waitpid ile bekler.
 *
 *   make gui-test
 */

#include "calc_ops.h"
#include "calc_worker.h"

#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct {
    int op;
    double a, b;
    CrashMode crash;
    int expect_ok;          /* 1: basari, 0: hatali cikis, -1: sinyal */
} Case;

static const Case CASES[] = {
    { OP_ADD,   12,   30,  CRASH_NONE,  1 },
    { OP_SUB,   100,  58,  CRASH_NONE,  1 },
    { OP_MUL,   123,  456, CRASH_NONE,  1 },
    { OP_DIV,   22,   7,   CRASH_NONE,  1 },
    { OP_DIV,   5,    0,   CRASH_NONE,  0 },   /* sifira bolme */
    { OP_POW,   2,    32,  CRASH_NONE,  1 },
    { OP_FACT,  20,   0,   CRASH_NONE,  1 },
    { OP_FACT,  25,   0,   CRASH_NONE,  0 },   /* aralik disi */
    { OP_FIB,   90,   0,   CRASH_NONE,  1 },
    { OP_PRIME, 1e7,  0,   CRASH_NONE,  1 },
    { OP_GCD,   84,   36,  CRASH_NONE,  1 },
    { OP_PI,    1e7,  0,   CRASH_NONE,  1 },
    { OP_ADD,   1,    1,   CRASH_SEGV, -1 },   /* kasitli cokme */
};
#define NCASES ((int)(sizeof(CASES) / sizeof(CASES[0])))

int main(void)
{
    pid_t pids[NCASES];
    int   fds[NCASES];
    int   failures = 0;

    /* Hepsini paralel baslat */
    for (int i = 0; i < NCASES; i++) {
        if (calc_spawn(i + 1, CASES[i].op, CASES[i].a, CASES[i].b,
                       CASES[i].crash, &pids[i], &fds[i]) < 0) {
            perror("calc_spawn");
            return 1;
        }
    }

    for (int i = 0; i < NCASES; i++) {
        CalcResult r;
        int got = calc_read_result(fds[i], &r);
        close(fds[i]);

        int status;
        waitpid(pids[i], &status, 0);

        char input[64];
        calc_format_input(CASES[i].op, CASES[i].a, CASES[i].b, input, sizeof(input));

        int outcome;
        char term[48];
        if (WIFEXITED(status)) {
            outcome = WEXITSTATUS(status) == 0 ? 1 : 0;
            snprintf(term, sizeof(term), "exit(%d)", WEXITSTATUS(status));
        } else {
            outcome = -1;
            snprintf(term, sizeof(term), "sinyal %d", WTERMSIG(status));
        }

        int pass = (outcome == CASES[i].expect_ok);
        if (!pass) failures++;

        printf("%-4s PID %-6d %-22s %-20s -> %-40s %s\n",
               pass ? "OK" : "FAIL", (int)pids[i],
               CALC_OPS[CASES[i].op].name, input,
               got ? r.text : "(sonuc yok)", term);
    }

    printf("\n%d/%d test gecti\n", NCASES - failures, NCASES);
    return failures == 0 ? 0 : 1;
}
