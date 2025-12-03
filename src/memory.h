#ifndef MEMORY_H
#define MEMORY_H

/*
 * Módulo de gestión de memoria virtual
 *
 * Este módulo simula:
 *  - Memoria principal dividida en marcos.
 *  - Tablas de páginas por proceso.
 *  - Algoritmos de reemplazo de página:
 *      * FIFO
 *      * LRU
 *      * Óptimo
 *
 * No depende directamente del scheduler, solo usa el pid del proceso
 * y el número de página que se quiere acceder.
 */

#include <stddef.h>  // size_t
#include <stdint.h>  // uint32_t, etc.
/* Callback para obtener el índice futuro donde un proceso volverá a usar una página
 * Si retorna -1 => esa página no se usará más.
 */
typedef int (*MemNextUseCallback)(int pid, int page_number, uint32_t current_time);


/* ==================== Constantes configurables ==================== */

/* Máximo de procesos que el simulador soportará */
#define MEM_MAX_PROCESSES          32

/* Máximo de páginas que puede tener un proceso */
#define MEM_MAX_PAGES_PER_PROCESS  64

/* Máximo de marcos (frames) en memoria física simulada */
#define MEM_MAX_FRAMES             128

/* Valor especial para indicar "no hay marco asignado" */
#define MEM_NO_FRAME               (-1)

/* ==================== Tipos y estructuras ==================== */

/* Algoritmos de reemplazo de página soportados */
typedef enum {
    PRA_FIFO = 0,  /* First In, First Out */
    PRA_LRU,       /* Least Recently Used */
    PRA_OPT        /* Óptimo */
} PageReplacementAlgorithm;

/* Entrada de la tabla de páginas de un proceso */
typedef struct {
    int page_number;        /* Número de página lógica */
    int frame_number;       /* Número de marco físico asignado, o MEM_NO_FRAME */
    int valid;              /* 1 si la página está en memoria, 0 si no */

    /* Campos para los algoritmos de reemplazo */
    uint32_t load_time;     /* Momento en que la página fue cargada (FIFO / Óptimo) */
    uint32_t last_access;   /* Último acceso a la página (LRU) */
} PageTableEntry;

/* Información de la tabla de páginas de un proceso */
typedef struct {
    int pid;                                /* Identificador del proceso */
    int num_pages;                          /* Cantidad total de páginas del proceso */
    PageTableEntry pages[MEM_MAX_PAGES_PER_PROCESS];
} ProcessPageTable;

/* Información de un marco de memoria física */
typedef struct {
    int frame_number;   /* Índice del marco */
    int occupied;       /* 1 si está ocupado, 0 si está libre */
    int pid;            /* PID del proceso que usa este marco (si ocupado) */
    int page_number;    /* Número de página que reside en este marco */
} FrameInfo;

/* Métricas de memoria */
typedef struct {
    uint32_t page_faults;   /* Cantidad total de fallos de página */
    uint32_t replacements;  /* Cantidad de reemplazos realizados */
} MemoryStats;

/* Estructura principal del sistema de memoria */
typedef struct {
    int total_frames;                    /* Número total de marcos disponibles */
    FrameInfo frames[MEM_MAX_FRAMES];    /* Información de cada marco */

    int total_processes;                 /* Cuántos procesos han sido registrados */
    ProcessPageTable processes[MEM_MAX_PROCESSES];

    PageReplacementAlgorithm algorithm;  /* Algoritmo de reemplazo activo */

    uint32_t time_counter;               /* Reloj lógico para FIFO/LRU/Óptimo */

    MemoryStats stats;                   /* Métricas acumuladas */
} MemorySystem;

/* ==================== API del módulo de memoria ==================== */

/*
 * Inicializa el sistema de memoria con:
 *  - num_frames: cantidad de marcos de memoria física.
 *  - algorithm: algoritmo de reemplazo a utilizar.
 *
 * Devuelve 0 si todo va bien, -1 si hay error en los parámetros.
 */
int memory_init(int num_frames, PageReplacementAlgorithm algorithm);

/*
 * Registra un proceso en el sistema de memoria.
 *  - pid: identificador del proceso (debe ser único).
 *  - num_pages: número total de páginas que usará el proceso.
 *
 * Devuelve 0 si se registró bien, -1 si no hay espacio para más procesos
 * o si num_pages es inválido.
 */
int memory_register_process(int pid, int num_pages);

/*
 * Cambia el algoritmo de reemplazo en tiempo de ejecución.
 */
void memory_set_algorithm(PageReplacementAlgorithm algorithm);

/*
 * Simula un acceso a una página de un proceso.
 *
 *  - pid: proceso que realiza el acceso.
 *  - page_number: número de página lógica que se quiere usar.
 *
 * Comportamiento:
 *  - Si la página ya está cargada y válida → solo actualiza last_access.
 *  - Si la página NO está en memoria → se produce un fallo de página.
 *      * Si hay marcos libres, se asigna uno.
 *      * Si no hay marcos libres, se elige una víctima según el algoritmo.
 *
 * Devuelve:
 *  - 0 si la página estaba ya en memoria (hit).
 *  - 1 si hubo fallo de página pero NO se necesitó reemplazo (se usó un marco libre).
 *  - 2 si hubo fallo de página y se reemplazó otra página.
 *  - -1 si ocurrió un error (proceso o página inválida).
 */
int memory_access_page(int pid, int page_number);

/*
 * Devuelve un puntero de solo lectura a las métricas de memoria.
 */
const MemoryStats *memory_get_stats(void);

/*
 * Imprime en stdout el estado actual de:
 *  - Marcos de memoria.
 *  - Tablas de páginas por proceso.
 *  - Métricas (fallos, reemplazos).
 *
 * Esta función se suele usar para depurar o para mostrar resultados.
 */
void memory_print_state(void);

/*
 * Limpia o reinicia las estructuras internas de memoria.
 * (Opcional según cómo organices tu simulador).
 */
void memory_reset(void);
/* Registra el callback utilizado por el algoritmo ÓPTIMO para consultar
 * el próximo uso futuro de una página.
 */
void memory_set_next_use_callback(MemNextUseCallback cb);

#endif /* MEMORY_H */
