#ifndef COMMON_H
#define COMMON_H

#include <sys/types.h>

#define TASK_NAME_LEN   32
#define RESULT_STR_LEN  128

/*
 * Child -> Parent pipe mesajı.
 * Sabit boyutlu bir struct olduğu için tek write()/read() ile taşınır.
 * sizeof(TaskResult) < PIPE_BUF olduğundan yazma işlemi atomiktir.
 */
typedef struct {
    int    task_id;                     /* Görev tablosundaki indeks      */
    pid_t  pid;                         /* Görevi çalıştıran child PID    */
    char   task_name[TASK_NAME_LEN];    /* Görev adı                      */
    char   result[RESULT_STR_LEN];      /* Hesaplama sonucu (metin)       */
    double elapsed_ms;                  /* Hesaplama süresi (ms)          */
    int    success;                     /* 1: başarılı, 0: hata           */
} TaskResult;

/* Parent tarafında her child için tutulan bilgiler */
typedef struct {
    pid_t      pid;             /* fork() dönüşü                          */
    int        task_id;         /* Çalıştırdığı görev                     */
    int        read_fd;         /* Pipe okuma ucu (parent tarafı)         */

    int        got_result;      /* Pipe'tan sonuç geldi mi?               */
    TaskResult result;          /* Gelen sonuç                            */

    int        reaped;          /* waitpid ile toplandı mı?               */
    int        term_order;      /* Kaçıncı sırada sonlandı (1..N)         */
    int        exited;          /* WIFEXITED                              */
    int        exit_code;       /* WEXITSTATUS                            */
    int        signaled;        /* WIFSIGNALED                            */
    int        term_signal;     /* WTERMSIG                               */
} ChildInfo;

#endif /* COMMON_H */
