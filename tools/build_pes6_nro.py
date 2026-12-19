"""Build a PES6 test NRO from the complete pinned FEXTendo v0.4.2 build tree."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

if __package__:
    from .prepare_pes6_sources import CMAKE, INPUT_HASHES, PRODUCER_FEATURE_ROOT, PRODUCER_RUNTIME_ROOT, RUNTIME, stage
    from .pes6_preflight import NRO_NAME, SD_ROOT
    from .pes6_nro import TITLE, VERSION, inspect_nro
else:
    from prepare_pes6_sources import CMAKE, INPUT_HASHES, PRODUCER_FEATURE_ROOT, PRODUCER_RUNTIME_ROOT, RUNTIME, stage
    from pes6_preflight import NRO_NAME, SD_ROOT
    from pes6_nro import TITLE, VERSION, inspect_nro


MESA_LIBS = Path('mesa-vulkan/install/opt/devkitpro/portlibs/switch/lib')
LIBNX_EXCEPTION = Path('fex-experiment/wine3/libnx-exception.o')


def prepared_digest(name, payload):
    # A local replay of the stock build writes its own absolute work paths.
    # Normalize only the two producer path shapes present in the release.
    if name == RUNTIME:
        payload = re.sub(rb'(?<=#include ")/[^"\r\n]+/approved/source/src/runtime(?=/)',
                         PRODUCER_RUNTIME_ROOT.encode('ascii'), payload)
    elif name == CMAKE:
        payload = re.sub(rb'(?<=")/[^"\r\n]+/feature/src/runtime(?=[/\"])',
                         PRODUCER_FEATURE_ROOT.encode('ascii'), payload)
    return hashlib.sha256(payload).hexdigest()


def required_inputs(prepared, cache, sdk):
    return (
        prepared / 'native-source/include/winternl.h',
        prepared / 'native-source/wine-nx-probe/cmake/switch-devkitA64.cmake',
        prepared / 'feature/src/fex/horizon_jit.c',
        prepared / 'feature/src/runtime/mesa-ralloc-recovery.o',
        cache / 'pe/include',
        cache / MESA_LIBS / 'libEGL.a',
        cache / LIBNX_EXCEPTION,
        sdk / 'devkitA64/bin/aarch64-none-elf-gcc',
        sdk / 'libnx/lib/libnx.a',
        sdk / 'tools/bin/nacptool',
        sdk / 'tools/bin/elf2nro',
    )


def check_inputs(prepared, cache, sdk):
    errors = [f'Missing build input: {item}' for item in required_inputs(prepared, cache, sdk) if not item.exists()]
    if sys.platform != 'linux':
        errors.insert(0, 'Use a Linux or WSL host with the pinned devkitPro Switch toolchain.')
    errors.extend(f'Missing host tool: {name}' for name in ('cmake', 'ninja') if not shutil.which(name))
    for name, expected in INPUT_HASHES.items():
        reference = prepared / name
        if not reference.is_file():
            errors.append(f'Missing original FEXTendo build file: {reference}')
        elif prepared_digest(name, reference.read_bytes()) != expected:
            errors.append(f'FEXTendo v0.4.2 build file fingerprint mismatch: {reference}')
    return errors


def patch_pes6_read(source):
    """Trace both sides of the syscall for the sound archive, including early returns."""
    signature = b'NTSTATUS WINAPI NtReadFile( HANDLE handle,'
    if source.count(signature) != 1:
        raise ValueError('Unexpected NtReadFile declaration')
    start = source.index(signature)
    body = source.index(b'\n{', start)
    end = source.index(b'\n}', body) + 2
    prototype = source[start:body]
    function = source[start:end]
    check = b'if (!virtual_check_buffer_for_write( buffer, length )) return STATUS_ACCESS_VIOLATION;'
    if function.count(check) != 1:
        raise ValueError('Unexpected NtReadFile buffer check')
    function = function.replace(check, b'''if (!virtual_check_buffer_for_write( buffer, length ))
    {
        if (!status && needs_close) close( unix_handle );
        return STATUS_ACCESS_VIOLATION;
    }''')
    function = function.replace(signature, b'static NTSTATUS pes6_read_file( HANDLE handle,', 1)
    wrapper = b'''
{
    NTSTATUS status;
#ifdef __SWITCH__
    extern unsigned int pes6_sound_handle;
    extern void wine_nx_runtime_trace( const char *msg ) __attribute__((weak));
    static unsigned int trace_count;
    unsigned int file = wine_server_obj_handle( handle );
    int trace = file && file == __atomic_load_n( &pes6_sound_handle, __ATOMIC_RELAXED ) &&
                wine_nx_runtime_trace && __atomic_fetch_add( &trace_count, 1, __ATOMIC_RELAXED ) < 64;
    char msg[104];
    if (trace)
    {
        snprintf( msg, sizeof(msg), "[AFS-READ] begin handle=%x bytes=%u", file, length );
        wine_nx_runtime_trace( msg );
    }
#endif
    status = pes6_read_file( handle, event, apc, apc_user, io, buffer, length, offset, key );
#ifdef __SWITCH__
    if (trace)
    {
        snprintf( msg, sizeof(msg), "[AFS-READ] end handle=%x status=%08x", file, (unsigned int)status );
        wine_nx_runtime_trace( msg );
    }
#endif
    return status;
}'''
    return source[:start] + function + b'\n\n' + prototype + wrapper + source[end:]


def relocate_native_runtime_roots(work, profiler_source=None):
    """Move known inherited Wine font, hive, and host path literals in the copied tree."""
    new_root = str(SD_ROOT).encode('ascii')
    feature_runtime = str(work / 'feature/src/runtime').encode('utf-8')
    paths = [(b'/switch/' + previous, new_root) for previous in (b'pes13-fex', b'pes13-nx')]
    paths += [(old.replace(b'/', b'\\\\'), new.replace(b'/', b'\\\\')) for old, new in tuple(paths)]
    paths.append((PRODUCER_RUNTIME_ROOT.encode('ascii'), feature_runtime))
    paths.append((b'/Users/ibnuputra/Desktop/NDSClient/SW/pes13_nx/local/fex3/production-v1-launchfix/project/src/runtime', feature_runtime))
    changes = {}
    for subtree in ('native-source', 'feature'):
        sources = work / subtree
        for file in sorted(sources.rglob('*')):
            if file.suffix not in ('.c', '.h', '.inc', '.cpp') or file.is_symlink() or not file.is_file():
                continue
            if not file.resolve().is_relative_to(sources):
                raise ValueError(f'Cannot relocate a native file outside the independent tree: {file}')
            original = updated = file.read_bytes()
            is_profiler = file == work / 'native-source/wine-nx-probe/source/thread_profile.c'
            if is_profiler and profiler_source is not None:
                updated = profiler_source.read_bytes().replace(b'\r\n', b'\n')
                if hashlib.sha256(updated).hexdigest() != '10e0486608831f53a4fbbaf3eb85aaab298cdc62c18923c351e371d32fe5a352':
                    raise ValueError(f'Unexpected r6 profiler fingerprint: {profiler_source}')
            for previous, replacement in paths:
                updated = updated.replace(previous, replacement)
            if file == sources / 'dlls/ntdll/unix/horizon.c':
                anchor = b'static int horizon_server_handle_create_file('
                guard = b'    if (is_dir)\n'
                if updated.count(anchor) != 1 or updated.count(guard) != 1:
                    raise ValueError('Unexpected PES6 file-open trace')
                updated = updated.replace(anchor, b'unsigned int pes6_sound_handle;\n\n' + anchor)
                updated = updated.replace(guard, b'''    if (filename && !reply.header.error && strrchr( filename, '/' ) &&
        !strcasecmp( strrchr( filename, '/' ) + 1, "0_sound.afs" ))
    {
        __atomic_store_n( &pes6_sound_handle, reply.handle, __ATOMIC_RELAXED );
    }
    if (filename && strstr( filename, "KONAMI-WIN32PES6" ))
    {
        horizon_trace( "[PES6-SAVE] create path=%s flags=%x access=%x opt=%x handle=%08x err=%08x\\n",
                       filename, flags, request->access, request->options, reply.handle, reply.header.error );
    }
''' + guard, 1)
                # Suppress per-input/message SD-card trace spam during gameplay
                updated = updated.replace(b'horizon_trace( "[HZINPUT]', b'if (0) horizon_trace( "[HZINPUT]')
                updated = updated.replace(b'horizon_trace( "[HZMSG]', b'if (0) horizon_trace( "[HZMSG]')
            if file == sources / 'dlls/ntdll/unix/signal_arm64.c':
                updated = updated.replace(b'horizon_trace( "[CONTINUE]', b'if (0) horizon_trace( "[CONTINUE]')
            if file == sources / 'dlls/ntdll/unix/virtual.c':
                prot_anchor = (
                    b'            old = get_win32_prot( vprot, view->protect );\n'
                    b'            status = set_protection( view, base, size, new_prot );'
                )
                if updated.count(prot_anchor) != 1:
                    raise ValueError('Unexpected NtProtectVirtualMemory anchor in virtual.c')
                updated = updated.replace(prot_anchor, (
                    b'            old = get_win32_prot( vprot, view->protect );\n'
                    b'            /* PES6 .rld/age RWX sections embed a spinlock (0x0461202b) on an executable\n'
                    b'             * page; MTRACK write-trapping it causes 52 full FEX cache wipes/sec (92% CPU).\n'
                    b'             * Inline FEX _ValidateCode guards still validate code bytes safely. */\n'
                    b'            if ((view->protect & SEC_IMAGE) &&\n'
                    b'                (new_prot == PAGE_EXECUTE_READ || new_prot == PAGE_READONLY) &&\n'
                    b'                size <= 0x10000 && (uintptr_t)base >= 0x03d5d000 && (uintptr_t)base < 0x05513000)\n'
                    b'                status = STATUS_SUCCESS;\n'
                    b'            else\n'
                    b'                status = set_protection( view, base, size, new_prot );'
                ), 1)
            if file == sources / 'dlls/win32u/winnx_drv.c':
                ext_anchor = b'        if ((scan & 0xff00) == 0xe000) input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;'
                if updated.count(ext_anchor) != 1:
                    raise ValueError('Unexpected winnx_drv.c extended key anchor')
                updated = updated.replace(ext_anchor, b'''        if ((scan & 0xff00) == 0xe000 ||
            input.ki.wVk == VK_UP || input.ki.wVk == VK_DOWN ||
            input.ki.wVk == VK_LEFT || input.ki.wVk == VK_RIGHT ||
            input.ki.wVk == VK_HOME || input.ki.wVk == VK_END ||
            input.ki.wVk == VK_PRIOR || input.ki.wVk == VK_NEXT ||
            input.ki.wVk == VK_INSERT || input.ki.wVk == VK_DELETE ||
            input.ki.wVk == VK_RCONTROL || input.ki.wVk == VK_RMENU ||
            input.ki.wVk == VK_DIVIDE)
            input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;''')
            if file.name == 'pes13_controller.h':
                updated = updated.replace(
                    b'    0x51, 0x45,             /* L: Q cursor; R: E dash */ \\\n'
                    b'    0x5a, 0x43,             /* ZL: Z manual; ZR: C special */ \\\n'
                    b'    0x1b, 0x0d,             /* Plus: Escape; Minus: Enter */ \\',
                    b'    0x51, 0x43,             /* L: Q cursor; R: C special */ \\\n'
                    b'    0x5a, 0x45,             /* ZL: Z manual; ZR: E dash (Sprint) */ \\\n'
                    b'    0x0d, 0x1b,             /* Plus: Enter (Start); Minus: Escape (Back) */ \\'
                )
            if file == sources / 'dlls/ntdll/unix/file.c':
                gfi_anchor = (
                    b'    *attr = 0;\n'
                    b'    ret = lstat( path, st );\n'
                    b'#ifdef __SWITCH__\n'
                    b'    if (ret == -1 && errno == EIO) ret = horizon_stat_open_file( path, st );\n'
                    b'#endif'
                )
                if updated.count(gfi_anchor) != 1:
                    raise ValueError('Unexpected get_file_info anchor in file.c')
                updated = updated.replace(gfi_anchor, (
                    b'    *attr = 0;\n'
                    b'#ifdef __SWITCH__\n'
                    b'    {\n'
                    b'        char clean_path[1024];\n'
                    b'        const char *stat_path = path;\n'
                    b'        size_t slen = len;\n'
                    b'        if (slen > 1 && slen < sizeof(clean_path) && path[slen - 1] == \'/\' && path[slen - 2] != \':\')\n'
                    b'        {\n'
                    b'            memcpy( clean_path, path, slen );\n'
                    b'            while (slen > 1 && clean_path[slen - 1] == \'/\' && clean_path[slen - 2] != \':\') slen--;\n'
                    b'            clean_path[slen] = 0;\n'
                    b'            stat_path = clean_path;\n'
                    b'        }\n'
                    b'        ret = lstat( stat_path, st );\n'
                    b'        if (ret == -1 && errno == EIO) ret = horizon_stat_open_file( stat_path, st );\n'
                    b'    }\n'
                    b'#else\n'
                    b'    ret = lstat( path, st );\n'
                    b'#endif'
                ), 1)
                qattr_anchor = b'    else WARN( "%s not found (%x)\\n", debugstr_us(attr->ObjectName), status );'
                if updated.count(qattr_anchor) == 1:
                    updated = updated.replace(qattr_anchor, (
                        b'    else {\n'
                        b'        extern void horizon_trace( const char *fmt, ... );\n'
                        b'        static int pes6_attr_fail;\n'
                        b'        if (pes6_attr_fail < 24) {\n'
                        b'            pes6_attr_fail++;\n'
                        b'            horizon_trace( "[PES6-ATTR] fail status=%08x unix=%s\\n", status, unix_name ? unix_name : "<null>" );\n'
                        b'        }\n'
                        b'        WARN( "%s not found (%x)\\n", debugstr_us(attr->ObjectName), status );\n'
                        b'    }'
                    ), 1)
                updated = updated.replace(
                    b'    info->TotalAllocationUnits.QuadPart = bsize * stfs.f_blocks / (info->BytesPerSector * info->SectorsPerAllocationUnit);\n'
                    b'    info->CallerAvailableAllocationUnits.QuadPart = bsize * stfs.f_bavail / (info->BytesPerSector * info->SectorsPerAllocationUnit);\n'
                    b'    info->ActualAvailableAllocationUnits.QuadPart = bsize * stfs.f_bfree / (info->BytesPerSector * info->SectorsPerAllocationUnit);',
                    b'    {\n'
                    b'        extern void horizon_trace( const char *fmt, ... );\n'
                    b'        static int diskfree_log_count;\n'
                    b'        ULONGLONG unit = (ULONGLONG)info->BytesPerSector * info->SectorsPerAllocationUnit;\n'
                    b'        ULONGLONG total = unit ? (bsize * stfs.f_blocks / unit) : 0;\n'
                    b'        ULONGLONG avail = unit ? (bsize * stfs.f_bavail / unit) : 0;\n'
                    b'        ULONGLONG freeu = unit ? (bsize * stfs.f_bfree / unit) : 0;\n'
                    b'        ULONGLONG cap_avail = unit ? ((1024ULL * 1024ULL * 1024ULL) / unit) : 262144ULL;\n'
                    b'        ULONGLONG cap_total = unit ? ((1536ULL * 1024ULL * 1024ULL) / unit) : 393216ULL;\n'
                    b'        if (avail == 0 && freeu > 0) avail = freeu;\n'
                    b'        if (avail == 0) avail = cap_avail;\n'
                    b'        if (freeu == 0) freeu = avail;\n'
                    b'        if (avail > cap_avail) avail = cap_avail;\n'
                    b'        if (freeu > cap_avail) freeu = cap_avail;\n'
                    b'        if (total == 0 || total > cap_total) total = cap_total;\n'
                    b'        if (total < avail) total = cap_total;\n'
                    b'        info->TotalAllocationUnits.QuadPart = total;\n'
                    b'        info->CallerAvailableAllocationUnits.QuadPart = avail;\n'
                    b'        info->ActualAvailableAllocationUnits.QuadPart = freeu;\n'
                    b'        if (diskfree_log_count < 16) {\n'
                    b'            diskfree_log_count++;\n'
                    b'            horizon_trace( "[PES6-DISKFREE] bsize=%llu blocks=%llu bfree=%llu bavail=%llu -> total=%llu avail=%llu unit=%llu\\n",\n'
                    b'                           (unsigned long long)bsize, (unsigned long long)stfs.f_blocks,\n'
                    b'                           (unsigned long long)stfs.f_bfree, (unsigned long long)stfs.f_bavail,\n'
                    b'                           (unsigned long long)total, (unsigned long long)avail, (unsigned long long)unit );\n'
                    b'        }\n'
                    b'    }'
                )
                updated = updated.replace(
                    b'    if ((status = server_get_unix_name( handle, &unix_name ))) return status;\n'
                    b'    if (!(ret = stat( unix_name, &st ))) ret = statvfs( unix_name, &stfs );\n'
                    b'    if (ret < 0) status = errno_to_status( errno );\n'
                    b'    free( unix_name );\n'
                    b'    if (status) return status;\n'
                    b'    if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode)) return STATUS_INVALID_DEVICE_REQUEST;\n'
                    b'    bsize = stfs.f_frsize;',
                    b'    memset( &stfs, 0, sizeof(stfs) );\n'
                    b'    unix_name = NULL;\n'
                    b'    status = server_get_unix_name( handle, &unix_name );\n'
                    b'    ret = -1;\n'
                    b'    if (!status && unix_name)\n'
                    b'    {\n'
                    b'        size_t ulen = strlen( unix_name );\n'
                    b'        while (ulen > 1 && unix_name[ulen - 1] == \'/\' && unix_name[ulen - 2] != \':\') unix_name[--ulen] = 0;\n'
                    b'        if (!stat( unix_name, &st )) ret = statvfs( unix_name, &stfs );\n'
                    b'    }\n'
                    b'    if (ret < 0) ret = statvfs( "sdmc:/", &stfs );\n'
                    b'    free( unix_name );\n'
                    b'    if (ret < 0) {\n'
                    b'        stfs.f_frsize = 4096; stfs.f_bsize = 4096;\n'
                    b'        stfs.f_blocks = 393216; stfs.f_bfree = 262144; stfs.f_bavail = 262144;\n'
                    b'    }\n'
                    b'    status = STATUS_SUCCESS;\n'
                    b'    bsize = stfs.f_frsize ? stfs.f_frsize : (stfs.f_bsize ? stfs.f_bsize : 4096);'
                )
            if file.name == 'pes13_preload.c':
                updated = updated.replace(b'0x0189a000', b'0x05200000')
            if file.name in ('fex_hang_gate.h', 'horizon_stall.h'):
                updated = updated.replace(
                    b'if (presents < 100 ||',
                    b'if ((presents < 100 && !(presents == 0 && seconds >= 15)) ||'
                )
            if is_profiler:
                gate = b'static int fex_hang_due(struct pes13_fex_stall_gate *gate,'
                guard = b'    if (presents < 100 ||'
                if updated.count(gate) != 1 or updated.count(guard) != 1:
                    raise ValueError(f'Unexpected hang capture gate in {file}: '
                                     f'{updated.count(gate)} declarations, {updated.count(guard)} guards')
                updated = updated.replace(gate, b'extern unsigned int pes6_sound_handle;\n' + gate)
                updated = updated.replace(guard, b'''    if (!presents && !__atomic_load_n(&pes6_sound_handle, __ATOMIC_RELAXED)) {
        gate->last_progress = seconds;
        return 0;
    }
    if ((presents && presents < 100) ||''')
                updated = updated.replace(b'"[FEX3-HANG] capture=%u', b'"[FEX3-HANG] afs-gate-v3 capture=%u')
                updated = updated.replace(
                    b'        for (j = 0; j < s->caller_count; ++j)\n'
                    b'            len += snprintf(line + len, sizeof(line) - len, " %llx", (unsigned long long)s->callers[j]);\n'
                    b'        wine_nx_runtime_trace(line);\n',
                    b'        for (j = 0; j < s->caller_count; ++j)\n'
                    b'            len += snprintf(line + len, sizeof(line) - len, " %llx", (unsigned long long)s->callers[j]);\n'
                    b'        wine_nx_runtime_trace(line);\n'
                    b'        if (s->tid == 4 && s->round == 0 && s->is_jit) {\n'
                    b'            uint32_t stk[48];\n'
                    b'            if (fex_stall_read(s->regs[8], stk, sizeof(stk))) {\n'
                    b'                len = snprintf(line, sizeof(line), "[FEX3-HANG-X86STACK] esp=%llx", (unsigned long long)s->regs[8]);\n'
                    b'                for (j = 0; j < 48 && len < (int)sizeof(line) - 12; ++j)\n'
                    b'                    len += snprintf(line + len, sizeof(line) - len, " %08x", stk[j]);\n'
                    b'                wine_nx_runtime_trace(line);\n'
                    b'            }\n'
                    b'        }\n'
                )
            if file.name == 'horizon_registry_server.h':
                updated = updated.replace(b'pes13-install.reg', b'pes6-install.reg')
                updated = updated.replace(b'[PES13-REG]', b'[PES6-REG]')
                updated = updated.replace(b'installdir=C:\\\\PES13\\\\', b'installdir=C:\\\\PES6\\\\')
                updated = updated.replace(
                    b'"WINE REGISTRY Version 2\\n[Software\\\\\\\\Wine\\\\\\\\Drivers]\\n\\"Audio\\"=\\"nxaudio\\"\\n";',
                    b'"WINE REGISTRY Version 2\\n"\n'
                    b'            "[Software\\\\\\\\Wine\\\\\\\\Drivers]\\n"\n'
                    b'            "\\"Audio\\"=\\"nxaudio\\"\\n"\n'
                    b'            "[Software\\\\\\\\Microsoft\\\\\\\\Windows\\\\\\\\CurrentVersion\\\\\\\\Explorer\\\\\\\\Shell Folders]\\n"\n'
                    b'            "\\"Personal\\"=\\"C:\\\\\\\\users\\\\\\\\steamuser\\\\\\\\Documents\\"\\n"\n'
                    b'            "[Software\\\\\\\\Microsoft\\\\\\\\Windows\\\\\\\\CurrentVersion\\\\\\\\Explorer\\\\\\\\User Shell Folders]\\n"\n'
                    b'            "\\"Personal\\"=\\"C:\\\\\\\\users\\\\\\\\steamuser\\\\\\\\Documents\\"\\n";'
                )
            if file.name in ('fextendo_startup_art.h', 'fextendo_keyboard_switch.h',
                             'fextendo_launch_memory.h', 'fextendo_startup_check.h'):
                updated = updated.replace(b'PES13  /  ', b'PES6  /  ')
                updated = updated.replace(b'PES13 - FEXTendo', b'Pro Evolution Soccer 6')
                updated = updated.replace(b'PES13-FEXTendo', b'Pro Evolution Soccer 6')
            if original != updated:
                file.write_bytes(updated)
                changes[file.relative_to(work).as_posix()] = hashlib.sha256(updated).hexdigest()
    return changes


def build(prepared, cache, sdk, upstream, work, jobs, shell32=None, fps_menu=False, warmup=False, branding=False, stability=False, jit_ladder=False, jit128_default=False, embed_art_dir=None):
    if embed_art_dir is not None and not jit128_default:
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
    version = '0.1.0-C43-FPS' if fps_menu else ('0.1.0-C39-ML' if shell32 else VERSION)
    if warmup:
        version = '0.1.0-C44-JIT'
    if branding:
        version = '0.1.0-C45-UI'
    if stability:
        version = '0.1.0-C46-JIT'
    if jit_ladder:
        version = '0.1.0-C47-JIT'
    if jit128_default:
        version = '0.1.0-C48-JIT'
    if embed_art_dir is not None:
        version = '0.1.0-C49-ART'
    work.mkdir(parents=True)
    embed_art = None
    if embed_art_dir is not None:
        if __package__:
            from .pes6_embed_art import prepare_compressed_art
        else:
            from pes6_embed_art import prepare_compressed_art
        embed_art = prepare_compressed_art(embed_art_dir, work / 'embedded-art')
    stage(upstream, work / 'pes6-overlay', shell32=shell32, fps_menu=fps_menu, warmup=warmup, branding=branding, stability=stability, jit_ladder=jit_ladder, jit128_default=jit128_default, embed_art=embed_art)
    for directory in ('native-source', 'feature'):
        shutil.copytree(prepared / directory, work / directory, symlinks=True)
    overlay = work / 'pes6-overlay'
    metadata = json.loads((overlay / 'overlay.json').read_text(encoding='utf-8'))
    for name in metadata['overlay_sha256']:
        destination = work / name
        if not destination.resolve().is_relative_to(work) or destination.is_symlink():
            raise ValueError(f'Overlay destination is outside the independent work tree: {destination}')
        shutil.copyfile(overlay / name, destination)
    profiler_source = upstream.parent / 'production-r6/source/generated/native-wine/wine-nx-probe/source/thread_profile.c'
    relocated = relocate_native_runtime_roots(work, profiler_source)

    source = work / 'native-source/wine-nx-probe'
    binary = work / 'native-build'
    env = dict(os.environ, DEVKITPRO=str(sdk), DEVKITA64=str(sdk / 'devkitA64'))
    env['PATH'] = os.pathsep.join((str(sdk / 'devkitA64/bin'), str(sdk / 'tools/bin'), env['PATH']))
    with (work / 'build.log').open('w', encoding='utf-8') as log:
        def run(*argv):
            subprocess.run(argv, cwd=work, env=env, stdout=log, stderr=subprocess.STDOUT, check=True)

        run('cmake', '-S', source, '-B', binary, '-G', 'Ninja',
            f'-DCMAKE_TOOLCHAIN_FILE={source / "cmake/switch-devkitA64.cmake"}',
            f'-DWINE_NX_PE_BUILD_DIR={cache / "pe"}', '-DWINE_NX_BOX64_DYNAREC=OFF',
            '-DWINE_NX_BOX64_INTERPRETER=OFF', '-DWINE_NX_STOCK_MESA=OFF',
            f'-DWINE_NX_MESA_SWITCH_DIR={cache / MESA_LIBS}', f'-DPES13_FEX_DIR={work / "feature/src/fex"}',
            f'-DPES13_LIBNX_EXCEPTION_OBJECT={cache / LIBNX_EXCEPTION}', '-DCMAKE_BUILD_TYPE=Release')
        run('cmake', '--build', binary, '--target', 'wine-nx-runtime', '-j', str(jobs))
        nacp = work / 'pes6-switch.nacp'
        elf = binary / 'wine-nx-runtime.elf'
        pending = work / 'pes6-switch.pending.nro'
        icon_file = Path(__file__).resolve().parent.parent / 'dist/PES6-Switch-v0.1.0-alpha/pes6-icon.jpg'
        run(sdk / 'tools/bin/nacptool', '--create', TITLE, 'PES6-Switch', version, nacp)
        nro_cmd = [sdk / 'tools/bin/elf2nro', elf, pending, f'--nacp={nacp}']
        if icon_file.is_file():
            nro_cmd.append(f'--icon={icon_file}')
        run(*nro_cmd)

    data = pending.read_bytes()
    assets = inspect_nro(data, expected_version=version)
    pending.rename(work / NRO_NAME)
    (work / 'build.json').write_text(json.dumps({
        'nro': NRO_NAME, 'sha256': hashlib.sha256(data).hexdigest(),
        'version': version, 'hardware_tested': False, 'overlay_sha256': metadata['overlay_sha256'],
        'runtime_catalog_id': metadata['runtime_catalog_id'], 'nro_assets': assets,
        'relocated_native_sha256': relocated,
        **({'shell32_sha256': hashlib.sha256(shell32.read_bytes()).hexdigest()} if shell32 else {}),
    }, indent=2) + '\n', encoding='utf-8')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--upstream', type=Path, required=True, help='public source/production-v0.4.2 snapshot')
    parser.add_argument('--prepared', type=Path, required=True, help='complete v0.4.2 native-source and feature build tree')
    parser.add_argument('--cache', type=Path, required=True, help='pinned upstream Wine PE and Mesa build cache')
    parser.add_argument('--sdk', type=Path, default=Path('/opt/devkitpro'))
    parser.add_argument('--work', type=Path, help='new isolated directory for the PES6 build')
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--check', action='store_true', help='check prerequisites without changing files')
    parser.add_argument('--shell32', type=Path, help='rebuilt C39 x86 shell32.dll to include in the verified catalog')
    parser.add_argument('--fps-menu', action='store_true', help='opt-in C43 30 FPS / 60 FPS launcher setting; requires C39 shell32')
    parser.add_argument('--warmup', action='store_true', help='C44 opt-in short JIT blocks and bounded frame timing; requires --fps-menu')
    parser.add_argument('--branding', action='store_true', help='C45 port branding and Debug pipeline/warmup reports; requires --warmup')
    parser.add_argument('--stability', action='store_true', help='C46 FEX JIT menu and opt-in detailed reporting; requires --branding')
    parser.add_argument('--jit-ladder', action='store_true', help='C47 opt-in JIT 64/96/128/500 ladder; requires --stability')
    parser.add_argument('--jit128-default', action='store_true', help='C48 128/500-only JIT menu with 128 as default; requires --stability')
    parser.add_argument('--embed-art', type=Path, help='C49 directory with background.rgba, blur.rgba, and icon.rgba to embed into NRO .rodata; requires --jit128-default')
    args = parser.parse_args()
    prepared, cache, sdk = (path.resolve() for path in (args.prepared, args.cache, args.sdk))
    if args.fps_menu and args.shell32 is None:
        parser.error('--fps-menu requires --shell32')
    if args.warmup and not args.fps_menu:
        parser.error('--warmup requires --fps-menu')
    if args.branding and not args.warmup:
        parser.error('--branding requires --warmup')
    if args.embed_art is not None and not args.jit128_default:
        parser.error('--embed-art requires --jit128-default')
    if (args.jit_ladder or args.jit128_default) and not args.stability:
        parser.error("--jit-ladder/--jit128-default requires --stability")
    if args.stability and not args.branding:
        parser.error('--stability requires --branding')
    if args.jobs <= 0 or (args.work is None and not args.check):
        parser.error('use positive --jobs and provide --work when building')
    errors = check_inputs(prepared, cache, sdk)
    if errors:
        print('\n'.join(errors), file=sys.stderr)
        return 1
    if args.check:
        print('PES6 NRO build prerequisites are present.')
        return 0
    work = args.work.resolve()
    if work.is_relative_to(prepared) or work.is_relative_to(args.upstream.resolve()):
        parser.error('--work must be outside the upstream source and build trees')
    try:
        build(prepared, cache, sdk, args.upstream.resolve(), work, args.jobs, shell32=args.shell32, fps_menu=args.fps_menu, warmup=args.warmup, branding=args.branding, stability=args.stability, jit_ladder=args.jit_ladder, jit128_default=args.jit128_default, embed_art_dir=args.embed_art.resolve() if args.embed_art else None)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f'PES6 build failed: {error}\nBuild log, when compilation starts: {work / "build.log"}', file=sys.stderr)
        return 1
    print(f'Built {work / NRO_NAME}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
