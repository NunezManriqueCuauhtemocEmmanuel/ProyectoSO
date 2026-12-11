#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include "vfs.h"
#include "vfs_internal.h"
#include <stdlib.h>
#include <sys/types.h>
#include <string.h>
#include <sys/stat.h>

static int seek_bloque(FILE *f, uint32_t b) {
    return fseeko(f, (off_t)b * VFS_BLOQUE, SEEK_SET) == 0;
}
int leer_bloque(FILE *f, uint32_t b, void *buf) {
    return seek_bloque(f,b) && fread(buf,1,VFS_BLOQUE,f)==VFS_BLOQUE;
}
int escribir_bloque(FILE *f, uint32_t b, const void *buf) {
    return seek_bloque(f,b) && fwrite(buf,1,VFS_BLOQUE,f)==VFS_BLOQUE;
}
int leer_super(FILE *f, Superbloque *sb) {
    unsigned char b[VFS_BLOQUE];
    if (!leer_bloque(f,0,b)) return 0;
    memcpy(sb,b,sizeof(*sb));
    return memcmp(sb->firma,VFS_FIRMA,strlen(VFS_FIRMA))==0 && sb->version==VFS_VERSION && sb->tam_bloque==VFS_BLOQUE;
}
int escribir_super(FILE *f, const Superbloque *sb) {
    unsigned char b[VFS_BLOQUE]={0};
    memcpy(b,sb,sizeof(*sb));
    return escribir_bloque(f,0,b) && fflush(f)==0;
}
int leer_inodo(FILE *f, const Superbloque *sb, uint32_t n, Inodo *ino) {
    if (n>=sb->total_inodos) return 0;
    off_t off=(off_t)sb->inicio_tabla_inodos*VFS_BLOQUE+(off_t)n*sizeof(Inodo);
    return fseeko(f,off,SEEK_SET)==0 && fread(ino,sizeof(*ino),1,f)==1;
}
int escribir_inodo(FILE *f, const Superbloque *sb, uint32_t n, const Inodo *ino) {
    if (n>=sb->total_inodos) return 0;
    off_t off=(off_t)sb->inicio_tabla_inodos*VFS_BLOQUE+(off_t)n*sizeof(Inodo);
    return fseeko(f,off,SEEK_SET)==0 && fwrite(ino,sizeof(*ino),1,f)==1;
}
uint32_t inodo_bloques(const Inodo *ino) {
    return ino->bloques_datos;
}
void inodo_set_bloques(Inodo *ino, uint32_t n) {
    ino->bloques_datos = n;
}
int bit_leer(FILE *f, uint32_t inicio, uint32_t indice, int *valor) {
    uint32_t byte=indice/8, bloque=inicio+byte/VFS_BLOQUE, pos=byte%VFS_BLOQUE;
    unsigned char buf[VFS_BLOQUE];
    if (!leer_bloque(f,bloque,buf)) return 0;
    *valor=(buf[pos]>>(indice%8))&1;
    return 1;
}
int bit_escribir(FILE *f, uint32_t inicio, uint32_t indice, int valor) {
    uint32_t byte=indice/8, bloque=inicio+byte/VFS_BLOQUE, pos=byte%VFS_BLOQUE;
    unsigned char buf[VFS_BLOQUE];
    if (!leer_bloque(f,bloque,buf)) return 0;
    if (valor) buf[pos]|=(unsigned char)(1u<<(indice%8));
    else buf[pos]&=(unsigned char)~(1u<<(indice%8));
    return escribir_bloque(f,bloque,buf);
}
int reservar_bloque(FILE *f, Superbloque *sb, uint32_t *fisico) {
    for (uint32_t i=0;i<sb->total_bloques_datos;i++) {
        int v;
        if (!bit_leer(f,sb->inicio_bitmap_datos,i,&v)) return 0;
        if (!v) {
            if (!bit_escribir(f,sb->inicio_bitmap_datos,i,1)) return 0;
            *fisico=sb->inicio_datos+i;
            if (sb->bloques_libres) sb->bloques_libres--;
            return escribir_super(f,sb);
        }
    }
    return 0;
}
int liberar_bloque(FILE *f, Superbloque *sb, uint32_t fisico) {
    if (fisico<sb->inicio_datos || fisico>=sb->total_bloques) return 0;
    uint32_t i=fisico-sb->inicio_datos; int v;
    if (!bit_leer(f,sb->inicio_bitmap_datos,i,&v)) return 0;
    if (v) {
        if (!bit_escribir(f,sb->inicio_bitmap_datos,i,0)) return 0;
        sb->bloques_libres++;
    }
    return 1;
}
int reservar_inodo(FILE *f, Superbloque *sb, uint32_t *numero) {
    for (uint32_t i=0;i<sb->total_inodos;i++) {
        int v;
        if (!bit_leer(f,sb->inicio_bitmap_inodos,i,&v)) return 0;
        if (!v) {
            if (!bit_escribir(f,sb->inicio_bitmap_inodos,i,1)) return 0;
            if (sb->inodos_libres) sb->inodos_libres--;
            *numero=i;
            return escribir_super(f,sb);
        }
    }
    return 0;
}
int liberar_inodo(FILE *f, Superbloque *sb, uint32_t n) {
    int v;
    if (n>=sb->total_inodos || !bit_leer(f,sb->inicio_bitmap_inodos,n,&v)) return 0;
    if (v) { if (!bit_escribir(f,sb->inicio_bitmap_inodos,n,0)) return 0; sb->inodos_libres++; }
    Inodo z={0};
    return escribir_inodo(f,sb,n,&z) && escribir_super(f,sb);
}
static off_t dir_offset(const Superbloque *sb, uint32_t slot) {
    return (off_t)sb->inicio_directorio*VFS_BLOQUE+(off_t)slot*sizeof(EntradaDirectorio);
}
int buscar_nombre(FILE *f,const Superbloque *sb,const char *nombre,uint32_t *slot,EntradaDirectorio *e) {
    for(uint32_t i=0;i<VFS_ENTRADAS_DIR;i++) {
        EntradaDirectorio x;
        if(fseeko(f,dir_offset(sb,i),SEEK_SET)!=0 || fread(&x,sizeof(x),1,f)!=1) return 0;
        if(x.nombre[0] && strncmp(x.nombre,nombre,VFS_NOMBRE_MAX+1)==0) { if(slot)*slot=i; if(e)*e=x; return 1; }
    }
    return 0;
}
int insertar_directorio(FILE *f,const Superbloque *sb,uint32_t slot,const EntradaDirectorio *e) {
    return slot<VFS_ENTRADAS_DIR && fseeko(f,dir_offset(sb,slot),SEEK_SET)==0 && fwrite(e,sizeof(*e),1,f)==1;
}
int limpiar_directorio(FILE *f,const Superbloque *sb,uint32_t slot) {
    EntradaDirectorio z={0}; return insertar_directorio(f,sb,slot,&z);
}

int vfs_formatear(const char *ruta,uint32_t mb,int forzar) {
    if (!ruta || !*ruta || mb==0) { fprintf(stderr,"Tamaño o ruta inválidos.\n"); return 1; }
    struct stat st;
    if (!forzar && stat(ruta,&st)==0) {
        char r[16]; printf("El archivo %s ya existe. ¿Sobrescribir? (s/N): ",ruta);
        if(!fgets(r,sizeof(r),stdin) || (r[0]!='s' && r[0]!='S')) { puts("Operación cancelada."); return 1; }
    }
    uint64_t total64=(uint64_t)mb*1024u;
    if(total64>UINT32_MAX || total64<32) { fprintf(stderr,"Tamaño fuera de rango o insuficiente.\n"); return 1; }
    uint32_t total=(uint32_t)total64;
    uint32_t bmap=(total+8191u)/8192u;
    uint32_t inicio_bmap=2, inicio_inodos= inicio_bmap+bmap;
    uint32_t bloques_inodos=(VFS_NUM_INODOS*sizeof(Inodo))/VFS_BLOQUE;
    uint32_t inicio_dir=inicio_inodos+bloques_inodos;
    uint32_t bloques_dir=(VFS_ENTRADAS_DIR*sizeof(EntradaDirectorio))/VFS_BLOQUE;
    uint32_t inicio_datos=inicio_dir+bloques_dir;
    if(inicio_datos+1>=total) { fprintf(stderr,"El disco es demasiado pequeño para las regiones de control y datos.\n"); return 1; }
    FILE *f=fopen(ruta,"w+b"); if(!f){perror("fopen");return 1;}
    if(fseeko(f,(off_t)total*VFS_BLOQUE-1,SEEK_SET)!=0 || fputc(0,f)==EOF) { perror("crear disco"); fclose(f); return 1; }
    Superbloque sb={0};
    memcpy(sb.firma,VFS_FIRMA,strlen(VFS_FIRMA)); sb.version=VFS_VERSION; sb.tam_bloque=VFS_BLOQUE;
    sb.total_bloques=total; sb.total_inodos=VFS_NUM_INODOS; sb.inodos_libres=VFS_NUM_INODOS;
    sb.inicio_bitmap_inodos=1; sb.inicio_bitmap_datos=inicio_bmap; sb.bloques_bitmap_datos=bmap;
    sb.inicio_tabla_inodos=inicio_inodos; sb.bloques_tabla_inodos=bloques_inodos;
    sb.inicio_directorio=inicio_dir; sb.bloques_directorio=bloques_dir; sb.inicio_datos=inicio_datos;
    sb.total_bloques_datos=total-inicio_datos; sb.bloques_libres=sb.total_bloques_datos;
    unsigned char zero[VFS_BLOQUE]={0};
    for(uint32_t b=0;b<inicio_datos;b++) if(!escribir_bloque(f,b,zero)){fprintf(stderr,"Error inicializando disco.\n");fclose(f);return 1;}
    if(!escribir_super(f,&sb)){fprintf(stderr,"Error escribiendo superbloque.\n");fclose(f);return 1;}
    fclose(f);
    printf("Disco virtual formateado: %s (%u MB, %u bloques de datos).\n",ruta,mb,sb.total_bloques_datos);
    printf("Inodos: %u de %u bytes; %u inodos por bloque.\n",VFS_NUM_INODOS,(unsigned)sizeof(Inodo),VFS_BLOQUE/(unsigned)sizeof(Inodo));
    return 0;
}
