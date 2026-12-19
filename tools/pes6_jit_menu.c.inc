/* BEGIN PES6 C46 JIT setting. Absence preserves C44 legacy config. */
int wine_nx_config_file_bool(const char *legacy_path, int fallback);
static int fx_pes6_jit_read(const char *path) {
    char b[4];
    if(fx_read(path,b,sizeof(b))!=sizeof(b))return 0;
    if(!memcmp(b,"128\n",4))return 128;
    if(!memcmp(b,"500\n",4))return 500;
    return 0;
}
static int fx_pes6_jit_load(const char *root) {
    char p[768],old[800];int n,v;
    n=snprintf(p,sizeof(p),"%s/launcher/pes6_jit.txt",root);
    if(n<0||(size_t)n>=sizeof(p))return 0;
    if((v=fx_pes6_jit_read(p)))return v;
    n=snprintf(old,sizeof(old),"%s.old",p);
    if(n>=0&&(size_t)n<sizeof(old)&&(v=fx_pes6_jit_read(old)))return v;
    return 0;
}
static int fx_pes6_jit_save(const char *root,int jit) {
    char p[768],old[800],tmp[800];int n;
    if(jit!=128&&jit!=500)return 0;
    n=snprintf(p,sizeof(p),"%s/launcher/pes6_jit.txt",root);
    if(n<0||(size_t)n>=sizeof(p))return 0;
    snprintf(old,sizeof(old),"%s.old",p);snprintf(tmp,sizeof(tmp),"%s.new",p);
    if(!fx_mkdir_parents(p)||!fx_write(tmp,jit==128?"128\n":"500\n",4))return 0;
    if(fx_pes6_jit_read(p)){
        if(unlink(old)&&errno!=ENOENT)return 0;
        if(rename(p,old))return 0;
    }else if(unlink(p)&&errno!=ENOENT)return 0;
    if(rename(tmp,p)){rename(old,p);return 0;}
    unlink(old);return 1;
}
/* END PES6 C46 JIT setting. */
