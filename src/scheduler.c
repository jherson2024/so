#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

#include "scheduler.h"
#include "process.h"
#include "sync.h"

/* ============================================================
 *                  RELOJ LÓGICO DE SIMULACIÓN
 * ============================================================ */

long long SIM_TIME_MS = 0;
pthread_mutex_t sim_time_lock = PTHREAD_MUTEX_INITIALIZER;

long long now_ms(void)
{
    long long t;
    pthread_mutex_lock(&sim_time_lock);
    t = SIM_TIME_MS;
    pthread_mutex_unlock(&sim_time_lock);
    return t;
}

void sim_time_advance(long long ms)
{
    pthread_mutex_lock(&sim_time_lock);
    SIM_TIME_MS += ms;
    pthread_mutex_unlock(&sim_time_lock);
}

/* ============================================================
 *                    INSTANCIA GLOBAL
 * ============================================================ */

Scheduler scheduler;

/* ============================================================
 *                  COLA READY (Linked List)
 * ============================================================ */

static SchedNode *create_node(SimProcess *p)
{
    SchedNode *n = malloc(sizeof(SchedNode));
    n->proc = p;
    n->next = NULL;
    return n;
}

/* Encolar al final */
static void enqueue_ready(SimProcess *p)
{
    SchedNode *node = create_node(p);
    if (!scheduler.ready_head)
        scheduler.ready_head = scheduler.ready_tail = node;
    else {
        scheduler.ready_tail->next = node;
        scheduler.ready_tail = node;
    }
}

/* Desencolar del inicio */
static SimProcess *dequeue_ready(void)
{
    if (!scheduler.ready_head)
        return NULL;

    SchedNode *n = scheduler.ready_head;
    SimProcess *p = n->proc;

    scheduler.ready_head = n->next;
    if (!scheduler.ready_head)
        scheduler.ready_tail = NULL;

    free(n);
    return p;
}

/* Eliminar un nodo arbitrario */
static SimProcess *remove_node(SchedNode *prev, SchedNode *n)
{
    if (!n) return NULL;

    if (!prev)
        scheduler.ready_head = n->next;
    else
        prev->next = n->next;

    if (scheduler.ready_tail == n)
        scheduler.ready_tail = prev;

    SimProcess *p = n->proc;
    free(n);
    return p;
}

/* Tiempo total CPU restante (para SJF) */
static int remaining_cpu_time(SimProcess *p)
{
    int total = 0;
    for (int i = p->current_burst; i < p->num_bursts; i++)
        if (p->bursts[i].type == BURST_CPU)
            total += p->bursts[i].duration;
    return total;
}

/* ============================================================
 *                 INICIALIZACIÓN DEL SCHEDULER
 * ============================================================ */

void scheduler_init(SchedulerAlgorithm alg, int quantum)
{
    scheduler.ready_head = NULL;
    scheduler.ready_tail = NULL;

    scheduler.algorithm = alg;
    scheduler.quantum = (quantum > 0 ? quantum : 1);

    scheduler.avg_wait_time = 0;
    scheduler.avg_turnaround_time = 0;
    scheduler.cpu_utilization = 0;

    SIM_TIME_MS = 0;
}

/* Agregar proceso a READY */
void scheduler_add_ready(SimProcess *p)
{
    enqueue_ready(p);
}

/* ============================================================
 *               SELECCIÓN DEL SIGUIENTE PROCESO
 * ============================================================ */

SimProcess *scheduler_select_next(void)
{
    if (!scheduler.ready_head)
        return NULL;

    switch (scheduler.algorithm)
    {
        case SCH_FCFS:
        case SCH_RR:
            return dequeue_ready();

        case SCH_SJF: {
            SchedNode *cur = scheduler.ready_head;
            SchedNode *best = cur;
            SchedNode *best_prev = NULL;

            int best_time = remaining_cpu_time(cur->proc);

            SchedNode *prev = NULL;
            while (cur) {
                int t = remaining_cpu_time(cur->proc);
                if (t < best_time) {
                    best = cur;
                    best_prev = prev;
                    best_time = t;
                }
                prev = cur;
                cur = cur->next;
            }
            return remove_node(best_prev, best);
        }

        case SCH_PRIORITY: {
            SchedNode *cur = scheduler.ready_head;
            SchedNode *best = cur;
            SchedNode *best_prev = NULL;

            int best_prio = cur->proc->priority;

            SchedNode *prev = NULL;
            while (cur) {
                if (cur->proc->priority > best_prio) {
                    best = cur;
                    best_prev = prev;
                    best_prio = cur->proc->priority;
                }
                prev = cur;
                cur = cur->next;
            }
            return remove_node(best_prev, best);
        }

        default:
            return dequeue_ready();
    }
}

/* Lista vacía = todos terminados */
int scheduler_all_terminated(void)
{
    return (scheduler.ready_head == NULL);
}

/* ============================================================
 *                    BUCLE PRINCIPAL DEL SCHEDULER
 * ============================================================ */

void scheduler_start(void)
{
    printf("[SCHED] Iniciando scheduler con algoritmo = %d\n",
           scheduler.algorithm);

    while (!scheduler_all_terminated())
    {
        SimProcess *p = scheduler_select_next();
        if (!p) break;

        printf("[SCHED] Seleccionado PID=%d\n", p->pid);

        /* RR usaría quantum aquí, pero tú ya ejecutas la CPU
           dentro del thread de proceso, así que el scheduler
           solo define el orden lógico. */
    }

    printf("[SCHED] Fin de scheduler (cola vacía).\n");
}

/* ============================================================
 *                      CÁLCULO DE MÉTRICAS
 * ============================================================ */

void scheduler_print_metrics(void)
{
    long long total_wait = 0;
    long long total_turn = 0;
    long long total_resp = 0;
    long long cpu_total  = 0;

    long long max_finish = 0;
    int count = 0;

    printf("===== MÉTRICAS COMPLETAS =====\n");

    for (int pid = 0; pid < 64; pid++)
    {
        SimProcess *p = process_get(pid);
        if (!p) continue;

        count++;

        long long arrival = p->arrival_time;
        long long start   = p->start_time;
        long long finish  = p->finish_time;
        long long cpu     = p->cpu_time_total;

        long long turnaround = finish - arrival;
        long long waiting    = turnaround - cpu;
        long long response   = start - arrival;

        total_wait += waiting;
        total_turn += turnaround;
        total_resp += response;
        cpu_total  += cpu;

        if (finish > max_finish)
            max_finish = finish;

        printf("PID=%d:\n", p->pid);
        printf("  Llegada:        %lld ms\n", arrival);
        printf("  Inicio:         %lld ms\n", start);
        printf("  Fin:            %lld ms\n", finish);
        printf("  CPU usada:      %lld ms\n", cpu);
        printf("  Espera:         %lld ms\n", waiting);
        printf("  Retorno:        %lld ms\n", turnaround);
        printf("  Respuesta:      %lld ms\n\n", response);
    }

    if (count == 0) {
        printf("No hay procesos.\n");
        return;
    }

    printf("----- PROMEDIOS -----\n");
    printf("Espera promedio:        %.2f ms\n", total_wait  / (double)count);
    printf("Retorno promedio:       %.2f ms\n", total_turn  / (double)count);
    printf("Respuesta promedio:     %.2f ms\n", total_resp  / (double)count);

    double cpu_util = 0;
    if (max_finish > 0)
        cpu_util = (cpu_total / (double)max_finish) * 100.0;

    printf("Utilización CPU:        %.2f %%\n", cpu_util);
    printf("==============================\n");
}

/* ============================================================
 *              DEBUG: IMPRIMIR COLA READY
 * ============================================================ */

void scheduler_print_ready_queue(void)
{
    printf("==== COLA DE LISTOS ====\n");
    SchedNode *cur = scheduler.ready_head;

    while (cur) {
        printf("PID=%d (prio=%d burst=%d/%d)\n",
               cur->proc->pid,
               cur->proc->priority,
               cur->proc->current_burst,
               cur->proc->num_bursts);
        cur = cur->next;
    }
    printf("========================\n");
}
