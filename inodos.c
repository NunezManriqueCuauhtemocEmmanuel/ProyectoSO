#include "vfs.h"
#include "vfs_internal.h"
#include <string.h>

static int leer_indices(FILE *f,uint32_t b,uint32_t a[256]) {
    unsigned char buf[VFS_BLOQUE]; if(!leer_bloque(f,b,buf)) return 0; memcpy(a,buf,VFS_BLOQUE); return 1;
}
static int escribir_indices(FILE *f,uint32_t b,const uint32_t a[256]) {
    unsigned char buf[VFS_BLOQUE]; memcpy(buf,a,VFS_BLOQUE); return escribir_bloque(f,b,buf);
}
int obtener_bloque_logico(FILE *f,Superbloque *sb,Inodo *ino,uint32_t l,int crear,uint32_t *fisico) {
    if(l>=VFS_MAX_BLOQUES_ARCHIVO) return 0;
    uint32_t z[256];
    if(l<VFS_NUM_DIRECTOS) {
        if(!ino->directos[l] && crear) { if(!reservar_bloque(f,sb,&ino->directos[l])) return 0; }
        *fisico=ino->directos[l]; return *fisico!=0;
    }
    l-=VFS_NUM_DIRECTOS;
    if(l<256) {
        if(!ino->indirecto_simple && crear) { if(!reservar_bloque(f,sb,&ino->indirecto_simple)) return 0; memset(z,0,sizeof(z)); if(!escribir_indices(f,ino->indirecto_simple,z)) return 0; }
        if(!ino->indirecto_simple) return 0;
        if(!leer_indices(f,ino->indirecto_simple,z)) return 0;
        if(!z[l] && crear) { if(!reservar_bloque(f,sb,&z[l]) || !escribir_indices(f,ino->indirecto_simple,z)) return 0; }
        *fisico=z[l]; return *fisico!=0;
    }
    l-=256;
    uint32_t i1=l/256,i2=l%256;
    if(i1>=256) return 0;
    if(!ino->indirecto_doble && crear) { if(!reservar_bloque(f,sb,&ino->indirecto_doble)) return 0; memset(z,0,sizeof(z)); if(!escribir_indices(f,ino->indirecto_doble,z)) return 0; }
    if(!ino->indirecto_doble) return 0;
    uint32_t nivel1[256]; if(!leer_indices(f,ino->indirecto_doble,nivel1)) return 0;
    if(!nivel1[i1] && crear) { if(!reservar_bloque(f,sb,&nivel1[i1])) return 0; memset(z,0,sizeof(z)); if(!escribir_indices(f,nivel1[i1],z) || !escribir_indices(f,ino->indirecto_doble,nivel1)) return 0; }
    if(!nivel1[i1]) return 0;
    if(!leer_indices(f,nivel1[i1],z)) return 0;
    if(!z[i2] && crear) { if(!reservar_bloque(f,sb,&z[i2]) || !escribir_indices(f,nivel1[i1],z)) return 0; }
    *fisico=z[i2]; return *fisico!=0;
}

int liberar_todos_bloques(FILE *f,Superbloque *sb,Inodo *ino) {
    for(unsigned i=0;i<VFS_NUM_DIRECTOS;i++) if(ino->directos[i]) { if(!liberar_bloque(f,sb,ino->directos[i])) return 0; ino->directos[i]=0; }
    uint32_t a[256];
    if(ino->indirecto_simple) {
        if(!leer_indices(f,ino->indirecto_simple,a)) return 0;
        for(unsigned i=0;i<256;i++) if(a[i] && !liberar_bloque(f,sb,a[i])) return 0;
        if(!liberar_bloque(f,sb,ino->indirecto_simple)) return 0;
        ino->indirecto_simple=0;
    }
    if(ino->indirecto_doble) {
        if(!leer_indices(f,ino->indirecto_doble,a)) return 0;
        for(unsigned i=0;i<256;i++) if(a[i]) {
            uint32_t b[256]; if(!leer_indices(f,a[i],b)) return 0;
            for(unsigned j=0;j<256;j++) if(b[j] && !liberar_bloque(f,sb,b[j])) return 0;
            if(!liberar_bloque(f,sb,a[i])) return 0;
        }
        if(!liberar_bloque(f,sb,ino->indirecto_doble)) return 0;
        ino->indirecto_doble=0;
    }
    return escribir_super(f,sb);
}
