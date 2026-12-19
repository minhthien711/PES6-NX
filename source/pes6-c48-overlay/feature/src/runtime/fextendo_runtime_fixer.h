/* LGPL-2.1-or-later. Manual runtime repair. No guest/game paths or background I/O.
 * The catalog is compiled into the NRO, never supplied by the download. */
#ifndef FEXTENDO_RUNTIME_FIXER_H
#define FEXTENDO_RUNTIME_FIXER_H
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include "fextendo_runtime_api.h"
#ifdef __SWITCH__
#include <switch.h>
#else
#include <openssl/sha.h>
typedef SHA256_CTX Sha256Context;
static void sha256ContextCreate(Sha256Context *c){SHA256_Init(c);}
static void sha256ContextUpdate(Sha256Context *c,const void *p,size_t n){SHA256_Update(c,p,n);}
static void sha256ContextGetHash(Sha256Context *c,void *p){SHA256_Final(p,c);}
#endif
struct fxr_file {const char *path;uint64_t size;const char *hash;};
#ifdef FXR_TEST_DEFINE
FXR_TEST_DEFINE
#endif
#ifndef FXR_TEST_CATALOG
#include "fextendo_runtime_catalog.h"
#endif
typedef char fxr_catalog_capacity_check[FXR_COUNT<=sizeof(((struct fxr_job *)0)->flags)?1:-1];
static int fxr_error(struct fxr_job *j,const char *s){snprintf(j->error,sizeof(j->error),"%s",s);return 0;}
static int fxr_cancel(struct fxr_job *j){return j->cancelled&&j->cancelled();}
static void fxr_progress(struct fxr_job *j,int phase,uint64_t n,uint64_t total,const char *s){if(j->progress)j->progress(phase,n,total,s);}
static int fxr_path(char *out,size_t capacity,const char *root,const char *relative){
    int n=snprintf(out,capacity,"%s/%s",root,relative);return n>0&&(size_t)n<capacity;
}
/* Runtime verification must stay inside ordinary SD directories. */
static int fxr_parents(const char *path){
    char p[1024];struct stat st;size_t n=strlen(path);if(n>=sizeof(p))return 0;
    memcpy(p,path,n+1);
    for(char *s=p+1;*s;s++)if(*s=='/'){
        if(s[-1]==':')continue; /* libnx device root, e.g. sdmc:/ */
        *s=0;
        if(lstat(p,&st)){
            if(errno!=ENOENT)return 0;
        }else if(!S_ISDIR(st.st_mode))return 0;
        *s='/';
    }
    return 1;
}
static int fxr_exists(const char *p){struct stat st;if(lstat(p,&st))return errno==ENOENT?0:-1;return S_ISREG(st.st_mode)?1:-1;}
static void fxr_hex(const unsigned char hash[32],char text[65]){static const char h[]="0123456789abcdef";for(int i=0;i<32;i++){text[2*i]=h[hash[i]>>4];text[2*i+1]=h[hash[i]&15];}text[64]=0;}
static int fxr_matches(const char *p,uint64_t size,const char *expected,struct fxr_job *job){
    struct stat st;if(!fxr_parents(p)||lstat(p,&st)||!S_ISREG(st.st_mode)||(uint64_t)st.st_size!=size)return 0;
    FILE *f=fopen(p,"rb");if(!f)return 0;
    Sha256Context c;unsigned char buffer[32768],hash[32];char hex[65];size_t n;uint64_t read=0;int ok=1;
    sha256ContextCreate(&c);
    while((n=fread(buffer,1,sizeof(buffer),f))){
        read+=n;if(read>size||(job&&fxr_cancel(job))){ok=0;break;}
        sha256ContextUpdate(&c,buffer,n);
    }
    if(ferror(f)||read!=size)ok=0;
    fclose(f);sha256ContextGetHash(&c,hash);fxr_hex(hash,hex);return ok&&!strcmp(hex,expected);
}
static int fxr_check(struct fxr_job *j){
    char p[1024];j->changed=0;memset(j->flags,0,sizeof(j->flags));
    for(unsigned i=0;i<FXR_COUNT;i++){
        if(fxr_cancel(j))return fxr_error(j,"Check cancelled. Runtime unchanged.");
        fxr_progress(j,FXR_CHECK,i,FXR_COUNT,fxr_files[i].path);
        if(!fxr_path(p,sizeof(p),j->root,fxr_files[i].path)||!fxr_parents(p))return fxr_error(j,"A runtime path is not a directory. Check the SD card.");
        int exists=fxr_exists(p);if(exists<0)return fxr_error(j,"A runtime file cannot be read or is not a regular file.");
        if(!fxr_matches(p,fxr_files[i].size,fxr_files[i].hash,j)){j->flags[i]=exists?3:1;j->changed++;}
    }
    if(fxr_cancel(j))return fxr_error(j,"Check cancelled. Runtime unchanged.");
    fxr_progress(j,FXR_CHECK,FXR_COUNT,FXR_COUNT,"");return 1;
}
#endif
