#ifndef VFS_INTERNAL_H
#define VFS_INTERNAL_H
#include "vfs.h"
#include <stdint.h>

int bit_leer(FILE *f, uint32_t bloque_inicio, uint32_t indice, int *valor);
int bit_escribir(FILE *f, uint32_t bloque_inicio, uint32_t indice, int valor);
int reservar_bloque(FILE *f, Superbloque *sb, uint32_t *bloque_fisico);
int liberar_bloque(FILE *f, Superbloque *sb, uint32_t bloque_fisico);
int reservar_inodo(FILE *f, Superbloque *sb, uint32_t *numero);
int liberar_inodo(FILE *f, Superbloque *sb, uint32_t numero);
int buscar_nombre(FILE *f, const Superbloque *sb, const char *nombre, uint32_t *slot, EntradaDirectorio *e);
int insertar_directorio(FILE *f, const Superbloque *sb, uint32_t slot, const EntradaDirectorio *e);
int limpiar_directorio(FILE *f, const Superbloque *sb, uint32_t slot);
int leer_bloque(FILE *f, uint32_t bloque, void *buf);
int escribir_bloque(FILE *f, uint32_t bloque, const void *buf);
int obtener_bloque_logico(FILE *f, Superbloque *sb, Inodo *ino, uint32_t logico, int crear, uint32_t *fisico);
int liberar_todos_bloques(FILE *f, Superbloque *sb, Inodo *ino);
#endif
