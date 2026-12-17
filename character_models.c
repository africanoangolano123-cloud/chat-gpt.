/* BZC1 static character mesh loader for PSP. */
#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <pspgu.h>
#include <pspgum.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "character_models.h"

typedef struct { unsigned int color; float x,y,z; } BzCharVertex;
static BzCharVertex *verts[4];
static unsigned int counts[4];
static unsigned int rd32c(const unsigned char *p) {
 return (unsigned int)p[0]|((unsigned int)p[1]<<8)|((unsigned int)p[2]<<16)|((unsigned int)p[3]<<24);
}
static int load_char(int id,const char *name) {
 char path[192]; SceUID fd; SceOff len; unsigned char head[8]; unsigned char *raw;
 unsigned int n,i; int got;
 snprintf(path,sizeof(path),"models/characters/%s",name);
 fd=sceIoOpen(path,PSP_O_RDONLY,0);
 if(fd<0) { snprintf(path,sizeof(path),"ms0:/PSP/GAME/Arena/models/characters/%s",name); fd=sceIoOpen(path,PSP_O_RDONLY,0); }
 if(fd<0) return 0;
 len=sceIoLseek(fd,0,PSP_SEEK_END);
 if(len<8 || sceIoLseek(fd,0,PSP_SEEK_SET)<0 || sceIoRead(fd,head,8)!=8) { sceIoClose(fd); return 0; }
 n=rd32c(head+4);
 if(memcmp(head,"BZC1",4)||!n||n>150000||len!=(SceOff)(8+n*12)) { sceIoClose(fd); return 0; }
 raw=(unsigned char*)malloc((size_t)(n*12));
 if(!raw) { sceIoClose(fd); return 0; }
 got=sceIoRead(fd,raw,(int)(n*12)); sceIoClose(fd);
 if(got!=(int)(n*12)) { free(raw); return 0; }
 verts[id]=(BzCharVertex*)malloc(n*sizeof(BzCharVertex));
 if(!verts[id]) { free(raw); return 0; }
 for(i=0;i<n;i++) {
  float x,y,z; memcpy(&x,raw+i*12,4); memcpy(&y,raw+i*12+4,4); memcpy(&z,raw+i*12+8,4);
  if(!isfinite(x)||!isfinite(y)||!isfinite(z)) { free(raw); free(verts[id]); verts[id]=0; return 0; }
  verts[id][i].color=0xFFFFFFFF; verts[id][i].x=x; verts[id][i].y=y; verts[id][i].z=z;
 }
 free(raw); counts[id]=n; return 1;
}
void bz_characters_init(void) {
 load_char(0,"inosuke_free_fire_original_rig.bzc");
 load_char(1,"nagi_free_fire_original_rig.bzc");
 load_char(2,"obito_free_fire_original_rig.bzc");
 load_char(3,"orochimaru_pose_figure.bzc");
}
int bz_character_draw(int id) {
 if(id<0||id>3||!verts[id]) return 0;
 sceGuDisable(GU_TEXTURE_2D);
 sceGumScale(&(ScePspFVector3){1.0f,1.0f,1.0f});
 sceGumDrawArray(GU_TRIANGLES,GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_3D,counts[id],0,verts[id]);
 sceGuEnable(GU_TEXTURE_2D);
 return 1;
}
void bz_characters_shutdown(void) {
 int i; for(i=0;i<4;i++){ free(verts[i]); verts[i]=0; counts[i]=0; }
}
