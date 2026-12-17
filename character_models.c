/* BZC1 static character meshes with lightweight PSP-side limb posing. */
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
static BzCharVertex *verts[4], *posed[4];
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
 posed[id]=(BzCharVertex*)malloc(n*sizeof(BzCharVertex));
 if(!verts[id]||!posed[id]) { free(raw); free(verts[id]); free(posed[id]); verts[id]=posed[id]=0; return 0; }
 for(i=0;i<n;i++) {
  float x,y,z; memcpy(&x,raw+i*12,4); memcpy(&y,raw+i*12+4,4); memcpy(&z,raw+i*12+8,4);
  if(!isfinite(x)||!isfinite(y)||!isfinite(z)) { free(raw); free(verts[id]); free(posed[id]); verts[id]=posed[id]=0; return 0; }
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
static void rotate_x_about(BzCharVertex *v,float px,float py,float pz,float cs,float sn) {
 float y=v->y-py,z=v->z-pz;
 v->y=py+y*cs-z*sn; v->z=pz+y*sn+z*cs;
}
static void rotate_y_about(BzCharVertex *v,float px,float py,float pz,float cs,float sn) {
 float x=v->x-px,z=v->z-pz;
 v->x=px+x*cs+z*sn; v->z=pz-x*sn+z*cs;
}
int bz_character_draw(int id,float phase,int pose,int punch,int punch_side) {
 unsigned int i;
 float walk=(phase!=0.0f)?sinf(phase):0.0f;
 float punch_power=punch>0?sinf((10-punch)*3.14159265f/10.0f):0.0f;
 float leg_cs[2],leg_sn[2],arm_cs[2],arm_sn[2];
 float head_a=sinf(phase*0.35f)*0.025f;
 float head_cs=cosf(head_a),head_sn=sinf(head_a);
 int side_index;
 if(id<0||id>3||!verts[id]||!posed[id]) return 0;
 for(side_index=0;side_index<2;side_index++) {
  float side=side_index?1.0f:-1.0f;
  float la=side*walk*0.30f+(pose==2?side*0.20f:0.0f);
  float aa=-side*walk*0.22f;
  if(punch>0 && ((punch_side&&side>0)||(!punch_side&&side<0)))
   aa-=punch_power*0.95f;
  leg_cs[side_index]=cosf(la); leg_sn[side_index]=sinf(la);
  arm_cs[side_index]=cosf(aa); arm_sn[side_index]=sinf(aa);
 }
 for(i=0;i<counts[id];i++) {
  BzCharVertex v=verts[id][i];
  /* Approximate articulated joints using normalized bind-pose regions.
     Legs swing in opposition; arms counter-swing and one arm extends on punch. */
  if(v.y<0.79f && v.y>0.08f) {
   float side=v.x>=0.0f?1.0f:-1.0f;
   int si=side>0.0f?1:0;
   rotate_x_about(&v,side*0.105f,0.82f,0.0f,leg_cs[si],leg_sn[si]);
  } else if(v.y>=0.90f && v.y<1.48f && fabsf(v.x)>0.13f) {
   float side=v.x>=0.0f?1.0f:-1.0f;
   int si=side>0.0f?1:0;
   float pulso=sinf(phase*1.7f+(side>0.0f?0.0f:1.2f))*0.045f;
   float pulso_soco=(punch>0 && ((punch_side&&side>0.0f)||(!punch_side&&side<0.0f)))?punch_power*0.18f:0.0f;
   rotate_x_about(&v,side*0.22f,1.42f,0.0f,arm_cs[si],arm_sn[si]);
   /* Cotovelo e pulso: antebraco acompanha a corrida e fecha a mao no soco. */
   if(v.y<1.20f)
    rotate_x_about(&v,side*0.25f,1.19f,0.0f,
                   cosf(pulso+pulso_soco),sinf(pulso+pulso_soco));
   if(v.y<1.02f)
    rotate_x_about(&v,side*0.25f,1.02f,0.0f,
                   cosf(-pulso*0.7f-pulso_soco*0.5f),sinf(-pulso*0.7f-pulso_soco*0.5f));
  } else if(v.y>=1.49f) {
   float cabeca=sinf(phase*0.8f)*0.018f;
   rotate_y_about(&v,0.0f,1.55f,0.0f,head_cs,head_sn);
   rotate_x_about(&v,0.0f,1.52f,0.0f,cosf(cabeca),sinf(cabeca));
  } else if(v.y<=0.08f && v.y>=-0.08f) {
   /* Tornozelos e pes: pequena inclinacao alternada ao caminhar e ao saltar. */
   float lado=v.x>=0.0f?1.0f:-1.0f;
   float pe=lado*walk*0.12f+(pose==2?lado*0.22f:0.0f);
   rotate_x_about(&v,lado*0.105f,0.10f,0.0f,cosf(pe),sinf(pe));
  }
  if(pose==1 && v.y<0.85f) v.y-=0.08f*(0.85f-v.y)/0.77f;
  posed[id][i]=v;
 }
 sceGuDisable(GU_TEXTURE_2D);
 sceGumDrawArray(GU_TRIANGLES,GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_3D,counts[id],0,posed[id]);
 sceGuEnable(GU_TEXTURE_2D);
 return 1;
}
void bz_characters_shutdown(void) {
 int i; for(i=0;i<4;i++){ free(verts[i]); free(posed[i]); verts[i]=posed[i]=0; counts[i]=0; }
}
