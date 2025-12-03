#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "loader.h"
#include "process.h"

/* Máximo de procesos soportados por el loader */
#define LOADER_MAX_PROCESSES 64

/* Para guardar resumen */
static SimProcess *loaded_processes[LOADER_MAX_PROCESSES];
static int loaded_count = 0;

/* Trim espacios al inicio y fin */
static char *trim(char *s)
{
    while (isspace((unsigned char)*s)) s++;
    if (*s == 0) return s;

    char *end = s + strlen(s) - 1;
    while (end > s && isspace((unsigned char)*end)) end--;

    end[1] = '\0';
    return s;
}

/* ---------------- PARSING DE RÁFAGAS ---------------- */

static int parse_bursts(SimProcess *proc, const char *burst_str)
{
    // Copiar para tokenizar
    char buf[256];
    strncpy(buf, burst_str, sizeof(buf));
    buf[sizeof(buf)-1] = '\0';

    char *token = strtok(buf, ",");

    while (token != NULL) {

        char *t = trim(token);

        if (strncmp(t, "CPU(", 4) == 0) {
            int dur = atoi(t + 4);   // CPU(dur)
            process_add_burst(proc, BURST_CPU, dur);
        }
        else if (strncmp(t, "E/S(", 4) == 0 || strncmp(t, "ES(", 3) == 0) {
            int dur = atoi(t + 4);   // E/S(dur)
            process_add_burst(proc, BURST_IO, dur);
        }
        else {
            fprintf(stderr, "[LOADER] Error: ráfaga desconocida: '%s'\n", t);
            return -1;
        }

        token = strtok(NULL, ",");
    }

    return 0;
}

/* ---------------- PARSING DE UNA LÍNEA COMPLETA ---------------- */

static int parse_line(char *line)
{
    char pid_str[16];
    int arrival, priority, pages;
    char bursts_str[256];

    /*
       Esperamos algo como:
       P1 0 CPU(4),E/S(3),CPU(5) 1 4
    */

    int n = sscanf(line, "%s %d %255s %d %d",
                   pid_str, &arrival, bursts_str, &priority, &pages);

    if (n != 5) {
        fprintf(stderr, "[LOADER] Formato inválido: %s\n", line);
        return -1;
    }

    /* Obtener número del PID (P1 -> 1) */
    int pid = 0;
    if (pid_str[0] == 'P' || pid_str[0] == 'p') {
        pid = atoi(pid_str + 1);
    } else {
        pid = atoi(pid_str);
    }

    /* Crear proceso
     *
     * OJO: process_create() ya se encarga de:
     *   - registrar el proceso en memoria (memory_register_process)
     *   - registrar el proceso en sincronización (sync_register_process)
     */
    SimProcess *p = process_create(pid, arrival, priority, pages);
    if (!p) {
        fprintf(stderr, "[LOADER] Error creando proceso PID=%d\n", pid);
        return -1;
    }

    /* Parsear ráfagas */
    if (parse_bursts(p, bursts_str) != 0) {
        fprintf(stderr, "[LOADER] Error en ráfagas para PID=%d\n", pid);
        return -1;
    }

    loaded_processes[loaded_count++] = p;

    return 0;
}

/* ---------------- API PRINCIPAL ---------------- */

int loader_load_process_file(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "[LOADER] No se pudo abrir archivo '%s'\n", path);
        return -1;
    }

    loaded_count = 0;

    char line[512];
    while (fgets(line, sizeof(line), f)) {

        char *clean = trim(line);

        /* Ignorar líneas vacías o comentarios */
        if (clean[0] == '\0' || clean[0] == '#')
            continue;

        if (parse_line(clean) != 0) {
            fclose(f);
            return -1;
        }
    }

    fclose(f);
    return loaded_count;
}

void loader_print_summary(void)
{
    printf("=========== RESUMEN DE PROCESOS CARGADOS ===========\n");
    printf("Total: %d procesos\n\n", loaded_count);

    for (int i = 0; i < loaded_count; i++) {
        SimProcess *p = loaded_processes[i];
        printf("PID=%d, llegada=%d, prioridad=%d, paginas=%d\n",
               p->pid, p->arrival_time, p->priority, p->num_pages);

        printf("  Rafagas: ");
        for (int j = 0; j < p->num_bursts; j++) {
            Burst *b = &p->bursts[j];
            if (b->type == BURST_CPU)
                printf("CPU(%d) ", b->duration);
            else
                printf("E/S(%d) ", b->duration);
        }
        printf("\n\n");
    }

    printf("====================================================\n");
}
