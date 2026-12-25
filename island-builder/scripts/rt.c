// small BVH ray caster. build: gcc -O3 -march=native -shared -fopenmp -o rt.dll rt.c
#include <stdlib.h>
#include <math.h>
#include <float.h>
#include <string.h>
#include <omp.h>
typedef struct {float mn[3],mx[3]; int l,n;} Node;   // n>0 leaf: first l count n ; n==0: children l,l+1
typedef struct {int nt; float*v; int*ix; Node*nd; int nn; unsigned char*two;} B;
static float*C_; static int cmpax; static float*V_;
static void bnd(B*b,int s,int e,float*mn,float*mx){for(int k=0;k<3;k++){mn[k]=FLT_MAX;mx[k]=-FLT_MAX;}for(int i=s;i<e;i++){float*t=b->v+9*(size_t)b->ix[i];for(int j=0;j<9;j++){int k=j%3;if(t[j]<mn[k])mn[k]=t[j];if(t[j]>mx[k])mx[k]=t[j];}}}
static float cen(B*b,int i,int k){float*t=b->v+9*(size_t)i;return (t[k]+t[k+3]+t[k+6]);}
static void rec(B*b,int ni,int s,int e){Node*n=&b->nd[ni];bnd(b,s,e,n->mn,n->mx);if(e-s<=4){n->l=s;n->n=e-s;return;}
 float mn[3]={FLT_MAX,FLT_MAX,FLT_MAX},mx[3]={-FLT_MAX,-FLT_MAX,-FLT_MAX};for(int i=s;i<e;i++)for(int k=0;k<3;k++){float c=cen(b,b->ix[i],k);if(c<mn[k])mn[k]=c;if(c>mx[k])mx[k]=c;}
 // binned SAH
 int bk=-1;float best=FLT_MAX,bs=0;for(int k=0;k<3;k++){if(mx[k]-mn[k]<1e-6)continue;enum{NB=12};int cnt[NB]={0};float bm[NB][3],bM[NB][3];for(int j=0;j<NB;j++)for(int a=0;a<3;a++){bm[j][a]=FLT_MAX;bM[j][a]=-FLT_MAX;}
  float sc=NB/(mx[k]-mn[k])*0.9999f;for(int i=s;i<e;i++){int j=(int)((cen(b,b->ix[i],k)-mn[k])*sc);cnt[j]++;float*t=b->v+9*(size_t)b->ix[i];for(int q=0;q<9;q++){int a=q%3;if(t[q]<bm[j][a])bm[j][a]=t[q];if(t[q]>bM[j][a])bM[j][a]=t[q];}}
  for(int c=1;c<NB;c++){float A[2]={0,0};int N[2]={0,0};for(int h=0;h<2;h++){float m[3]={FLT_MAX,FLT_MAX,FLT_MAX},M[3]={-FLT_MAX,-FLT_MAX,-FLT_MAX};for(int j=h?c:0;j<(h?NB:c);j++){if(!cnt[j])continue;N[h]+=cnt[j];for(int a=0;a<3;a++){if(bm[j][a]<m[a])m[a]=bm[j][a];if(bM[j][a]>M[a])M[a]=bM[j][a];}}
    if(N[h]){float x=M[0]-m[0],y=M[1]-m[1],z=M[2]-m[2];A[h]=x*y+y*z+z*x;}}
   if(!N[0]||!N[1])continue;float co=A[0]*N[0]+A[1]*N[1];if(co<best){best=co;bk=k;bs=mn[k]+c/sc;}}}
 int m;if(bk<0)m=(s+e)/2;else{int i=s,j=e;while(i<j){if(cen(b,b->ix[i],bk)<bs)i++;else{j--;int t=b->ix[i];b->ix[i]=b->ix[j];b->ix[j]=t;}}m=i;if(m==s||m==e)m=(s+e)/2;}
 int l=b->nn;b->nn+=2;n->l=l;n->n=0;rec(b,l,s,m);rec(b,l+1,m,e);}
__declspec(dllexport) void* rt_build(int nt,const float*v,const unsigned char*two){B*b=calloc(1,sizeof(B));b->nt=nt;b->v=malloc(36*(size_t)nt);memcpy(b->v,v,36*(size_t)nt);b->two=malloc(nt);memcpy(b->two,two,nt);b->ix=malloc(4*(size_t)nt);for(int i=0;i<nt;i++)b->ix[i]=i;b->nd=malloc(sizeof(Node)*(2*(size_t)nt+2));b->nn=1;rec(b,0,0,nt);return b;}
__declspec(dllexport) void rt_free(B*b){free(b->v);free(b->ix);free(b->nd);free(b->two);free(b);}
// cull: 0 hit everything, 1 only front faces (counter-clockwise seen from the eye) unless two. out: t (inf = miss), id, side(1 front,0 back)
__declspec(dllexport) void rt_cast(B*b,int nr,const float*o,const float*d,float tmax,int cull,float*ot,int*oi,unsigned char*os,int th){
#pragma omp parallel for num_threads(th) schedule(dynamic,256)
 for(int r=0;r<nr;r++){const float*O=o+3*(size_t)r,*D=d+3*(size_t)r;float inv[3];for(int k=0;k<3;k++)inv[k]=1.0f/(fabsf(D[k])<1e-12f?1e-12f:D[k]);float best=tmax;int bi=-1,bsd=0;int st[128],sp=0;st[sp++]=0;
  while(sp){Node*n=&b->nd[st[--sp]];float t0=0,t1=best;for(int k=0;k<3;k++){float a=(n->mn[k]-O[k])*inv[k],c=(n->mx[k]-O[k])*inv[k];if(a>c){float q=a;a=c;c=q;}if(a>t0)t0=a;if(c<t1)t1=c;}if(t0>t1*1.00001f+1e-6f)continue;
   if(n->n==0){int a=n->l,c=n->l+1;Node*A=&b->nd[a];float q=0;for(int k=0;k<3;k++)q+=((A->mn[k]+A->mx[k])-(b->nd[c].mn[k]+b->nd[c].mx[k]))*D[k];if(q<0){st[sp++]=c;st[sp++]=a;}else{st[sp++]=a;st[sp++]=c;}continue;}
   for(int i=n->l;i<n->l+n->n;i++){int id=b->ix[i];float*t=b->v+9*(size_t)id;double e1[3],e2[3],p[3],s[3],q[3];for(int k=0;k<3;k++){e1[k]=t[3+k]-t[k];e2[k]=t[6+k]-t[k];s[k]=O[k]-t[k];}
    p[0]=D[1]*e2[2]-D[2]*e2[1];p[1]=D[2]*e2[0]-D[0]*e2[2];p[2]=D[0]*e2[1]-D[1]*e2[0];double det=e1[0]*p[0]+e1[1]*p[1]+e1[2]*p[2];if(fabs(det)<1e-14)continue;int front=det>0;if(cull&&!front&&!b->two[id])continue;
    double iv=1/det,u=(s[0]*p[0]+s[1]*p[1]+s[2]*p[2])*iv;if(u<-1e-6||u>1+1e-6)continue;q[0]=s[1]*e1[2]-s[2]*e1[1];q[1]=s[2]*e1[0]-s[0]*e1[2];q[2]=s[0]*e1[1]-s[1]*e1[0];double v=(D[0]*q[0]+D[1]*q[1]+D[2]*q[2])*iv;if(v<-1e-6||u+v>1+1e-6)continue;double tt=(e2[0]*q[0]+e2[1]*q[1]+e2[2]*q[2])*iv;if(tt>1e-4&&tt<best){best=(float)tt;bi=id;bsd=front;}}}
  ot[r]=bi<0?INFINITY:best;oi[r]=bi;os[r]=(unsigned char)bsd;}}
