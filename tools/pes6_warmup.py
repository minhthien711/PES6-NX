"""C44: opt-in short FEX blocks and existing bounded frame timing reports."""

WARMUP_VERSION = '0.1.0-C44-JIT'


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f'Unexpected C43 warmup source anchor: {old[:100]}')
    return text.replace(old, new, 1)


def patch_warmup(runtime):
    # The DXVK flag depends on an optional sibling settings file. PES6 can
    # load its own D3D9 DLL without that flag, so the old JIT switch was not
    # reached in the user's logs. Do not change the flag or the DLL path.
    anchor = '    else { environment = runtime_environment; environment_bytes = sizeof(runtime_environment); }'
    runtime = replace_once(runtime, anchor, anchor + r'''
    /* C44: exact game only; no other guest environment changes. The opt-in
     * must not override pre-existing developer disk-cache/large-block modes. */
    if (!strcasecmp(dos_path, "C:\\PES6\\pes6.exe")) {
        int small = wine_nx_config_file_bool(RUNTIME_DIR "/pes6_jit_small", 0);
        if (small && environment == runtime_environment) {
            environment = fex_jit_small_environment;
            environment_bytes = sizeof(fex_jit_small_environment);
        }
        log_line("[PES6-WARMUP-C44] requested_small=%d selected=%s; only MAXINST changes in baseline",
                 small, environment == fex_jit_small_environment ? "128" :
                        environment == runtime_environment ? "500" : "existing-developer-profile");
    }''')
    # The upstream histogram is already populated on Present; the production
    # flusher no longer calls the report. Reuse it instead of per-frame I/O.
    runtime = replace_once(runtime, 'static void fex_frame_report(void)\n{\n    fx_history_flush();',
                           'static void fex_frame_report(void)\n{')
    runtime = replace_once(runtime, '            wine_nx_thread_report();\n            fx_debug_file_tick();',
                           '            wine_nx_thread_report();\n            if(ticks%50==0)fex_frame_report();\n            fx_debug_file_tick();')
    runtime = replace_once(runtime, '#define FX_APP_VERSION "0.1.0-C43-FPS"',
                           f'#define FX_APP_VERSION "{WARMUP_VERSION}"')
    runtime = replace_once(runtime, '#define FX_RELEASE "v0.1.0-C43-FPS"',
                           f'#define FX_RELEASE "v{WARMUP_VERSION}"')
    return runtime
