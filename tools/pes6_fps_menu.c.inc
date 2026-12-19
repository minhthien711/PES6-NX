/* BEGIN PES6 C43 FPS helpers (launcher preference and guest environment only). */
static int fx_pes6_fps_read(const char *path) {
    char b[3];
    if(fx_read(path,b,sizeof(b))!=sizeof(b))return 0;
    if(!memcmp(b,"30\n",3))return 30;
    if(!memcmp(b,"60\n",3))return 60;
    return 0;
}
static int fx_pes6_fps_load(const char *root) {
    char p[768],old[800];int v,n;
    n=snprintf(p,sizeof(p),"%s/launcher/pes6_fps.txt",root);
    if(n<0||(size_t)n>=sizeof(p))return 60;
    if((v=fx_pes6_fps_read(p)))return v;
    n=snprintf(old,sizeof(old),"%s.old",p);
    if(n>=0&&(size_t)n<sizeof(old)&&(v=fx_pes6_fps_read(old)))return v;
    return 60;
}
static int fx_pes6_fps_save(const char *root,int fps) {
    char p[768],old[800],tmp[800];int n;
    if(fps!=30&&fps!=60)return 0;
    n=snprintf(p,sizeof(p),"%s/launcher/pes6_fps.txt",root);
    if(n<0||(size_t)n>=sizeof(p))return 0;
    snprintf(old,sizeof(old),"%s.old",p);snprintf(tmp,sizeof(tmp),"%s.new",p);
    if(!fx_mkdir_parents(p)||!fx_write(tmp,fps==30?"30\n":"60\n",3))return 0;
    if(fx_pes6_fps_read(p)){
        if(unlink(old)&&errno!=ENOENT)return 0;
        if(rename(p,old))return 0;
    }else if(unlink(p)&&errno!=ENOENT)return 0;
    if(rename(tmp,p)){rename(old,p);return 0;}
    unlink(old);return 1;
}
/* Preserve all entries, including diagnostics, and the final double-NUL.
 * 60 is the original VSync/automatic mode, not a second hard limiter.
 * 30 is an experimental renderer cap, NOT a guest simulation clock change. */
static size_t fx_pes6_fps_environment(char *dest,size_t cap,const char *src,size_t bytes,int fps) {
    static const char fps30[]="DXVK_CONFIG=d3d9.maxFrameRate=30";
    static const char fps60[]="DXVK_CONFIG=d3d9.maxFrameRate=-1";
    const char *key=fps==30?fps30:fps60;
    size_t k=fps==30?sizeof(fps30):sizeof(fps60);
    if((fps!=30&&fps!=60)||bytes<2||bytes>cap||k>cap-bytes||src[bytes-1]||src[bytes-2])return 0;
    memcpy(dest,src,bytes-1);
    memcpy(dest+bytes-1,key,k);
    dest[bytes+k-1]=0;
    return bytes+k;
}
/* END PES6 C43 FPS helpers */
