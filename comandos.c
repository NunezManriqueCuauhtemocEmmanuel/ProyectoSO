#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include "vfs.h"
#include "vfs_internal.h"
#include <stdlib.h>
#include <sys/types.h>
#include <string.h>
#include <inttypes.h>
#include <sys/stat.h>

static int cargar_disco(const char *ruta,FILE **f,Superbloque *sb) {
    *f=fopen(ruta,"r+b"); if(!*f){perror(ruta);return 0;}
    if(!leer_super(*f,sb)){fprintf(stderr,"El archivo no contiene un VFS válido.\n");fclose(*f);*f=NULL;return 0;}
    return 1;
}
static int buscar_slot_libre(FILE *f,const Superbloque *sb,uint32_t *slot) {
    for(uint32_t i=0;i<VFS_ENTRADAS_DIR;i++) {
        EntradaDirectorio e;
        off_t off=(off_t)sb->inicio_directorio*VFS_BLOQUE+(off_t)i*sizeof(e);
        if(fseeko(f,off,SEEK_SET)!=0 || fread(&e,sizeof(e),1,f)!=1) return 0;
        if(!e.nombre[0]) {*slot=i;return 1;}
    }
    return 0;
}
static uint32_t contar_bloques_indice(FILE *f,const Inodo *ino) {
    uint32_t n=0,a[256];
    if(ino->indirecto_simple) n++;
    if(ino->indirecto_doble) {
        n++;
        if(leer_bloque(f,ino->indirecto_doble,a)) for(unsigned i=0;i<256;i++) if(a[i]) n++;
    }
    return n;
}

int vfs_copiar(const char *modo,const char *disco,const char *origen,const char *destino) {
    if(strcmp(modo,"rv")!=0 && strcmp(modo,"vr")!=0) {fprintf(stderr,"Modo inválido: use rv o vr.\n");return 1;}
    FILE *vf=NULL; Superbloque sb;
    if(!cargar_disco(disco,&vf,&sb)) return 1;
    if(strcmp(modo,"rv")==0) {
        FILE *src=fopen(origen,"rb"); if(!src){perror(origen);fclose(vf);return 1;}
        if(strlen(destino)==0 || strlen(destino)>VFS_NOMBRE_MAX || strchr(destino,'/')) {fprintf(stderr,"El nombre virtual debe tener entre 1 y 27 caracteres y no contener '/'.\n");fclose(src);fclose(vf);return 1;}
        if(buscar_nombre(vf,&sb,destino,NULL,NULL)){fprintf(stderr,"Ya existe un archivo con ese nombre en el VFS.\n");fclose(src);fclose(vf);return 1;}
        uint32_t slot,ni;
        if(!buscar_slot_libre(vf,&sb,&slot) || !reservar_inodo(vf,&sb,&ni)){fprintf(stderr,"No hay entradas de directorio o nodos-i libres.\n");fclose(src);fclose(vf);return 1;}
        if(fseeko(src,0,SEEK_END)!=0){fprintf(stderr,"No se pudo medir el archivo origen.\n");fclose(src);liberar_inodo(vf,&sb,ni);fclose(vf);return 1;}
        off_t tam=ftello(src); if(tam<0 || (uint64_t)tam>UINT32_MAX){fprintf(stderr,"El archivo supera el límite de tamaño de 4 GiB.\n");fclose(src);liberar_inodo(vf,&sb,ni);fclose(vf);return 1;}
        uint32_t nd=(uint32_t)(((uint64_t)tam+VFS_BLOQUE-1)/VFS_BLOQUE);
        uint32_t indices=(nd>10u?1u:0u);
        if(nd>266u) indices += 1u + (nd-266u+255u)/256u;
        uint64_t requeridos=(uint64_t)nd+indices;
        if(nd>VFS_MAX_BLOQUES_ARCHIVO || requeridos>sb.bloques_libres){fprintf(stderr,"No hay espacio suficiente (incluyendo bloques de índices) o el archivo excede la capacidad de un inodo.\n");fclose(src);liberar_inodo(vf,&sb,ni);fclose(vf);return 1;}
        rewind(src);
        Inodo ino={0}; ino.estado=1; ino.tam_bytes=(uint32_t)tam; ino.fecha_creacion=(int64_t)time(NULL); inodo_set_bloques(&ino,0);
        unsigned char buf[VFS_BLOQUE]; int ok=1;
        for(uint32_t i=0;i<nd;i++) {
            memset(buf,0,sizeof(buf)); size_t por=(uint64_t)tam-(uint64_t)i*VFS_BLOQUE>VFS_BLOQUE?VFS_BLOQUE:(size_t)((uint64_t)tam-(uint64_t)i*VFS_BLOQUE);
            if(por && fread(buf,1,por,src)!=por){ok=0;break;}
            uint32_t fis;
            if(!obtener_bloque_logico(vf,&sb,&ino,i,1,&fis) || !escribir_bloque(vf,fis,buf)){ok=0;break;}
            inodo_set_bloques(&ino,i+1);
        }
        if(ok && !escribir_inodo(vf,&sb,ni,&ino)) ok=0;
        if(ok) {
            EntradaDirectorio e={0}; strncpy(e.nombre,destino,VFS_NOMBRE_MAX); e.numero_inodo=ni;
            if(!insertar_directorio(vf,&sb,slot,&e) || fflush(vf)!=0) ok=0;
        }
        if(!ok) {
            fprintf(stderr,"Error durante la copia; se intenta revertir la asignación.\n");
            liberar_todos_bloques(vf,&sb,&ino); liberar_inodo(vf,&sb,ni); limpiar_directorio(vf,&sb,slot);
        } else printf("Copiado al VFS: %s (%" PRIu64 " bytes, %u bloques de datos).\n",destino,(uint64_t)tam,nd);
        fclose(src); fclose(vf); return ok?0:1;
    } else {
        uint32_t slot; EntradaDirectorio e;
        if(!buscar_nombre(vf,&sb,origen,&slot,&e)){fprintf(stderr,"No existe '%s' en el VFS.\n",origen);fclose(vf);return 1;}
        Inodo ino; if(!leer_inodo(vf,&sb,e.numero_inodo,&ino) || !ino.estado){fprintf(stderr,"Entrada de directorio con inodo inválido.\n");fclose(vf);return 1;}
        FILE *dst=fopen(destino,"wb"); if(!dst){perror(destino);fclose(vf);return 1;}
        uint32_t nd=inodo_bloques(&ino); unsigned char buf[VFS_BLOQUE]; uint32_t restante=ino.tam_bytes; int ok=1;
        for(uint32_t i=0;i<nd;i++) {
            uint32_t fis; if(!obtener_bloque_logico(vf,&sb,&ino,i,0,&fis) || !leer_bloque(vf,fis,buf)){ok=0;break;}
            size_t n=restante>VFS_BLOQUE?VFS_BLOQUE:restante;
            if(n && fwrite(buf,1,n,dst)!=n){ok=0;break;} restante-=(uint32_t)n;
        }
        if(restante!=0) ok=0;
        if(fflush(dst)!=0) ok=0;
        fclose(dst); fclose(vf);
        if(!ok){fprintf(stderr,"Error al extraer el archivo; el destino puede estar incompleto.\n");return 1;}
        printf("Extraído del VFS: %s -> %s (%u bytes).\n",origen,destino,ino.tam_bytes); return 0;
    }
}

int vfs_borrar(const char *disco,const char *nombre) {
    FILE *f=NULL; Superbloque sb; if(!cargar_disco(disco,&f,&sb)) return 1;
    uint32_t slot; EntradaDirectorio e;
    if(!buscar_nombre(f,&sb,nombre,&slot,&e)){fprintf(stderr,"No existe '%s' en el VFS.\n",nombre);fclose(f);return 1;}
    Inodo ino; if(!leer_inodo(f,&sb,e.numero_inodo,&ino) || !ino.estado){fprintf(stderr,"Inodo inválido.\n");fclose(f);return 1;}
    if(!liberar_todos_bloques(f,&sb,&ino) || !limpiar_directorio(f,&sb,slot) || !liberar_inodo(f,&sb,e.numero_inodo) || fflush(f)!=0){fprintf(stderr,"Error al borrar el archivo.\n");fclose(f);return 1;}
    printf("Archivo eliminado: %s.\n",nombre); fclose(f); return 0;
}

int vfs_listar(const char *disco) {
    FILE *f=NULL; Superbloque sb; if(!cargar_disco(disco,&f,&sb)) return 1;
    printf("\n%-28s %7s %14s %10s %12s %s\n","Nombre","Nodo-i","Tamaño (B)","Datos","Índices","Fecha creación");
    printf("------------------------------------------------------------------------------------------------------\n");
    for(uint32_t i=0;i<VFS_ENTRADAS_DIR;i++) {
        EntradaDirectorio e; off_t off=(off_t)sb.inicio_directorio*VFS_BLOQUE+(off_t)i*sizeof(e);
        if(fseeko(f,off,SEEK_SET)!=0 || fread(&e,sizeof(e),1,f)!=1){fclose(f);return 1;}
        if(!e.nombre[0]) continue;
        Inodo ino; if(!leer_inodo(f,&sb,e.numero_inodo,&ino) || !ino.estado) continue;
        char fecha[32]="desconocida"; time_t t=(time_t)ino.fecha_creacion; struct tm *tmv=localtime(&t);
        if(tmv) strftime(fecha,sizeof(fecha),"%Y-%m-%d %H:%M:%S",tmv);
        printf("%-28s %7u %14u %10u %12u %s\n",e.nombre,e.numero_inodo,ino.tam_bytes,inodo_bloques(&ino),contar_bloques_indice(f,&ino),fecha);
    }
    printf("\nRecursos: inodos libres %u/%u | bloques de datos libres %u/%u\n",sb.inodos_libres,sb.total_inodos,sb.bloques_libres,sb.total_bloques_datos);
    printf("Espacio disponible: %" PRIu64 " bytes (%.2f KB)\n",(uint64_t)sb.bloques_libres*VFS_BLOQUE,(double)sb.bloques_libres*VFS_BLOQUE/1024.0);
    fclose(f); return 0;
}
