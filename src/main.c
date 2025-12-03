#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>

#include "loader.h"
#include "scheduler.h"
#include "memory.h"
#include "sync.h"
#include "process.h"

/*
 * MAIN DEL SIMULADOR
 *
 * Ahora permite:
 *  - Seleccionar algoritmo de memoria:  fifo | lru | opt
 *  - Seleccionar algoritmo de CPU:      fcfs | sjf | prio | rr
 *  - Configurar quantum para RR
 *
 * Uso:
 *   ./simulador procesos.txt [mem=fifo|lru|opt] [sch=fcfs|sjf|prio|rr] [q=valor]
 */

// ------------------------------
// PARSERS DE ARGUMENTOS
// ------------------------------

PageReplacementAlgorithm parse_mem_alg(const char *s) {
    if (!s) return PRA_FIFO;
    if (strcmp(s, "fifo") == 0) return PRA_FIFO;
    if (strcmp(s, "lru")  == 0) return PRA_LRU;
    if (strcmp(s, "opt")  == 0) return PRA_OPT;
    return PRA_FIFO;
}

SchedulerAlgorithm parse_sched_alg(const char *s) {
    if (!s) return SCH_FCFS;
    if (strcmp(s, "fcfs") == 0) return SCH_FCFS;
    if (strcmp(s, "sjf")  == 0) return SCH_SJF;
    if (strcmp(s, "prio") == 0) return SCH_PRIORITY;
    if (strcmp(s, "rr")   == 0) return SCH_RR;
    return SCH_FCFS;
}

// ------------------------------
// MAIN
// ------------------------------

int main(int argc, char *argv[])
{
    if (argc < 2) {
        printf("Uso: %s <archivo_procesos> [mem=fifo|lru|opt] [sch=fcfs|sjf|prio|rr] [q=quantum]\n",
               argv[0]);
        return 1;
    }

    const char *file_path = argv[1];

    // Valores por defecto
    PageReplacementAlgorithm mem_alg = PRA_FIFO;
    SchedulerAlgorithm sch_alg = SCH_FCFS;
    int quantum = 3;

    // Leer argumentos opcionales
    for (int i = 2; i < argc; i++) {
        if (strncmp(argv[i], "mem=", 4) == 0)
            mem_alg = parse_mem_alg(argv[i] + 4);

        else if (strncmp(argv[i], "sch=", 4) == 0)
            sch_alg = parse_sched_alg(argv[i] + 4);

        else if (strncmp(argv[i], "q=", 2) == 0)
            quantum = atoi(argv[i] + 2);
    }

    printf("=== SIMULADOR DE CPU + MEMORIA ===\n");
    printf("Archivo de entrada: %s\n", file_path);
    printf("Algoritmo de memoria: %d\n", mem_alg);
    printf("Algoritmo de scheduler: %d\n", sch_alg);
    printf("Quantum: %d\n\n", quantum);

    // 1. Inicializar memoria
    if (memory_init(10, mem_alg) != 0) {
        fprintf(stderr, "Error inicializando memoria.\n");
        return 1;
    }

    sync_system_init();

    // 2. Cargar procesos
    int n = loader_load_process_file(file_path);
    if (n < 0) {
        fprintf(stderr, "Error cargando archivo de procesos.\n");
        return 1;
    }

    loader_print_summary();

    // 3. Inicializar scheduler
    scheduler_init(sch_alg, quantum);

    // 4. Iniciar hilos de procesos
    printf("=== Iniciando hilos de procesos ===\n");

    for (int pid = 0; pid < 64; pid++) {
        SimProcess *p = process_get(pid);
        if (p) {
            process_start(p);
            scheduler_add_ready(p);
        }
    }

    usleep(200000); // 200 ms

    printf("\n=== Iniciando scheduler ===\n");
    scheduler_start();

    // 6. Esperar a los hilos
    printf("\n=== Esperando fin de todos los procesos ===\n");

    for (int pid = 0; pid < 64; pid++) {
        SimProcess *p = process_get(pid);
        if (p) {
            pthread_join(p->thread, NULL);
        }
    }

    // 7. Métricas
    printf("\n=== Métricas finales ===\n");
    scheduler_print_metrics();

    printf("\n=== Estado final de Memoria ===\n");
    memory_print_state();

    printf("\nSimulación finalizada.\n");
    return 0;
}
