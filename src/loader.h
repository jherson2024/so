#ifndef LOADER_H
#define LOADER_H

/*
 * Módulo encargado de leer archivos de entrada
 * y construir los procesos del simulador.
 *
 * Formato esperado para cada línea del archivo:
 *
 *   P1 0 CPU(4),E/S(3),CPU(5) 1 4
 *
 * Donde:
 *   - PID          → "P1" (o "P2", etc.)
 *   - llegada      → entero (ms)
 *   - ráfagas      → lista alternada CPU(t) o E/S(t)
 *   - prioridad    → entero
 *   - páginas      → entero
 *
 * Ejemplo válido:
 *   P2 2 CPU(6),E/S(2),CPU(3) 2 5
 *
 */

#include "process.h"

/*
 * Carga todos los procesos desde un archivo
 * y los devuelve ya creados en la estructura global de process.c
 *
 * Devuelve:
 *   - número de procesos cargados
 *   - -1 si hubo error
 */
int loader_load_process_file(const char *path);

/*
 * Función auxiliar para imprimir cómo se interpretó el archivo.
 */
void loader_print_summary(void);

#endif /* LOADER_H */
