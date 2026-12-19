/* SPDX-License-Identifier: LGPL-2.1-or-later. Read-only installation validation.
 * Game contents are never downloaded, repaired or hashed by the runtime fixer. */
#ifndef FEXTENDO_INSTALL_CHECK_H
#define FEXTENDO_INSTALL_CHECK_H
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#include <errno.h>

static int fx_install_path(char *out,size_t cap,const char *root,const char *name){
    int n=snprintf(out,cap,"%s/%s",root,name);return n>0&&(size_t)n<cap;
}
static int fx_install_directory(const char *p){
    struct stat st;return !lstat(p,&st)&&S_ISDIR(st.st_mode);
}
static int fx_install_file(const char *p){
    struct stat st;return !lstat(p,&st)&&S_ISREG(st.st_mode)&&st.st_size>0;
}
static int fx_install_error(char *out,size_t cap,const char *text){
    snprintf(out,cap,"Installation is not correct. %s",text);return 0;
}
static uint32_t fx_install_u32(const unsigned char *b){
    return (uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
}
/* Validate AFS directory entries, not multi-GB payloads. Sizes vary with
 * language and patches; only each entry's bounds within its own file matter.
 * Empty entries occur in the real game and need no backing payload. */
static int fx_install_archive(const char *path){
    struct stat st;unsigned char header[8],entries[4096];
    if(lstat(path,&st))return errno==ENOENT?0:-1;
    if(!S_ISREG(st.st_mode)||st.st_size<8)return -1;
    FILE *f=fopen(path,"rb");if(!f)return -1;
    int valid=0;
    if(fread(header,1,sizeof(header),f)==sizeof(header)&&!memcmp(header,"AFS",3)&&(header[3]==0||header[3]==3)){
        uint32_t remaining=fx_install_u32(header+4);
        uint64_t end=8+(uint64_t)remaining*8;
        /* Bound work even for a corrupt count. The reference game has at most
         * 17,323 entries in one archive; permit up to a million for mods. */
        valid=remaining>0&&remaining<=1048576&&end<=(uint64_t)st.st_size;
        while(valid&&remaining){
            unsigned count=remaining>512?512:remaining;
            if(fread(entries,8,count,f)!=count){valid=0;break;}
            for(unsigned i=0;i<count;i++){
                uint32_t offset=fx_install_u32(entries+i*8),size=fx_install_u32(entries+i*8+4);
                if(size&&(offset<end||(uint64_t)offset+size>(uint64_t)st.st_size)){valid=0;break;}
            }
            remaining-=count;
        }
    }
    fclose(f);return valid?1:-1;
}
static int fx_install_archive_error(char *error,size_t cap,const char *name,int result){
    char detail[512];
    snprintf(detail,sizeof(detail),result==0?"Missing dat/%s. Copy the complete dat folder.":
        "Unreadable or incomplete dat/%s. Recopy this file from the game.",name);
    return fx_install_error(error,cap,detail);
}
static int fx_install_game(const char *game,char *error,size_t cap){
    char path[1024];unsigned char dos[64],pe[26];struct stat st;
    error[0]=0;
    if(!fx_install_directory(game))return fx_install_error(error,cap,
        "Put the game in /switch/pes6-switch/drive_c/PES6.");
    if(!fx_install_path(path,sizeof(path),game,"pes6.exe")||!fx_install_file(path))
        return fx_install_error(error,cap,"Missing drive_c/PES6/pes6.exe. Copy the complete game folder.");
    FILE *f=fopen(path,"rb");int valid=0;
    if(f){
        if(!fstat(fileno(f),&st)&&fread(dos,1,sizeof(dos),f)==sizeof(dos)&&dos[0]=='M'&&dos[1]=='Z'){
            uint32_t at=fx_install_u32(dos+60);
            if(at>=sizeof(dos)&&(uint64_t)at+sizeof(pe)<=(uint64_t)st.st_size&&
               !fseek(f,(long)at,SEEK_SET)&&fread(pe,1,sizeof(pe),f)==sizeof(pe))
                valid=!memcmp(pe,"PE\0\0",4)&&pe[4]==0x4c&&pe[5]==1&&pe[24]==0x0b&&pe[25]==1;
        }
        fclose(f);
    }
    if(!valid)return fx_install_error(error,cap,"pes6.exe is unreadable or is not a valid 32-bit Windows executable.");
    char data[1024];
    if(!fx_install_path(data,sizeof(data),game,"dat")||!fx_install_directory(data))
        return fx_install_error(error,cap,"Missing or invalid drive_c/PES6/dat folder.");
    const char *const common[]={"0_sound.afs","0_text.afs"};
    for(unsigned i=0;i<sizeof(common)/sizeof(common[0]);i++){
        if(!fx_install_path(path,sizeof(path),data,common[i]))
            return fx_install_error(error,cap,"Game path is too long.");
        int result=fx_install_archive(path);
        if(result!=1)return fx_install_archive_error(error,cap,common[i],result);
    }
    DIR *dir=opendir(data);
    if(!dir)return fx_install_error(error,cap,"Cannot read the PES6 dat folder.");
    int languages[2]={0,0};
    char invalid[2][256]={{0},{0}};
    struct dirent *entry;
    while((entry=readdir(dir))){
        const char *name=entry->d_name;
        size_t n=strlen(name);
        unsigned char language=(unsigned char)name[0];
        if(n<10||!isalpha(language)||strcasecmp(name+n-4,".afs"))continue;
        int kind=!strncasecmp(name+1,"_sound",6)?0:!strncasecmp(name+1,"_text",5)?1:-1;
        if(kind<0||languages[kind])continue;
        size_t stem_end=kind==0?7:6;
        if(n-4!=stem_end&&name[stem_end]!='_')continue;
        if(!fx_install_path(path,sizeof(path),data,name))continue;
        if(fx_install_archive(path)==1)languages[kind]=1;
        else if(!invalid[kind][0])snprintf(invalid[kind],sizeof(invalid[kind]),"%s",name);
    }
    closedir(dir);
    for(unsigned i=0;i<2;i++){
        if(languages[i])continue;
        if(invalid[i][0])return fx_install_archive_error(error,cap,invalid[i],-1);
        return fx_install_error(error,cap,i==0?
            "Missing PES6 commentary archive (for example dat/e_sound.afs).":
            "Missing PES6 menu language archive (for example dat/e_text.afs).");
    }
    return 1;
}

static int fx_install_check(const char *root,char *error,size_t cap){
    char path[1024];struct stat st;
    error[0]=0;
    if(!fx_install_directory(root))return fx_install_error(error,cap,
        "Copy switch/pes6-switch to the SD root; avoid an extra nested switch folder.");
    if(!fx_install_path(path,sizeof(path),root,"drive_c")||!fx_install_directory(path))
        return fx_install_error(error,cap,"Put the drive_c folder directly inside /switch/pes6-switch.");
    if(!fx_install_path(path,sizeof(path),root,"drive_c/PES6"))return fx_install_error(error,cap,"Game path is too long.");
    if(!fx_install_game(path,error,cap))return 0;
    /* Missing runtime directories can be restored. A file/symlink in their
     * place is an installation error, never a destination for extraction. */
    static const char *const directories[]={"drive_c/windows","drive_c/windows/system32",
        "drive_c/windows/syswow64","share","launcher"};
    for(unsigned i=0;i<sizeof(directories)/sizeof(directories[0]);i++){
        if(!fx_install_path(path,sizeof(path),root,directories[i]))return 0;
        if(!lstat(path,&st)){if(!S_ISDIR(st.st_mode))return fx_install_error(error,cap,"A runtime folder is a file or link. Recopy the package with its folder structure.");}
        else if(errno!=ENOENT)return fx_install_error(error,cap,"A runtime folder cannot be read. Check the SD card.");
    }
    return 1;
}
#endif
