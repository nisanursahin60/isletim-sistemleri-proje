#ifndef CALC_WORKER_H
#define CALC_WORKER_H

/*
 * calc_worker.h
 * Her hesaplama istegi icin pipe + fork ile bir Child Process olusturur.
 * GTK'dan bagimsizdir; arayuz sadece bu fonksiyonlari cagirir.
 */

#include "calc_ops.h"

#include <sys/types.h>

typedef enum {
    CRASH_NONE = 0,
    CRASH_SEGV         /* Child kasitli olarak SIGSEGV ile coker (demo) */
} CrashMode;

/*
 * Yeni child olusturur. Basariliysa 0 doner ve:
 *   *out_pid -> child'in PID'i
 *   *out_fd  -> pipe'in okuma ucu (Parent bunu okur)
 * Hata durumunda -1 doner.
 */
int calc_spawn(int job_id, int op, double a, double b, CrashMode crash,
               pid_t *out_pid, int *out_fd);

/*
 * Pipe'tan CalcResult okur. Tam mesaj geldiyse 1, gelmediyse 0 doner.
 * (Child mesaj yazmadan olduyse EOF gelir ve 0 doner.)
 */
int calc_read_result(int fd, CalcResult *out);

#endif /* CALC_WORKER_H */
