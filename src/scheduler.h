#ifndef SCHEDULER_H
#define SCHEDULER_H

/*
 * Scheduler del simulador (EN USERSPACE)
 *
 * Este módulo reemplaza completamente al scheduler del kernel que ya tenías.
 * Ahora funciona con:
 *   - process.c (hilos reales)
 *   - memory.c (fallos de página)
 *   - sync.c    (bloqueos y condición)
 *   - loader.c  (entrada desde archivo)
 *
 * Implementa los algoritmos requeridos:
 *   - FCFS
 *   - SJF
 *   - PRIORITY
 *   - ROUND ROBIN
 *
 * Mantiene colas de procesos:
 *   - Cola de Listos
 *   - Bloqueados por Memoria
 *   - Bloqueados por E/S
 *   - Terminados
 */

#include "process.h"

/* Tipos de algoritmo de planificación */
typedef enum {
    SCH_FCFS = 0,
    SCH_SJF,
    SCH_PRIORITY,
    SCH_RR
} SchedulerAlgorithm;

/* Nodo de cola de procesos */
typedef struct SchedNode {
    SimProcess *proc;
    struct SchedNode *next;
} SchedNode;

/* Estructura del scheduler */
typedef struct {

    /* Cola de listos */
    SchedNode *ready_head;
    SchedNode *ready_tail;

    /* Algoritmo actual */
    SchedulerAlgorithm algorithm;

    /* Quantum para Round Robin */
    int quantum;

    /* Tiempo global simulado */
    unsigned long time;

    /* Métricas */
    double avg_wait_time;
    double avg_turnaround_time;
    double cpu_utilization;

} Scheduler;

/* Instancia global del scheduler */
extern Scheduler scheduler;

/* ===================== API PÚBLICA ===================== */

/* Inicializa el scheduler */
void scheduler_init(SchedulerAlgorithm algorithm, int quantum);

/* Añade proceso a la cola de listos */
void scheduler_add_ready(SimProcess *proc);

/* Selecciona el siguiente proceso según el algoritmo activo */
SimProcess *scheduler_select_next(void);

/* Inicia el bucle principal del scheduler */
void scheduler_start(void);

/* Retorna 1 si todos los procesos han terminado */
int scheduler_all_terminated(void);

/* Imprime métricas finales */
void scheduler_print_metrics(void);

/* Imprime estado del scheduler (debug) */
void scheduler_print_ready_queue(void);

#endif /* SCHEDULER_H */
