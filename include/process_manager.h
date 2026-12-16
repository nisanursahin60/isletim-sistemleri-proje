#ifndef PROCESS_MANAGER_H
#define PROCESS_MANAGER_H

#include "common.h"

/*
 * Her görev için bir pipe + fork ile child oluşturur.
 * crash_task >= 0 ise o görevin child'ı kasıtlı olarak çöker (SIGSEGV),
 * böylece sonlanma takibinin sinyal durumunu da gösterebiliriz.
 * Dönüş: oluşturulan child sayısı, hata durumunda -1.
 */
int  pm_spawn_children(ChildInfo *children, int count, int crash_task);

/* Her child'ın pipe'ından TaskResult okur. */
void pm_collect_results(ChildInfo *children, int count);

/* waitpid ile tüm child'ları toplar, sonlanma durumlarını kaydeder. */
void pm_wait_children(ChildInfo *children, int count);

#endif /* PROCESS_MANAGER_H */
