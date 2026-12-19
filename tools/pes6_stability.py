"""C46: C44 debug verbosity by default and user-selectable JIT mode."""
from pathlib import Path

STABILITY_VERSION = '0.1.0-C46-JIT'


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f'Unexpected C45 stability source anchor: {old[:100]}')
    return text.replace(old, new, 1)


def patch_stability(runtime, menu):
    r=replace_once
    helper=Path(__file__).with_name('pes6_jit_menu.c.inc').read_text(encoding='utf-8')
    runtime=r(runtime,'static int fx_menu_sound(const char *root) {',helper+'\nstatic int fx_menu_sound(const char *root) {')
    runtime=r(runtime,'debug_launch,boot_patch,fps;float tile_mix','debug_launch,boot_patch,fps,jit;float tile_mix')
    runtime=r(runtime,'    fx_ui_view.fps=fx_pes6_fps_load(RUNTIME_DIR);',
              '    fx_ui_view.fps=fx_pes6_fps_load(RUNTIME_DIR);\n'
              '    fx_ui_view.jit=fx_pes6_jit_load(RUNTIME_DIR);\n'
              '    if(!fx_ui_view.jit)fx_ui_view.jit=wine_nx_config_file_bool(RUNTIME_DIR "/pes6_jit_small",0)?128:500;')
    runtime=r(runtime,'        int small = wine_nx_config_file_bool(RUNTIME_DIR "/pes6_jit_small", 0);\n'
              '        if (small && environment == runtime_environment) {\n'
              '            environment = fex_jit_small_environment;\n'
              '            environment_bytes = sizeof(fex_jit_small_environment);\n'
              '        }',
              '        int jit = fx_pes6_jit_load(RUNTIME_DIR);\n'
              '        int small = jit ? jit == 128 : wine_nx_config_file_bool(RUNTIME_DIR "/pes6_jit_small", 0);\n'
              '        if (small && environment == runtime_environment) {\n'
              '            environment = fex_jit_small_environment;\n'
              '            environment_bytes = sizeof(fex_jit_small_environment);\n'
              '        } else if (jit == 500 && environment == fex_jit_small_environment) {\n'
              '            environment = runtime_environment;\n'
              '            environment_bytes = sizeof(runtime_environment);\n'
              '        }\n'
              '        log_line("[PES6-JIT-C46] preference=%d source=%s actual=%s",jit,jit?"launcher":"legacy/default",\n'
              '                 environment==runtime_environment?"500":environment==fex_jit_small_environment?"128":"developer-profile");')
    # The extra C45 pipeline and warm reports may be useful for diagnostics,
    # but restore C44's reporting volume for ordinary Debug A/B comparisons.
    # Read once, no INI cache race with the game launch, no per-frame I/O.
    runtime=r(runtime,'    unsigned ticks = 0;\n    (void)arg;\n    for (;;) {',
              '    unsigned ticks = 0;\n    char detail_flag[2];\n'
              '    const int detail=fx_read(RUNTIME_DIR "/pes6_perf_detail",detail_flag,sizeof(detail_flag))==2 &&\n'
              '                     !memcmp(detail_flag,"1\\n",2);\n    (void)arg;\n    for (;;) {')
    runtime=r(runtime,'            if(ticks%50==0){fex_frame_report();fex_pipeline_report();fex_warm_report();}',
              '            if(ticks%50==0){fex_frame_report();if(detail){fex_pipeline_report();fex_warm_report();}}')
    runtime=r(runtime,'#define FX_APP_VERSION "0.1.0-C45-UI"',f'#define FX_APP_VERSION "{STABILITY_VERSION}"')
    runtime=r(runtime,'#define FX_RELEASE "v0.1.0-C45-UI"',f'#define FX_RELEASE "v{STABILITY_VERSION}"')

    # Append a root group; leave all existing menu indices intact.
    menu=r(menu,'FX_SETTINGS_HOLD,FX_SETTINGS_PAGES','FX_SETTINGS_HOLD,FX_SETTINGS_JIT,FX_SETTINGS_PAGES')
    menu=r(menu,'counts[FX_SETTINGS_PAGES]={7,6,2,3,FX_KEYBOARD_SHORTCUTS,2,2,1,FX_KEYBOARD_HOLD_CHOICES}',
           'counts[FX_SETTINGS_PAGES]={8,6,2,3,FX_KEYBOARD_SHORTCUTS,2,2,1,FX_KEYBOARD_HOLD_CHOICES,2}')
    menu=r(menu,'counts[page]:7','counts[page]:8')
    menu=r(menu,'    case FX_SETTINGS_HOLD:fx_settings_enter(v,FX_SETTINGS_KEYBOARD,2);break;',
           '    case FX_SETTINGS_HOLD:fx_settings_enter(v,FX_SETTINGS_KEYBOARD,2);break;\n'
           '    case FX_SETTINGS_JIT:fx_settings_enter(v,FX_SETTINGS_ROOT,7);break;')
    menu=r(menu,'"Maintenance","Keyboard activation"};','"Maintenance","Keyboard activation","FEX JIT block size"};')
    menu=r(menu,'"Choose how long to hold a combo. Capture always uses a short press."};',
           '"Choose how long to hold a combo. Capture always uses a short press.",\n'
           '        "Choose the FEX block size for your next game."};')
    menu=r(menu,'"Show debug launch","Maintenance"};','"Show debug launch","Maintenance","FEX JIT block size"};')
    menu=r(menu,'    case FX_SETTINGS_FPS:return row?"30 FPS":"60 FPS";',
           '    case FX_SETTINGS_FPS:return row?"30 FPS":"60 FPS";\n'
           '    case FX_SETTINGS_JIT:return row?"128 (Trial)":"500 (Default)";')
    menu=r(menu,'row==5?"Add a tile for troubleshooting startup":"Check the runtime";',
           'row==5?"Add a tile for troubleshooting startup":row==6?"Check the runtime":\n'
           '            v->jit==128?"128 (Trial)":"500 (Default)";')
    menu=r(menu,'    case FX_SETTINGS_FPS:return row?"Experimental cap; check match speed and input":"Original automatic VSync pacing";',
           '    case FX_SETTINGS_FPS:return row?"Experimental cap; check match speed and input":"Original automatic VSync pacing";\n'
           '    case FX_SETTINGS_JIT:return row?"Shorter blocks; experimental, compare performance":"Original C44/C45 block size";')
    menu=r(menu,'    case FX_SETTINGS_FPS:return (v->fps==30)==row;',
           '    case FX_SETTINGS_FPS:return (v->fps==30)==row;\n'
           '    case FX_SETTINGS_JIT:return (v->jit==128)==row;')
    menu=r(menu,'(row<4||row==6)','(row<4||row==6||row==7)')
    menu=r(menu,'    if(page==FX_SETTINGS_ROOT&&row==6){fx_settings_enter(v,FX_SETTINGS_MAINTENANCE,0);return 1;}',
           '    if(page==FX_SETTINGS_ROOT&&row==6){fx_settings_enter(v,FX_SETTINGS_MAINTENANCE,0);return 1;}\n'
           '    if(page==FX_SETTINGS_ROOT&&row==7){fx_settings_enter(v,FX_SETTINGS_JIT,v->jit==128);return 1;}')
    menu=r(menu,'    else if(page==FX_SETTINGS_FPS){int fps=row?30:60;if(!fx_pes6_fps_save(root,fps))return 0;v->fps=fps;}',
           '    else if(page==FX_SETTINGS_FPS){int fps=row?30:60;if(!fx_pes6_fps_save(root,fps))return 0;v->fps=fps;}\n'
           '    else if(page==FX_SETTINGS_JIT){int jit=row?128:500;if(!fx_pes6_jit_save(root,jit))return 0;v->jit=jit;}')
    return runtime,menu
