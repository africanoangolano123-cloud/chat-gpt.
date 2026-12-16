/* BZS1 static weapon model loader for PSP. Models are optional: the
 * procedural weapon remains available whenever a file is missing. */
#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <pspgu.h>
#include <pspgum.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "weapon_models.h"

typedef struct { unsigned int first, count; int material; } BzMesh;
typedef struct { float u,v; unsigned int color; float x,y,z; } BzVertex;
typedef struct {
    BzMesh *meshes;
    BzVertex *vertices;
    unsigned int mesh_count, vertex_count;
    int ready;
} BzModel;
static BzModel models[5];

static unsigned int rd32(const unsigned char *p)
{
    return (unsigned int)p[0] | ((unsigned int)p[1]<<8) |
           ((unsigned int)p[2]<<16) | ((unsigned int)p[3]<<24);
}
static int load_one(int type, const char *path)
{
    SceUID fd;
    SceOff length;
    unsigned char head[20], *raw;
    unsigned int count, stride, nm, i, data_off;
    BzModel *m=&models[type];
    fd=sceIoOpen(path, PSP_O_RDONLY, 0);
    if(fd<0) return 0;
    length=sceIoLseek(fd,0,PSP_SEEK_END);
    if(length<20 || sceIoLseek(fd,0,PSP_SEEK_SET)<0 ||
       sceIoRead(fd,head,20)!=20) { sceIoClose(fd); return 0; }
    if(memcmp(head,"BZS1",4)!=0 || rd32(head+4)!=1) { sceIoClose(fd); return 0; }
    count=rd32(head+8); stride=rd32(head+12); nm=rd32(head+16);
    if(!count || count>250000 || !nm || nm>64 || stride!=32 ||
       20ULL+(unsigned long long)nm*12ULL+(unsigned long long)count*32ULL!=(unsigned long long)length) {
        sceIoClose(fd); return 0;
    }
    raw=(unsigned char*)malloc((size_t)length);
    if(!raw) { sceIoClose(fd); return 0; }
    if(sceIoLseek(fd,0,PSP_SEEK_SET)<0 || sceIoRead(fd,raw,(int)length)!=(int)length) {
        free(raw); sceIoClose(fd); return 0;
    }
    sceIoClose(fd);
    m->meshes=(BzMesh*)malloc(nm*sizeof(BzMesh));
    m->vertices=(BzVertex*)malloc(count*sizeof(BzVertex));
    if(!m->meshes || !m->vertices) { free(raw); free(m->meshes); free(m->vertices); memset(m,0,sizeof(*m)); return 0; }
    data_off=20;
    for(i=0;i<nm;i++) {
        m->meshes[i].first=rd32(raw+data_off);
        m->meshes[i].count=rd32(raw+data_off+4);
        m->meshes[i].material=(int)rd32(raw+data_off+8);
        if(m->meshes[i].count%3 || m->meshes[i].first+m->meshes[i].count>count) {
            free(raw); free(m->meshes); free(m->vertices); memset(m,0,sizeof(*m)); return 0;
        }
        data_off+=12;
    }
    /* Convert the packed BZS stream to the PSP GU vertex layout. */
    {
        float mn[3]={1e20f,1e20f,1e20f}, mx[3]={-1e20f,-1e20f,-1e20f};
        for(i=0;i<count;i++) {
            const unsigned char *p=raw+data_off+i*32;
            float x,y,z;
            memcpy(&x,p,4); memcpy(&y,p+4,4); memcpy(&z,p+8,4);
            if(!isfinite(x)||!isfinite(y)||!isfinite(z)) { free(raw); free(m->meshes); free(m->vertices); memset(m,0,sizeof(*m)); return 0; }
            if(x<mn[0])mn[0]=x; if(y<mn[1])mn[1]=y; if(z<mn[2])mn[2]=z;
            if(x>mx[0])mx[0]=x; if(y>mx[1])mx[1]=y; if(z>mx[2])mx[2]=z;
        }
        {
            float span=fmaxf(mx[0]-mn[0],fmaxf(mx[1]-mn[1],mx[2]-mn[2]));
            float scale=span>0.0001f ? 0.72f/span : 1.0f;
            float cx=(mn[0]+mx[0])*0.5f, cy=(mn[1]+mx[1])*0.5f, cz=(mn[2]+mx[2])*0.5f;
            for(i=0;i<count;i++) {
                const unsigned char *p=raw+data_off+i*32;
                float x,y,z,u,v;
                memcpy(&x,p,4); memcpy(&y,p+4,4); memcpy(&z,p+8,4);
                memcpy(&u,p+24,4); memcpy(&v,p+28,4);
                m->vertices[i].u=u; m->vertices[i].v=v;
                m->vertices[i].color=0xFFFFFFFF;
                m->vertices[i].x=(x-cx)*scale;
                m->vertices[i].y=(y-cy)*scale;
                m->vertices[i].z=(z-cz)*scale;
            }
        }
    }
    free(raw); m->mesh_count=nm; m->vertex_count=count; m->ready=1; return 1;
}
static void load_with_fallback(int type, const char *name)
{
    char relative[160];
    char absolute[192];
    /* PSP homebrew normally starts in its own game folder. */
    snprintf(relative, sizeof(relative), "models/weapons/%s", name);
    snprintf(absolute, sizeof(absolute), "ms0:/PSP/GAME/Arena/models/weapons/%s", name);
    if (!load_one(type, relative)) load_one(type, absolute);
}
void bz_weapons_init(void)
{
    load_with_fallback(1,"free_fire_scar_incubator_3d_model.bzs");
    load_with_fallback(2,"cobra_mp40_free_fire.bzs");
    load_with_fallback(3,"xm8level_max_free_fire_3d_model.bzs");
    load_with_fallback(4,"green_flame_draco_m1014_evo_gun_skin_free_fire.bzs");
}
int bz_weapon_draw(int type)
{
    unsigned int i;
    BzModel *m;
    if(type<1 || type>4 || !models[type].ready) return 0;
    m=&models[type];
    sceGuDisable(GU_TEXTURE_2D);
    sceGumPushMatrix();
    /* Keep the imported model compact in the character's hand. */
    sceGumTranslate(&(ScePspFVector3){0.0f,0.0f,0.12f});
    sceGumScale(&(ScePspFVector3){0.72f,0.72f,0.72f});
    for(i=0;i<m->mesh_count;i++) {
        BzMesh *part=&m->meshes[i];
        sceGumDrawArray(GU_TRIANGLES,
            GU_TEXTURE_32BITF|GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_3D,
            part->count,0,m->vertices+part->first);
    }
    sceGumPopMatrix();
    sceGuEnable(GU_TEXTURE_2D);
    return 1;
}
void bz_weapons_shutdown(void)
{
    int i;
    for(i=1;i<=4;i++) { free(models[i].meshes); free(models[i].vertices); memset(&models[i],0,sizeof(models[i])); }
}
