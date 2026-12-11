#include "vfs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void uso(const char *p) {
    fprintf(stderr,
      "Uso:\n"
      "  %s formatear <archivo_disco> <tamano_MB> [-f]\n"
      "  %s copiar [rv|vr] <archivo_disco> <archivo_origen> <archivo_destino>\n"
      "  %s borrar <archivo_disco> <nombre_archivo_virtual>\n"
      "  %s listar <archivo_disco>\n",p,p,p,p);
}
int main(int argc,char **argv) {
    if(argc<2){uso(argv[0]);return 1;}
    if(strcmp(argv[1],"formatear")==0) {
        if(argc<4 || argc>5){uso(argv[0]);return 1;}
        char *end=NULL; unsigned long n=strtoul(argv[3],&end,10);
        if(!end || *end || n==0 || n>UINT32_MAX){fprintf(stderr,"Tamaño MB inválido.\n");return 1;}
        int force=argc==5 && strcmp(argv[4],"-f")==0;
        if(argc==5 && !force){uso(argv[0]);return 1;}
        return vfs_formatear(argv[2],(uint32_t)n,force);
    }
    if(strcmp(argv[1],"copiar")==0) {
        if(argc!=6){uso(argv[0]);return 1;}
        return vfs_copiar(argv[2],argv[3],argv[4],argv[5]);
    }
    if(strcmp(argv[1],"borrar")==0) {
        if(argc!=4){uso(argv[0]);return 1;}
        return vfs_borrar(argv[2],argv[3]);
    }
    if(strcmp(argv[1],"listar")==0) {
        if(argc!=3){uso(argv[0]);return 1;}
        return vfs_listar(argv[2]);
    }
    uso(argv[0]); return 1;
}
