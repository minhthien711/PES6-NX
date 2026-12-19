"""Opt-in C43 FPS menu on top of the exact C39 runtime overlay."""
from pathlib import Path

FPS_VERSION = '0.1.0-C43-FPS'

def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f'Unexpected C39 FPS-menu source anchor: {old[:100]}')
    return text.replace(old, new, 1)

def patch_fps_menu(runtime, menu):
    r=replace_once
    helper=Path(__file__).with_name('pes6_fps_menu.c.inc').read_text(encoding='utf-8')
    runtime=r(runtime,'static int fx_menu_sound(const char *root) {',helper+'\nstatic int fx_menu_sound(const char *root) {')
    runtime=r(runtime,'debug_launch,boot_patch;float tile_mix','debug_launch,boot_patch,fps;float tile_mix')
    runtime=r(runtime,'    fx_ui_view.selected=fx_pes6_preset_load(RUNTIME_DIR);','    fx_ui_view.selected=fx_pes6_preset_load(RUNTIME_DIR);\n    fx_ui_view.fps=fx_pes6_fps_load(RUNTIME_DIR);')
    runtime=r(runtime,'    chars += environment_bytes;',r'''    /* Only PES6 game process; leave test utilities and all guest clocks unchanged. */
    if(!strcasecmp(dos_path,"C:\\PES6\\pes6.exe")){
        static char fps_environment[8192];
        int fps=fx_pes6_fps_load(RUNTIME_DIR);
        size_t n=fx_pes6_fps_environment(fps_environment,sizeof(fps_environment),environment,environment_bytes,fps);
        if(n){environment=fps_environment;environment_bytes=n;}
        log_line("[PES6-FPS-C43] target=%d config_override=%s applied=%d; guest clock unchanged",fps,fps==30?"30":"-1",n!=0);
    }
    chars += environment_bytes;''')
    runtime=r(runtime,'#define FX_APP_VERSION "0.1.0-C39-ML"',f'#define FX_APP_VERSION "{FPS_VERSION}"')
    runtime=r(runtime,'#define FX_RELEASE "v0.1.0-C39-ML"',f'#define FX_RELEASE "v{FPS_VERSION}"')
    menu=menu.replace('FX_SETTINGS_RENDERER','FX_SETTINGS_FPS')
    menu=r(menu,'counts[FX_SETTINGS_PAGES]={6,6,2,3,','counts[FX_SETTINGS_PAGES]={7,6,2,3,')
    menu=r(menu,'counts[page]:6','counts[page]:7')
    if menu.count('    if(v->settings_page==FX_SETTINGS_ROOT&&row>=1)row+=1;\n')!=4:
        raise ValueError('Unexpected C39 root row remapping')
    menu=menu.replace('    if(v->settings_page==FX_SETTINGS_ROOT&&row>=1)row+=1;\n','')
    menu=r(menu,'    if(page==FX_SETTINGS_ROOT&&row>=1)row+=1;\n    if(page==FX_SETTINGS_FPS)return 0;\n','')
    menu=r(menu,'case FX_SETTINGS_KEYBOARD:fx_settings_enter(v,FX_SETTINGS_ROOT,1);','case FX_SETTINGS_FPS:fx_settings_enter(v,FX_SETTINGS_ROOT,1);break;\n    case FX_SETTINGS_KEYBOARD:fx_settings_enter(v,FX_SETTINGS_ROOT,2);')
    menu=r(menu,'case FX_SETTINGS_AUDIO:fx_settings_enter(v,FX_SETTINGS_ROOT,2);','case FX_SETTINGS_AUDIO:fx_settings_enter(v,FX_SETTINGS_ROOT,3);')
    menu=r(menu,'case FX_SETTINGS_MAINTENANCE:fx_settings_enter(v,FX_SETTINGS_ROOT,5);','case FX_SETTINGS_MAINTENANCE:fx_settings_enter(v,FX_SETTINGS_ROOT,6);')
    menu=menu.replace('"Renderer"','"Frame rate"').replace('Choose the renderer for your next game.','Choose the frame rate for your next game.')
    menu=r(menu,'    case FX_SETTINGS_GRAPHICS:return fx_preset_names[row];','    case FX_SETTINGS_GRAPHICS:return fx_preset_names[row];\n    case FX_SETTINGS_FPS:return row?"30 FPS":"60 FPS";')
    menu=r(menu,'return row==0?fx_preset_names[v->selected]:\n','return row==0?fx_preset_names[v->selected]:row==1?(v->fps==30?"30 FPS (test)":"60 FPS (VSync)"):\n')
    menu=r(menu,'    case FX_SETTINGS_GRAPHICS:return fx_preset_details[row];','    case FX_SETTINGS_GRAPHICS:return fx_preset_details[row];\n    case FX_SETTINGS_FPS:return row?"Experimental cap; check match speed and input":"Original automatic VSync pacing";')
    menu=r(menu,'    case FX_SETTINGS_GRAPHICS:return v->selected==row;','    case FX_SETTINGS_GRAPHICS:return v->selected==row;\n    case FX_SETTINGS_FPS:return (v->fps==30)==row;')
    menu=r(menu,'row==1?v->renderer:0','row==1?(v->fps==30):0')
    menu=r(menu,'    else if(page==FX_SETTINGS_SHORTCUT||page==FX_SETTINGS_POSITION||page==FX_SETTINGS_HOLD){','    else if(page==FX_SETTINGS_FPS){int fps=row?30:60;if(!fx_pes6_fps_save(root,fps))return 0;v->fps=fps;}\n    else if(page==FX_SETTINGS_SHORTCUT||page==FX_SETTINGS_POSITION||page==FX_SETTINGS_HOLD){')
    return runtime,menu
