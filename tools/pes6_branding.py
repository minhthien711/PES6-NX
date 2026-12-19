"""C45: PES6 launcher port branding, with original runtime credits preserved."""

BRANDING_VERSION = '0.1.0-C45-UI'


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f'Unexpected C44 branding source anchor: {old[:100]}')
    return text.replace(old, new, 1)


def patch_branding(runtime):
    r = replace_once
    # The exact owner-supplied spelling is intentional. Header text fits the
    # measured 192-pixel slot left of the existing battery indicator.
    runtime = r(runtime, '    fx_image(c,c->art->wordmark,600,128,1018,16,125,27,0,255);\n    fx_text(c,1018,45,"by AndroSwitch Project",3,FX_MUTED);',
                '    fx_text(c,1018,18,"Pes 6 PC Port Nintedo",3,FX_WHITE);\n    fx_text(c,1018,42,"by Minh Thien",0,FX_MUTED);')
    # The supplied background already contains the PES6 brand. Do not obscure
    # its donation QR/contact information with another logo or tagline.
    runtime = r(runtime, '        fx_image(c,c->art->logo,480,158,62,304,438,144,0,255);\n        fx_text(c,76,463,"The beautiful game,",1,FX_WHITE);\n        fx_text(c,76,493,"reborn.",1,FX_WHITE);',
                '        /* C45 home artwork supplies its own title and contacts. */')
    # Place the carousel below the supplied QR panel (ends near y=306).
    # Keep the focused tile's labels above the existing y=623 status row.
    runtime = r(runtime, '#define FX_TILE_MIN 212', '#define FX_TILE_MIN 188')
    runtime = r(runtime, '#define FX_TILE_MAX 260', '#define FX_TILE_MAX 220')
    runtime = r(runtime, 'yy=384-w/2;', 'yy=434-w/2;')
    runtime = r(runtime, 'if(alpha)for(y=230;y<604;y++){', 'if(alpha)for(y=306;y<621;y++){')
    # The port is credited separately from the FEXTendo base and author.
    runtime = r(runtime, '    fx_image(c,c->art->wordmark,600,128,60,185,310,66,0,255);\n    fx_text(c,70,278,"AndroSwitch Project",0,FX_WHITE);\n    fx_text(c,70,333,"AUTHOR",3,FX_MUTED);\n    fx_text(c,70,356,"Ibnuard",1,FX_WHITE);',
                '    fx_text(c,70,185,"Pes 6 PC Port Nintedo",1,FX_WHITE);\n    fx_text(c,70,228,"by Minh Thien",0,FX_WHITE);\n    fx_text(c,70,333,"PORT AUTHOR",3,FX_MUTED);\n    fx_text(c,70,356,"Minh Thien",1,FX_WHITE);')
    runtime = r(runtime, '"FEXTendo / AndroSwitch Project"', '"FEXTendo / AndroSwitch Project (Ibnuard)"')
    runtime = r(runtime, '"Unofficial project. Supply your own PES 2013 PC v1.0."',
                '"Unofficial project. Supply your own PES 6 PC copy."')
    start = runtime.index('    int lift=(int)lroundf(18*(1-reveal));')
    end = runtime.index('    int width=(int)(100*fx_ease((elapsed-550)/950.f));', start)
    old = runtime[start:end]
    if '"by AndroSwitch Project"' not in old or 'c->art->wordmark' not in old:
        raise ValueError('Unexpected C44 splash block')
    runtime = r(runtime, old, '''    int lift=(int)lroundf(18*(1-reveal));
    if(reveal*fade>.01f)fx_center(c,640,305+lift,"Pes 6 PC Port Nintedo",2,
        fx_blend(FX_COLOR(5,21,43),FX_WHITE,(unsigned)(reveal*fade*255)));
    float subtitle=fx_ease((elapsed-420)/600.f)*fade;
    if(subtitle>.01f)fx_center(c,640,374,"by Minh Thien",0,
        fx_blend(FX_COLOR(5,21,43),FX_MUTED,(unsigned)(subtitle*255)));
''')
    # Measurements show the actual Present call is very short. Publish the
    # already-collected acquire/submit/fence/semaphore and warmup counters in
    # the existing Debug-only interval; no per-frame I/O or game timing change.
    runtime = r(runtime, '            if(ticks%50==0)fex_frame_report();',
                '            if(ticks%50==0){fex_frame_report();fex_pipeline_report();fex_warm_report();}')
    runtime = r(runtime, '#define FX_APP_VERSION "0.1.0-C44-JIT"',
                f'#define FX_APP_VERSION "{BRANDING_VERSION}"')
    runtime = r(runtime, '#define FX_RELEASE "v0.1.0-C44-JIT"',
                f'#define FX_RELEASE "v{BRANDING_VERSION}"')
    return runtime
