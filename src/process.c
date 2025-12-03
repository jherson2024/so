#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>

#include "process.h"
#include "memory.h"
#include "sync.h"
#include "scheduler.h"   // para usar now_ms() y sim_time_advance()

/* ====================== Lista global de procesos ====================== */

#define PROCESS_MAX 64

static SimProcess *process_list[PROCESS_MAX];
static int process_count = 0;

/* Buscar proceso por pid */
SimProcess *process_get(int pid)
{
    for (int i = 0; i < process_count; i++) {
        if (process_list[i]->pid == pid)
            return process_list[i];
    }
    return NULL;
}

/* ========================= Creación del proceso ========================= */

SimProcess *process_create(int pid, int arrival_time, int priority, int num_pages)
{
    if (process_count >= PROCESS_MAX) {
        fprintf(stderr, "[PROC] Error: se alcanzó el máximo de procesos.\n");
        return NULL;
    }

    SimProcess *p = calloc(1, sizeof(SimProcess));
    if (!p) {
        fprintf(stderr, "[PROC] Error: no se pudo asignar memoria.\n");
        return NULL;
    }

    p->pid           = pid;
    p->arrival_time  = arrival_time;  // en ms (simulados)
    p->priority      = priority;
    p->num_pages     = num_pages;
    p->num_bursts    = 0;
    p->current_burst = 0;
    p->state         = P_NEW;

    /* Inicializar métricas */
    p->start_time     = -1;
    p->finish_time    = -1;
    p->cpu_time_total = 0;
    p->started        = 0;

    /* Registrar proceso para sincronización */
    sync_register_process(pid);

    /* Registrar proceso en memoria */
    if (memory_register_process(pid, num_pages) != 0) {
        fprintf(stderr, "[PROC] Error: memory_register_process falló para PID=%d\n", pid);
        free(p);
        return NULL;
    }

    process_list[process_count++] = p;

    return p;
}

/* ========================= Agregar ráfagas ========================= */

void process_add_burst(SimProcess *proc, BurstType type, int duration)
{
    if (proc->num_bursts >= 32) {
        fprintf(stderr, "[PROC] Error: demasiadas ráfagas para PID=%d\n", proc->pid);
        return;
    }

    proc->bursts[proc->num_bursts].type     = type;
    proc->bursts[proc->num_bursts].duration = duration;
    proc->num_bursts++;
}

/* ========================= Ejecutar como hilo ========================= */

/*
 * Ejecutar una ráfaga de CPU:
 *  - Accede a páginas aleatorias del proceso.
 *  - Simula tiempo de CPU con usleep.
 *  - Cuenta fallos de página (via memory_access_page).
 *  - Avanza el tiempo lógico de la simulación y acumula CPU usada.
 */
static void execute_cpu_burst(SimProcess *p, int duration)
{
    printf("[PROC %d] Comienza ráfaga CPU de %d ticks\n", p->pid, duration);

    for (int i = 0; i < duration; i++) {

        /* Acceder a una página (simulación simple) */
        int page = rand() % p->num_pages;

        int r = memory_access_page(p->pid, page);

        if (r < 0) {
            fprintf(stderr, "[PROC] Error en acceso a memoria PID=%d\n", p->pid);
            return;
        }

        if (r == 1) {
            printf("[PROC %d] Page fault sin reemplazo en página %d (frame libre usado)\n",
                   p->pid, page);
        } else if (r == 2) {
            printf("[PROC %d] Page fault con reemplazo en página %d\n",
                   p->pid, page);
        }

        /* Simular el uso de CPU: 5 ms reales por tick (solo para ver algo),
           pero lo importante es el avance del tiempo lógico y CPU usada. */
        usleep(5000);          // tiempo real (visual)
        sim_time_advance(5);   // tiempo simulado
        p->cpu_time_total += 5;
    }

    printf("[PROC %d] Termina ráfaga CPU\n", p->pid);
}

/*
 * Ejecutar una ráfaga de E/S:
 *  - Cambia estado a BLOQUEADO_IO.
 *  - Simula tiempo de E/S con usleep.
 *  - Avanza tiempo lógico.
 *  - Cambia vuelta a READY.
 *
 * No usamos sync_block_for_io para evitar deadlocks con este diseño.
 */
static void execute_io_burst(SimProcess *p, int duration)
{
    printf("[PROC %d] Comienza ráfaga E/S de duración %d\n", p->pid, duration);

    p->state = P_BLOCKED_IO;

    /* Simulación de E/S: 3 ms reales por unidad (ajustable) */
    usleep(duration * 3000);
    sim_time_advance(duration * 3);  // avance lógico

    /* Notificar fin de E/S (puramente informativo ahora mismo) */
    sync_notify_io_complete(p->pid);

    p->state = P_READY;
    printf("[PROC %d] Termina ráfaga E/S\n", p->pid);
}
/* ========================= Hilo del proceso ========================= */

void *process_thread_fn(void *arg)
{
    SimProcess *p = (SimProcess *)arg;

    /* El proceso "llega" al sistema en arrival_time ms (simulados) */
    usleep(p->arrival_time * 1000);         // tiempo real para ver efecto
    sim_time_advance(p->arrival_time);      // tiempo lógico

    p->state = P_READY;
    sync_notify_memory_ready(p->pid);

    printf("[PROC %d] Llegó al sistema (tiempo llegada = %d ms)\n",
           p->pid, p->arrival_time);

    while (p->current_burst < p->num_bursts) {

        Burst *b = &p->bursts[p->current_burst];

        /* Esperar a que el scheduler lo "active" (lógicamente) */
        sync_wait_until_ready(p->pid);

        p->state = P_RUNNING;

        /* Si es la PRIMERA vez que entra a CPU, registramos start_time */
        if (!p->started) {
            p->start_time = now_ms();
            p->started = 1;
        }

        if (b->type == BURST_CPU) {
            execute_cpu_burst(p, b->duration);
        } else {
            execute_io_burst(p, b->duration);
        }

        /* Termina esta ráfaga */
        p->current_burst++;

        /* Volver a estado listo y notificar */
        p->state = P_READY;
        sync_notify_memory_ready(p->pid);
    }

    /* El proceso terminó por completo */
    p->state = P_TERMINATED;
    p->finish_time = now_ms();   /* tiempo lógico final */
    sync_notify_memory_ready(p->pid);

    printf("[PROC %d] PROCESO TERMINADO (T_fin = %lld ms)\n",
           p->pid, p->finish_time);

    return NULL;
}

/* ========================= Lanzar un proceso ========================= */

void process_start(SimProcess *proc)
{
    if (pthread_create(&proc->thread, NULL, process_thread_fn, proc) != 0) {
        fprintf(stderr, "[PROC] Error: no se pudo crear hilo para PID=%d\n", proc->pid);
    }
}

/* ========================= Utilidades ========================= */

void process_mark_terminated(int pid)
{
    SimProcess *p = process_get(pid);
    if (p)
        p->state = P_TERMINATED;
}

void process_print(const SimProcess *p)
{
    printf("PID=%d, estado=%d, bursts=%d/%d\n",
           p->pid, p->state, p->current_burst, p->num_bursts);
}

void process_print_all(void)
{
    printf("======== LISTA DE PROCESOS ========\n");
    for (int i = 0; i < process_count; i++) {
        process_print(process_list[i]);
    }
    printf("===================================\n");
}
