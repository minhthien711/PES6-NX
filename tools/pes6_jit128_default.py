"""C48: C46 500/128-only JIT menu with 128 as the default."""

JIT128_DEFAULT_VERSION = '0.1.0-C48-JIT'


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f'Unexpected C48 JIT128-default anchor: {old[:100]}')
    return text.replace(old, new, 1)


def patch_jit128_default(runtime, menu):
    r = replace_once
    runtime = r(
        runtime,
        '    if(!fx_ui_view.jit)fx_ui_view.jit=wine_nx_config_file_bool(RUNTIME_DIR "/pes6_jit_small",0)?128:500;',
        '    if(!fx_ui_view.jit)fx_ui_view.jit=128;',
    )
    runtime = r(
        runtime,
        '        int small = jit ? jit == 128 : wine_nx_config_file_bool(RUNTIME_DIR "/pes6_jit_small", 0);',
        '        int small = jit ? (jit == 128) : 1;',
    )
    runtime = r(
        runtime,
        '        log_line("[PES6-JIT-C46] preference=%d source=%s actual=%s",jit,jit?"launcher":"legacy/default",',
        '        log_line("[PES6-JIT-C48] preference=%d source=%s actual=%s",jit,jit?"launcher":"default-128",',
    )
    runtime = r(runtime, '#define FX_APP_VERSION "0.1.0-C46-JIT"', f'#define FX_APP_VERSION "{JIT128_DEFAULT_VERSION}"')
    runtime = r(runtime, '#define FX_RELEASE "v0.1.0-C46-JIT"', f'#define FX_RELEASE "v{JIT128_DEFAULT_VERSION}"')

    menu = r(
        menu,
        '    case FX_SETTINGS_JIT:return row?"128 (Trial)":"500 (Default)";',
        '    case FX_SETTINGS_JIT:return row?"500 (Legacy)":"128 (Default)";',
    )
    menu = r(
        menu,
        '            v->jit==128?"128 (Trial)":"500 (Default)";',
        '            v->jit==500?"500 (Legacy)":"128 (Default)";',
    )
    menu = r(
        menu,
        '    case FX_SETTINGS_JIT:return row?"Shorter blocks; experimental, compare performance":"Original C44/C45 block size";',
        '    case FX_SETTINGS_JIT:return row?"Original C44/C45 block size":"Recommended default (smoothest 60 FPS)";',
    )
    menu = r(
        menu,
        '    case FX_SETTINGS_JIT:return (v->jit==128)==row;',
        '    case FX_SETTINGS_JIT:return (v->jit==500)==row;',
    )
    menu = r(
        menu,
        '    if(page==FX_SETTINGS_ROOT&&row==7){fx_settings_enter(v,FX_SETTINGS_JIT,v->jit==128);return 1;}',
        '    if(page==FX_SETTINGS_ROOT&&row==7){fx_settings_enter(v,FX_SETTINGS_JIT,v->jit==500);return 1;}',
    )
    menu = r(
        menu,
        '    else if(page==FX_SETTINGS_JIT){int jit=row?128:500;if(!fx_pes6_jit_save(root,jit))return 0;v->jit=jit;}',
        '    else if(page==FX_SETTINGS_JIT){int jit=row?500:128;if(!fx_pes6_jit_save(root,jit))return 0;v->jit=jit;}',
    )
    return runtime, menu
