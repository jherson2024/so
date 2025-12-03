#ifndef PROCESS_H
#define PROCESS_H

/*
 * Módulo de procesos simulados como hilos (threads).
 *
 * Cada proceso:
 *   - Se ejecuta como un hilo independiente usando pthreads.
 *   - Ejecuta ráfagas de CPU (CPU(t)) y puede tener ráfagas de E/S (E/S(t)).
 *   - Se bloquea si:
 *        * Le falta memoria (sync_block_for_memory)
 *        * Entra en una ráfaga de E/S
 *   - Notifica al scheduler cuando termina una ráfaga.
 *
 * Este módulo interactúa con:
 *   - scheduler.c   → Para pedir planificación
 *   - memory.c      → Para solicitar acceso a páginas
 *   - sync.c        → Para bloquearse o desbloquearse
 */

#include <pthread.h>
#include <stdint.h>

/* ========================= Estados del proceso ========================= */

typedef enum {
    P_NEW = 0,       /* Recién creado */
    P_READY,         /* Listo para ejecutar */
    P_RUNNING,       /* Ejecutándose */
    P_BLOCKED_MEM,   /* Bloqueado por memoria */
    P_BLOCKED_IO,    /* Bloqueado por E/S */
    P_TERMINATED     /* Finalizado */
} ProcessState;

/* ========================= Tipos de ráfagas ========================= */

typedef enum {
    BURST_CPU = 0,
    BURST_IO
} BurstType;

/* Estructura de una ráfaga CPU(t) o E/S(t) */
typedef struct {
    BurstType type;   /* CPU o E/S */
    int duration;     /* duración en "ticks" */
} Burst;

/* ========================= Estructura del proceso ========================= */

typedef struct {
    int pid;                   /* Identificador */
    int arrival_time;          /* Tiempo de llegada al sistema (param. entrada) */
    int priority;              /* Prioridad (si aplica) */

    int num_pages;             /* Páginas requeridas para ejecutar */
    int num_bursts;            /* Cantidad de ráfagas */
    Burst bursts[32];          /* Lista de ráfagas CPU/E/S */

    int current_burst;         /* Índice de ráfaga actual */
    ProcessState state;        /* Estado actual */

    pthread_t thread;          /* Hilo asociado */
    // Métricas
    long long start_time;      // primer instante en que RUNNING
    long long finish_time;     // instante en que terminó
    long long cpu_time_total;  // suma de duración de CPU real
    int started;               // flag para saber si ya arrancó
    
} SimProcess;

/* ========================= API pública ========================= */

/*
 * Crea el proceso (estructura) y lo registra en:
 *  - memoria (memory_register_process)
 *  - sincronización (sync_register_process)
 *
 * NO inicia el hilo todavía.
 */
SimProcess *process_create(
    int pid,
    int arrival_time,
    int priority,
    int num_pages
);

/*
 * Agregar una ráfaga a la lista del proceso.
 * type = BURST_CPU o BURST_IO
 */
void process_add_burst(SimProcess *proc, BurstType type, int duration);

/*
 * Inicia el hilo del proceso.
 */
void process_start(SimProcess *proc);

/*
 * Función interna que ejecutará cada proceso como hilo.
 * Contiene el bucle: ejecutar ráfaga → avisar → esperar planificación.
 */
void *process_thread_fn(void *arg);

/*
 * Obtiene proceso por pid.
 */
SimProcess *process_get(int pid);

/*
 * Marca proceso como terminado.
 */
void process_mark_terminated(int pid);

/*
 * Imprime información del proceso.
 */
void process_print(const SimProcess *p);

/*
 * Imprime todos los procesos (debug).
 */
void process_print_all(void);

#endif /* PROCESS_H */
