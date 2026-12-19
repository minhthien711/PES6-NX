"""Stage the initial PES6 launcher source overlay for FEXTendo v0.4.2."""

import argparse
import hashlib
import json
from pathlib import Path
import sys
import tempfile

if __package__:
    from .pes6_nro import VERSION
    from .pes6_preflight import GAME_EXE, GUEST_CWD, NRO_NAME, SD_ROOT
    from .pes6_runtime import catalog_identity, render_catalog, runtime_inventory
else:
    from pes6_nro import VERSION
    from pes6_preflight import GAME_EXE, GUEST_CWD, NRO_NAME, SD_ROOT
    from pes6_runtime import catalog_identity, render_catalog, runtime_inventory


RUNTIME = 'native-source/wine-nx-probe/source/runtime.c'
CMAKE = 'native-source/wine-nx-probe/CMakeLists.txt'
HORIZON = 'native-source/dlls/ntdll/unix/horizon.c'
FEATURE = 'feature/src/runtime/'
PRODUCER_RUNTIME_ROOT = '/home/blekjek/pes13-build/production-input-fix/approved/source/src/runtime'
PRODUCER_FEATURE_ROOT = '/home/blekjek/pes13-original-v042-fastest-default/feature/src/runtime'
INPUT_HASHES = {
    RUNTIME: '07848db4d09e531454d32274f45f66cb3ca2677bdd9e1b54710d292efb8e874d',
    CMAKE: 'a757f850b3b8f81eb553e31eaa8d23d95f20566172cbbb00572b95419e334dd5',
    HORIZON: '626e076c12950cf0c22e0fcc5fe04a4a23482a408111df96dd78fb0dcfbe40e8',
    FEATURE + 'fextendo_install_check.h': '0d66bd13a80188adcbfff8d98702f85da2bce46892355e7fae7b68bee421e76c',
    FEATURE + 'fextendo_runtime_fixer.h': '7d916d4300ec3f95d0c53f3e09ffec0e9108e0dc0d3b2cce19682ada2fa81fa5',
    FEATURE + 'fextendo_runtime_module.c': '3ee15d9b9f43d250e76c8cb2e44a5ee7bc9bc0ff2cb9b2bee280bbdc03652ea5',
    FEATURE + 'fextendo_startup_cache.h': 'eb89acb6f4949cc5e1bb44d4c77794e3497ba9651ef079fdda817e6224062d1d',
    FEATURE + 'fextendo_startup_check.h': 'd3b50cc4b37f75af0d1dff804d7cf91aa3302ce3411276ec1060fa15377fa78a',
    FEATURE + 'fextendo_startup_switch.h': '11451b96c50be32d14fd8b2a8165b021de94db81ab962e44ca710808e358f072',
    FEATURE + 'fextendo_settings.h': '9ad841753baea98dcb3cf209605c39b61eba8e849d0456b9e7f78a38b0129213',
}
SUPPORT_HASHES = {
    'fex_short_trace.h': '6663390e0de7364c2d02b3f343d745b495b9222e00d63668682a11bb3e37b389',
    'fex_yield_runtime.h': 'cd8cf0de2c8dfa48e648b58b49d71db322a00385ca08f9c1b47438ffb9e21a06',
    'fex_jit_log_queue.h': '6e65beec47c52d4fef683678127893697656b0a6212d14b41feb3f7ea9ce6cb6',
    'pes13_config.h': '0b2400f1f4877cd8e9f33e090f14db768710f19d5436493dfd4eab76a3544396',
}


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f'Unexpected v0.4.2 source anchor: {old.splitlines()[0]}')
    return text.replace(old, new, 1)


def remove_between(text, start, end):
    first = text.index(start)
    return text[:first] + text[text.index(end, first + len(start)):]


def validate_install(text):
    text = text.replace('switch/pes13-fex', str(SD_ROOT).lstrip('/'))
    text = text.replace('drive_c/PES13', f'drive_c/{GUEST_CWD.name}')
    text = text.replace('pes2013.exe', GAME_EXE)
    text = replace_once(text, '!memcmp(header,"AFS\\0",4)',
                        '!memcmp(header,"AFS",3)&&(header[3]==0||header[3]==3)')
    start = text.index('    char img[1024];')
    end = text.index('\nstatic int fx_install_check', start)
    return text[:start] + '''    char data[1024];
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
''' + text[end:]


def patch_install(text):
    text = validate_install(text).replace(' img/%s', ' dat/%s').replace('complete img folder', 'complete dat folder')
    start = text.index('static int fx_install_locale_name')
    end = text.index('static int fx_install_game', start)
    return text[:start] + text[end:]


def patch_runtime(text):
    for name in SUPPORT_HASHES:
        original = f'#include "{PRODUCER_RUNTIME_ROOT}/{name}"'
        text = replace_once(text, original, f'#include "{name}"')
    text = text.replace('/switch/pes13-fex', str(SD_ROOT))
    # Match upstream FEXTendo v0.4.2 fastest default when neither an INI key nor a legacy flag exists.
    text = replace_once(text, 'wine_nx_config_file_bool(RUNTIME_DIR "/fex-fastest.txt", 1)',
                        'wine_nx_config_file_bool(RUNTIME_DIR "/fex-fastest.txt", 1)')
    text = text.replace('/PES13/pes2013.exe', f'/{GUEST_CWD.name}/{GAME_EXE}')
    text = text.replace('/PES13/pes2013.keys.txt', f'/{GUEST_CWD.name}/pes6.keys.txt')
    text = text.replace(r'C:\\PES13\\dxvk.conf', r'C:\\PES6\\dxvk.conf')
    text = text.replace('"PES13"', '"PES6"').replace('Starting PES13', 'Starting PES6')
    text = text.replace('PES13 exited', 'PES6 exited').replace('PES13 was not found', 'PES6 was not found')
    text = text.replace('PES13 could not start', 'PES6 could not start')
    text = replace_once(text, '#define FX_APP_VERSION "0.4.2"', f'#define FX_APP_VERSION "{VERSION}"')
    text = replace_once(text, '#define FX_RELEASE "v0.4.2"', f'#define FX_RELEASE "v{VERSION}"')
    text = text.replace('the updated PES13-FEXTendo HOME tile. The legacy 32-bit no-alias tile supports Medium/Low.',
                        'the Pro Evolution Soccer 6 HOME tile.')
    text = replace_once(text, '"pes13-fextendo-production-no-log-v1"', '"pes6-switch-wine-d3d8-alpha"')
    start = text.index('    if(!fx_renderer_recover(RUNTIME_DIR)||!fx_recover(RUNTIME_DIR)){')
    end = text.index('    fx_keyboard_options=fx_keyboard_options_load(RUNTIME_DIR);', start)
    text = text[:start] + '''    fx_ui_view.selected=fx_pes6_preset_load(RUNTIME_DIR);
    fx_ui_view.renderer=0;
    fx_ui_view.boot_patch=fx_boot_patch_active;
''' + text[end:]
    text = replace_once(text, 'fx_preset_names[v->selected],v->boot_patch?',
                        'fx_preset_names[v->selected],v->boot_patch?')
    start = text.index('        log_line("[STARTUP] verifying renderer files...");')
    end = text.index('        if(__atomic_load_n(&fx_ui_command', start)
    text = text[:start] + '        int ready=fx_boot_launch_ready;\n' + text[end:]
    text = replace_once(text,
        'if(ready){log_line("[FEXTENDO-RENDERER] selected=%s verified=1",fx_renderer_ids[renderer]);break;}',
        'if(ready){log_line("[PES6-SWITCH] using the Wine renderer control");break;}')
    text = replace_once(text, 'Could not prepare the renderer. Copy both renderer folders and check SD space.',
                        'PES6 cannot start in this boot memory mode.')
    text = replace_once(text,
        'fx_launch_debug_log("[STARTUP] preset=%s renderer=%s",fx_preset_names[selected],fx_renderer_names[renderer]);',
        'fx_launch_debug_log("[STARTUP] renderer control=Wine D3D8; runtime DLL load not yet observed");')
    text = replace_once(text, '        int renderer=fx_ui_view.renderer,selected=fx_ui_view.selected;\n#ifdef FX_SCREEN_DEBUG',
                        '#ifdef FX_SCREEN_DEBUG\n        int renderer=fx_ui_view.renderer,selected=fx_ui_view.selected;')
    start = text.index('    log_line("[FEXTENDO] launch requested; canonical settings=')
    end = text.index('\n', start)
    text = text[:start] + '    log_line("[PES6-SWITCH] launch requested; the game supplies its settings");' + text[end:]
    text = text.replace('400000-1c9a000', '400000-5600000')
    text = replace_once(text, 'runtime_d3d9_dxvk = settings.dxvk;', 'runtime_d3d9_dxvk = 1;')
    text = replace_once(text, 'settings.dxvk ? "DXVK from C:\\\\dxvk" : "Wine"', '"DXVK/Wine (PES6)"')
    text = replace_once(text, '#include "pes13_graphics.h"\n', '')
    text = replace_once(text, '    else environment = pes13_graphics_environment(target, &environment_bytes);',
        '    else { environment = runtime_environment; environment_bytes = sizeof(runtime_environment); }')
    text = replace_once(text, '    wine_nx_pes13_registry_enabled = !guest_tests;\n'
                        '    log_line( "[PES13-REG] installation metadata %s", wine_nx_pes13_registry_enabled ? "enabled" : "disabled" );',
                        '    wine_nx_pes13_registry_enabled = !guest_tests;\n'
                        '    log_line("[PES6-REG] installation metadata %s", wine_nx_pes13_registry_enabled ? "enabled" : "disabled");')
    text = remove_between(text, 'static const char *const fx_preset_ids[4]', 'static uint32_t fx_u32(')
    text = remove_between(text, 'static uint16_t fx_crc(', 'static size_t fx_read(')
    text = remove_between(text, '/* A small journal makes an interrupted multi-file update',
                          'static int fx_menu_sound(')
    text = remove_between(text, 'static int fx_apply_preset(', '#endif\n')
    text = remove_between(text, '/* LGPL-2.1-or-later. Renderer files are installed',
                          '/* LGPL-2.1-or-later. Software UI,')
    text = replace_once(text, 'static uint32_t fx_u32(', '''static const char *const fx_preset_names[6] = {
    "720p Low","720p Medium","720p High",
    "1080p Low","1080p Medium","1080p High"
};
static const char *const fx_preset_details[6] = {
    "1280 x 720  /  Low quality","1280 x 720  /  Medium quality","1280 x 720  /  High quality",
    "1920 x 1080  /  Low quality","1920 x 1080  /  Medium quality","1920 x 1080  /  High quality"
};
static int fx_pes6_preset_load(const char *root) {
    char p[512];
    if(snprintf(p,sizeof(p),"%s/launcher/pes6_preset.txt",root)<(int)sizeof(p)){
        FILE *f=fopen(p,"rb");
        if(f){int v=2;if(fscanf(f,"%d",&v)==1&&v>=0&&v<6){fclose(f);return v;}fclose(f);}
    }
    return 2;
}
static int fx_apply_preset(const char *root,int selected) {
    static const uint16_t widths[6]={1280,1280,1280,1920,1920,1920};
    static const uint16_t heights[6]={720,720,720,1080,1080,1080};
    static const uint8_t quals[6]={0,1,2,0,1,2};
    static const uint8_t def_hdr[48]={
        0x03,0x00,0x00,0x00,0x00,0x05,0xd0,0x02,0x01,0x0a,0x02,0x00,0x01,0x00,0x00,0x00,
        0x61,0x2b,0x1d,0x6f,0xa0,0xd5,0xcf,0x11,0xbf,0xc7,0x44,0x45,0x53,0x54,0x00,0x00,
        0x3b,0xff,0xff,0x39,0xc8,0xcd,0xd0,0xcb,0x2c,0x2e,0x10,0x12,0x11,0x20,0x2d,0x1e
    };
    uint8_t buf[420];
    char paths[3][512], preset_path[512];
    int loaded=0;
    if(selected<0||selected>=6)return 0;
    if(snprintf(paths[0],sizeof(paths[0]),"%s/drive_c/users/steamuser/Documents/KONAMI/Pro Evolution Soccer 6/settings.dat",root)>=(int)sizeof(paths[0]))return 0;
    if(snprintf(paths[1],sizeof(paths[1]),"%s/drive_c/KONAMI/Pro Evolution Soccer 6/settings.dat",root)>=(int)sizeof(paths[1]))return 0;
    if(snprintf(paths[2],sizeof(paths[2]),"%s/drive_c/PES6/settings.dat",root)>=(int)sizeof(paths[2]))return 0;
    memset(buf,0,sizeof(buf));
    for(int i=0;i<3&&!loaded;i++){
        FILE *f=fopen(paths[i],"rb");
        if(f){if(fread(buf,1,sizeof(buf),f)==sizeof(buf))loaded=1;fclose(f);}
    }
    if(!loaded){
        memcpy(buf,def_hdr,sizeof(def_hdr));
        memset(buf+48,0xff,8);
        memset(buf+76,0xff,24);
        memset(buf+120,0xff,8);
    }
    buf[0]=0x03;buf[1]=0x00;
    buf[4]=(uint8_t)(widths[selected]&0xff);buf[5]=(uint8_t)(widths[selected]>>8);
    buf[6]=(uint8_t)(heights[selected]&0xff);buf[7]=(uint8_t)(heights[selected]>>8);
    buf[8]=0x01;
    buf[10]=quals[selected];
    uint32_t sum=0;
    for(size_t i=4;i<sizeof(buf);i++)sum+=buf[i];
    buf[2]=(uint8_t)(sum&0xff);buf[3]=(uint8_t)((sum>>8)&0xff);
    {
        char d[512];
        if(snprintf(d,sizeof(d),"%s/drive_c/KONAMI",root)<(int)sizeof(d))mkdir(d,0777);
        if(snprintf(d,sizeof(d),"%s/drive_c/KONAMI/Pro Evolution Soccer 6",root)<(int)sizeof(d))mkdir(d,0777);
        if(snprintf(d,sizeof(d),"%s/drive_c/users",root)<(int)sizeof(d))mkdir(d,0777);
        if(snprintf(d,sizeof(d),"%s/drive_c/users/steamuser",root)<(int)sizeof(d))mkdir(d,0777);
        if(snprintf(d,sizeof(d),"%s/drive_c/users/steamuser/Documents",root)<(int)sizeof(d))mkdir(d,0777);
        if(snprintf(d,sizeof(d),"%s/drive_c/users/steamuser/Documents/KONAMI",root)<(int)sizeof(d))mkdir(d,0777);
        if(snprintf(d,sizeof(d),"%s/drive_c/users/steamuser/Documents/KONAMI/Pro Evolution Soccer 6",root)<(int)sizeof(d))mkdir(d,0777);
    }
    int wrote=0;
    for(int i=0;i<3;i++){
        FILE *f=fopen(paths[i],"wb");
        if(f){if(fwrite(buf,1,sizeof(buf),f)==sizeof(buf))wrote++;fclose(f);}
    }
    if(snprintf(preset_path,sizeof(preset_path),"%s/launcher/pes6_preset.txt",root)<(int)sizeof(preset_path)){
        FILE *f=fopen(preset_path,"wb");
        if(f){fprintf(f,"%d\\n",selected);fclose(f);}
    }
    return wrote>0;
}
static uint32_t fx_u32(''')
    text = replace_once(text,
                        '        if(ticks%5==0)fx_debug_file_tick();',
                        '        if(ticks%5==0)fx_debug_file_tick();\n'
                        '        if(wine_nx_launch_debug_active()&&ticks%25==0){\n'
                        '            wine_nx_thread_report();\n'
                        '            fx_debug_file_tick();\n'
                        '        }')
    text = text.replace(
        '    "SystemDrive=C:\\0"\n',
        '    "SystemDrive=C:\\0"\n'
        '    "USERPROFILE=C:\\\\users\\\\steamuser\\0"\n'
        '    "USERNAME=steamuser\\0"\n'
        '    "HOMEDRIVE=C:\\0"\n'
        '    "HOMEPATH=\\\\users\\\\steamuser\\0"\n'
    )
    text = replace_once(text,
                        '    log_line("[PES6-SWITCH] launch requested; the game supplies its settings");',
                        '    {\n'
                        '        static const char *const save_dirs[] = {\n'
                        '            "/drive_c/KONAMI",\n'
                        '            "/drive_c/KONAMI/Pro Evolution Soccer 6",\n'
                        '            "/drive_c/KONAMI/Pro Evolution Soccer 6/save",\n'
                        '            "/drive_c/KONAMI/Pro Evolution Soccer 6/save/folder1",\n'
                        '            "/drive_c/PES6/KONAMI",\n'
                        '            "/drive_c/PES6/KONAMI/Pro Evolution Soccer 6",\n'
                        '            "/drive_c/PES6/KONAMI/Pro Evolution Soccer 6/save",\n'
                        '            "/drive_c/PES6/KONAMI/Pro Evolution Soccer 6/save/folder1",\n'
                        '            "/drive_c/users",\n'
                        '            "/drive_c/users/steamuser",\n'
                        '            "/drive_c/users/steamuser/Documents",\n'
                        '            "/drive_c/users/steamuser/Documents/KONAMI",\n'
                        '            "/drive_c/users/steamuser/Documents/KONAMI/Pro Evolution Soccer 6",\n'
                        '            "/drive_c/users/steamuser/Documents/KONAMI/Pro Evolution Soccer 6/save",\n'
                        '            "/drive_c/users/steamuser/Documents/KONAMI/Pro Evolution Soccer 6/save/folder1"\n'
                        '        };\n'
                        '        char dirp[512];\n'
                        '        for (unsigned si = 0; si < sizeof(save_dirs)/sizeof(save_dirs[0]); ++si) {\n'
                        '            if (snprintf(dirp, sizeof(dirp), "%s%s", RUNTIME_DIR, save_dirs[si]) < (int)sizeof(dirp))\n'
                        '                mkdir(dirp, 0777);\n'
                        '        }\n'
                        '        if (snprintf(dirp, sizeof(dirp), "%s/mesa-cache", RUNTIME_DIR) < (int)sizeof(dirp)) {\n'
                        '            mkdir(dirp, 0777);\n'
                        '            setenv("MESA_SHADER_CACHE_DIR", dirp, 1);\n'
                        '            setenv("MESA_SHADER_CACHE_DISABLE", "false", 1);\n'
                        '            setenv("MESA_SHADER_CACHE_MAX_SIZE", "256M", 1);\n'
                        '            log_line("[MESA-CACHE] dir=%s enabled=1 max=256M", dirp);\n'
                        '        }\n'
                        '    }\n'
                        '    log_line("[PES6-SWITCH] launch requested; the game supplies its settings");')
    return text


def patch_settings(text):
    # Keep Graphics preset (6 PES6 presets: 720p/1080p x Low/Medium/High); hide Renderer row (row 1).
    text = replace_once(text, 'counts[FX_SETTINGS_PAGES]={7,4,2,3,',
                        'counts[FX_SETTINGS_PAGES]={6,6,2,3,')
    for page, old_row, new_row in (('KEYBOARD', 2, 1), ('AUDIO', 3, 2), ('MAINTENANCE', 6, 5)):
        text = replace_once(text, f'case FX_SETTINGS_{page}:fx_settings_enter(v,FX_SETTINGS_ROOT,{old_row});',
                            f'case FX_SETTINGS_{page}:fx_settings_enter(v,FX_SETTINGS_ROOT,{new_row});')
    for fn in ('label', 'detail', 'toggle', 'group'):
        marker = f'fx_settings_{fn}(const struct fx_view *v,int row) {{\n'
        text = replace_once(text, marker, marker + '    if(v->settings_page==FX_SETTINGS_ROOT&&row>=1)row+=1;\n')
    anchor = '    if(row<0||row>=fx_settings_rows(page))return 0;\n'
    text = replace_once(text, anchor, anchor + '    if(page==FX_SETTINGS_ROOT&&row>=1)row+=1;\n'
                        '    if(page==FX_SETTINGS_RENDERER)return 0;\n')
    text = '\n'.join(line for line in text.split('\n') if not line.lstrip().startswith('case FX_SETTINGS_RENDERER:'))
    text = replace_once(text, 'case FX_SETTINGS_GRAPHICS:return row==3&&!v->boot_patch?"LOCKED  /  Boot FEXTendo Patch with the updated HOME tile":fx_preset_details[row];',
                        'case FX_SETTINGS_GRAPHICS:return fx_preset_details[row];')
    text = replace_once(text, '    if(page==FX_SETTINGS_GRAPHICS){if(row==3&&!v->boot_patch)return 0;if(!fx_apply_preset(root,row))return 0;v->selected=row;}',
                        '    if(page==FX_SETTINGS_GRAPHICS){if(!fx_apply_preset(root,row))return 0;v->selected=row;}')
    text = replace_once(text, '        return row==0?fx_preset_names[v->selected]:row==1?fx_renderer_names[v->renderer]:\n'
                        '            row==2?', '        return row==0?fx_preset_names[v->selected]:\n'
                        '            row==2?')
    text = replace_once(text, '    else if(page==FX_SETTINGS_RENDERER){if(!fx_renderer_save(root,row))return 0;v->renderer=row;}\n', '')
    return text


def patch_startup(text):
    start = text.index('    if(!fx_runtime_recover(job)')
    end = text.index('\nstatic int fx_high_allowed', start)
    return text[:start] + '''    if(!fx_runtime_check(job))return 0;
    if(!job->changed)return 1;
    snprintf(job->error,sizeof(job->error),"Runtime files are missing or changed. Recopy the verified PES6-Switch runtime.");
    return 0;
}
''' + text[end:]


def patch_offline_checker(text):
    text = text.replace('#include <minizip/unzip.h>\n', '')
    text = remove_between(text, '#ifndef FXR_SYNC', 'typedef char fxr_catalog_capacity_check')
    text = remove_between(text, 'static int fxr_slot(', '/* Parents may be created')
    text = replace_once(text, '/* Parents may be created, but a symlink or non-directory must never redirect writes. */\n'
                        'static int fxr_parents(const char *path,int create){',
                        '/* Runtime verification must stay inside ordinary SD directories. */\n'
                        'static int fxr_parents(const char *path){')
    text = replace_once(text, '            if(create&&mkdir(p,0777)&&errno!=EEXIST)return 0;\n', '')
    text = remove_between(text, 'static void fxr_digest(', 'static void fxr_hex(')
    text = remove_between(text, 'static int fxr_write(', 'static int fxr_check(')
    return text[:text.index('static int fxr_stage(')].replace('fxr_parents(p,0)', 'fxr_parents(p)') + '#endif\n'


def stage(base, output, shell32=None, fps_menu=False, warmup=False, branding=False, stability=False, jit_ladder=False, jit128_default=False, embed_art=None):
    if embed_art is not None and not jit128_default:
        raise ValueError("C49 --embed-art requires --jit128-default")
    if jit_ladder and jit128_default:
        raise ValueError("Cannot combine --jit-ladder and --jit128-default")
    if (jit_ladder or jit128_default) and not stability:
        raise ValueError("C47/C48 requires C46 stability")
    if stability and not branding:
        raise ValueError('C46 requires C45 branding and C44 warmup')
    if branding and not warmup:
        raise ValueError('C45 requires C44 warmup and C43 FPS menu')
    if warmup and not fps_menu:
        raise ValueError('C44 requires the C43 FPS menu and C39 shell32')
    if fps_menu and shell32 is None:
        raise ValueError('C43 FPS menu requires the verified C39 shell32.dll')
    inputs = {}
    for name, expected in INPUT_HASHES.items():
        payload = (base / name).read_bytes()
        if hashlib.sha256(payload).hexdigest() != expected:
            raise ValueError(f'v0.4.2 fingerprint mismatch for {name}')
        inputs[name] = payload.decode('utf-8')
    for name, expected in SUPPORT_HASHES.items():
        payload = (base.parent / 'src/runtime' / name).read_bytes()
        if hashlib.sha256(payload).hexdigest() != expected:
            raise ValueError(f'v0.4.2 support header fingerprint mismatch for {name}')
        inputs[FEATURE + name] = payload.decode('utf-8')

    inputs[RUNTIME] = patch_runtime(inputs[RUNTIME])
    relative_feature = '${CMAKE_CURRENT_SOURCE_DIR}/../../feature/src/runtime'
    inputs[CMAKE] = inputs[CMAKE].replace(PRODUCER_FEATURE_ROOT, relative_feature)
    inputs[HORIZON] = replace_once(inputs[HORIZON], '/switch/pes13-fex/wine-nx-session-',
                                   f'{SD_ROOT}/wine-nx-session-')
    inputs[HORIZON] = replace_once(inputs[HORIZON],
                                   '    ULONG_PTR mask = requested_mask & system_mask;\n',
                                   '    ULONG_PTR mask = (requested_mask == 1) ? 0 : (requested_mask & system_mask);\n')
    inputs[HORIZON] = replace_once(inputs[HORIZON],
                                   '    int manual_reset;\n'
                                   '    int signaled;\n',
                                   '    int manual_reset;\n'
                                   '    int signaled;\n'
                                   '    uint64_t pulse_gen;\n'
                                   '    unsigned int pulse_auto;\n')
    inputs[HORIZON] = replace_once(inputs[HORIZON],
                                   '        case HORIZON_PULSE_EVENT:\n'
                                   '            object->signaled = 0;\n'
                                   '            break;\n',
                                   '        case HORIZON_PULSE_EVENT:\n'
                                   '            object->signaled = 0;\n'
                                   '            object->pulse_gen++;\n'
                                   '            if (!object->manual_reset) object->pulse_auto = 1;\n'
                                   '            fex_sync_signal_object_locked(object);\n'
                                   '            break;\n')
    inputs[HORIZON] = replace_once(inputs[HORIZON],
                                   '    for (int initial = 1;; initial = 0)\n'
                                   '    {\n'
                                   '        LARGE_INTEGER now;\n'
                                   '        long long timeout = HORIZON_SERVER_WAIT_SLICE;\n'
                                   '\n'
                                   '        horizon_server_update_timers_locked();\n'
                                   '        reply.header.error = horizon_server_select_status( request, data, data_size, initial );\n'
                                   '        if (reply.header.error != HORIZON_STATUS_TIMEOUT || !request->timeout) break;\n',
                                   '    uint64_t pulse_snap[64] = {0};\n'
                                   '    const struct horizon_select_wait_op *pulse_wait_op = NULL;\n'
                                   '    unsigned int pulse_wait_count = 0;\n'
                                   '    if (request->size >= sizeof(int))\n'
                                   '    {\n'
                                   '        const unsigned char *sdata = (data_size >= HORIZON_APC_RESULT_SIZE + request->size)\n'
                                   '            ? (data + HORIZON_APC_RESULT_SIZE) : (data_size >= request->size ? data : NULL);\n'
                                   '        int sop = 0;\n'
                                   '        if (sdata) memcpy(&sop, sdata, sizeof(sop));\n'
                                   '        if (sdata && sop == HORIZON_SELECT_WAIT && request->size >= sizeof(int))\n'
                                   '        {\n'
                                   '            pulse_wait_op = (const struct horizon_select_wait_op *)sdata;\n'
                                   '            pulse_wait_count = (request->size - sizeof(int)) / sizeof(unsigned int);\n'
                                   '            if (pulse_wait_count > 64) pulse_wait_count = 64;\n'
                                   '            for (unsigned int pi = 0; pi < pulse_wait_count; ++pi)\n'
                                   '            {\n'
                                   '                struct horizon_server_handle_entry *pe = horizon_server_find_handle_locked(pulse_wait_op->handles[pi]);\n'
                                   '                if (pe && pe->object && pe->object->type == HORIZON_SERVER_OBJECT_EVENT)\n'
                                   '                    pulse_snap[pi] = pe->object->pulse_gen;\n'
                                   '            }\n'
                                   '        }\n'
                                   '    }\n'
                                   '    for (int initial = 1;; initial = 0)\n'
                                   '    {\n'
                                   '        LARGE_INTEGER now;\n'
                                   '        long long timeout = HORIZON_SERVER_WAIT_SLICE;\n'
                                   '\n'
                                   '        horizon_server_update_timers_locked();\n'
                                   '        reply.header.error = horizon_server_select_status( request, data, data_size, initial );\n'
                                   '        if (!initial && reply.header.error == HORIZON_STATUS_TIMEOUT && pulse_wait_op)\n'
                                   '        {\n'
                                   '            for (unsigned int pi = 0; pi < pulse_wait_count; ++pi)\n'
                                   '            {\n'
                                   '                struct horizon_server_handle_entry *pe = horizon_server_find_handle_locked(pulse_wait_op->handles[pi]);\n'
                                   '                if (pe && pe->object && pe->object->type == HORIZON_SERVER_OBJECT_EVENT &&\n'
                                   '                    pe->object->pulse_gen != pulse_snap[pi])\n'
                                   '                {\n'
                                   '                    pulse_snap[pi] = pe->object->pulse_gen;\n'
                                   '                    if (pe->object->manual_reset)\n'
                                   '                    {\n'
                                   '                        reply.header.error = HORIZON_STATUS_SUCCESS + pi;\n'
                                   '                        break;\n'
                                   '                    }\n'
                                   '                    if (pe->object->pulse_auto)\n'
                                   '                    {\n'
                                   '                        pe->object->pulse_auto = 0;\n'
                                   '                        reply.header.error = HORIZON_STATUS_SUCCESS + pi;\n'
                                   '                        break;\n'
                                   '                    }\n'
                                   '                }\n'
                                   '            }\n'
                                   '        }\n'
                                   '        if (reply.header.error != HORIZON_STATUS_TIMEOUT || !request->timeout) break;\n')
    name = FEATURE + 'fextendo_install_check.h'
    inputs[name] = patch_install(inputs[name])
    name = FEATURE + 'fextendo_startup_cache.h'
    inputs[name] = replace_once(inputs[name], '"0.4.1-gui1"', '"pes6-dat-alpha1"')
    inputs[name] = replace_once(inputs[name], '"drive_c/PES13/pes2013.exe","drive_c/PES13/img"',
                                '"drive_c/PES6/pes6.exe","drive_c/PES6/dat"')
    name = FEATURE + 'fextendo_startup_check.h'
    inputs[name] = patch_startup(inputs[name])
    name = FEATURE + 'fextendo_startup_switch.h'
    inputs[name] = replace_once(inputs[name], '    int ok=1;\n    if(!cached){',
        '    int ok=!cached||fx_install_check(RUNTIME_DIR,job.error,sizeof(job.error));\n    if(!cached){')
    inputs[name] = inputs[name].replace('Retry to check and repair the runtime.', 'Retry to check the runtime.')
    name = FEATURE + 'fextendo_settings.h'
    inputs[name] = patch_settings(inputs[name])
    inputs[name] = inputs[name].replace('Check and repair the runtime', 'Check the runtime')
    inputs[name] = inputs[name].replace('Ignore saved verification and repair missing runtime files',
                                       'Check runtime files against the pinned catalog')
    files, _ = runtime_inventory(base.parent.parent)
    if shell32 is not None:
        payload = shell32.read_bytes()
        entry = 'drive_c/windows/syswow64/shell32.dll'
        if not any(name == entry for name, _, _ in files):
            raise ValueError('Missing shell32 entry in runtime catalog')
        pe_offset = int.from_bytes(payload[60:64], 'little')
        if (payload[:2] != b'MZ' or payload[pe_offset:pe_offset + 6] != b'PE\0\0\x4c\x01'
                or b'[PES6-ML-C39]' not in payload):
            raise ValueError('Expected rebuilt x86 C39 shell32.dll')
        files = [(name, len(payload), hashlib.sha256(payload).hexdigest()) if name == entry
                 else (name, size, digest) for name, size, digest in files]
        inputs[RUNTIME] = replace_once(inputs[RUNTIME], '[PES6-SWITCH] using the Wine renderer control',
                                      '[PES6-SWITCH] C39 ML shell32 compatibility build')
        inputs[RUNTIME] = replace_once(inputs[RUNTIME], f'#define FX_APP_VERSION "{VERSION}"',
                                      '#define FX_APP_VERSION "0.1.0-C39-ML"')
        inputs[RUNTIME] = replace_once(inputs[RUNTIME], f'#define FX_RELEASE "v{VERSION}"',
                                      '#define FX_RELEASE "v0.1.0-C39-ML"')
    if fps_menu:
        if __package__:
            from .pes6_fps_menu import patch_fps_menu
        else:
            from pes6_fps_menu import patch_fps_menu
        menu_name = FEATURE + 'fextendo_settings.h'
        inputs[RUNTIME], inputs[menu_name] = patch_fps_menu(inputs[RUNTIME], inputs[menu_name])
    if warmup:
        if __package__:
            from .pes6_warmup import patch_warmup
        else:
            from pes6_warmup import patch_warmup
        inputs[RUNTIME] = patch_warmup(inputs[RUNTIME])
    if branding:
        if __package__:
            from .pes6_branding import patch_branding
        else:
            from pes6_branding import patch_branding
        inputs[RUNTIME] = patch_branding(inputs[RUNTIME])
    if stability:
        if __package__:
            from .pes6_stability import patch_stability
        else:
            from pes6_stability import patch_stability
        menu_name = FEATURE + 'fextendo_settings.h'
        inputs[RUNTIME], inputs[menu_name] = patch_stability(inputs[RUNTIME], inputs[menu_name])
    if jit_ladder:
        if __package__:
            from .pes6_jit_ladder import patch_jit_ladder
        else:
            from pes6_jit_ladder import patch_jit_ladder
        inputs[RUNTIME], inputs[menu_name] = patch_jit_ladder(inputs[RUNTIME], inputs[menu_name])
    if jit128_default:
        if __package__:
            from .pes6_jit128_default import patch_jit128_default
        else:
            from pes6_jit128_default import patch_jit128_default
        inputs[RUNTIME], inputs[menu_name] = patch_jit128_default(inputs[RUNTIME], inputs[menu_name])
    if embed_art is not None:
        if __package__:
            from .pes6_embed_art import patch_embed_art
        else:
            from pes6_embed_art import patch_embed_art
        inputs[RUNTIME] = patch_embed_art(
            inputs[RUNTIME],
            embed_art['background.rgba'],
            embed_art['blur.rgba'],
            embed_art['icon.rgba'],
        )
    inputs[FEATURE + 'fextendo_runtime_catalog.h'] = render_catalog(files)
    name = FEATURE + 'fextendo_runtime_fixer.h'
    inputs[name] = patch_offline_checker(inputs[name])
    name = FEATURE + 'fextendo_runtime_module.c'
    inputs[name] = '''/* LGPL-2.1-or-later. Offline PES6 runtime verification. */
#include "fextendo_runtime_fixer.h"
int fx_runtime_check(struct fxr_job *job){return fxr_check(job);}
unsigned fx_runtime_file_count(void){return FXR_COUNT;}
const char *fx_runtime_catalog_id(void){return FXR_CATALOG_ID;}
'''

    inputs['native-source/dlls/ntdll/unix/pes13_registry.h'] = '''/* PES6 installation metadata for the fixed C:\\PES6 deployment.
 * Included after horizon_registry.h. Synthesizes Software\\KONAMIPES6\\PES6
 * (installdir, fallback installfrom/lang_e) and mirrors imported code/lang_*
 * values to an existing 32-bit Wow6432Node view.
 */
#ifndef PES13_REGISTRY_H
#define PES13_REGISTRY_H

#ifndef HORIZON_REG_DWORD
#define HORIZON_REG_DWORD 4u
#endif

static inline unsigned int pes13_registry_copy_metadata(struct horizon_reg *reg,
                                                       const struct horizon_reg_key *from,
                                                       struct horizon_reg_key *to)
{
    static const unsigned short names[8][12] = {
        {'c','o','d','e'},
        {'i','n','s','t','a','l','l','f','r','o','m'},
        {'l','a','n','g','_','e'},
        {'l','a','n','g','_','v'},
        {'l','a','n','g','_','g'},
        {'l','a','n','g','_','i'},
        {'l','a','n','g','_','s'},
        {'l','a','n','g','_','p'}
    };
    static const unsigned int lengths[] = {8, 22, 12, 12, 12, 12, 12, 12};
    unsigned int i, index, status;
    for (i = 0; i < 8; i++)
    {
        struct horizon_reg_value *value = horizon_reg_find_value(from, names[i], lengths[i], &index);
        if (!value) continue;
        status = horizon_reg_set_value(reg, to, names[i], lengths[i],
                                       value->type, value->data, value->len);
        if (status) return status;
    }
    return HORIZON_REG_SUCCESS;
}

static inline unsigned int pes13_registry_install(struct horizon_reg *reg,
                                                  struct horizon_reg_key *machine,
                                                  int enabled, unsigned int *views)
{
    static const unsigned short value_name[] = {'i','n','s','t','a','l','l','d','i','r'};
    static const unsigned short install_from_name[] = {'i','n','s','t','a','l','l','f','r','o','m'};
    static const unsigned short lang_e_name[] = {'l','a','n','g','_','e'};
    static const unsigned short install_dir[] = {'C',':','\\\\','P','E','S','6','\\\\',0};
    static const unsigned char dword_one[4] = {1, 0, 0, 0};
    static const unsigned short wow_path[] = {
        'S','o','f','t','w','a','r','e','\\\\','W','o','w','6','4','3','2','N','o','d','e'
    };
    struct horizon_reg_key *key, *native, *wow = NULL;
    unsigned int status, index;
    *views = 0;
    if (!enabled) return HORIZON_REG_SUCCESS;

    {
        static const char com_seed[] =
            "WINE REGISTRY Version 2\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{47D4D946-62E8-11CF-93BC-444553540000}\\\\\\\\InprocServer32]\\n"
            "@=\\"dsound.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{3901CC3F-84B5-4FA4-BA35-AA8172B8A09B}\\\\\\\\InprocServer32]\\n"
            "@=\\"dsound.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{B0210780-89CD-11D0-AF08-00A0C925CD16}\\\\\\\\InprocServer32]\\n"
            "@=\\"dsound.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{E4BCAC13-7F99-4908-9A8E-74E3BF24B6E1}\\\\\\\\InprocServer32]\\n"
            "@=\\"dsound.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{FEA4300C-7959-4147-B26A-2377B9E7A91D}\\\\\\\\InprocServer32]\\n"
            "@=\\"dsound.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{11AB3EC0-25EC-11D1-A4D8-00C04FC28ACA}\\\\\\\\InprocServer32]\\n"
            "@=\\"dsound.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{BCDE0395-E52F-467C-8E3D-C4579291692E}\\\\\\\\InprocServer32]\\n"
            "@=\\"mmdevapi.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{47D4D946-62E8-11CF-93BC-444553540000}\\\\\\\\InprocServer32]\\n"
            "@=\\"dsound.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{3901CC3F-84B5-4FA4-BA35-AA8172B8A09B}\\\\\\\\InprocServer32]\\n"
            "@=\\"dsound.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{B0210780-89CD-11D0-AF08-00A0C925CD16}\\\\\\\\InprocServer32]\\n"
            "@=\\"dsound.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{E4BCAC13-7F99-4908-9A8E-74E3BF24B6E1}\\\\\\\\InprocServer32]\\n"
            "@=\\"dsound.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{FEA4300C-7959-4147-B26A-2377B9E7A91D}\\\\\\\\InprocServer32]\\n"
            "@=\\"dsound.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{11AB3EC0-25EC-11D1-A4D8-00C04FC28ACA}\\\\\\\\InprocServer32]\\n"
            "@=\\"dsound.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{D2AC2892-B39B-11D1-8704-00600893B1BD}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmloader.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{D2AC2892-B39B-11D1-8704-00600893B1BD}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmloader.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{9301E380-1F22-11D3-8226-D2FA76255D47}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmloader.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{9301E380-1F22-11D3-8226-D2FA76255D47}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmloader.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{D2AC2881-B39B-11D1-8704-00600893B1BD}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmime.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{D2AC2881-B39B-11D1-8704-00600893B1BD}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmime.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{D2AC2882-B39B-11D1-8704-00600893B1BD}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmime.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{D2AC2882-B39B-11D1-8704-00600893B1BD}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmime.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{636B9F10-0C7D-11D1-95B2-0020AFDC7421}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmusic.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{636B9F10-0C7D-11D1-95B2-0020AFDC7421}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmusic.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{480FF4B0-28B2-11D1-BEF7-00C04FBF8FEF}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmusic.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{480FF4B0-28B2-11D1-BEF7-00C04FBF8FEF}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmusic.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{58C2B4D0-46E7-11D1-89AC-00A0C9054129}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmsynth.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{58C2B4D0-46E7-11D1-89AC-00A0C9054129}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmsynth.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{AEC17CE3-A514-11D1-AFA6-00AA0024D8B6}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmsynth.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{AEC17CE3-A514-11D1-AFA6-00AA0024D8B6}\\\\\\\\InprocServer32]\\n"
            "@=\\"dmsynth.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Both\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{00021400-0000-0000-C000-000000000046}\\\\\\\\InprocServer32]\\n"
            "@=\\"shell32.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Apartment\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{00021400-0000-0000-C000-000000000046}\\\\\\\\InprocServer32]\\n"
            "@=\\"shell32.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Apartment\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{20D04FE0-3AEA-1069-A2D8-08002B30309D}\\\\\\\\InprocServer32]\\n"
            "@=\\"shell32.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Apartment\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{20D04FE0-3AEA-1069-A2D8-08002B30309D}\\\\\\\\InprocServer32]\\n"
            "@=\\"shell32.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Apartment\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{450D8FBA-AD25-11D0-98A8-0800361B1103}\\\\\\\\InprocServer32]\\n"
            "@=\\"shell32.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Apartment\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{450D8FBA-AD25-11D0-98A8-0800361B1103}\\\\\\\\InprocServer32]\\n"
            "@=\\"shell32.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Apartment\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\CLSID\\\\\\\\{F3364BA0-65B9-11CE-A9BA-00AA004AE837}\\\\\\\\InprocServer32]\\n"
            "@=\\"shell32.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Apartment\\"\\n"
            "[Software\\\\\\\\Classes\\\\\\\\Wow6432Node\\\\\\\\CLSID\\\\\\\\{F3364BA0-65B9-11CE-A9BA-00AA004AE837}\\\\\\\\InprocServer32]\\n"
            "@=\\"shell32.dll\\"\\n"
            "\\"ThreadingModel\\"=\\"Apartment\\"\\n";
        unsigned int com_errors = 0;
        status = horizon_reg_load(reg, machine, com_seed, sizeof(com_seed) - 1, &com_errors);
        if (status) return status;
    }

    key = horizon_reg_create_ascii(reg, machine, "Software\\\\KONAMIPES6\\\\PES6");
    if (!key) return HORIZON_REG_NO_MEMORY;
    status = horizon_reg_set_value(reg, key, value_name, sizeof(value_name),
                                   HORIZON_REG_SZ, install_dir, sizeof(install_dir));
    if (status) return status;
    if (!horizon_reg_find_value(key, install_from_name, sizeof(install_from_name), &index))
    {
        status = horizon_reg_set_value(reg, key, install_from_name, sizeof(install_from_name),
                                       HORIZON_REG_SZ, install_dir, sizeof(install_dir));
        if (status) return status;
    }
    if (!horizon_reg_find_value(key, lang_e_name, sizeof(lang_e_name), &index))
    {
        status = horizon_reg_set_value(reg, key, lang_e_name, sizeof(lang_e_name),
                                       HORIZON_REG_DWORD, dword_one, sizeof(dword_one));
        if (status) return status;
    }
    native = key;
    *views = 1;

    status = horizon_reg_open(reg, machine, wow_path, sizeof(wow_path), 0, &wow);
    if (status == HORIZON_REG_NAME_NOT_FOUND) return HORIZON_REG_SUCCESS;
    if (status) return status;
    key = horizon_reg_create_ascii(reg, wow, "KONAMIPES6\\\\PES6");
    status = key ? horizon_reg_set_value(reg, key, value_name, sizeof(value_name),
                                         HORIZON_REG_SZ, install_dir, sizeof(install_dir))
                 : HORIZON_REG_NO_MEMORY;
    if (!status) status = pes13_registry_copy_metadata(reg, native, key);
    horizon_reg_release(reg, wow);
    if (!status) *views = 2;
    return status;
}

#endif
'''
    output = output.resolve()
    if output.exists():
        raise FileExistsError(f'Output already exists: {output}')
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='pes6-overlay-', dir=output.parent) as scratch:
        candidate = Path(scratch) / 'source'
        hashes = {}
        for name, content in inputs.items():
            target = candidate / name
            target.parent.mkdir(parents=True, exist_ok=True)
            data = content.encode('utf-8')
            target.write_bytes(data)
            hashes[name] = hashlib.sha256(data).hexdigest()
        info = {'kind': 'pes6-fex-source-overlay', 'upstream': 'FEXTendo v0.4.2',
                'built': False, 'nro_target': str(SD_ROOT / NRO_NAME),
                'guest_target': str(GUEST_CWD / GAME_EXE), 'renderer_control': 'Wine D3D8',
                'runtime_catalog_id': catalog_identity(files),
                'upstream_sha256': INPUT_HASHES, 'support_sha256': SUPPORT_HASHES,
                'overlay_sha256': hashes}
        (candidate / 'overlay.json').write_text(json.dumps(info, indent=2) + '\n', encoding='utf-8')
        candidate.rename(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--upstream', type=Path, required=True, help='source/production-v0.4.2 from the verified SD package')
    parser.add_argument('--output', type=Path, required=True, help='new directory for the staged source overlay')
    args = parser.parse_args()
    try:
        stage(args.upstream, args.output)
    except (OSError, ValueError) as error:
        print(f'Could not stage PES6 sources: {error}', file=sys.stderr)
        return 1
    print(f'Staged PES6 source overlay in {args.output.resolve()}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
