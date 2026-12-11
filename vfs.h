#ifndef VFS_H
#define VFS_H

#include <stdint.h>
#include <stdio.h>
#include <time.h>

#define VFS_BLOQUE 1024u
#define VFS_NUM_INODOS 128u
#define VFS_NUM_DIRECTOS 10u
#define VFS_NOMBRE_MAX 27u
#define VFS_ENTRADAS_DIR 128u
#define VFS_FIRMA "VFS_INODE_ESCOM"
#define VFS_VERSION 1u
#define VFS_MAX_BLOQUES_ARCHIVO (10u + 256u + 256u*256u)

typedef struct {
    char firma[16];
    uint32_t version;
    uint32_t tam_bloque;
    uint32_t total_bloques;
    uint32_t total_inodos;
    uint32_t inodos_libres;
    uint32_t bloques_libres;
    uint32_t inicio_bitmap_inodos;
    uint32_t inicio_bitmap_datos;
    uint32_t bloques_bitmap_datos;
    uint32_t inicio_tabla_inodos;
    uint32_t bloques_tabla_inodos;
    uint32_t inicio_directorio;
    uint32_t bloques_directorio;
    uint32_t inicio_datos;
    uint32_t total_bloques_datos;
} Superbloque;

/*
 * Inodo en disco: exactamente 64 bytes.
 * Los tres bytes que el enunciado llama "reservado" almacenan el contador
 * de bloques de datos en formato little-endian de 24 bits. El byte estado
 * permanece separado. Esto conserva los metadatos y los 12 apuntadores.
 * El contador cabe sobradamente: el máximo direccionable es 65,802 bloques.
 */
typedef struct {
    uint32_t estado : 8;
    uint32_t bloques_datos : 24;
    uint32_t tam_bytes;
    int64_t fecha_creacion;
    uint32_t directos[VFS_NUM_DIRECTOS];
    uint32_t indirecto_simple;
    uint32_t indirecto_doble;
} Inodo;

typedef struct {
    char nombre[VFS_NOMBRE_MAX + 1];
    uint32_t numero_inodo;
} EntradaDirectorio;

_Static_assert(sizeof(Inodo) == 64, "Inodo debe medir exactamente 64 bytes");
_Static_assert(sizeof(EntradaDirectorio) == 32, "Entrada de directorio debe medir 32 bytes");

int vfs_formatear(const char *ruta, uint32_t tam_mb, int forzar);
int vfs_copiar(const char *modo, const char *disco, const char *origen, const char *destino);
int vfs_borrar(const char *disco, const char *nombre);
int vfs_listar(const char *disco);

int leer_super(FILE *f, Superbloque *sb);
int escribir_super(FILE *f, const Superbloque *sb);
int leer_inodo(FILE *f, const Superbloque *sb, uint32_t n, Inodo *ino);
int escribir_inodo(FILE *f, const Superbloque *sb, uint32_t n, const Inodo *ino);
uint32_t inodo_bloques(const Inodo *ino);
void inodo_set_bloques(Inodo *ino, uint32_t n);

#endif
