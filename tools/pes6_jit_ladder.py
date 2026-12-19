"""C47: opt-in JIT ladder, patch only the verified C46 settings/runtime."""
import re

LADDER_VERSION='0.1.0-C47-JIT'

def replace_once(text,old,new):
    if text.count(old)!=1:
        raise ValueError(f'Unexpected C46 JIT ladder anchor: {old[:100]}')
    return text.replace(old,new,1)

def patch_jit_ladder(runtime,menu):
    r=replace_once
    runtime=r(runtime,'/* BEGIN PES6 C46 JIT setting. Absence preserves C44 legacy config. */','/* BEGIN PES6 C47 JIT setting. Absence preserves C44 legacy config. */')
    runtime=r(runtime,'/* END PES6 C46 JIT setting. */','/* END PES6 C47 JIT setting. */')
    runtime=r(runtime,'''    if(fx_read(path,b,sizeof(b))!=sizeof(b))return 0;
    if(!memcmp(b,"128\\n",4))return 128;
    if(!memcmp(b,"500\\n",4))return 500;''','''    size_t n=fx_read(path,b,sizeof(b));
    if(n==3&&!memcmp(b,"64\\n",3))return 64;
    if(n==3&&!memcmp(b,"96\\n",3))return 96;
    if(n==4&&!memcmp(b,"128\\n",4))return 128;
    if(n==4&&!memcmp(b,"500\\n",4))return 500;''')
    runtime=r(runtime,'    if(jit!=128&&jit!=500)return 0;', '''    const char *value=jit==64?"64\\n":jit==96?"96\\n":jit==128?"128\\n":jit==500?"500\\n":NULL;
    if(!value)return 0;''')
    runtime=r(runtime,'!fx_write(tmp,jit==128?"128\\n":"500\\n",4)', '!fx_write(tmp,value,strlen(value))')
    # Each environment is a byte-for-byte copy of 128 except its MAXINST string.
    match=re.search(r'static const char fex_jit_small_environment\[\] =\n.*?;\n',runtime,re.S)
    if not match or match.group().count('FEX_MAXINST=128')!=1:raise ValueError('Missing ordinary small JIT environment')
    base=match.group()
    runtime=r(runtime,base,base+'\n'+''.join(base.replace('fex_jit_small_environment',f'fex_jit_{value}_environment').replace('FEX_MAXINST=128',f'FEX_MAXINST={value}')+'\n' for value in (96,64)))
    start=runtime.index('        int jit = fx_pes6_jit_load(RUNTIME_DIR);',runtime.index('    /* C44: exact game only;'))
    end=runtime.index('\n    }\n    {\n        static char short_environment',start)
    old=runtime[start:end]
    if '[PES6-JIT-C46]' not in old or '[PES6-WARMUP-C44]' not in old:raise ValueError('Missing C46 launch block')
    runtime=r(runtime,old,'''        int jit = fx_pes6_jit_load(RUNTIME_DIR);
        int chosen = jit ? jit : wine_nx_config_file_bool(RUNTIME_DIR "/pes6_jit_small", 0) ? 128 : 0;
        /* Explicit preferences apply only to ordinary non-disk profiles. */
        if (environment == runtime_environment || environment == fex_jit_small_environment) {
            switch(chosen) {
            case 64: environment=fex_jit_64_environment; environment_bytes=sizeof(fex_jit_64_environment); break;
            case 96: environment=fex_jit_96_environment; environment_bytes=sizeof(fex_jit_96_environment); break;
            case 128: environment=fex_jit_small_environment; environment_bytes=sizeof(fex_jit_small_environment); break;
            case 500: environment=runtime_environment; environment_bytes=sizeof(runtime_environment); break;
            }
        }
        const char *actual=environment==fex_jit_64_environment?"64":environment==fex_jit_96_environment?"96":
                           environment==fex_jit_small_environment?"128":environment==runtime_environment?"500":"developer-profile";
        log_line("[PES6-JIT-C47] preference=%d source=%s actual=%s",jit,jit?"launcher":"legacy/default",actual);
        log_line("[PES6-WARMUP-C44] requested_small=%d selected=%s; only MAXINST changes in baseline",
                 chosen==64||chosen==96||chosen==128,actual);''')
    runtime=r(runtime,'#define FX_APP_VERSION "0.1.0-C46-JIT"',f'#define FX_APP_VERSION "{LADDER_VERSION}"')
    runtime=r(runtime,'#define FX_RELEASE "v0.1.0-C46-JIT"',f'#define FX_RELEASE "v{LADDER_VERSION}"')
    menu=r(menu,'FX_KEYBOARD_HOLD_CHOICES,2};','FX_KEYBOARD_HOLD_CHOICES,4};')
    menu=r(menu,'static const char *fx_settings_label(const struct fx_view *v,int row) {','''static int fx_jit_row(int jit) {return jit==64?3:jit==96?2:jit==128?1:0;}
static int fx_jit_value(int row) {static const int values[]={500,128,96,64};return row>=0&&row<4?values[row]:0;}
static const char *fx_jit_label(int row) {static const char *const labels[]={"500 (Default)","128 (Trial)","96 (Trial)","64 (Trial)"};return row>=0&&row<4?labels[row]:"";}
static const char *fx_settings_label(const struct fx_view *v,int row) {''')
    menu=r(menu,'case FX_SETTINGS_JIT:return row?"128 (Trial)":"500 (Default)";','case FX_SETTINGS_JIT:return fx_jit_label(row);')
    menu=r(menu,'v->jit==128?"128 (Trial)":"500 (Default)";','fx_jit_label(fx_jit_row(v->jit));')
    menu=r(menu,'case FX_SETTINGS_JIT:return row?"Shorter blocks; experimental, compare performance":"Original C44/C45 block size";','case FX_SETTINGS_JIT:return row==0?"Original block size":row==1?"Previous device-tested trial":row==2?"Smaller blocks; experimental":"Smallest blocks; experimental";')
    menu=r(menu,'case FX_SETTINGS_JIT:return (v->jit==128)==row;','case FX_SETTINGS_JIT:return fx_jit_row(v->jit)==row;')
    menu=r(menu,'fx_settings_enter(v,FX_SETTINGS_JIT,v->jit==128);','fx_settings_enter(v,FX_SETTINGS_JIT,fx_jit_row(v->jit));')
    menu=r(menu,'int jit=row?128:500;if(!fx_pes6_jit_save(root,jit))','int jit=fx_jit_value(row);if(!fx_pes6_jit_save(root,jit))')
    return runtime,menu
