/*
 * Fork ile Izole Gorev Calistirma Sistemi
 *
 * Parent process, her hesaplama gorevi icin ayri bir pipe ve child process
 * olusturur. Child'lar gorevlerini bagimsiz olarak calistirip sonucu pipe
 * uzerinden parent'a gonderir. Parent sonuclari toplar, child'larin sonlanma
 * durumlarini waitpid ile takip eder ve rapor uretir.
 *
 * Kullanim:
 *   ./bin/fork_gorev               -> normal calisma
 *   ./bin/fork_gorev --crash N     -> N. gorevin child'i kasitli coker (1..10)
 *
 * Gorevler arayuzdeki 10 islemle aynidir (bkz. src/tasks.c).
 */
#include "common.h"
#include "tasks.h"
#include "process_manager.h"
#include "report.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define MAX_CHILDREN 16

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

int main(int argc, char *argv[])
{
    int crash_task = -1;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--crash") == 0 && i + 1 < argc) {
            int n = atoi(argv[++i]);
            if (n < 1 || n > TASK_COUNT) {
                fprintf(stderr, "--crash 1..%d arasında olmalı\n", TASK_COUNT);
                return EXIT_FAILURE;
            }
            crash_task = n - 1;
        } else {
            fprintf(stderr, "Kullanım: %s [--crash N]\n", argv[0]);
            return EXIT_FAILURE;
        }
    }

    ChildInfo children[MAX_CHILDREN];
    int count = TASK_COUNT;

    printf("[Parent] PID %d, %d görev için child oluşturuluyor...\n\n",
           (int)getpid(), count);

    double t0 = now_ms();

    if (pm_spawn_children(children, count, crash_task) < 0) {
        fprintf(stderr, "Child oluşturma başarısız.\n");
        return EXIT_FAILURE;
    }

    printf("\n");
    pm_collect_results(children, count);   /* pipe'lardan oku */
    printf("\n");
    pm_wait_children(children, count);     /* sonlanma durumlarini topla */

    double total = now_ms() - t0;
    report_print(children, count, total);

    return EXIT_SUCCESS;
}
