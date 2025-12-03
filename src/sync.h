#ifndef SYNC_H
#define SYNC_H

/*
 * Módulo de sincronización entre:
 *  - Scheduler
 *  - Módulo de memoria
 *  - Hilos (procesos simulados)
 *
 * Reglas:
 *  - Un proceso NO puede ejecutar CPU si sus páginas no están aseguradas.
 *  - Los hilos deben bloquearse cuando:
 *       * Falta memoria
 *       * Están en E/S
 *  - El scheduler debe esperar a que un proceso esté listo.
 */

#include <pthread.h>

/* Razones por las cuales un proceso puede quedar bloqueado */
typedef enum {
    BLOCK_NONE = 0,
    BLOCK_MEMORY, /* esperando páginas */
    BLOCK_IO      /* esperando E/S */
} BlockReason;

/* Estructura interna de sincronización por proceso */
typedef struct {
    int pid;

    pthread_mutex_t mutex;        /* protección del estado */
    pthread_cond_t  cond_ready;   /* proceso listo para ejecutar */
    pthread_cond_t  cond_mem;     /* memoria cargada */
    pthread_cond_t  cond_io;      /* fin de E/S */

    int is_ready;                 /* 1 = listo, 0 = no */
    int waiting_memory;           /* 1 si está esperando memoria */
    int waiting_io;               /* 1 si está esperando E/S */
} SyncProcess;

/* ---------------------------------------------------------------------- */
/*                   API del sistema de sincronización                    */
/* ---------------------------------------------------------------------- */

/* Inicializar el sistema de sincronización (por ejemplo al inicio). */
void sync_system_init(void);

/* Registrar un proceso dentro del sistema de sincronización. */
void sync_register_process(int pid);

/*
 * Llamado por el scheduler:
 * - Bloquea ejecución hasta que el proceso esté en estado "ready".
 */
void sync_wait_until_ready(int pid);

/*
 * Llamado por el módulo de memoria:
 * - Marca que el proceso YA TIENE las páginas necesarias.
 */
void sync_notify_memory_ready(int pid);

/*
 * Llamado por el proceso simulador (hilo):
 * - Pide bloquearse por memoria.
 */
void sync_block_for_memory(int pid);

/*
 * Llamado por el proceso simulador (hilo):
 * - Pide bloquearse por E/S.
 */
void sync_block_for_io(int pid);

/*
 * Llamado por el módulo de E/S simulado:
 * - El proceso vuelve a Listo.
 */
void sync_notify_io_complete(int pid);

/* Para debugging: imprime el estado de sincronización */
void sync_print_state(void);

#endif /* SYNC_H */
