#include <stdio.h>
#include <string.h>

#include "memory.h"

/* ===================================================================== */
/*        Implementación del sistema de memoria virtual simulado         */
/* ===================================================================== */

/* Estructura global de memoria */
static MemorySystem memsys;
/* ===== Traza de accesos a páginas (para algoritmo Óptimo) ===== */
static int page_trace[200000];   // tamaño grande
static int trace_pid[200000];    // PID del acceso
static int trace_len = 0;        // cantidad de accesos registrados

/* ==================== Funciones auxiliares internas ==================== */

/* Buscar la tabla de páginas de un proceso por PID */
static ProcessPageTable *get_process_pt(int pid)
{
    for (int i = 0; i < memsys.total_processes; i++) {
        if (memsys.processes[i].pid == pid) {
            return &memsys.processes[i];
        }
    }
    return NULL;
}

/* Obtener una entrada de la tabla de páginas (PTE) de un proceso */
static PageTableEntry *get_pte(int pid, int page_number)
{
    ProcessPageTable *pt = get_process_pt(pid);
    if (!pt)
        return NULL;

    if (page_number < 0 || page_number >= pt->num_pages)
        return NULL;

    return &pt->pages[page_number];
}

/* Buscar un marco libre */
static int find_free_frame(void)
{
    for (int i = 0; i < memsys.total_frames; i++) {
        if (!memsys.frames[i].occupied) {
            return i;
        }
    }
    return -1; /* No hay marcos libres */
}

/* Dado un frame, obtener el PTE que está usando ese frame */
static PageTableEntry *get_pte_from_frame(const FrameInfo *f)
{
    return get_pte(f->pid, f->page_number);
}

/* Elegir víctima según FIFO:
 * La víctima es la página cargada hace más tiempo (menor load_time).
 */
static int choose_victim_fifo(void)
{
    int victim = -1;
    uint32_t oldest_time = 0;

    for (int i = 0; i < memsys.total_frames; i++) {
        if (!memsys.frames[i].occupied)
            continue;

        PageTableEntry *pte = get_pte_from_frame(&memsys.frames[i]);
        if (!pte)
            continue;

        if (victim == -1 || pte->load_time < oldest_time) {
            victim = i;
            oldest_time = pte->load_time;
        }
    }

    return victim;
}

/* Elegir víctima según LRU:
 * La víctima es la página menos recientemente usada (menor last_access).
 */
static int choose_victim_lru(void)
{
    int victim = -1;
    uint32_t oldest_access = 0;

    for (int i = 0; i < memsys.total_frames; i++) {
        if (!memsys.frames[i].occupied)
            continue;

        PageTableEntry *pte = get_pte_from_frame(&memsys.frames[i]);
        if (!pte)
            continue;

        if (victim == -1 || pte->last_access < oldest_access) {
            victim = i;
            oldest_access = pte->last_access;
        }
    }

    return victim;
}

/* Elegir víctima según Óptimo:
 *
 * NOTA IMPORTANTE:
 *   El algoritmo óptimo de reemplazo necesita conocer las referencias
 *   FUTURAS para decidir qué página será usada más lejos en el tiempo.
 *   Eso requiere que el simulador tenga una traza de accesos próxima.
 *
 *   Aquí, como placeholder, hacemos que Óptimo se comporte igual que FIFO,
 *   pero dejando el punto marcado para que lo mejores más adelante.
 */
static int choose_victim_optimal(void)
{
    int victim = -1;
    int farthest_index = -1;

    int current_index = trace_len - 1; // índice del acceso actual

    for (int i = 0; i < memsys.total_frames; i++) {
        FrameInfo *f = &memsys.frames[i];
        if (!f->occupied) continue;

        int pid = f->pid;
        int page = f->page_number;

        int next_use = -1;

        for (int k = current_index + 1; k < trace_len; k++) {
            if (trace_pid[k] == pid && page_trace[k] == page) {
                next_use = k;
                break;
            }
        }

        if (next_use == -1) {
            return i; // ideal: no se usará más
        }

        if (next_use > farthest_index) {
            farthest_index = next_use;
            victim = i;
        }
    }

    return victim;
}

/* Elegir víctima según el algoritmo actual */
static int choose_victim_frame(void)
{
    switch (memsys.algorithm) {
        case PRA_FIFO:
            return choose_victim_fifo();
        case PRA_LRU:
            return choose_victim_lru();
        case PRA_OPT:
            return choose_victim_optimal();
        default:
            /* Por seguridad, usamos FIFO por defecto */
            return choose_victim_fifo();
    }
}

/* ==================== Implementación de la API pública ==================== */

int memory_init(int num_frames, PageReplacementAlgorithm algorithm)
{
    if (num_frames <= 0 || num_frames > MEM_MAX_FRAMES) {
        fprintf(stderr, "[MEM] Error: número de marcos inválido: %d\n", num_frames);
        return -1;
    }

    /* Limpiar toda la estructura */
    memset(&memsys, 0, sizeof(memsys));

    memsys.total_frames = num_frames;
    memsys.algorithm = algorithm;
    memsys.time_counter = 0;
    memsys.total_processes = 0;

    /* Inicializar los frames como libres */
    for (int i = 0; i < num_frames; i++) {
        memsys.frames[i].frame_number = i;
        memsys.frames[i].occupied = 0;
        memsys.frames[i].pid = -1;
        memsys.frames[i].page_number = -1;
    }

    /* Métricas en cero */
    memsys.stats.page_faults = 0;
    memsys.stats.replacements = 0;

    return 0;
}

int memory_register_process(int pid, int num_pages)
{
    if (num_pages <= 0 || num_pages > MEM_MAX_PAGES_PER_PROCESS) {
        fprintf(stderr, "[MEM] Error: número de páginas inválido: %d\n", num_pages);
        return -1;
    }

    /* Verificar que no se duplique el PID */
    if (get_process_pt(pid) != NULL) {
        fprintf(stderr, "[MEM] Error: el proceso PID=%d ya está registrado.\n", pid);
        return -1;
    }

    if (memsys.total_processes >= MEM_MAX_PROCESSES) {
        fprintf(stderr, "[MEM] Error: se alcanzó el máximo de procesos (%d).\n",
                MEM_MAX_PROCESSES);
        return -1;
    }

    ProcessPageTable *pt = &memsys.processes[memsys.total_processes++];
    pt->pid = pid;
    pt->num_pages = num_pages;

    /* Inicializar las entradas de la tabla de páginas */
    for (int i = 0; i < num_pages; i++) {
        pt->pages[i].page_number = i;
        pt->pages[i].frame_number = MEM_NO_FRAME;
        pt->pages[i].valid = 0;
        pt->pages[i].load_time = 0;
        pt->pages[i].last_access = 0;
    }

    /* El resto de entradas (si las hay) se marcan como inválidas */
    for (int i = num_pages; i < MEM_MAX_PAGES_PER_PROCESS; i++) {
        pt->pages[i].page_number = i;
        pt->pages[i].frame_number = MEM_NO_FRAME;
        pt->pages[i].valid = 0;
        pt->pages[i].load_time = 0;
        pt->pages[i].last_access = 0;
    }

    return 0;
}

void memory_set_algorithm(PageReplacementAlgorithm algorithm)
{
    memsys.algorithm = algorithm;
}

int memory_access_page(int pid, int page_number)
{
    ProcessPageTable *pt = get_process_pt(pid);
    if (!pt) {
        fprintf(stderr, "[MEM] Error: acceso a página de proceso desconocido PID=%d\n", pid);
        return -1;
    }

    if (page_number < 0 || page_number >= pt->num_pages) {
        fprintf(stderr, "[MEM] Error: página inválida %d para PID=%d\n", page_number, pid);
        return -1;
    }

    PageTableEntry *pte = &pt->pages[page_number];

    /* Avanzar el "tiempo" del sistema */
    memsys.time_counter++;
    /* Registrar este acceso en la traza */
    page_trace[trace_len] = page_number;
    trace_pid[trace_len] = pid;
    trace_len++;
    
    /* Si la página ya está en memoria y es válida: HIT */
    if (pte->valid && pte->frame_number != MEM_NO_FRAME) {
        pte->last_access = memsys.time_counter;
        return 0; /* hit */
    }

    /* Fallo de página */
    memsys.stats.page_faults++;

    /* Primero intentamos usar un frame libre */
    int frame = find_free_frame();
    int result_code = 0;

    if (frame >= 0) {
        /* Se encontró un marco libre, no hay reemplazo */
        result_code = 1; /* page fault sin reemplazo */
    } else {
        /* No hay marcos libres, debemos elegir víctima */
        frame = choose_victim_frame();
        if (frame < 0) {
            fprintf(stderr, "[MEM] Error: no se pudo elegir víctima de reemplazo.\n");
            return -1;
        }

        /* Invalidar la página anterior que estaba en ese frame */
        FrameInfo *victim = &memsys.frames[frame];
        PageTableEntry *victim_pte = get_pte(victim->pid, victim->page_number);
        if (victim_pte) {
            victim_pte->valid = 0;
            victim_pte->frame_number = MEM_NO_FRAME;
        }

        memsys.stats.replacements++;
        result_code = 2; /* page fault con reemplazo */
    }

    /* Asignar el frame a la nueva página */
    FrameInfo *f = &memsys.frames[frame];
    f->occupied = 1;
    f->pid = pid;
    f->page_number = page_number;

    pte->valid = 1;
    pte->frame_number = frame;
    pte->load_time = memsys.time_counter;
    pte->last_access = memsys.time_counter;

    return result_code;
}

const MemoryStats *memory_get_stats(void)
{
    return &memsys.stats;
}

void memory_print_state(void)
{
    printf("========== ESTADO DE MEMORIA ==========\n");
    printf("Algoritmo actual: ");
    switch (memsys.algorithm) {
        case PRA_FIFO: printf("FIFO\n"); break;
        case PRA_LRU:  printf("LRU\n");  break;
        case PRA_OPT:  printf("OPTIMO\n"); break;
        default:       printf("DESCONOCIDO\n"); break;
    }

    printf("\n-- Marcos de memoria (frames) --\n");
    printf("Total de frames: %d\n\n", memsys.total_frames);
    printf("Frame\tOcupado\tPID\tPag\n");
    for (int i = 0; i < memsys.total_frames; i++) {
        FrameInfo *f = &memsys.frames[i];
        printf("%d\t%s\t%d\t%d\n",
               f->frame_number,
               f->occupied ? "SI" : "NO",
               f->pid,
               f->page_number);
    }

    printf("\n-- Tablas de páginas por proceso --\n");
    for (int i = 0; i < memsys.total_processes; i++) {
        ProcessPageTable *pt = &memsys.processes[i];
        printf("Proceso PID=%d, num_pages=%d\n", pt->pid, pt->num_pages);
        printf("Pag\tValida\tFrame\tLoadT\tLastAcc\n");
        for (int p = 0; p < pt->num_pages; p++) {
            PageTableEntry *pte = &pt->pages[p];
            printf("%d\t%d\t%d\t%u\t%u\n",
                   pte->page_number,
                   pte->valid,
                   pte->frame_number,
                   pte->load_time,
                   pte->last_access);
        }
        printf("\n");
    }

    printf("-- Métricas de memoria --\n");
    printf("Fallos de página: %u\n", memsys.stats.page_faults);
    printf("Reemplazos:       %u\n", memsys.stats.replacements);
    printf("=======================================\n");
}


void memory_reset(void)
{
    int num_frames = memsys.total_frames;
    PageReplacementAlgorithm alg = memsys.algorithm;

    /* Volvemos a inicializar con los mismos parámetros */
    memory_init(num_frames, alg);
}
