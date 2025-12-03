#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "sync.h"

/* Máximo de procesos que vamos a sincronizar */
#define SYNC_MAX_PROCESSES 64

/* Lista interna de procesos registrados para sincronización */
static SyncProcess sync_processes[SYNC_MAX_PROCESSES];
static int sync_process_count = 0;

/* Mutex global para proteger la lista de SyncProcess */
static pthread_mutex_t global_sync_mutex = PTHREAD_MUTEX_INITIALIZER;

/* ================== Funciones internas auxiliares ================== */

static SyncProcess *find_sync_process(int pid)
{
    for (int i = 0; i < sync_process_count; i++) {
        if (sync_processes[i].pid == pid) {
            return &sync_processes[i];
        }
    }
    return NULL;
}

/* ================== Implementación de la API pública ================== */

void sync_system_init(void)
{
    pthread_mutex_lock(&global_sync_mutex);

    sync_process_count = 0;
    memset(sync_processes, 0, sizeof(sync_processes));

    pthread_mutex_unlock(&global_sync_mutex);
}

void sync_register_process(int pid)
{
    pthread_mutex_lock(&global_sync_mutex);

    if (sync_process_count >= SYNC_MAX_PROCESSES) {
        fprintf(stderr, "[SYNC] Error: máximo de procesos de sincronización alcanzado.\n");
        pthread_mutex_unlock(&global_sync_mutex);
        return;
    }

    /* Evitar doble registro del mismo PID */
    SyncProcess *existing = find_sync_process(pid);
    if (existing != NULL) {
        pthread_mutex_unlock(&global_sync_mutex);
        return;
    }

    SyncProcess *sp = &sync_processes[sync_process_count++];
    sp->pid = pid;

    pthread_mutex_init(&sp->mutex, NULL);
    pthread_cond_init(&sp->cond_ready, NULL);
    pthread_cond_init(&sp->cond_mem, NULL);
    pthread_cond_init(&sp->cond_io, NULL);

    sp->is_ready = 0;
    sp->waiting_memory = 0;
    sp->waiting_io = 0;

    pthread_mutex_unlock(&global_sync_mutex);
}

/*
 * El scheduler llama a esta función para asegurarse de que el proceso
 * esté listo antes de ser planificado.
 */
void sync_wait_until_ready(int pid)
{
    SyncProcess *sp;

    pthread_mutex_lock(&global_sync_mutex);
    sp = find_sync_process(pid);
    pthread_mutex_unlock(&global_sync_mutex);

    if (!sp) {
        fprintf(stderr, "[SYNC] Advertencia: sync_wait_until_ready PID=%d no registrado.\n", pid);
        return;
    }

    pthread_mutex_lock(&sp->mutex);
    while (!sp->is_ready) {
        pthread_cond_wait(&sp->cond_ready, &sp->mutex);
    }
    pthread_mutex_unlock(&sp->mutex);
}

/*
 * Llamado por el módulo de memoria cuando las páginas del proceso ya
 * están cargadas y puede ejecutar.
 */
void sync_notify_memory_ready(int pid)
{
    SyncProcess *sp;

    pthread_mutex_lock(&global_sync_mutex);
    sp = find_sync_process(pid);
    pthread_mutex_unlock(&global_sync_mutex);

    if (!sp) {
        fprintf(stderr, "[SYNC] Advertencia: sync_notify_memory_ready PID=%d no registrado.\n", pid);
        return;
    }

    pthread_mutex_lock(&sp->mutex);

    sp->waiting_memory = 0;
    sp->is_ready = 1;

    /* Despertar a quien espera por memoria y a quien espera que esté listo */
    pthread_cond_broadcast(&sp->cond_mem);
    pthread_cond_broadcast(&sp->cond_ready);

    pthread_mutex_unlock(&sp->mutex);
}

/*
 * Llamado por el hilo que simula al proceso cuando necesita bloquearse
 * esperando a que memoria cargue sus páginas.
 */
void sync_block_for_memory(int pid)
{
    SyncProcess *sp;

    pthread_mutex_lock(&global_sync_mutex);
    sp = find_sync_process(pid);
    pthread_mutex_unlock(&global_sync_mutex);

    if (!sp) {
        fprintf(stderr, "[SYNC] Advertencia: sync_block_for_memory PID=%d no registrado.\n", pid);
        return;
    }

    pthread_mutex_lock(&sp->mutex);

    sp->waiting_memory = 1;
    sp->is_ready = 0;

    while (sp->waiting_memory) {
        pthread_cond_wait(&sp->cond_mem, &sp->mutex);
    }

    pthread_mutex_unlock(&sp->mutex);
}

/*
 * Llamado por el hilo que simula al proceso cuando entra a E/S.
 */
void sync_block_for_io(int pid)
{
    SyncProcess *sp;

    pthread_mutex_lock(&global_sync_mutex);
    sp = find_sync_process(pid);
    pthread_mutex_unlock(&global_sync_mutex);

    if (!sp) {
        fprintf(stderr, "[SYNC] Advertencia: sync_block_for_io PID=%d no registrado.\n", pid);
        return;
    }

    pthread_mutex_lock(&sp->mutex);

    sp->waiting_io = 1;
    sp->is_ready = 0;

    while (sp->waiting_io) {
        pthread_cond_wait(&sp->cond_io, &sp->mutex);
    }

    pthread_mutex_unlock(&sp->mutex);
}

/*
 * Llamado por el módulo de E/S simulado cuando termina la operación
 * y el proceso puede volver al estado Listo.
 */
void sync_notify_io_complete(int pid)
{
    SyncProcess *sp;

    pthread_mutex_lock(&global_sync_mutex);
    sp = find_sync_process(pid);
    pthread_mutex_unlock(&global_sync_mutex);

    if (!sp) {
        fprintf(stderr, "[SYNC] Advertencia: sync_notify_io_complete PID=%d no registrado.\n", pid);
        return;
    }

    pthread_mutex_lock(&sp->mutex);

    sp->waiting_io = 0;
    sp->is_ready = 1;

    /* Despertar al proceso bloqueado por E/S y al scheduler */
    pthread_cond_broadcast(&sp->cond_io);
    pthread_cond_broadcast(&sp->cond_ready);

    pthread_mutex_unlock(&sp->mutex);
}

void sync_print_state(void)
{
    pthread_mutex_lock(&global_sync_mutex);

    printf("==== ESTADO DE SINCRONIZACION ====\n");
    printf("Total procesos sync: %d\n", sync_process_count);
    for (int i = 0; i < sync_process_count; i++) {
        SyncProcess *sp = &sync_processes[i];
        printf("PID=%d, ready=%d, waiting_mem=%d, waiting_io=%d\n",
               sp->pid, sp->is_ready, sp->waiting_memory, sp->waiting_io);
    }
    printf("==================================\n");

    pthread_mutex_unlock(&global_sync_mutex);
}
