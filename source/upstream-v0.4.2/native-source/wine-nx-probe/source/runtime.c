#include <switch.h>
#define FX_SCREEN_DEBUG 1
#include "fextendo_launch_debug.h"
#include "fextendo_launch_memory.h"
#include "fextendo_startup_heap.h"
void wine_nx_transition_event(unsigned,unsigned,uint64_t,uint64_t);
#define FX_TRANSITION_TRACE 1
#define FX_RUST_HEAP 1

#define FX_SCRATCH_PAGES 2
#define FX_PAGE_STORE 1
#define FX_SCRATCH_RESERVE 1
#define FX_SCRATCH_RESERVE_VERSION 3
#define FX_LIVE_TRACE 1


#define FX_THREAD_STACK_RESERVE 1
#include "fextendo_thread_stack.h"

#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>

#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winbase.h"
#include "winnt.h"
#include "winternl.h"
#include "wine/server.h"
#include "unix_private.h"
#include "horizon_private.h"
#include "launcher.h"
#include "launcher_list.h"
#include "launcher_settings.h"
#include "pointer_cursor.h"
#include "compositor.h"
#include "std_stream_lines.h"
#include "thread_profile.h"
#include "xinput.h"
#include "../../dlls/xinput1_3/nx_pad.h"
#include "pes13_controller.h"
#include "wine_bridge.h"
/* LGPL-2.1-or-later. No-storage stdio for the production-only runtime. */
#ifndef FEXTENDO_SILENT_IO_H
#define FEXTENDO_SILENT_IO_H
#include <sys/iosupport.h>
#include <string.h>

#define FX_NULL_PATH "fextendo-null:/stdio"

static int fx_null_open(struct _reent *r, void *fd, const char *path, int flags, int mode)
{
    (void)r; (void)fd; (void)path; (void)flags; (void)mode;
    return 0;
}
static int fx_null_close(struct _reent *r, void *fd)
{
    (void)r; (void)fd; return 0;
}
static ssize_t fx_null_write(struct _reent *r, void *fd, const char *data, size_t size)
{
    (void)r; (void)fd; wine_nx_launch_debug_write(data,size); return (ssize_t)size;
}
static ssize_t fx_null_read(struct _reent *r, void *fd, char *data, size_t size)
{
    (void)r; (void)fd; (void)data; (void)size; return 0;
}
static off_t fx_null_seek(struct _reent *r, void *fd, off_t offset, int whence)
{
    (void)r; (void)fd; (void)offset; (void)whence; return 0;
}
static int fx_null_fstat(struct _reent *r, void *fd, struct stat *st)
{
    (void)r; (void)fd;
    memset(st, 0, sizeof(*st));
    st->st_mode = S_IFCHR | 0666;
    st->st_nlink = 1;
    return 0;
}
static int fx_null_stat(struct _reent *r, const char *path, struct stat *st)
{
    (void)path; return fx_null_fstat(r, NULL, st);
}
static int fx_null_truncate(struct _reent *r, void *fd, off_t size)
{
    (void)size; return fx_null_close(r, fd);
}
static const devoptab_t fx_null_device = {
    .name = "fextendo-null", .structSize = 0,
    .open_r = fx_null_open, .close_r = fx_null_close,
    .write_r = fx_null_write, .read_r = fx_null_read,
    .seek_r = fx_null_seek, .fstat_r = fx_null_fstat, .stat_r = fx_null_stat,
    .ftruncate_r = fx_null_truncate, .fsync_r = fx_null_close,
};
static int fx_silent_io_init(void)
{
    if (AddDevice(&fx_null_device) < 0) return 0;
    /* Native libraries use descriptors 0/1/2; Wine gets ordinary, duplicable
     * file handles backed by this same device instead of std*.txt on SD. */
    devoptab_list[STD_IN] = &fx_null_device;
    devoptab_list[STD_OUT] = &fx_null_device;
    devoptab_list[STD_ERR] = &fx_null_device;
    return 1;
}
#endif


/* The sampler finds an x86 context through these without Wine's headers. */
C_ASSERT( FIELD_OFFSET( TEB, TlsSlots[WOW64_TLS_CPURESERVED] ) == NX_PROF_TEB_CPU_AREA );
C_ASSERT( sizeof(WOW64_CPURESERVED) == NX_PROF_CPU_CONTEXT && TYPE_ALIGNMENT( I386_CONTEXT ) <= NX_PROF_CPU_CONTEXT );
C_ASSERT( FIELD_OFFSET( I386_CONTEXT, Ebp ) == NX_PROF_I386_EBP );
C_ASSERT( FIELD_OFFSET( I386_CONTEXT, Esp ) == NX_PROF_I386_ESP );

u32 __nx_applet_type = AppletType_Application;
size_t __nx_heap_size = 256 * 1024 * 1024;
unsigned char __attribute__((aligned(16))) __nx_exception_stack[0x10000];
uint64_t __nx_exception_stack_size = sizeof(__nx_exception_stack);
/* Run __libnx_exception_handler even when hbloader/Atmosphere has attached
 * as the debugger (which is always the case for NRO launches). Without this,
 * libnx's exception.s short-circuits to abort before calling our handler. */
u32 __nx_exception_ignoredebug = 1;

#define WINE_ROOT "sdmc:/switch/pes13-fex"
#define WINE_DRIVE_C WINE_ROOT "/drive_c"
#define WINE_SYSTEM_DIR WINE_DRIVE_C "/windows/system32"
#define RUNTIME_DIR WINE_ROOT
#define FX_CRASH_LOG 1
#include "fextendo_crash.h"
void wine_nx_transition_fex_image(uint64_t base,uint64_t size) {(void)base;(void)size;}
void wine_nx_transition_event(unsigned kind,unsigned code,uint64_t detail,uint64_t address) {
    fx_launch_debug_log("[FAILURE] kind=%u code=%08x detail=%llu address=%llx",kind,code,
        (unsigned long long)detail,(unsigned long long)address);
}
#include "fextendo_rust_heap.h"
#define DEFAULT_TARGET WINE_DRIVE_C "/PES13/pes2013.exe"
#ifdef WINE_NX_BOX64_DYNAREC
#define WINE_NX_RUNTIME_BUILD "pes13-nx-0.2.0-vk1-production"
#else
#define WINE_NX_RUNTIME_BUILD "pes13-fextendo-production-no-log-v1"
#endif
#define MAX_RUNTIME_MODULES 64
#define MAX_IMPORT_DEPTH 16

extern void wine_nx_runtime_platform_init(void);
extern void wine_nx_runtime_environment_init(void);
extern NTSTATUS wine_nx_loader_bootstrap( const UNICODE_STRING *main_nt_name );
extern NTSTATUS wine_nx_loader_fixup_main_imports(void);
extern NTSTATUS wine_nx_loader_attach_main(void);
extern const char *wine_nx_loader_last_import_dll(void);
extern NTSTATUS wine_nx_loader_last_import_status(void);
extern const char *wine_nx_loader_last_open_path(void);
extern NTSTATUS wine_nx_loader_last_open_status(void);
extern const char *wine_nx_loader_last_export_diag(void);
extern int wine_nx_sd_cache_install(void);

static FILE *log_file;

struct runtime_module
{
    char path[512];
    char dir[512];
    char name[128];
    void *base;
    SIZE_T size;
    IMAGE_NT_HEADERS64 *nt;
    int is_main;
    int resolving_imports;
    int imports_scanned;
};

struct import_stats
{
    unsigned int dlls;
    unsigned int loaded_dlls;
    unsigned int missing_dlls;
    unsigned int imports;
    unsigned int bound;
    unsigned int unresolved;
    unsigned int forwarded;
};

static struct runtime_module modules[MAX_RUNTIME_MODULES];
static unsigned int module_count;

static pthread_t log_main_thread;
static int log_main_thread_set;

/* The text console and the Wine framebuffer both own the default nwindow, so
 * once a GUI app brings up the display driver we hand the screen over to the
 * framebuffer and stop driving the console (logs still go to the file). */
static int wine_nx_console_active = 0;
static Framebuffer wine_nx_fb;
static int wine_nx_fb_ready;
static pthread_mutex_t wine_nx_fb_mutex = PTHREAD_MUTEX_INITIALIZER;
static void *wine_nx_fb_pending_bits;
static int wine_nx_fb_pending_stride;
static int wine_nx_fb_pending_dirty;
static int wine_nx_fb_lock_depth;
static u64 wine_nx_fb_last_present;
static unsigned int wine_nx_fb_frames; /* frames queued to the display, for [PROGRESS] */

static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;
static char log_file_buffer[64 * 1024];
/* LGPL-2.1-or-later. Only the diagnostics thread enters a metrics batch.
 * Fault/exit records still flush immediately. Other threads cannot inherit
 * this TLS state, so a concurrent bring-up failure is not buffered. */
/* LGPL-2.1-or-later. Defer only known routine lines to the existing flusher.
 * Unknown FEX messages, fault/error messages and flusher failure keep the
 * old immediate-flush policy. fwrite can still flush a full stdio buffer. */
static uint64_t fex_warm_deferred;
static int fex_warm_routine_line(const char *line)
{
    static const char *const prefixes[] = {
        "[FEX3-SMC2] blocks=", "[FEX-JIT] slot=",
        "[FEX2] thread create\n", "[FEX2] thread ready\n",
        "[FEX3-RESUME] waits=", "[FEX3-JIT] phase="
    };
    unsigned i;
    for (i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i)
        if (!strncmp(line, prefixes[i], strlen(prefixes[i]))) return 1;
    return 0;
}

static __thread int fex_log_metrics_batch;

static int fex_log_should_flush(const char *line, int running, int urgent)
{
    if (running && !urgent && !fex_log_metrics_batch && fex_warm_routine_line(line)) {
        __atomic_add_fetch(&fex_warm_deferred, 1, __ATOMIC_RELAXED);
        return 0;
    }
    return !running || urgent ||
           (!fex_log_metrics_batch && !strncmp(line, "[FEX", 4));
}

/* Only placement policy; do not change guest processor count or time. */
int wine_nx_fex_auto_core3;
extern int wine_nx_fex_balance_stable;
static int log_flusher_running;
static int wine_nx_production;

/* Lines that must reach the SD card even if the process dies right after. */
static int log_line_is_urgent( const char *line )
{
    return !strncmp( line, "[EXC]", 5 ) || !strncmp( line, "[EXIT]", 6 ) ||
           !strncmp( line, "[FAIL]", 6 ) || !strncmp( line, "[PE32 TEST]", 11 ) ||
           !strncmp( line, "[LIFECYCLE] final", 17 ) || !strncmp( line, "[LIFECYCLE] verdict", 19 );
}

static void runtime_tick_std_streams(void);
static void runtime_report_interpreter(void);

/* Set at startup unless gl-noclean.txt or gl-clean.txt chose: the cache clean
 * of pinned GPU buffers before each submission goes off and on. */
static int clean_alternates;
extern int wine_nx_nouveau_skip_clean __attribute__((weak));

/* A test of the clean libdrm_nouveau does before every GPU submission, ~12% of
 * Direct3D's drawing thread in NFSU2: from a minute in, 30 seconds off, 30
 * seconds on. [PROGRESS] cleans= stops growing while it is off, so one race
 * shows its cost, and whether anything flickers shows whether the GPU needs it. */
static void runtime_alternate_clean(void)
{
    static u64 start;
    static int last = -1;
    u64 now = armGetSystemTick(), seconds;
    int skip;

    if (!clean_alternates) return;
    if (!start) start = now;
    seconds = armTicksToNs( now - start ) / 1000000000ull;
    skip = seconds >= 60 && (seconds / 30) % 2 == 0;
    if (skip == last) return;
    last = skip;
    wine_nx_nouveau_skip_clean = skip;
    if (log_file)
    {
        pthread_mutex_lock( &log_mutex );
        fprintf( log_file, "[CLEAN] %s at %llus\n", skip ? "off" : "on", (unsigned long long)seconds );
        pthread_mutex_unlock( &log_mutex );
    }
}

/* The production profile keeps routine SD writes off the hot path. Fatal
 * messages still flush immediately; routine logs may lose their final 5 s. */
/* LGPL-2.1-or-later. Cumulative diagnostics only; never change guest time.
 * No allocation, sleep, mutex, or I/O on the presentation path. Snapshots
 * may straddle a concurrent update; totals are retained in the next report. */
#ifndef PES13_FEX_FRAME_METRICS_H
#define PES13_FEX_FRAME_METRICS_H
#include <stdint.h>

#define FEX_FRAME_BINS 9
static const uint64_t fex_frame_limits_us[FEX_FRAME_BINS - 1] = {
    8334, 16667, 20000, 33334, 50000, 100000, 250000, 500000
};
struct fex_frame_hist {
    uint64_t bins[FEX_FRAME_BINS], sum_us, peak_us;
};

static unsigned fex_frame_bucket(uint64_t us)
{
    unsigned i = 0;
    while (i < FEX_FRAME_BINS - 1 && us > fex_frame_limits_us[i]) ++i;
    return i;
}

static void fex_frame_add(struct fex_frame_hist *hist, uint64_t us)
{
    uint64_t peak = __atomic_load_n(&hist->peak_us, __ATOMIC_RELAXED);
    __atomic_add_fetch(&hist->bins[fex_frame_bucket(us)], 1, __ATOMIC_RELAXED);
    __atomic_add_fetch(&hist->sum_us, us, __ATOMIC_RELAXED);
    while (us > peak && !__atomic_compare_exchange_n(&hist->peak_us, &peak, us,
                                                   1, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {}
}

/* Peak is since launch, not a misleading reset/re-race maximum. */
static struct fex_frame_hist fex_frame_delta(const struct fex_frame_hist *hist,
                                            struct fex_frame_hist *previous)
{
    struct fex_frame_hist now, delta;
    unsigned i;
    for (i = 0; i < FEX_FRAME_BINS; ++i) {
        now.bins[i] = __atomic_load_n(&hist->bins[i], __ATOMIC_RELAXED);
        delta.bins[i] = now.bins[i] - previous->bins[i];
    }
    now.sum_us = __atomic_load_n(&hist->sum_us, __ATOMIC_RELAXED);
    delta.sum_us = now.sum_us - previous->sum_us;
    now.peak_us = delta.peak_us = __atomic_load_n(&hist->peak_us, __ATOMIC_RELAXED);
    *previous = now;
    return delta;
}
#endif

/* LGPL-2.1-or-later. Included in runtime.c before the log flusher.
 * Raw ticks belong to libnx's physical counter. No guest-clock modification.
 * Stream history is thread-local so different queues/swapchains are not
 * interpreted as a burst of frames from the PES swapchain. */
static void log_line(const char *fmt, ...);
#include "/home/blekjek/pes13-build/production-input-fix/approved/source/src/runtime/fex_short_trace.h"
/* Retain the previous four runs before opening the current runtime log.
 * Only exact runtime-owned names are rotated. No save/config/cache paths. */
#ifndef FEXTENDO_LOGS_H
#define FEXTENDO_LOGS_H
#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>

static FILE *fx_open_log(const char *directory, int *rotation_error)
{
    (void)directory; *rotation_error = 0; return NULL;
}
#endif

/* LGPL-2.1-or-later. Preset writes complete before the guest can start. */
#ifndef FEXTENDO_PRESETS_H
#define FEXTENDO_PRESETS_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include "fextendo_keyboard_options.h"

static const char *const fx_preset_ids[4] = {"medium-720","low-720","extra-low-540","high-720"};
static const char *const fx_preset_names[4] = {"Medium 720p","Low 720p","Extra Low 540p","High 720p"};
static const char *const fx_preset_details[4] = {"1280 x 720  /  Balanced detail","1280 x 720  /  Reduced detail","960 x 540  /  Low detail","1280 x 720  /  Maximum detail"};
static const char *const fx_targets[5] = {
    "/drive_c/KONAMI/Pro Evolution Soccer 2013/settings.dat",
    "/drive_c/PES13/settings.dat",
    "/drive_c/users/steamuser/Documents/KONAMI/Pro Evolution Soccer 2013/settings.dat",
    "/drive_c/PES13/dxvk.conf", "/launcher/selected.txt"};
static uint32_t fx_u32(const unsigned char *p) { return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static uint16_t fx_crc(const unsigned char *d) {
    unsigned v=0,i,j;
    for(i=0;i<852;i++){v^=(unsigned)((i==12||i==13)?0:d[i])<<8;
        for(j=0;j<8;j++)v=((v<<1)^((v&32768)?0x1021:0))&65535;}
    return (uint16_t)~v;
}
static int fx_valid_settings(const unsigned char *d,size_t n) {
    return n==852 && fx_u32(d)==0x46434557 && fx_u32(d+4)==2 && fx_u32(d+8)==852 &&
        ((unsigned)d[12]|(unsigned)d[13]<<8)==fx_crc(d);
}
static size_t fx_read(const char *path,void *data,size_t cap) {
    FILE *f=fopen(path,"rb");size_t n;if(!f)return 0;
    n=fread(data,1,cap,f);if(ferror(f)||fgetc(f)!=EOF)n=0;fclose(f);return n;
}
static int fx_write(const char *path,const void *data,size_t size) {
    FILE *f=fopen(path,"wb");int ok;if(!f)return 0;
    ok=fwrite(data,1,size,f)==size && !fflush(f) && !fsync(fileno(f));
    if(fclose(f))ok=0;
    return ok;
}
static int fx_mkdir_parents(const char *path) {
    char p[768];size_t i;if(strlen(path)>=sizeof(p))return 0;strcpy(p,path);
    for(i=1;p[i];i++)if(p[i]=='/' && p[i-1]!=':'){
        p[i]=0;if(mkdir(p,0777)&&errno!=EEXIST)return 0;p[i]='/';}
    return 1;
}
static int fx_keyboard_options_read(const char *path,struct fx_keyboard_options *out) {
    char data[128]={0};unsigned shortcut,top,hold=0;int end=0,tail=0;
    size_t n=fx_read(path,data,sizeof(data)-1);
    if(!n||sscanf(data,"[keyboard]\nshortcut=%u\ntop=%u\n%n",&shortcut,&top,&end)!=2||
       shortcut>=FX_KEYBOARD_SHORTCUTS||top>1)return 0;
    /* Existing two-field files keep their shortcut/position and get Instant.
     * Do not rewrite preferences just because a new build was opened. */
    if(end!=(int)n&&(sscanf(data+end,"hold_ms=%u\n%n",&hold,&tail)!=1||end+tail!=(int)n))return 0;
    if(hold>2000||fx_keyboard_hold_index((int)hold)<0)return 0;
    *out=(struct fx_keyboard_options){(int)shortcut,(int)top,(int)hold};return 1;
}
static struct fx_keyboard_options fx_keyboard_options_load(const char *root) {
    struct fx_keyboard_options out={0};char path[800];
    snprintf(path,sizeof(path),"%s/launcher/keyboard.ini",root);
    if(fx_keyboard_options_read(path,&out))return out;
    snprintf(path,sizeof(path),"%s/launcher/keyboard.ini.old",root);
    fx_keyboard_options_read(path,&out);return out;
}
static int fx_keyboard_options_save(const char *root,struct fx_keyboard_options value) {
    char path[768],old[800],tmp[800],text[80];struct fx_keyboard_options previous;
    if(value.shortcut<0||value.shortcut>=FX_KEYBOARD_SHORTCUTS||value.top<0||value.top>1||
       fx_keyboard_hold_index(value.hold_ms)<0)return 0;
    snprintf(path,sizeof(path),"%s/launcher/keyboard.ini",root);
    snprintf(old,sizeof(old),"%s.old",path);snprintf(tmp,sizeof(tmp),"%s.new",path);
    int n=snprintf(text,sizeof(text),"[keyboard]\nshortcut=%d\ntop=%d\nhold_ms=%d\n",value.shortcut,value.top,value.hold_ms);
    if(!fx_mkdir_parents(path)||!fx_write(tmp,text,(size_t)n))return 0;
    if(fx_keyboard_options_read(path,&previous)){
        if(unlink(old)&&errno!=ENOENT)return 0;
        if(rename(path,old))return 0;
    }else if(unlink(path)&&errno!=ENOENT)return 0;
    if(rename(tmp,path)){rename(old,path);return 0;}
    unlink(old);return 1;
}
/* A small journal makes an interrupted multi-file update recoverable on restart.
 * The game is never allowed to launch while recovery is incomplete. */
static int fx_recover(const char *root) {
    char journal[768],path[768],old[800],tmp[800];unsigned char mask;int i;
    snprintf(journal,sizeof(journal),"%s/launcher/preset.txn",root);
    if(access(journal,F_OK))return errno==ENOENT;
    if(fx_read(journal,&mask,1)!=1 || mask&~31)return 0;
    for(i=0;i<5;i++){
        snprintf(path,sizeof(path),"%s%s",root,fx_targets[i]);
        snprintf(old,sizeof(old),"%s.fxt-old",path);snprintf(tmp,sizeof(tmp),"%s.fxt-new",path);
        if(!access(old,F_OK)) {
            /* Horizon's rename does not replace an existing destination. */
            if(unlink(path)&&errno!=ENOENT)return 0;
            if(rename(old,path))return 0;
        }
        else if(!(mask&(1u<<i)) && unlink(path) && errno!=ENOENT)return 0;
        else if((mask&(1u<<i)) && access(path,F_OK))return 0;
        unlink(tmp);
    }
    return !unlink(journal);
}
static int fx_selected(const char *root) {
    char path[768],b[8]={0};snprintf(path,sizeof(path),"%s/launcher/selected.txt",root);
    return fx_read(path,b,7)==2 && b[0]>='0' && b[0]<='3' && b[1]=='\n' ? b[0]-'0':0;
}
static int fx_menu_sound(const char *root) {
    char p[768],b[2];snprintf(p,sizeof(p),"%s/launcher/menu-sound.txt",root);
    return fx_read(p,b,2)!=2||b[0]!='0'||b[1]!='\n';
}
static int fx_menu_sound_save(const char *root,int on) {
    char p[768];snprintf(p,sizeof(p),"%s/launcher/menu-sound.txt",root);
    return fx_write(p,on?"1\n":"0\n",2);
}
static int fx_background_music(const char *root) {
    char p[768],b[2];snprintf(p,sizeof(p),"%s/launcher/background-music.txt",root);
    return fx_read(p,b,2)!=2||b[0]!='0'||b[1]!='\n';
}
static int fx_background_music_save(const char *root,int on) {
    char p[768];snprintf(p,sizeof(p),"%s/launcher/background-music.txt",root);
    return fx_write(p,on?"1\n":"0\n",2);
}
static uint64_t fx_last_played(const char *root) {
    char path[768],text[32];snprintf(path,sizeof(path),"%s/launcher/last-played.txt",root);
    size_t n=fx_read(path,text,sizeof(text));uint64_t value=0;
    if(n<2||n>11||text[n-1]!='\n')return 0;
    for(size_t i=0;i<n-1;i++){if(text[i]<'0'||text[i]>'9')return 0;value=value*10+text[i]-'0';}
    return value>=946684800ull&&value<=4102444800ull?value:0;
}
static int fx_last_played_save(const char *root,uint64_t timestamp) {
    if(timestamp<946684800ull||timestamp>4102444800ull)return 0;
    char path[768],text[32];snprintf(path,sizeof(path),"%s/launcher/last-played.txt",root);
    int n=snprintf(text,sizeof(text),"%llu\n",(unsigned long long)timestamp);
    return fx_write(path,text,(size_t)n);
}
static void fx_last_played_label(char text[48],uint64_t played,uint64_t now) {
    if(!played){snprintf(text,48,"Never");return;}
    if(now<played||now<946684800ull){snprintf(text,48,"Recently");return;}
    uint64_t seconds=now-played,value;const char *unit;
    if(seconds<60){snprintf(text,48,"Just now");return;}
    if(seconds<3600){value=seconds/60;unit="minute";}
    else if(seconds<86400){value=seconds/3600;unit="hour";}
    else if(seconds<2592000){value=seconds/86400;unit="day";}
    else if(seconds<31536000){value=seconds/2592000;unit="month";}
    else{value=seconds/31536000;unit="year";}
    snprintf(text,48,"%llu %s%s ago",(unsigned long long)value,unit,value==1?"":"s");
}
static int fx_debug_timestamp(const char *root) {
    char p[768],b[2];snprintf(p,sizeof(p),"%s/launcher/debug-timestamp.txt",root);
    return fx_read(p,b,2)==2&&b[0]=='1'&&b[1]=='\n';
}
static int fx_debug_timestamp_save(const char *root,int on) {
    char p[768];snprintf(p,sizeof(p),"%s/launcher/debug-timestamp.txt",root);
    return fx_write(p,on?"1\n":"0\n",2);
}
static int fx_debug_launch(const char *root) {
    char p[768],b[2];snprintf(p,sizeof(p),"%s/launcher/debug-launch.txt",root);
    return fx_read(p,b,2)==2&&b[0]=='1'&&b[1]=='\n';
}
static int fx_debug_launch_save(const char *root,int on) {
    char p[768];snprintf(p,sizeof(p),"%s/launcher/debug-launch.txt",root);
    return fx_write(p,on?"1\n":"0\n",2);
}
static int fx_apply_preset(const char *root,int selected) {
    unsigned char data[5][4096],mask=0;size_t sizes[5];
    char path[5][768],tmp[5][800],old[5][800],source[768],journal[768],journal_tmp[800];
    unsigned char templ[852],canonical[852];int i;size_t n;
    if(selected<0||selected>3||!fx_recover(root))return 0;
    snprintf(source,sizeof(source),"%s/launcher/presets/%s.dat",root,fx_preset_ids[selected]);
    if(fx_read(source,templ,sizeof(templ))!=852||!fx_valid_settings(templ,852))return 0;
    if(fx_u32(templ+16)!=(selected==2?960u:1280u)||fx_u32(templ+20)!=(selected==2?540u:720u)||
       fx_u32(templ+24)!=1||fx_u32(templ+28)!=(selected==0?1u:selected==3?2u:0u)||!(templ[14]&1))return 0;
    snprintf(journal,sizeof(journal),"%s/launcher/preset.txn",root);
    snprintf(journal_tmp,sizeof(journal_tmp),"%s.tmp",journal);
    snprintf(source,sizeof(source),"%s%s",root,fx_targets[0]);
    n=fx_read(source,canonical,sizeof(canonical));
    if(!fx_valid_settings(canonical,n))memcpy(canonical,templ,852);
    for(i=0;i<5;i++){
        snprintf(path[i],sizeof(path[i]),"%s%s",root,fx_targets[i]);
        snprintf(tmp[i],sizeof(tmp[i]),"%.*s.fxt-new",767,path[i]);
        snprintf(old[i],sizeof(old[i]),"%.*s.fxt-old",767,path[i]);
        if(!fx_mkdir_parents(path[i]))return 0;
        if(!access(path[i],F_OK))mask|=1u<<i;
        if(i<3){
            memcpy(data[i],canonical,852);
            data[i][14]|=1; /* VSync; preserve other controller/display flags. */
            data[i][15]|=2; /* Global PES XInput flag 0x0200, for both native slots. */
            memcpy(data[i]+16,templ+16,16); /* resolution, 16:9, quality */
            uint16_t crc=fx_crc(data[i]);data[i][12]=crc;data[i][13]=crc>>8;sizes[i]=852;
        } else if(i==3){
            snprintf(source,sizeof(source),"%s/launcher/presets/dxvk.conf",root);
            sizes[i]=fx_read(source,data[i],sizeof(data[i])-1);
            if(!sizes[i])return 0;
            data[i][sizes[i]]=0;
            if(!strstr((char*)data[i],"d3d9.presentInterval = 1\n"))return 0;
        } else {data[i][0]='0'+selected;data[i][1]='\n';sizes[i]=2;}
    }
    /* An ordinary launch verifies settings without rewriting five files and
     * their transaction journal. Preserve canonical controller edits above. */
    int unchanged=1;
    for(i=0;i<5;i++){
        unsigned char existing[4096];
        if(fx_read(path[i],existing,sizeof(existing))!=sizes[i]||memcmp(existing,data[i],sizes[i]))unchanged=0;
    }
    if(unchanged)return 1;
    for(i=0;i<5;i++)if(!fx_write(tmp[i],data[i],sizes[i]))goto stage_failed;
    /* Remove only stale backups left after a committed transaction. */
    for(i=0;i<5;i++)if(unlink(old[i])&&errno!=ENOENT)goto stage_failed;
    if(!fx_write(journal_tmp,&mask,1)||rename(journal_tmp,journal)){unlink(journal_tmp);goto stage_failed;}
    for(i=0;i<5;i++){
        if((mask&(1u<<i))&&rename(path[i],old[i]))goto rollback;
        if(rename(tmp[i],path[i]))goto rollback;
    }
    if(unlink(journal))goto rollback;
    for(i=0;i<5;i++)unlink(old[i]);
    return 1;
rollback:
    fx_recover(root);return 0;
stage_failed:
    for(i=0;i<5;i++)unlink(tmp[i]);
    return 0;
}
#endif

/* LGPL-2.1-or-later. Renderer files are installed before any guest DLL loads. */
#ifndef FEXTENDO_RENDERERS_H
#define FEXTENDO_RENDERERS_H
static const char *const fx_renderer_ids[2]={"dxvk-3.1.1","dxvk-2.7.1-async"};
static const char *const fx_renderer_names[2]={"DXVK 3.1.1","DXVK 2.7.1 async"};
static const char *const fx_renderer_targets[5]={
    "/drive_c/PES13/d3d9.dll","/drive_c/dxvk/d3d9.dll",
    "/drive_c/PES13/dxvk.conf","/launcher/presets/dxvk.conf","/launcher/renderer.txt"};
static int fx_renderer_selected(const char *root) {
    char p[768],b[2];snprintf(p,sizeof(p),"%s/launcher/renderer-choice.txt",root);
    return fx_read(p,b,2)==2&&b[0]=='1'&&b[1]=='\n';
}
static int fx_renderer_save(const char *root,int selected) {
    char p[768],b[2]={(char)('0'+selected),'\n'};
    if(selected<0||selected>1)return 0;
    snprintf(p,sizeof(p),"%s/launcher/renderer-choice.txt",root);
    return fx_write(p,b,2);
}
static int fx_renderer_recover(const char *root) {
    char journal[768],p[768],old[800],tmp[800];unsigned char mask;
    snprintf(journal,sizeof(journal),"%s/launcher/renderer.txn",root);
    if(access(journal,F_OK))return errno==ENOENT;
    if(fx_read(journal,&mask,1)!=1||(mask&~31))return 0;
    for(int i=0;i<5;i++){
        snprintf(p,sizeof(p),"%s%s",root,fx_renderer_targets[i]);
        snprintf(old,sizeof(old),"%s.fxr-old",p);snprintf(tmp,sizeof(tmp),"%s.fxr-new",p);
        if(!access(old,F_OK)){
            if(unlink(p)&&errno!=ENOENT)return 0;
            if(rename(old,p))return 0;
        }else if(!(mask&(1u<<i))&&unlink(p)&&errno!=ENOENT)return 0;
        else if((mask&(1u<<i))&&access(p,F_OK))return 0;
        unlink(tmp);
    }
    return !unlink(journal);
}
static int fx_files_equal(const char *a,const char *b) {
    unsigned char x[16384],y[16384];size_t nx,ny;int same=0;
    FILE *fa=fopen(a,"rb"),*fb=fopen(b,"rb");
    if(fa&&fb)do{
        nx=fread(x,1,sizeof(x),fa);ny=fread(y,1,sizeof(y),fb);
        if(nx!=ny||memcmp(x,y,nx)||ferror(fa)||ferror(fb))break;
        if(nx<sizeof(x)){same=1;break;}
    }while(1);
    if(fa)fclose(fa);if(fb)fclose(fb);return same;
}
static int fx_copy_file(const char *source,const char *target) {
    unsigned char buffer[16384];size_t n;int ok=0;
    FILE *in=fopen(source,"rb"),*out=NULL;if(!in)return 0;
    out=fopen(target,"wb");if(!out){fclose(in);return 0;}
    while((n=fread(buffer,1,sizeof(buffer),in)))if(fwrite(buffer,1,n,out)!=n)goto done;
    ok=!ferror(in)&&!fflush(out)&&!fsync(fileno(out));
done:
    fclose(in);if(fclose(out))ok=0;return ok;
}
static int fx_renderer_valid(const char *dll,const char *conf,int selected) {
    unsigned char head[64],pe[26];char config[4096];struct stat st;
    if(stat(dll,&st)||st.st_size<1024*1024||st.st_size>32*1024*1024)return 0;
    FILE *f=fopen(dll,"rb");if(!f)return 0;
    int ok=fread(head,1,64,f)==64&&head[0]=='M'&&head[1]=='Z';
    if(ok){uint32_t offset=fx_u32(head+60);
        ok=offset<=(uint64_t)st.st_size-26&&!fseek(f,(long)offset,SEEK_SET)&&
            fread(pe,1,26,f)==26&&!memcmp(pe,"PE\0\0\x4c\x01",6)&&pe[24]==0x0b&&pe[25]==1;}
    fclose(f);size_t n=fx_read(conf,config,sizeof(config)-1);config[n]=0;
    return ok&&n&&strstr(config,"d3d9.presentInterval = 1\n")&&
        (selected==0||strstr(config,"dxvk.enableAsync = True\n"));
}
static int fx_apply_renderer(const char *root,int selected) {
    char source[2][768],p[5][768],tmp[5][800],old[5][800],journal[768],journal_tmp[800];
    unsigned char mask=0;char choice[2]={(char)('0'+selected),'\n'};int same=1;
    if(selected<0||selected>1||!fx_renderer_recover(root)||!fx_recover(root))return 0;
    snprintf(source[0],sizeof(source[0]),"%s/launcher/renderers/%s/d3d9.dll",root,fx_renderer_ids[selected]);
    snprintf(source[1],sizeof(source[1]),"%s/launcher/renderers/%s/dxvk.conf",root,fx_renderer_ids[selected]);
    if(!fx_renderer_valid(source[0],source[1],selected))return 0;
    for(int i=0;i<5;i++){
        snprintf(p[i],sizeof(p[i]),"%s%s",root,fx_renderer_targets[i]);
        snprintf(tmp[i],sizeof(tmp[i]),"%.*s.fxr-new",767,p[i]);snprintf(old[i],sizeof(old[i]),"%.*s.fxr-old",767,p[i]);
        if(!fx_mkdir_parents(p[i]))return 0;
        if(!access(p[i],F_OK))mask|=1u<<i;
        if(i<4){if(!fx_files_equal(source[i/2],p[i]))same=0;}
        else {char b[2];if(fx_read(p[i],b,2)!=2||memcmp(b,choice,2))same=0;}
    }
    if(same)return 1; /* Read-only verification: do not rewrite multi-MB DLLs each launch. */
    for(int i=0;i<5;i++){
        if(i<4){if(!fx_copy_file(source[i/2],tmp[i])||!fx_files_equal(source[i/2],tmp[i]))goto failed;}
        else if(!fx_write(tmp[i],choice,2))goto failed;
    }
    for(int i=0;i<5;i++)if(unlink(old[i])&&errno!=ENOENT)goto failed;
    snprintf(journal,sizeof(journal),"%s/launcher/renderer.txn",root);
    snprintf(journal_tmp,sizeof(journal_tmp),"%s.tmp",journal);
    if(!fx_write(journal_tmp,&mask,1)||rename(journal_tmp,journal)){unlink(journal_tmp);goto failed;}
    for(int i=0;i<5;i++){
        if((mask&(1u<<i))&&rename(p[i],old[i]))goto rollback;
        if(rename(tmp[i],p[i]))goto rollback;
    }
    if(unlink(journal))goto rollback;
    for(int i=0;i<5;i++)unlink(old[i]);
    return 1;
rollback:
    fx_renderer_recover(root);return 0;
failed:
    for(int i=0;i<5;i++)unlink(tmp[i]);
    return 0;
}
#endif

/* LGPL-2.1-or-later. Software UI, shared by Switch and host screenshot tests. */
#ifndef FEXTENDO_UI_H
#define FEXTENDO_UI_H
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "fextendo_gamepad.h"
#include "fextendo_keyboard_options.h"
#define FX_W 1280
#define FX_H 720
#define FX_COLOR(r,g,b) ((uint32_t)(r)|((uint32_t)(g)<<8)|((uint32_t)(b)<<16)|0xff000000u)
#define FX_WHITE FX_COLOR(242,248,252)
#define FX_MUTED FX_COLOR(170,185,208)
#define FX_BLUE FX_COLOR(51,194,255)
#define FX_APP_VERSION "0.4.2"
#define FX_RELEASE "v0.4.2"
#define FX_TILE_MIN 212
#define FX_TILE_MAX 260
#define FX_SCENES 6
#ifndef FX_SPLASH_MS
#define FX_SPLASH_MS 2400
#endif
enum fx_screen { FX_HOME,FX_SETTINGS,FX_LOADING,FX_FAILED,FX_CREDITS,FX_GAMEPAD };
#include "fextendo_startup_view.h"
struct fx_view { struct fx_pad_sample pads[2]; struct fx_check_view check; unsigned players; int pad_test; enum fx_screen screen;int tile,row,selected,saved,fatal,timestamp,sound,battery,charging,credit_page,music,renderer,settings_page,debug_launch,boot_patch;float tile_mix,settings_scroll;unsigned frame,splash_ms;uint64_t last_played,wall_time;const char *message; };
#include "fextendo_settings.h"
struct fx_art { uint32_t *bg,*blur,*logo,*icon,*buttons,*gamepad,*wordmark,*settings_icon,*credits_icon,*gamepad_icon,*scene[FX_SCENES],*tiles[4][FX_TILE_MAX-FX_TILE_MIN+1];uint16_t spinner[43*43];float decay[4097];unsigned char *font;size_t font_size; };
struct fx_canvas { uint32_t *pixels;int stride;const struct fx_art *art;int clip_top,clip_bottom,clip_left,clip_right; };
static int fx_prepare_art(struct fx_art *a);
static void *fx_asset_read(const char *path,size_t expected) {
    void *p=malloc(expected);if(!p)return NULL;
    if(fx_read(path,p,expected)!=expected){free(p);return NULL;}return p;
}
static void fx_art_free(struct fx_art *a) {for(int i=0;i<FX_SCENES;i++)free(a->scene[i]);for(int k=0;k<4;k++)for(int i=0;i<=FX_TILE_MAX-FX_TILE_MIN;i++)free(a->tiles[k][i]);free(a->gamepad_icon);free(a->settings_icon);free(a->credits_icon);free(a->bg);free(a->blur);free(a->logo);free(a->icon);free(a->buttons);free(a->gamepad);free(a->wordmark);free(a->font);memset(a,0,sizeof(*a));}
static int fx_font_load(struct fx_art *a,const char *root) {
    char p[768];struct stat st;unsigned i;
    snprintf(p,sizeof(p),"%s/launcher/font.bin",root);
    if(stat(p,&st)||st.st_size<6088||st.st_size>1024*1024)return 0;
    a->font_size=st.st_size;a->font=fx_asset_read(p,a->font_size);
    if(!a->font||memcmp(a->font,"FXF2",4)||fx_u32(a->font+4)!=a->font_size-6088)return 0;
    for(i=0;i<380;i++){
        const unsigned char *g=a->font+8+i*16;
        unsigned w=g[8]|g[9]<<8,h=g[10]|g[11]<<8;
        if(w>96||h>96||fx_u32(g)>a->font_size-6088||w*h>a->font_size-6088-fx_u32(g))return 0;
    }
    return 1;
}
static int fx_art_load(struct fx_art *a,const char *root) {
    char p[768];memset(a,0,sizeof(*a));
    snprintf(p,sizeof(p),"%s/launcher/background.rgba",root);a->bg=fx_asset_read(p,FX_W*FX_H*4);
    snprintf(p,sizeof(p),"%s/launcher/blur.rgba",root);a->blur=fx_asset_read(p,FX_W*FX_H*4);
    snprintf(p,sizeof(p),"%s/launcher/logo.rgba",root);a->logo=fx_asset_read(p,480*158*4);
    snprintf(p,sizeof(p),"%s/launcher/icon.rgba",root);a->icon=fx_asset_read(p,256*256*4);
    snprintf(p,sizeof(p),"%s/launcher/settings-icon.rgba",root);a->settings_icon=fx_asset_read(p,256*256*4);
    snprintf(p,sizeof(p),"%s/launcher/credits-icon.rgba",root);a->credits_icon=fx_asset_read(p,256*256*4);
    snprintf(p,sizeof(p),"%s/launcher/buttons.rgba",root);a->buttons=fx_asset_read(p,7*80*80*4);
    snprintf(p,sizeof(p),"%s/launcher/gamepad.rgba",root);a->gamepad=fx_asset_read(p,128*96*4);
    snprintf(p,sizeof(p),"%s/launcher/wordmark.rgba",root);a->wordmark=fx_asset_read(p,600*128*4);
    if(!fx_font_load(a,root))goto fail;
    if(a->settings_icon&&a->credits_icon&&a->bg&&a->blur&&a->logo&&a->icon&&a->buttons&&a->gamepad&&a->wordmark&&fx_prepare_art(a))return 1;
fail:fx_art_free(a);return 0;
}
static uint32_t fx_blend(uint32_t dst,uint32_t src,unsigned a) {
    unsigned r=((dst&255)*(255-a)+(src&255)*a+127)/255;
    unsigned g=(((dst>>8)&255)*(255-a)+((src>>8)&255)*a+127)/255;
    unsigned b=(((dst>>16)&255)*(255-a)+((src>>16)&255)*a+127)/255;
    return FX_COLOR(r,g,b);
}
static void fx_rect(struct fx_canvas *c,int x,int y,int w,int h,uint32_t color,unsigned alpha) {
    int right=x+w,bottom=y+h,xx,yy;if(x<0)x=0;if(y<0)y=0;if(right>FX_W)right=FX_W;if(bottom>FX_H)bottom=FX_H;
    if(c->clip_bottom){if(y<c->clip_top)y=c->clip_top;if(bottom>c->clip_bottom)bottom=c->clip_bottom;}
    if(c->clip_right){if(x<c->clip_left)x=c->clip_left;if(right>c->clip_right)right=c->clip_right;}
    for(yy=y;yy<bottom;yy++)for(xx=x;xx<right;xx++){
        uint32_t *p=c->pixels+yy*c->stride+xx;*p=alpha==255?color:fx_blend(*p,color,alpha);}
}
static int fx_text_width(const struct fx_art *a,const char *s,int font) {
    int w=0;for(;*s;s++){unsigned n=(unsigned char)*s;if(n<32||n>126)n='?';
        const unsigned char *g=a->font+8+(font*95+n-32)*16;w+=g[12]|g[13]<<8;}return w;
}
static void fx_text(struct fx_canvas *c,int x,int y,const char *s,int font,uint32_t color) {
    static const int heights[4]={20,26,40,14};
    for(;*s;s++){
        unsigned n=(unsigned char)*s;if(n<32||n>126)n='?';
        const unsigned char *g=c->art->font+8+(font*95+n-32)*16;
        int bx=(int16_t)(g[4]|g[5]<<8),by=(int16_t)(g[6]|g[7]<<8);
        int w=g[8]|g[9]<<8,h=g[10]|g[11]<<8,xx,yy;
        const unsigned char *mask=c->art->font+6088+fx_u32(g);
        for(yy=0;yy<h;yy++)for(xx=0;xx<w;xx++){
            int dx=x+bx+xx,dy=y+heights[font]+by+yy;
            if(dx>=0&&dx<FX_W&&dy>=0&&dy<FX_H&&(!c->clip_right||(dx>=c->clip_left&&dx<c->clip_right))&&(!c->clip_bottom||(dy>=c->clip_top&&dy<c->clip_bottom))&&mask[yy*w+xx]){
                uint32_t *p=c->pixels+dy*c->stride+dx;*p=fx_blend(*p,color,mask[yy*w+xx]);}}
        x+=g[12]|g[13]<<8;
    }
}
static void fx_center(struct fx_canvas *c,int x,int y,const char *s,int font,uint32_t color) {
    fx_text(c,x-fx_text_width(c->art,s,font)/2,y,s,font,color);
}
/* Analytic coverage at the pixel center: all curves have a one-pixel AA fringe. */
static float fx_clamp(float x,float lo,float hi) {return fmaxf(lo,fminf(hi,x));}
static float fx_round_distance(float x,float y,float w,float h,float r) {
    float qx=fabsf(x-w*.5f)-(w*.5f-r),qy=fabsf(y-h*.5f)-(h*.5f-r);
    if(qx<=0||qy<=0)return fmaxf(qx,qy)-r;
    return hypotf(qx,qy)-r;
}
static void fx_put(struct fx_canvas *c,int x,int y,uint32_t color,unsigned a) {
    if(x>=0&&x<FX_W&&y>=0&&y<FX_H&&(!c->clip_right||(x>=c->clip_left&&x<c->clip_right))&&(!c->clip_bottom||(y>=c->clip_top&&y<c->clip_bottom))&&a){uint32_t *d=c->pixels+y*c->stride+x;*d=fx_blend(*d,color,a);}
}
static void fx_circle(struct fx_canvas *c,int x,int y,int r,uint32_t col) {
    for(int yy=-r;yy<=r;yy++)for(int xx=-r;xx<=r;xx++)
        fx_put(c,x+xx,y+yy,col,(unsigned)(255*fx_clamp(r+.5f-hypotf(xx,yy),0,1)));
}
static void fx_round(struct fx_canvas *c,int x,int y,int w,int h,int r,uint32_t col,unsigned a) {
    r=(int)fminf(r,fminf(w,h)*.5f);
    fx_rect(c,x+r,y,w-2*r,h,col,a);
    fx_rect(c,x,y+r,r,h-2*r,col,a);fx_rect(c,x+w-r,y+r,r,h-2*r,col,a);
    for(int yy=0;yy<r;yy++)for(int xx=0;xx<r;xx++){
        float d=hypotf(r-xx-.5f,r-yy-.5f)-r;
        unsigned alpha=(unsigned)(a*fx_clamp(.5f-d,0,1));
        fx_put(c,x+xx,y+yy,col,alpha);fx_put(c,x+w-1-xx,y+yy,col,alpha);
        fx_put(c,x+xx,y+h-1-yy,col,alpha);fx_put(c,x+w-1-xx,y+h-1-yy,col,alpha);
    }
}
/* Premultiplied bilinear sampling avoids both nearest-neighbour steps and
 * dark fringes at the transparent edges of generated artwork. */
static void fx_image(struct fx_canvas *c,const uint32_t *src,int sw,int sh,int x,int y,int w,int h,int r,unsigned opacity) {
    if(w<=0||h<=0)return;
    for(int yy=0;yy<h;yy++){
        int dy=y+yy;if(dy<0||dy>=FX_H)continue;
        float sy=fx_clamp((yy+.5f)*sh/h-.5f,0,sh-1);int y0=(int)sy,y1=y0+1<sh?y0+1:y0;float ty=sy-y0;
        for(int xx=0;xx<w;xx++){
            int dx=x+xx;if(dx<0||dx>=FX_W)continue;
            float cover=r?fx_clamp(.5f-fx_round_distance(xx+.5f,yy+.5f,w,h,r),0,1):1;
            if(!cover)continue;
            float sx=fx_clamp((xx+.5f)*sw/w-.5f,0,sw-1);int x0=(int)sx,x1=x0+1<sw?x0+1:x0;float tx=sx-x0;
            uint32_t p[4]={src[y0*sw+x0],src[y0*sw+x1],src[y1*sw+x0],src[y1*sw+x1]};
            float weight[4]={(1-tx)*(1-ty),tx*(1-ty),(1-tx)*ty,tx*ty},a=0,red=0,g=0,b=0;
            for(int i=0;i<4;i++){float k=(p[i]>>24)*weight[i];a+=k;red+=(p[i]&255)*k;g+=((p[i]>>8)&255)*k;b+=((p[i]>>16)&255)*k;}
            if(a>.01f)fx_put(c,dx,dy,FX_COLOR((unsigned)(red/a+.5f),(unsigned)(g/a+.5f),(unsigned)(b/a+.5f)),(unsigned)(a*opacity/255*cover+.5f));
        }
    }
}
static void fx_sprite(struct fx_canvas *c,int id,int x,int y,int size) {
    fx_image(c,c->art->buttons+id*6400,80,80,x,y,size,size,0,255);
}
/* Keep three roomy rows fully visible at rest, including the focused row. */
static void fx_motion_step(struct fx_view *v,float ms) {
    float target=(float)v->tile;
    v->tile_mix=target+(v->tile_mix-target)*expf(-fx_clamp(ms,0,100)/65.f);
    if(fabsf(v->tile_mix-target)<.001f)v->tile_mix=target;
    target=fx_settings_scroll_target(v->row,v->settings_page);
    v->settings_scroll=target+(v->settings_scroll-target)*expf(-fx_clamp(ms,0,100)/65.f);
    if(fabsf(v->settings_scroll-target)<.1f)v->settings_scroll=target;
}
static void fx_text_middle(struct fx_canvas *c,int x,int center,const char *s,uint32_t color) {
    int top=96,bottom=-96;
    for(const char *p=s;*p;p++){
        unsigned n=(unsigned char)*p;if(n<32||n>126)n='?';
        const unsigned char *g=c->art->font+8+(n-32)*16;
        int by=(int16_t)(g[6]|g[7]<<8),h=g[10]|g[11]<<8;
        if(h){if(by<top)top=by;if(by+h>bottom)bottom=by+h;}
    }
    fx_text(c,x,center-(top+bottom)/2-20,s,0,color);
}
static void fx_hint(struct fx_canvas *c,int x,int center,const char *key,const char *label) {
    int id=*key=='B'?1:*key=='L'?2:*key=='R'?3:*key=='+'?4:*key=='H'?5:*key=='Y'?6:0;
    fx_sprite(c,id,x,center-18,36);fx_text_middle(c,x+42,center,label,FX_WHITE);
}
/* Opaque cover art is scaled once for each animated tile size. */
static void fx_tile_image(struct fx_canvas *c,int x,int y,int w,int id,int dim) {
    const uint32_t *tile=c->art->tiles[id][w-FX_TILE_MIN];
    int left=x<0?-x:0,right=w,top=y<0?-y:0,bottom=w;
    if(x+right>FX_W)right=FX_W-x;if(y+bottom>FX_H)bottom=FX_H-y;
    if(c->clip_right){if(x+left<c->clip_left)left=c->clip_left-x;if(x+right>c->clip_right)right=c->clip_right-x;}
    for(int yy=top;yy<bottom;yy++)for(int xx=left;xx<right;xx++){
        uint32_t p=tile[yy*w+xx];unsigned a=p>>24;
        /* Dim in the same copy pass, without re-evaluating rounded geometry. */
        if(dim)p=fx_blend(p,FX_COLOR(2,8,16),45);
        uint32_t *dst=c->pixels+(y+yy)*c->stride+x+xx;
        if(a==255)*dst=p;
        else if(a)*dst=fx_blend(*dst,p,a);
    }
}
/* One moving light supplies both the glass gradient and its soft edge bloom.
 * Arc-length motion follows the rounded contour without a hard head/tail seam. */
struct fx_light {float x,y;};
static struct fx_light fx_orbit(int w,int h,int r,unsigned frame) {
    const float pi=3.141592654f;float a=w-2*r,b=h-2*r,q=r*pi*.5f;
    float t=(frame%360)/360.f*(2*a+2*b+4*q);struct fx_light l;
    if(t<a){l.x=r+t;l.y=0;return l;}t-=a;
    if(t<q){float z=t/r-pi*.5f;l.x=w-r+r*cosf(z);l.y=r+r*sinf(z);return l;}t-=q;
    if(t<b){l.x=w;l.y=r+t;return l;}t-=b;
    if(t<q){float z=t/r;l.x=w-r+r*cosf(z);l.y=h-r+r*sinf(z);return l;}t-=q;
    if(t<a){l.x=w-r-t;l.y=h;return l;}t-=a;
    if(t<q){float z=t/r+pi*.5f;l.x=r+r*cosf(z);l.y=h-r+r*sinf(z);return l;}t-=q;
    if(t<b){l.x=0;l.y=h-r-t;return l;}t-=b;
    float z=t/r+pi;l.x=r+r*cosf(z);l.y=r+r*sinf(z);return l;
}
static float fx_decay(const struct fx_art *a,float value) {
    unsigned index=(unsigned)(value*256.f);
    return index<4096?a->decay[index]:0.f;
}
static void fx_light_axes(int w,int h,struct fx_light l,float *xs,float *ys,int pad) {
    for(int x=-pad;x<w+pad;x++){float dx=(x+.5f-l.x)/(w*.54f+10);xs[x+pad]=expf(-dx*dx*1.35f);}
    for(int y=-pad;y<h+pad;y++){float dy=(y+.5f-l.y)/(h*.88f+10);ys[y+pad]=expf(-dy*dy*1.35f);}
}
static void fx_glass(struct fx_canvas *c,int x,int y,int w,int h,int r,unsigned frame,int artwork) {
    struct fx_light l=fx_orbit(w,h,r,frame);float xs[FX_W],ys[FX_H];
    fx_light_axes(w,h,l,xs,ys,0);
    for(int yy=0;yy<h;yy++)for(int xx=0;xx<w;xx++){
        float d=fx_round_distance(xx+.5f,yy+.5f,w,h,r),coverage=fx_clamp(.5f-d,0,1);
        if(!coverage)continue;
        float light=xs[xx]*ys[yy];
        if(artwork){
            float rim=fx_decay(c->art,d*d/420.f);
            fx_put(c,x+xx,y+yy,FX_COLOR(44,163,235),(unsigned)(coverage*light*rim*28));
        }else{
            float shade=.18f+.80f*light+.02f*(1-yy/(float)h);
            uint32_t color=fx_blend(FX_COLOR(2,6,12),FX_COLOR(8,112,241),(unsigned)(shade*255));
            /* Light-facing blue is saturated; the dark side shows the stadium. */
            fx_put(c,x+xx,y+yy,color,(unsigned)(coverage*(174+72*light)));
        }
    }
}
static void fx_glow(struct fx_canvas *c,int x,int y,int w,int h,int r,unsigned frame,float intensity) {
    struct fx_light l=fx_orbit(w,h,r,frame);float xs[FX_W+36],ys[FX_H+36];
    fx_light_axes(w,h,l,xs,ys,18);
    int border=r+18;
    for(int yy=-18;yy<h+18;yy++)for(int xx=-18;xx<w+18;xx++){
        /* Only the perimeter contributes; skip the entire interior span. */
        if(yy>=border&&yy<h-border&&xx==border)xx=w-border;
        float signed_d=fx_round_distance(xx+.5f,yy+.5f,w,h,r),d=fabsf(signed_d);if(d>18)continue;
        float light=xs[xx+18]*ys[yy+18];
        float halo=fx_decay(c->art,d*d/(signed_d<0?12.f:66.f))*(8+light*144);
        float edge=fx_decay(c->art,d*d/1.35f)*(4+light*225);
        fx_put(c,x+xx,y+yy,FX_COLOR(5,124,255),(unsigned)fx_clamp(halo*intensity,0,190));
        fx_put(c,x+xx,y+yy,FX_COLOR(24,207,255),(unsigned)fx_clamp(edge*intensity,0,240));
    }
}
static void fx_focus(struct fx_canvas *c,int x,int y,int w,int h,int r,unsigned frame) {
    fx_glow(c,x,y,w,h,r,frame,1.f);
}
static void fx_play(struct fx_canvas *c,int x,int y,int focus,unsigned frame) {
    if(focus){fx_glass(c,x,y,240,58,29,frame,0);fx_glow(c,x,y,240,58,29,frame,1.f);}
    else fx_round(c,x,y,240,58,29,FX_COLOR(9,19,31),218);
    uint32_t ink=focus?FX_WHITE:FX_COLOR(113,132,153);
    int group_x=x+(240-24-12-fx_text_width(c->art,"Play",0))/2;
    /* Rounded AA triangle, sampled above native resolution. */
    for(int yy=0;yy<26;yy++)for(int xx=0;xx<24;xx++){
        unsigned hit=0;
        for(int sy=0;sy<4;sy++)for(int sx=0;sx<4;sx++){
            float px=xx+(sx+.5f)/4,py=yy+(sy+.5f)/4;
            hit+=px>1&&px<22&&fabsf(py-13)<(23-px)*.56f;
        }
        fx_put(c,group_x+xx,y+16+yy,ink,hit*255/16);
    }
    fx_text_middle(c,group_x+36,y+29,"Play",ink);
}
static void fx_frost(struct fx_canvas *c,int top,int bottom,int side) {
    for(int y=top;y<bottom;y++)for(int x=0;x<FX_W;x++){
        float mask=side==0?1.f:side<0?fx_clamp((460.f-x)/130.f,0,1):fx_clamp((x-870.f)/105.f,0,1);
        if(!mask)continue;
        uint32_t frosted=fx_blend(c->art->blur[y*FX_W+x],FX_COLOR(4,10,18),155);
        fx_put(c,x,y,frosted,(unsigned)(mask*235));
    }
}
static void fx_footer(struct fx_canvas *c) {fx_frost(c,658,FX_H,0);}
static void fx_header(struct fx_canvas *c) {
    fx_frost(c,0,78,-1);fx_frost(c,0,78,1);
    fx_image(c,c->art->gamepad,128,96,39,21,44,33,0,255);
    fx_text(c,119,26,"PES13",0,FX_WHITE);
    fx_round(c,117,63,59,3,1,FX_BLUE,230);
    fx_image(c,c->art->icon,256,256,964,17,42,42,11,255);
    fx_image(c,c->art->wordmark,600,128,1018,16,125,27,0,255);
    fx_text(c,1018,45,"by AndroSwitch Project",3,FX_MUTED);
}
static void fx_battery(struct fx_canvas *c,const struct fx_view *v) {
    fx_round(c,1214,23,33,16,4,FX_MUTED,255);
    fx_round(c,1216,25,29,12,2,FX_COLOR(8,17,26),255);
    fx_round(c,1248,28,3,6,1,FX_MUTED,255);
    if(v->battery>=0){
        int fill=(int)(25*fx_clamp(v->battery,0,100)/100);
        if(fill)fx_round(c,1218,27,fill,8,1,v->charging?FX_COLOR(104,229,182):FX_WHITE,255);
        char percent[12];snprintf(percent,sizeof(percent),"%d%%",v->battery);
        fx_center(c,1231,45,percent,3,FX_MUTED);
    }else fx_center(c,1231,45,"--",3,FX_MUTED);
}
static void fx_wrapped(struct fx_canvas *c,int x,int y,const char *message,int width) {
    char line[192]={0};size_t used=0;int rows=0;
    while(*message&&rows<3){
        const char *end=message;while(*end&&*end!=' ')end++;
        size_t word=(size_t)(end-message),extra=word+(used!=0);
        if(used&&(used+extra>=sizeof(line)||fx_text_width(c->art,line,0)+20+(int)word*12>width)){
            fx_text(c,x,y+rows*27,line,0,FX_MUTED);rows++;used=0;
        }
        if(rows==3)break;
        if(used)line[used++]=' ';
        while(word--&&used<sizeof(line)-1)line[used++]=*message++;
        line[used]=0;message=end;while(*message==' ')message++;
    }
    if(used&&rows<3)fx_text(c,x,y+rows*27,line,0,FX_MUTED);
}
static void fx_static_scene(struct fx_canvas *c,int settings) {
    int y;
    for(y=0;y<FX_H;y++)memcpy(c->pixels+y*c->stride,c->art->bg+y*FX_W,FX_W*4);
    /* Soft scrims leave the stadium visible and protect label contrast. */
    for(y=0;y<FX_H;y++){
        unsigned a=y>380?(unsigned)(y-380)*170/340:15;
        fx_rect(c,0,y,FX_W,1,FX_COLOR(3,9,20),a);
    }
    fx_header(c);
    if(!settings){
        fx_image(c,c->art->logo,480,158,62,304,438,144,0,255);
        fx_text(c,76,463,"The beautiful game,",1,FX_WHITE);
        fx_text(c,76,493,"reborn.",1,FX_WHITE);
    }else{
        fx_rect(c,0,78,FX_W,580,FX_COLOR(3,12,27),165);
        fx_text(c,66,116,"Make it",2,FX_WHITE);fx_text(c,66,164,"your game.",2,FX_WHITE);
        fx_text(c,69,232,"Your preferences.",0,FX_MUTED);fx_text(c,69,260,"Organized by category.",0,FX_MUTED);
        fx_image(c,c->art->logo,480,158,63,477,276,91,0,220);
        fx_round(c,380,96,834,529,23,FX_COLOR(9,23,41),244);
    }
    fx_footer(c);
    fx_hint(c,210,689,"B","Back");fx_hint(c,950,689,"+","Exit");fx_hint(c,1084,689,"H","HOME");
}
static void fx_credits_scene(struct fx_canvas *c,int page) {
    for(int y=0;y<FX_H;y++)for(int x=0;x<FX_W;x++)
        c->pixels[y*c->stride+x]=fx_blend(c->art->blur[y*FX_W+x],FX_COLOR(3,12,25),192);
    fx_header(c);fx_footer(c);
    fx_text(c,68,127,"BEHIND THE PROJECT",3,FX_BLUE);
    fx_image(c,c->art->wordmark,600,128,60,185,310,66,0,255);
    fx_text(c,70,278,"AndroSwitch Project",0,FX_WHITE);
    fx_text(c,70,333,"AUTHOR",3,FX_MUTED);
    fx_text(c,70,356,"Ibnuard",1,FX_WHITE);
    fx_text(c,70,420,"VERSION",3,FX_MUTED);
    fx_text(c,70,443,FX_APP_VERSION "  /  FEXTendo " FX_RELEASE,0,FX_WHITE);
    fx_text(c,70,539,"PC football. On your Switch.",0,FX_MUTED);
    fx_round(c,405,107,801,516,24,FX_COLOR(16,35,55),178);
    fx_text(c,442,136,"Credits",2,FX_WHITE);
    fx_round(c,page?574:439,201,page?182:120,36,18,FX_COLOR(26,91,131),165);
    fx_text(c,460,208,"Project",0,page?FX_MUTED:FX_WHITE);
    fx_text(c,593,208,"What's new",0,page?FX_WHITE:FX_MUTED);
    fx_text(c,1100,212,page?"2 / 2":"1 / 2",3,FX_MUTED);
    if(!page){
        fx_text(c,446,266,"FEXTendo / AndroSwitch Project",1,FX_WHITE);
        fx_text(c,446,308,"FEX-Emu port to Switch, Horizon/Wine integration,",0,FX_MUTED);
        fx_text(c,446,335,"native launcher and PES-specific runtime work.",0,FX_MUTED);
        fx_text(c,446,387,"Built with open source",1,FX_WHITE);
        fx_text(c,446,429,"FEX-Emu - upstream CPU translation engine.",0,FX_MUTED);
        fx_text(c,446,456,"Autorun / Wine-NX - runtime base and backports.",0,FX_MUTED);
        fx_text(c,446,483,"Wine, DXVK, Mesa and libnx - platform foundations.",0,FX_MUTED);
        fx_text(c,446,553,"Full attribution and licenses: THIRD_PARTY.md",3,FX_MUTED);
        fx_text(c,446,576,"Unofficial project. Supply your own PES 2013 PC v1.0.",3,FX_MUTED);
    }else{
        const char *title[]={FX_RELEASE "  /  Faster API calls","v3.3  /  Renderer choices","v3.1  /  Console navigation"};
        const char *a[]={"Shorter clock and delay paths; same game timing.","DXVK 3.1.1 or 2.7.1 async, saved in Settings.","Focus-only glow, menu audio and on-screen timestamp."};
        const char *b[]={"Shared yield timing and per-thread statistics.","Smaller JIT blocks for the cold-start trial.","Rounded artwork, battery and Last played."};
        for(int i=0;i<3;i++){
            int y=266+i*106;
            fx_text(c,446,y,title[i],1,FX_WHITE);
            fx_text(c,446,y+38,a[i],0,FX_MUTED);
            fx_text(c,446,y+65,b[i],0,FX_MUTED);
        }
    }
    fx_hint(c,56,689,"L","Previous");fx_hint(c,255,689,"R","Next");
    fx_hint(c,427,689,"B","Back");fx_hint(c,950,689,"+","Exit");fx_hint(c,1084,689,"H","HOME");
}
static void fx_prepare_motion(struct fx_art *a) {
    for(int i=0;i<=4096;i++)a->decay[i]=expf(-i/256.f);
    for(int y=-21;y<=21;y++)for(int x=-21;x<=21;x++){
        float distance=hypotf(x,y),angle=atan2f(y,x)+1.57079632679f;
        if(angle<0)angle+=6.28318530718f;
        unsigned coverage=(unsigned)(255*fx_clamp(1.8f-fabsf(distance-18),0,1));
        unsigned phase=(unsigned)(angle*256.f/6.28318530718f)&255;
        a->spinner[(y+21)*43+x+21]=(uint16_t)((coverage<<8)|phase);
    }
}
static int fx_prepare_art(struct fx_art *a) {
    fx_prepare_motion(a);
    a->gamepad_icon=calloc(256*256,4);if(!a->gamepad_icon)return 0;
    /* Restrict the canvas so drawing helpers cannot escape the 256px icon. */
    struct fx_canvas icon_canvas={a->gamepad_icon,256,a,0,256,0,256};
    fx_rect(&icon_canvas,0,0,256,256,FX_COLOR(15,42,62),255);
    fx_image(&icon_canvas,a->gamepad,128,96,24,48,208,156,0,255);
    /* Bilinear RGB for opaque cover art; rounded coverage remains an AA mask. */
    for(int id=0;id<4;id++)for(int w=FX_TILE_MIN;w<=FX_TILE_MAX;w++){
        const uint32_t *icon=id==0?a->icon:id==1?a->settings_icon:id==2?a->gamepad_icon:a->credits_icon;
        uint32_t *tile=a->tiles[id][w-FX_TILE_MIN]=malloc((size_t)w*w*4);if(!tile)return 0;
        for(int y=0;y<w;y++)for(int x=0;x<w;x++){
            float sx=fx_clamp((x+.5f)*256/w-.5f,0,255),sy=fx_clamp((y+.5f)*256/w-.5f,0,255);
            int x0=(int)sx,y0=(int)sy,x1=x0<255?x0+1:x0,y1=y0<255?y0+1:y0;
            unsigned tx=(unsigned)((sx-x0)*256),ty=(unsigned)((sy-y0)*256);
            uint32_t top=fx_blend(icon[y0*256+x0],icon[y0*256+x1],tx>255?255:tx);
            uint32_t bot=fx_blend(icon[y1*256+x0],icon[y1*256+x1],tx>255?255:tx);
            uint32_t rgb=fx_blend(top,bot,ty>255?255:ty);
            unsigned alpha=(unsigned)(255*fx_clamp(.5f-fx_round_distance(x+.5f,y+.5f,w,w,22),0,1));
            tile[y*w+x]=(rgb&0xffffff)|(alpha<<24);
        }
    }
    for(int i=0;i<FX_SCENES;i++){
        a->scene[i]=malloc(FX_W*FX_H*4);if(!a->scene[i])return 0;
        struct fx_canvas c={a->scene[i],FX_W,a,0,0};
        if(i<2)fx_static_scene(&c,i);
        else if(i==2){
            /* Translucent glass is composed once; only the spinner moves. */
            for(int y=0;y<FX_H;y++)for(int x=0;x<FX_W;x++)
                c.pixels[y*FX_W+x]=fx_blend(a->blur[y*FX_W+x],FX_COLOR(2,8,19),135);
            const int left=416,top=154,width=448,height=412,radius=30;
            for(int y=-28;y<height+28;y++)for(int x=-28;x<width+28;x++){
                float d=fx_round_distance(x+.5f,y+.5f,width,height,radius);
                /* A narrow contact shade, no broad black drop shadow. */
                if(d>0)fx_put(&c,left+x,top+y,FX_COLOR(2,8,19),(unsigned)(fx_decay(a,d*d/12.f)*18));
                if(d<=1){
                    float dx=(x-45)/260.f,dy=(y-25)/175.f;
                    float highlight=fx_decay(a,dx*dx+dy*dy);
                    float edge=fx_decay(a,d*d/1.1f);
                    uint32_t tint=fx_blend(FX_COLOR(6,14,29),FX_COLOR(21,69,108),(unsigned)(highlight*210));
                    float cover=fx_clamp(.5f-d,0,1);
                    fx_put(&c,left+x,top+y,tint,(unsigned)(cover*(138+highlight*35)));
                    fx_put(&c,left+x,top+y,FX_COLOR(78,159,210),(unsigned)(cover*edge*(10+highlight*105)));
                }
            }
            /* Light transmitted through the glass behind the cover, baked once. */
            for(int y=-112;y<=112;y++)for(int x=-132;x<=132;x++){
                float dx=x/85.f,dy=y/73.f;
                fx_put(&c,640+x,330+y,FX_COLOR(5,109,233),(unsigned)(fx_decay(a,dx*dx+dy*dy)*53));
            }
            fx_center(&c,640,190,"Launching game",1,FX_WHITE);
            fx_round(&c,570,252,140,140,27,FX_COLOR(96,188,230),105);
            fx_image(&c,a->icon,256,256,573,255,134,134,24,255);
        }else if(i==3){
            for(int y=0;y<FX_H;y++)for(int x=0;x<FX_W;x++){
                float dx=(x-640)/320.f,dy=(y-350)/190.f;
                unsigned amount=(unsigned)(fx_decay(a,dx*dx+dy*dy)*145);
                c.pixels[y*FX_W+x]=fx_blend(FX_COLOR(3,8,17),FX_COLOR(7,39,76),amount);
            }
        }else{
            fx_credits_scene(&c,i-4);
        }
    }
    return 1;
}
static void fx_spinner(struct fx_canvas *c,int x,int y,unsigned frame) {
    unsigned phase=(frame%40)*256/40;
    for(int yy=-21;yy<=21;yy++)for(int xx=-21;xx<=21;xx++){
        unsigned mask=c->art->spinner[(yy+21)*43+xx+21],alpha=mask>>8;if(!alpha)continue;
        unsigned trail=((mask&255)+256-phase)&255;
        uint32_t color=fx_blend(FX_COLOR(32,58,86),FX_BLUE,trail<160?(160-trail)*255/160:0);
        fx_put(c,x+xx,y+yy,color,alpha);
    }
}
static float fx_ease(float t) {t=fx_clamp(t,0,1);return t*t*(3-2*t);}
static void fx_splash(struct fx_canvas *c,unsigned remaining) {
    float elapsed=FX_SPLASH_MS>remaining?FX_SPLASH_MS-remaining:0;
    float reveal=fx_ease(elapsed/680.f),fade=fx_ease(remaining/300.f);
    int lift=(int)lroundf(18*(1-reveal));
    float beam=(elapsed-800)/2.1f;
    /* Native-resolution logo: only alpha/color arithmetic in the frame loop. */
    for(int y=0;y<128;y++)for(int x=0;x<600;x++){
        uint32_t pixel=c->art->wordmark[y*600+x];unsigned alpha=(unsigned)((pixel>>24)*reveal*fade);
        if(!alpha)continue;
        float light=fx_clamp(1-fabsf(x-beam)/66.f,0,1);
        uint32_t tint=fx_blend(pixel,FX_COLOR(156,225,255),(unsigned)(light*55));
        fx_put(c,340+x,262+lift+y,tint,alpha);
    }
    float subtitle=fx_ease((elapsed-420)/600.f)*fade;
    if(subtitle>.01f)fx_center(c,640,413,"by AndroSwitch Project",0,fx_blend(FX_COLOR(5,21,43),FX_MUTED,(unsigned)(subtitle*255)));
    int width=(int)(100*fx_ease((elapsed-550)/950.f));
    if(width)fx_round(c,640-width/2,460,width,2,1,FX_BLUE,(unsigned)(170*fade));
}
#include "fextendo_gamepad_ui.h"
#include "fextendo_startup_art.h"
static void fx_render(struct fx_canvas *c,const struct fx_view *v) {
    int y,i;char status[96];
    int scene_index=v->splash_ms?3:v->check.visible?0:v->screen==FX_LOADING?2:v->screen==FX_CREDITS?4+(v->credit_page!=0):v->screen==FX_SETTINGS;
    const uint32_t *scene=c->art->scene[scene_index];
    for(y=0;y<FX_H;y++)memcpy(c->pixels+y*c->stride,scene+y*FX_W,FX_W*4);
    if(v->splash_ms){fx_splash(c,v->splash_ms);return;}
    if(v->check.visible){fx_check_draw(c,v);return;}
    if(v->screen==FX_LOADING){fx_spinner(c,640,462,v->frame);return;}
    fx_battery(c,v);
    if(v->screen==FX_CREDITS)return;
    if(v->screen==FX_GAMEPAD){fx_gamepad_page(c,v);return;}
    if(v->screen!=FX_SETTINGS){
        fx_play(c,76,552,v->tile==0,v->frame);
        char played[48];fx_last_played_label(played,v->last_played,v->wall_time);
        fx_text(c,76,623,"Last played",0,FX_MUTED);
        fx_text(c,76+fx_text_width(c->art,"Last played",0)+15,623,played,0,FX_WHITE);
        c->clip_left=600;c->clip_right=FX_W;
        int tiles=v->debug_launch?5:4;
        float slide=fx_clamp(v->tile_mix-1,0,tiles-2);
        for(i=0;i<tiles;i++){
            float amount=fx_clamp(1-fabsf(v->tile_mix-i),0,1);
            int w=(int)lroundf(FX_TILE_MIN+(FX_TILE_MAX-FX_TILE_MIN)*amount),x=750+260*i-(int)lroundf(260*slide)-w/2,yy=384-w/2;
            int selected=v->tile==i;
            if(i==4){
                fx_round(c,x,yy,w,w,22,FX_COLOR(8,16,24),255);
                fx_text(c,x+36,yy+w/2-25,">_",2,selected?FX_BLUE:FX_MUTED);
            }else fx_tile_image(c,x,yy,w,i,!selected);
            if(selected)fx_glass(c,x,yy,w,w,22,v->frame,1);
            if(selected)fx_glow(c,x,yy,w,w,22,v->frame,1.f);
            fx_text(c,x+9,yy+w+16,i==4?"Debug launch":i==3?"Credits":i==2?"Gamepad":i?"Settings":"PES13",1,selected?FX_WHITE:FX_MUTED);
            fx_circle(c,x+14,yy+w+65,4,selected?FX_BLUE:FX_COLOR(90,112,140));
            fx_text(c,x+28,yy+w+53,i==4?"Startup console":i==3?"About":i==2?"Controllers":i?"Preferences":"Launch",0,selected?FX_BLUE:FX_MUTED);
        }
        c->clip_left=c->clip_right=0;
        /* Fade the cropped tile back into the cached background, including
         * its label and halo. No extra full-screen offscreen render. */
        for(int x=600;x<FX_W;x++){
            float left=fx_clamp((732-x)/132.f,0,1)*fx_clamp(slide,0,1);
            float right=fx_clamp((x-1160)/120.f,0,1)*fx_clamp(tiles-2-slide,0,1);
            unsigned alpha=(unsigned)(255*fmaxf(left,right));
            if(alpha)for(y=230;y<604;y++){
                uint32_t *p=c->pixels+y*c->stride+x;*p=fx_blend(*p,scene[y*FX_W+x],alpha);
            }
        }
        snprintf(status,sizeof(status),"%s / Patch %s",fx_preset_names[v->selected],v->boot_patch?"active":"inactive");
        fx_text(c,643,623,status,0,FX_MUTED);
    }else{
        int rows=fx_settings_rows(v->settings_page);
        fx_text(c,417,122,fx_settings_title(v->settings_page),2,FX_WHITE);
        fx_text(c,417,172,fx_settings_subtitle(v->settings_page),0,FX_MUTED);
        char position[16];snprintf(position,sizeof(position),"%d / %d",v->row+1,rows);
        fx_text(c,1116,135,position,0,FX_MUTED);
        /* Clip every primitive, including text/glow, inside the scroll viewport. */
        c->clip_top=204;c->clip_bottom=560;
        for(i=0;i<rows;i++){
            int on=v->row==i;y=216+i*116-(int)lroundf(v->settings_scroll);
            if(y+118<c->clip_top||y-18>=c->clip_bottom)continue;
            if(on)fx_glass(c,412,y,766,100,14,v->frame,0);
            else fx_round(c,412,y,766,100,14,FX_COLOR(12,25,39),255);
            if(on)fx_focus(c,412,y,766,100,14,v->frame);
            fx_text(c,435,y+20,fx_settings_label(v,i),1,FX_WHITE);
            fx_text(c,437,y+61,fx_settings_detail(v,i),0,FX_MUTED);
            int toggle=fx_settings_toggle(v,i);
            if(fx_settings_selected(v,i)){
                fx_round(c,1060,y+35,95,29,14,FX_COLOR(18,98,132),255);
                fx_center(c,1107,y+38,"SELECTED",3,FX_WHITE);
            }else if(toggle>=0){
                fx_round(c,1080,y+34,72,32,16,toggle?FX_COLOR(21,144,208):FX_COLOR(50,61,76),255);
                fx_circle(c,toggle?1136:1096,y+50,12,FX_WHITE);
            }else if(fx_settings_group(v,i))fx_text(c,1135,y+34,">",1,FX_MUTED);
        }
        for(int fade=0;fade<16;fade++){
            unsigned alpha=(unsigned)(255*(1-fade/16.f)*(1-fade/16.f));
            fx_rect(c,394,204+fade,791,1,FX_COLOR(9,23,41),alpha);
            fx_rect(c,394,559-fade,791,1,FX_COLOR(9,23,41),alpha);
        }
        c->clip_top=c->clip_bottom=0;
        if(rows>3){
            fx_round(c,1194,216,3,332,1,FX_COLOR(32,51,70),255);
            int thumb=(int)(332.f*332.f/(rows*116.f-16.f));
            int thumb_y=216+(int)((332-thumb)*v->settings_scroll/((rows-3)*116.f));
            fx_round(c,1194,thumb_y,3,thumb,1,FX_COLOR(45,142,202),255);
        }
        fx_text(c,418,589,v->saved?"Settings saved. Ready to play.":v->boot_patch?"FEXTendo Patch active  /  High unlocked":"FEXTendo Patch inactive  /  High locked",0,v->saved?FX_BLUE:FX_MUTED);
    }
    fx_hint(c,56,689,"A",v->screen==FX_SETTINGS?(fx_settings_group(v,v->row)?"Open":fx_settings_toggle(v,v->row)>=0?"Toggle":"Apply"):"Select");
    if(v->screen==FX_FAILED){
        int failed=v->screen==FX_FAILED;uint32_t accent=failed?FX_COLOR(255,142,138):FX_BLUE;
        fx_rect(c,0,0,FX_W,FX_H,FX_COLOR(1,7,17),202);
        for(i=12;i>=4;i-=4)fx_round(c,332-i,214+i,616+i*2,294,26+i,FX_COLOR(0,0,0),30);
        fx_round(c,331,207,618,298,25,FX_COLOR(66,93,126),190);
        fx_round(c,333,209,614,294,23,FX_COLOR(14,29,49),255);
        fx_round(c,369,244,50,50,14,failed?FX_COLOR(66,37,49):FX_COLOR(15,62,98),255);
        fx_center(c,394,248,failed?"!":"P",1,accent);
        fx_text(c,438,239,failed?"Launch failed":"Starting PES13",2,FX_WHITE);
        fx_wrapped(c,373,315,v->message?v->message:"Getting your game ready...",532);
        if(!failed){
            fx_round(c,373,418,534,5,2,FX_COLOR(36,58,84),255);
            int pos=v->frame%160;pos=pos<80?pos:160-pos;
            fx_round(c,373+pos*5,418,134,5,2,FX_BLUE,255);
            fx_text(c,373,447,"Your match is loading",0,FX_MUTED);
        }else{
            fx_round(c,371,418,536,52,14,FX_COLOR(28,71,118),255);
            fx_hint(c,498,444,"A",v->fatal?"Close launcher":"Back to launcher");
        }
    }
}
#endif

/* LGPL-2.1-or-later. Small AA digit atlas with a built-in fallback. */
#ifndef FEXTENDO_TIMESTAMP_PIXELS_H
#define FEXTENDO_TIMESTAMP_PIXELS_H
#define FX_TIME_W 224
#define FX_TIME_H 32
static unsigned char fx_timestamp_font[14*14*28];
static int fx_timestamp_font_ready;
static void fx_timestamp_format(char text[32],uint64_t ms) {
    snprintf(text,32,"T+ %02u:%02u:%02u.%u",(unsigned)(ms/3600000%100),
             (unsigned)(ms/60000%60),(unsigned)(ms/1000%60),(unsigned)(ms/100%10));
}
static void fx_timestamp_pixels(uint32_t *pixels,unsigned stride,uint64_t ms) {
    static const unsigned char glyph[14][7]={
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14},{0,4,4,0,4,4,0},{0,0,0,0,0,4,4},
        {31,4,4,4,4,4,4},{0,4,4,31,4,4,0}};
    char text[32];fx_timestamp_format(text,ms);
    for(unsigned y=0;y<FX_TIME_H;y++)for(unsigned x=0;x<FX_TIME_W;x++)
        pixels[y*stride+x]=0xff140c06u;
    if(fx_timestamp_font_ready){
        for(unsigned i=0;text[i];i++){
            const char *chars="0123456789:.T+",*g=strchr(chars,text[i]);if(!g)continue;
            const unsigned char *mask=fx_timestamp_font+(g-chars)*14*28;
            for(unsigned y=0;y<28;y++)for(unsigned x=0;x<14;x++){
                unsigned a=mask[y*14+x],dx=10+i*14+x;if(dx>=FX_TIME_W)continue;
                uint32_t bg=0xff140c06u,col=i<2?0xffffc233u:0xfff8f6f0u;
                unsigned r=((bg&255)*(255-a)+(col&255)*a)/255;
                unsigned green=(((bg>>8)&255)*(255-a)+((col>>8)&255)*a)/255;
                unsigned b=(((bg>>16)&255)*(255-a)+((col>>16)&255)*a)/255;
                pixels[(y+2)*stride+dx]=r|(green<<8)|(b<<16)|0xff000000u;
            }
        }
        return;
    }
    for(unsigned i=0;text[i];i++){
        char ch=text[i];int g=ch>='0'&&ch<='9'?ch-'0':ch==':'?10:ch=='.'?11:ch=='T'?12:ch=='+'?13:-1;
        if(g<0)continue;
        for(unsigned y=0;y<7;y++)for(unsigned x=0;x<5;x++)if(glyph[g][y]&(1u<<(4-x)))
            for(unsigned yy=0;yy<2;yy++)for(unsigned xx=0;xx<2;xx++){
                unsigned dx=12+i*14+x*2+xx,dy=9+y*2+yy;
                if(dx<FX_TIME_W)pixels[dy*stride+dx]=i<2?0xffffc233u:0xfff8f6f0u;
            }
    }
}
#endif

/* LGPL-2.1-or-later. Explicit VI overlay ownership. Do not change the global
 * __nx_vi_layer_id: it belongs to the application's default game surface.
 * Protocol: libnx vi.c (OpenLayer 2020), VI manager AddToLayerStack 6000. */
#include <assert.h>
/* libnx IPC macros use the C11 spelling even in this runtime's GNU99 build. */
#ifndef static_assert
#define static_assert _Static_assert
#define FX_OVERLAY_UNDEF_STATIC_ASSERT
#endif
static int fx_overlay_binder(const unsigned char *raw,size_t capacity,uint64_t size,uint32_t *binder) {
    uint32_t length,offset;
    if(size<16||size>capacity)return 0;
    memcpy(&length,raw,4);memcpy(&offset,raw+4,4);
    if(offset<16||offset>size||length<12||length>size-offset)return 0;
    memcpy(binder,raw+offset+8,4);return 1;
}
static void fx_overlay_layer_close(ViLayer *layer) {
    ViLayer managed={.layer_id=layer->layer_id};
    if(layer->initialized)viCloseLayer(layer);
    if(managed.layer_id)viDestroyManagedLayer(&managed);
    memset(layer,0,sizeof(*layer));
}
static Result fx_overlay_layer_create(const ViDisplay *display,ViLayer *layer) {
    union { uint64_t alignment; unsigned char raw[0x100]; } parcel={0};
    uint64_t size=0,aruid=appletGetAppletResourceUserId();Result rc;
    memset(layer,0,sizeof(*layer));
    if(!serviceIsActive(viGetSession_IManagerDisplayService()))
        return MAKERESULT(Module_Libnx,LibnxError_NotInitialized);
    rc=viCreateManagedLayer(display,(ViLayerFlags)0,aruid,&layer->layer_id);
    if(R_FAILED(rc))return rc;
    /* Foreground applications have a nonzero resource-user ID. Zero belongs
     * to AppletType_None overlays such as Tesla, not this game application. */
    const struct { ViDisplayName name; uint64_t id,aruid; } in={display->display_name,layer->layer_id,aruid};
    rc=serviceDispatchInOut(viGetSession_IApplicationDisplayService(),2020,in,size,
        .in_send_pid=true,
        .buffer_attrs={SfBufferAttr_Out|SfBufferAttr_HipcMapAlias},
        .buffers={{parcel.raw,sizeof(parcel.raw)}});
    if(R_SUCCEEDED(rc)){
        layer->initialized=true;
        if(!fx_overlay_binder(parcel.raw,sizeof(parcel.raw),size,&layer->igbp_binder_obj_id))
            rc=MAKERESULT(Module_Libnx,LibnxError_BadInput);
    }
    if(R_FAILED(rc))fx_overlay_layer_close(layer);
    return rc;
}
static Result fx_overlay_stack(ViLayer *layer,uint32_t stack) {
    const struct { uint32_t stack,padding; uint64_t id; } in={stack,0,layer->layer_id};
    return serviceDispatchIn(viGetSession_IManagerDisplayService(),6000,in);
}
#ifdef FX_OVERLAY_UNDEF_STATIC_ASSERT
#undef static_assert
#undef FX_OVERLAY_UNDEF_STATIC_ASSERT
#endif

/* LGPL-2.1-or-later. libnx opens Default before main for nwindowGetDefault.
 * Capture that successful handle via --wrap=viOpenDisplay and borrow it. Opening
 * Default again on the same VI session failed with 0x1272 on the tested Switch.
 * The overlay must never close this borrowed display or the game's window. */
static ViDisplay fx_default_display;
static int fx_default_display_ready;
extern Result __real_viOpenDisplay(const char *name,ViDisplay *display);
Result __wrap_viOpenDisplay(const char *name,ViDisplay *display) {
    Result rc=__real_viOpenDisplay(name,display);
    if(R_SUCCEEDED(rc)&&!strcmp(name,"Default")){
        fx_default_display=*display;
        __atomic_store_n(&fx_default_display_ready,1,__ATOMIC_RELEASE);
    }
    return rc;
}
static Result fx_overlay_display_open(ViDisplay *display,int *borrowed) {
    *borrowed=__atomic_load_n(&fx_default_display_ready,__ATOMIC_ACQUIRE);
    if(*borrowed){*display=fx_default_display;return 0;}
    return viOpenDefaultDisplay(display);
}

/* LGPL-2.1-or-later. Optional independent VI layer, never the game window.
 * The small 10Hz stopwatch keeps moving even if the game stops presenting.
 * OFF creates no worker/layer. Failures disable only the overlay. */
static uint64_t fx_timestamp_origin;
static int fx_timestamp_enabled,fx_timestamp_created,fx_timestamp_stop_requested;
static pthread_t fx_timestamp_thread;


static void fx_timestamp_arm(int enabled,uint64_t tick) {
    __atomic_store_n(&fx_timestamp_origin,tick,__ATOMIC_RELEASE);
    __atomic_store_n(&fx_timestamp_enabled,enabled,__ATOMIC_RELEASE);
    log_line("[FEXTENDO-TIME] origin_tick=%llu enabled=%d units=19200000_ticks_per_second; T+ starts at Play",
             (unsigned long long)tick,enabled);
}
static uint64_t fx_timestamp_elapsed(uint64_t tick) {
    uint64_t origin=__atomic_load_n(&fx_timestamp_origin,__ATOMIC_ACQUIRE);
    return origin&&tick>=origin?armTicksToNs(tick-origin)/1000000:0;
}
static void *fx_timestamp_main(void *unused) {
    ViDisplay display={0};ViLayer layer={0};NWindow window={0};Framebuffer fb={0};
    int have_window=0,have_fb=0,borrowed_display=0;Result rc=0;s32 z=0,width=1920,height=1080;
    const char *stage="display";unsigned submitted=0;
    (void)unused;
    log_line("[FEXTENDO-TIME] setup aruid=%llu manager=%d; independent application overlay",
             (unsigned long long)appletGetAppletResourceUserId(),serviceIsActive(viGetSession_IManagerDisplayService()));
    if(R_FAILED(rc=fx_overlay_display_open(&display,&borrowed_display)))goto done;
    log_line("[FEXTENDO-TIME] display id=%llu borrowed=%d",(unsigned long long)display.display_id,borrowed_display);
    stage="independent managed layer";
    if(R_FAILED(rc=fx_overlay_layer_create(&display,&layer)))goto done;
    stage="display stacks";
    if(R_FAILED(rc=fx_overlay_stack(&layer,ViLayerStack_Default)))goto done;
    if(R_FAILED(rc=fx_overlay_stack(&layer,ViLayerStack_Lcd)))goto done;
    /* Capture stacks are independent of on-screen display availability. */
    for(unsigned stack=ViLayerStack_Screenshot;stack<=ViLayerStack_Recording;stack++){
        Result capture=fx_overlay_stack(&layer,stack);
        if(R_FAILED(capture))log_line("[FEXTENDO-TIME] capture stack=%u rc=0x%x",stack,(unsigned)capture);
    }
    viGetDisplayLogicalResolution(&display,&width,&height);
    if(width<=0||height<=0){width=1920;height=1080;}
    stage="geometry";
    if(R_FAILED(rc=viSetLayerSize(&layer,FX_TIME_W*width/1280,FX_TIME_H*height/720)))goto done;
    if(R_FAILED(rc=viSetLayerPosition(&layer,(1280-FX_TIME_W-24)*width/1280.f,92*height/720.f)))goto done;
    stage="z-order";
    if(R_FAILED(rc=viGetZOrderCountMax(&display,&z)))goto done;
    if(R_FAILED(rc=viSetLayerZ(&layer,z)))goto done;
    if(R_FAILED(rc=viSetLayerScalingMode(&layer,ViScalingMode_FitToLayer)))goto done;
    stage="window/framebuffer";
    if(R_FAILED(rc=nwindowCreateFromLayer(&window,&layer)))goto done;
    have_window=1;
    if(R_FAILED(rc=framebufferCreate(&fb,&window,FX_TIME_W,FX_TIME_H,PIXEL_FORMAT_RGBA_8888,2)))goto done;
    have_fb=1;
    if(R_FAILED(rc=framebufferMakeLinear(&fb)))goto done;
    char font_path[768];snprintf(font_path,sizeof(font_path),"%s/launcher/timestamp-font.bin",RUNTIME_DIR);
    fx_timestamp_font_ready=fx_read(font_path,fx_timestamp_font,sizeof(fx_timestamp_font))==sizeof(fx_timestamp_font);
    log_line("[FEXTENDO-TIME] overlay ready layer=%llu size=224x32 update_hz=10; separate from game Present",
             (unsigned long long)layer.layer_id);
    while(!__atomic_load_n(&fx_timestamp_stop_requested,__ATOMIC_ACQUIRE)){
        if(appletGetFocusState()!=AppletFocusState_InFocus){svcSleepThread(100000000);continue;}
        u32 stride;uint64_t tick=armGetSystemTick();
        uint32_t *pixels=framebufferBegin(&fb,&stride);
        if(!pixels){log_line("[FEXTENDO-TIME] overlay stopped: framebuffer unavailable after %u submissions",submitted);break;}
        fx_timestamp_pixels(pixels,stride/4,fx_timestamp_elapsed(tick));
        framebufferEnd(&fb);
        if(!submitted++)log_line("[FEXTENDO-TIME] first overlay frame submitted; position=%d,%d logical=%dx%d z=%d",
            (1280-FX_TIME_W-24)*width/1280,92*height/720,width,height,z);
        uint64_t elapsed=armTicksToNs(armGetSystemTick()-tick);
        if(elapsed<100000000)svcSleepThread(100000000-elapsed);
    }
done:
    if(have_fb)framebufferClose(&fb);
    if(have_window)nwindowClose(&window);
    if(layer.layer_id)fx_overlay_layer_close(&layer);
    if(display.initialized&&!borrowed_display)viCloseDisplay(&display);
    if(R_FAILED(rc))log_line("[FEXTENDO-TIME] overlay unavailable stage=%s rc=0x%x; game continues",stage,(unsigned)rc);
    return NULL;
}
static void fx_timestamp_shutdown(void) {
    if(!fx_timestamp_created)return;
    __atomic_store_n(&fx_timestamp_stop_requested,1,__ATOMIC_RELEASE);
    pthread_join(fx_timestamp_thread,NULL);fx_timestamp_created=0;
}
static void fx_timestamp_start(void) {
    pthread_attr_t attr;int rc;
    if(!__atomic_load_n(&fx_timestamp_enabled,__ATOMIC_ACQUIRE)||fx_timestamp_created)return;
    if(pthread_attr_init(&attr))return;
    rc=pthread_attr_setstacksize(&attr,64*1024);
    __atomic_store_n(&fx_timestamp_stop_requested,0,__ATOMIC_RELEASE);
    if(!rc)rc=pthread_create(&fx_timestamp_thread,&attr,fx_timestamp_main,NULL);
    pthread_attr_destroy(&attr);
    if(rc){log_line("[FEXTENDO-TIME] overlay worker unavailable rc=%d",rc);return;}
    fx_timestamp_created=1;atexit(fx_timestamp_shutdown);
}

/* LGPL-2.1-or-later. Original soft mallet/click cues and an original ambient
 * loop. One launcher-only mixer owns audout; no decoding or SD reads in play. */
#include <pthread.h>
enum fx_cue { FX_NAV,FX_CONFIRM,FX_BACK,FX_ERROR,FX_CUES };
#define FX_SFX_FRAMES 4800
#define FX_AUDIO_FRAMES 1024
#define FX_AUDIO_BUFFERS 3
#define FX_AUDIO_BYTES 4096
static void fx_sfx_pcm(int16_t *samples,unsigned frames,unsigned channels,enum fx_cue cue) {
    const float tau=6.28318530718f;
    for(unsigned i=0;i<frames;i++){
        float t=i/48000.f,signal=0;
        float duration=cue==FX_NAV?.027f:cue==FX_CONFIRM?.098f:cue==FX_BACK?.065f:.09f;
        if(t<duration){
            float env=fminf(1,t/.0015f)*expf(-t/(duration*.22f));
            env*=fminf(1,(duration-t)/.007f);
            float f=cue==FX_NAV?1480:cue==FX_CONFIRM?880:cue==FX_BACK?554:196;
            /* Inharmonic mallet partials replace the old swept UI chirps. */
            signal=(sinf(tau*f*t)+.23f*sinf(tau*f*2.73f*t))*env*.105f;
            if(cue==FX_CONFIRM&&t>.034f){float u=t-.034f;
                signal+=sinf(tau*1320*u)*fminf(1,u/.002f)*expf(-u/.013f)*fminf(1,(duration-t)/.007f)*.072f;}
        }
        int16_t value=(int16_t)(signal*32767);
        for(unsigned c=0;c<channels;c++)samples[i*channels+c]=value;
    }
}
static AudioOutBuffer fx_audio_buffers[FX_AUDIO_BUFFERS];
static int16_t fx_cues[FX_CUES][FX_SFX_FRAMES];
static unsigned char *fx_music_data;
static unsigned fx_music_frames,fx_music_cursor,fx_cue_cursor=FX_SFX_FRAMES;
static int fx_sfx_ready,fx_audio_created,fx_audio_stop,fx_music_enabled,fx_pending_cue=-1,fx_active_cue;
static float fx_music_gain;
static pthread_t fx_audio_thread;
static void fx_audio_mix(int16_t *out,unsigned frames) {
    int cue=__atomic_exchange_n(&fx_pending_cue,-1,__ATOMIC_ACQ_REL);
    if(cue>=0&&cue<FX_CUES){fx_active_cue=cue;fx_cue_cursor=0;}
    float target=__atomic_load_n(&fx_music_enabled,__ATOMIC_ACQUIRE)?1.f:0.f;
    for(unsigned i=0;i<frames;i++){
        fx_music_gain+=(target-fx_music_gain)*.0007f;
        int value=0;
        if(fx_music_frames){
            unsigned char *p=fx_music_data+12+2*fx_music_cursor;
            int16_t sample=(int16_t)(p[0]|p[1]<<8);
            value=(int)(sample*fx_music_gain*.65f);
            fx_music_cursor=(fx_music_cursor+1)%fx_music_frames;
        }
        if(fx_cue_cursor<FX_SFX_FRAMES)value+=fx_cues[fx_active_cue][fx_cue_cursor++];
        if(value>32767)value=32767;if(value<-32768)value=-32768;
        out[i*2]=out[i*2+1]=(int16_t)value;
    }
}
static void *fx_audio_main(void *unused) {
    (void)unused;
    while(!__atomic_load_n(&fx_audio_stop,__ATOMIC_ACQUIRE)){
        AudioOutBuffer *released;u32 count;
        if(R_FAILED(audoutGetReleasedAudioOutBuffer(&released,&count)))break;
        for(unsigned i=0;i<FX_AUDIO_BUFFERS;i++){
            bool busy=true;AudioOutBuffer *b=&fx_audio_buffers[i];
            if(R_FAILED(audoutContainsAudioOutBuffer(b,&busy)))continue;
            if(busy)continue;
            fx_audio_mix(b->buffer,FX_AUDIO_FRAMES);armDCacheFlush(b->buffer,b->data_size);
            if(R_FAILED(audoutAppendAudioOutBuffer(b)))goto done;
        }
        svcSleepThread(10000000);
    }
done:return NULL;
}
static void fx_sfx_close(void) {
    if(!fx_sfx_ready)return;
    __atomic_store_n(&fx_audio_stop,1,__ATOMIC_RELEASE);
    if(fx_audio_created){pthread_join(fx_audio_thread,NULL);fx_audio_created=0;}
    audoutStopAudioOut();audoutExit();fx_sfx_ready=0;
    for(unsigned i=0;i<FX_AUDIO_BUFFERS;i++){free(fx_audio_buffers[i].buffer);memset(&fx_audio_buffers[i],0,sizeof(AudioOutBuffer));}
    free(fx_music_data);fx_music_data=NULL;fx_music_frames=fx_music_cursor=0;
    fx_music_gain=0;fx_cue_cursor=FX_SFX_FRAMES;
    __atomic_store_n(&fx_pending_cue,-1,__ATOMIC_RELEASE);
}
static void fx_sfx_init(const char *root) {
    if(R_FAILED(audoutInitialize()))return;
    fx_sfx_ready=1;
    if(audoutGetSampleRate()!=48000||audoutGetChannelCount()!=2){fx_sfx_close();return;}
    char path[768];struct stat st;snprintf(path,sizeof(path),"%s/launcher/background-music.bin",root);
    if(!stat(path,&st)&&st.st_size>=12&&st.st_size<=12+48000*30*2){
        fx_music_data=malloc((size_t)st.st_size);
        if(fx_music_data&&fx_read(path,fx_music_data,(size_t)st.st_size)==(size_t)st.st_size&&
           !memcmp(fx_music_data,"FXM1",4)&&fx_u32(fx_music_data+4)==48000&&
           fx_u32(fx_music_data+8)>0&&fx_u32(fx_music_data+8)==(st.st_size-12)/2&&!(st.st_size%2))
            fx_music_frames=fx_u32(fx_music_data+8);
        else{free(fx_music_data);fx_music_data=NULL;}
    }
    for(unsigned i=0;i<FX_CUES;i++)fx_sfx_pcm(fx_cues[i],FX_SFX_FRAMES,1,(enum fx_cue)i);
    for(unsigned i=0;i<FX_AUDIO_BUFFERS;i++){
        AudioOutBuffer *b=&fx_audio_buffers[i];b->buffer=memalign(4096,FX_AUDIO_BYTES);
        if(!b->buffer){fx_sfx_close();return;}
        b->buffer_size=FX_AUDIO_BYTES;b->data_size=FX_AUDIO_FRAMES*4;memset(b->buffer,0,FX_AUDIO_BYTES);
    }
    if(R_FAILED(audoutStartAudioOut())){fx_sfx_close();return;}
    pthread_attr_t attr;if(pthread_attr_init(&attr)){fx_sfx_close();return;}
    int rc=pthread_attr_setstacksize(&attr,64*1024);
    __atomic_store_n(&fx_audio_stop,0,__ATOMIC_RELEASE);
    if(!rc)rc=pthread_create(&fx_audio_thread,&attr,fx_audio_main,NULL);
    pthread_attr_destroy(&attr);
    if(rc){fx_sfx_close();return;}fx_audio_created=1;
}
static void fx_music_set(int enabled){__atomic_store_n(&fx_music_enabled,enabled!=0,__ATOMIC_RELEASE);}
static void fx_sfx_play(enum fx_cue cue,int enabled) {
    if(enabled&&fx_sfx_ready&&cue>=0&&cue<FX_CUES)__atomic_store_n(&fx_pending_cue,(int)cue,__ATOMIC_RELEASE);
}

/* LGPL-2.1-or-later. Included once by runtime.c, after UI/VI helpers.
 * Native input has one owner/configuration. No Wine or FEX worker is suspended
 * while holding arbitrary locks: game entry points wait at input/frame boundaries. */
#include "fextendo_gamepad.h"
#include "fextendo_keyboard.h"
static int fx_keyboard_ready;
static int fx_keyboard_applet_active;
static int fx_keyboard_last_blocked[2];
static uint32_t fx_keyboard_packet_offset[2];
static void fx_keyboard_poll_locked(void);
static void fx_keyboard_service(void);
static void fx_keyboard_cancel_all(void);
static pthread_once_t fx_pad_once=PTHREAD_ONCE_INIT;
static pthread_mutex_t fx_pad_lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t fx_pad_applet_lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t fx_pad_cond=PTHREAD_COND_INITIALIZER;
static PadState fx_native_pads[2];
static struct fx_pad_sample fx_samples[2];
static struct fx_reconnect fx_recovery;
static unsigned fx_players=1;
static int fx_game_active,fx_game_paused,fx_pad_stop,fx_pad_thread_created,fx_pad_session_captured;
static pthread_t fx_pad_thread;

static void fx_pads_once(void) {
    padConfigureInput(2,HidNpadStyleSet_NpadStandard|HidNpadStyleTag_NpadJoyLeft|HidNpadStyleTag_NpadJoyRight);
    hidSetNpadJoyHoldType(HidNpadJoyHoldType_Horizontal);
    padInitializeDefault(&fx_native_pads[0]);
    padInitialize(&fx_native_pads[1],HidNpadIdType_No2);
}
void fx_pads_init(void) {pthread_once(&fx_pad_once,fx_pads_once);}
unsigned fx_pads_players(void) {fx_pads_init();return __atomic_load_n(&fx_players,__ATOMIC_ACQUIRE);}
static unsigned fx_pads_mask(void) {
    return (fx_samples[0].connected?1u:0u)|(fx_samples[1].connected?2u:0u);
}
static void fx_pads_poll_locked(void) {
    for(unsigned i=0;i<2;i++){
        PadState *p=&fx_native_pads[i];padUpdate(p);
        u32 style=padGetStyleSet(p),attr=padGetAttributes(p);int kind=FX_PAD_FULL,connected=padIsConnected(p);
        if(style&HidNpadStyleTag_NpadHandheld)kind=FX_PAD_HANDHELD;
        else if(style&HidNpadStyleTag_NpadJoyDual){
            kind=FX_PAD_DUAL;
            if(!(attr&HidNpadAttribute_IsLeftConnected)||!(attr&HidNpadAttribute_IsRightConnected))connected=0;
        }else if(style&HidNpadStyleTag_NpadJoyLeft)kind=FX_PAD_LEFT;
        else if(style&HidNpadStyleTag_NpadJoyRight)kind=FX_PAD_RIGHT;
        HidAnalogStickState l=padGetStickPos(p,0),r=padGetStickPos(p,1);
        fx_pad_update(&fx_samples[i],fx_pad_normalize(kind,connected,padGetButtons(p),l.x,l.y,r.x,r.y));
    }
    fx_keyboard_poll_locked();
    if(!fx_pad_session_captured)__atomic_store_n(&fx_players,fx_samples[1].connected?2:1,__ATOMIC_RELEASE);
    /* P2 may join later, but a loss must never silently shrink an active session. */
    if(fx_game_active&&fx_samples[1].connected){
        fx_recovery.required|=2;__atomic_store_n(&fx_players,2,__ATOMIC_RELEASE);
    }
    if(fx_game_active&&!__atomic_load_n(&fx_keyboard_applet_active,__ATOMIC_ACQUIRE)&&fx_reconnect_poll(&fx_recovery,fx_pads_mask(),0,0))
        __atomic_store_n(&fx_game_paused,1,__ATOMIC_RELEASE);
}
void fx_pads_snapshot(struct fx_pad_sample out[2]) {
    fx_pads_init();pthread_mutex_lock(&fx_pad_lock);fx_pads_poll_locked();
    memcpy(out,fx_samples,sizeof(fx_samples));pthread_mutex_unlock(&fx_pad_lock);
}
int fx_pads_ready(void) {
    struct fx_pad_sample p[2];fx_pads_snapshot(p);
    return p[0].connected;
}
/* Keep the one-shot Play boundary visible to the linked startup regression. */
int __attribute__((noinline)) fx_pads_capture_session(void) {
    fx_pads_init();pthread_mutex_lock(&fx_pad_lock);fx_pads_poll_locked();
    int ready=fx_samples[0].connected;
    if(ready){fx_pad_session_captured=1;fx_recovery.required=(1u<<fx_players)-1;}
    pthread_mutex_unlock(&fx_pad_lock);return ready;
}
int fx_pads_connect(void) {
    HidLaControllerSupportArg arg;HidLaControllerSupportResultInfo result={0};Result rc;
    fx_pads_init();pthread_mutex_lock(&fx_pad_applet_lock);
    hidLaCreateControllerSupportArg(&arg);
    /* A pre-game Change Controller always accepts either one or two players. */
    pthread_mutex_lock(&fx_pad_lock);
    arg.hdr.player_count_min=fx_game_active?fx_players:1;
    pthread_mutex_unlock(&fx_pad_lock);
    arg.hdr.player_count_max=2;
    arg.hdr.enable_take_over_connection=1;arg.hdr.enable_left_justify=0;
    arg.hdr.enable_permit_joy_dual=1;arg.hdr.enable_single_mode=0;
    arg.enable_explain_text=1;
    hidLaSetExplainText(&arg,"Player 1",HidNpadIdType_No1);
    hidLaSetExplainText(&arg,"Player 2",HidNpadIdType_No2);
    /* Explicit Change Grip/Order must display even when both slots are ready. */
    rc=hidLaShowControllerSupportForSystem(&result,&arg,true);
    pthread_mutex_unlock(&fx_pad_applet_lock);return R_SUCCEEDED(rc);
}
int fx_pads_paused(void) {return __atomic_load_n(&fx_game_paused,__ATOMIC_ACQUIRE);}
void wine_nx_gamepad_wait(void) {
    if(!fx_pads_paused()&&!__atomic_load_n(&fx_keyboard_applet_active,__ATOMIC_ACQUIRE))return;
    pthread_mutex_lock(&fx_pad_lock);
    while(fx_pads_paused()||__atomic_load_n(&fx_keyboard_applet_active,__ATOMIC_ACQUIRE))pthread_cond_wait(&fx_pad_cond,&fx_pad_lock);
    pthread_mutex_unlock(&fx_pad_lock);
}
int fx_pads_game_state(unsigned index,struct fx_pad_sample *out) {
    memset(out,0,sizeof(*out));if(index>=2)return 0;fx_pads_init();
    for(;;){
        wine_nx_gamepad_wait();
        pthread_mutex_lock(&fx_pad_lock);fx_pads_poll_locked();
        if(fx_pads_paused()||__atomic_load_n(&fx_keyboard_applet_active,__ATOMIC_ACQUIRE)){pthread_mutex_unlock(&fx_pad_lock);continue;}
        *out=fx_samples[index];
        int blocked=fx_keyboard_input_blocked();
        if(blocked!=fx_keyboard_last_blocked[index]){fx_keyboard_last_blocked[index]=blocked;fx_keyboard_packet_offset[index]++;}
        out->packet+=fx_keyboard_packet_offset[index];
        if(blocked){out->buttons=0;out->lx=out->ly=out->rx=out->ry=0;}
        pthread_mutex_unlock(&fx_pad_lock);return out->connected;
    }
}
struct fx_pause_display {
    ViDisplay display;ViLayer layer;NWindow window;Framebuffer fb;struct fx_art art;
    int borrowed,have_window,have_fb;
};
static void fx_pause_close(struct fx_pause_display *p) {
    if(p->have_fb)framebufferClose(&p->fb);
    if(p->have_window)nwindowClose(&p->window);
    if(p->layer.layer_id)fx_overlay_layer_close(&p->layer);
    if(p->display.initialized&&!p->borrowed)viCloseDisplay(&p->display);
    free(p->art.font);memset(p,0,sizeof(*p));
}
static int fx_pause_open(struct fx_pause_display *p) {
    s32 w=1280,h=720,z=0;
    if(!fx_font_load(&p->art,RUNTIME_DIR))goto fail;
    if(R_FAILED(fx_overlay_display_open(&p->display,&p->borrowed)))goto fail;
    if(R_FAILED(fx_overlay_layer_create(&p->display,&p->layer)))goto fail;
    if(R_FAILED(fx_overlay_stack(&p->layer,ViLayerStack_Default))||R_FAILED(fx_overlay_stack(&p->layer,ViLayerStack_Lcd)))goto fail;
    viGetDisplayLogicalResolution(&p->display,&w,&h);if(w<=0||h<=0){w=1280;h=720;}
    if(R_FAILED(viSetLayerSize(&p->layer,w,h))||R_FAILED(viSetLayerPosition(&p->layer,0,0)))goto fail;
    if(R_FAILED(viGetZOrderCountMax(&p->display,&z))||R_FAILED(viSetLayerZ(&p->layer,z)))goto fail;
    if(R_FAILED(viSetLayerScalingMode(&p->layer,ViScalingMode_FitToLayer)))goto fail;
    if(R_FAILED(nwindowCreateFromLayer(&p->window,&p->layer)))goto fail;p->have_window=1;
    if(R_FAILED(framebufferCreate(&p->fb,&p->window,FX_W,FX_H,PIXEL_FORMAT_RGBA_8888,2)))goto fail;p->have_fb=1;
    if(R_FAILED(framebufferMakeLinear(&p->fb)))goto fail;
    return 1;
fail:fx_pause_close(p);return 0;
}
static void fx_pause_display_failed(void) {
    ErrorApplicationConfig error;
    if(R_SUCCEEDED(errorApplicationCreate(&error,"The FEXTendo pause screen is unavailable.",
        "The game has stopped because a controller is unavailable. Close and restart FEXTendo.")))errorApplicationShow(&error);
    exit(1);
}
#include "fextendo_keyboard_switch.h"
#include "fextendo_osk_display.h"
#include "fextendo_osk_switch.h"
#include "fextendo_keyboard_capture.h"
static void *fx_pads_monitor(void *unused) {
    struct fx_pause_display display={0};uint64_t previous=0;int applet_ok=1;
    (void)unused;fx_keyboard_capture_start();
    while(!__atomic_load_n(&fx_pad_stop,__ATOMIC_ACQUIRE)){
        /* This worker takes over libnx applet events after launcher handoff. */
        if(!appletMainLoop())exit(0);
        fx_keyboard_capture_poll();
        if(appletGetFocusState()!=AppletFocusState_InFocus){fx_osk_abort(0);fx_osk_display_close();svcSleepThread(20000000);continue;}
        struct fx_pad_sample p[2];fx_pads_snapshot(p);
        if(!fx_pads_paused()){fx_keyboard_service();fx_osk_service();svcSleepThread(20000000);continue;}
        fx_keyboard_cancel_all();fx_osk_service();
        pthread_mutex_lock(&fx_pad_lock);int open=fx_recovery.phase==FX_RECONNECT_APPLET;
        pthread_mutex_unlock(&fx_pad_lock);
        if(open){
            /* Never hold the input mutex across an applet or VI operation. */
            fx_pause_close(&display);applet_ok=fx_pads_connect();previous=0;
            pthread_mutex_lock(&fx_pad_lock);fx_recovery.phase=FX_RECONNECT_NEUTRAL;
            pthread_mutex_unlock(&fx_pad_lock);continue;
        }
        if(!display.have_fb&&!fx_pause_open(&display))fx_pause_display_failed();
        uint64_t held=p[0].buttons|(fx_pads_players()==2?p[1].buttons:0),down=held&~previous;
        int neutral=fx_pad_neutral(&p[0])&&(fx_pads_players()==1||fx_pad_neutral(&p[1]));
        previous=held;
        pthread_mutex_lock(&fx_pad_lock);
        if(fx_recovery.phase==FX_RECONNECT_WAIT&&(down&FX_PAD_X))fx_recovery.phase=FX_RECONNECT_APPLET;
        else fx_reconnect_poll(&fx_recovery,fx_pads_mask(),neutral,!!(down&FX_PAD_A));
        enum fx_reconnect_phase phase=fx_recovery.phase;
        pthread_mutex_unlock(&fx_pad_lock);
        if(phase==FX_RECONNECT_RUNNING){
            fx_pause_close(&display);
            pthread_mutex_lock(&fx_pad_lock);
            /* A disconnect during VI teardown starts a new incident. */
            fx_pads_poll_locked();
            if(fx_recovery.phase==FX_RECONNECT_RUNNING){
                __atomic_store_n(&fx_game_paused,0,__ATOMIC_RELEASE);pthread_cond_broadcast(&fx_pad_cond);
            }
            pthread_mutex_unlock(&fx_pad_lock);continue;
        }
        if(phase==FX_RECONNECT_APPLET)continue;
        if(appletGetFocusState()!=AppletFocusState_InFocus){svcSleepThread(20000000);continue;}
        u32 stride;uint32_t *pixels=framebufferBegin(&display.fb,&stride);
        if(!pixels)fx_pause_display_failed();
        struct fx_canvas canvas={pixels,(int)stride/4,&display.art};
        fx_gamepad_pause(&canvas,p,fx_pads_players(),p[0].connected&&(fx_pads_players()==1||p[1].connected),
            phase!=FX_RECONNECT_WAIT,applet_ok);
        framebufferEnd(&display.fb);svcSleepThread(20000000);
    }
    fx_osk_abort(0);fx_osk_display_close();fx_pause_close(&display);return NULL;
}
static void fx_pads_shutdown(void) {
    if(!fx_pad_thread_created)return;
    __atomic_store_n(&fx_pad_stop,1,__ATOMIC_RELEASE);
    /* exit() can originate in the monitor's fatal display path. */
    if(!pthread_equal(pthread_self(),fx_pad_thread))pthread_join(fx_pad_thread,NULL);
    fx_keyboard_capture_stop();fx_pad_thread_created=0;
}
int fx_pads_begin_game(void) {
    pthread_attr_t attr;int rc;
    fx_pads_init();if(fx_pad_thread_created)return 1;
    if(R_FAILED(appletSetFocusHandlingMode(AppletFocusHandlingMode_AlwaysSuspend)))return 0;
    if(pthread_attr_init(&attr))return 0;
    rc=pthread_attr_setstacksize(&attr,128*1024);
    pthread_mutex_lock(&fx_pad_lock);fx_recovery.required=(1u<<fx_players)-1;
    fx_game_active=1;fx_pads_poll_locked();pthread_mutex_unlock(&fx_pad_lock);
    if(!rc)rc=pthread_create(&fx_pad_thread,&attr,fx_pads_monitor,NULL);
    pthread_attr_destroy(&attr);
    if(rc){
        pthread_mutex_lock(&fx_pad_lock);fx_game_active=0;fx_recovery.phase=FX_RECONNECT_RUNNING;
        __atomic_store_n(&fx_game_paused,0,__ATOMIC_RELEASE);pthread_cond_broadcast(&fx_pad_cond);
        pthread_mutex_unlock(&fx_pad_lock);return 0;
    }
    fx_pad_thread_created=1;__atomic_store_n(&fx_keyboard_ready,1,__ATOMIC_RELEASE);atexit(fx_pads_shutdown);return 1;
}

/* LGPL-2.1-or-later. A single UI thread owns and releases its framebuffer.
 * The thread and artwork are gone before Wine acquires the 3D surface. */
#ifndef FEXTENDO_LAUNCHER_H
#define FEXTENDO_LAUNCHER_H
#include <pthread.h>
#ifndef FX_SPLASH_MS
#define FX_SPLASH_MS 2400
#endif
#define FX_UI_FRAME_NS 16666667ull
#ifdef FX_SCREEN_DEBUG
#include "fextendo_debug_console.h"
#include "fextendo_debug_file.h"
#endif

static pthread_t fx_ui_thread;
static pthread_mutex_t fx_ui_lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t fx_handoff_lock=PTHREAD_MUTEX_INITIALIZER;
static int fx_ui_created,fx_ui_owned,fx_ui_stop,fx_ui_command,fx_boot_started,fx_first_present;
static struct fx_view fx_ui_view={.screen=FX_HOME,.sound=1,.battery=-1};
static char fx_ui_message[192];
#include "fextendo_startup_switch.h"
static uint64_t fx_history_tick;
static int fx_history_written;
static void fx_record_first_present(void) {
    if(!__atomic_load_n(&fx_first_present,__ATOMIC_ACQUIRE)&&
       !__atomic_exchange_n(&fx_first_present,1,__ATOMIC_ACQ_REL))
        __atomic_store_n(&fx_history_tick,armGetSystemTick(),__ATOMIC_RELEASE);
}
static void fx_history_flush(void) {
    uint64_t tick=__atomic_load_n(&fx_history_tick,__ATOMIC_ACQUIRE);
    if(!tick||__atomic_load_n(&fx_history_written,__ATOMIC_ACQUIRE))return;
    time_t now=time(NULL);uint64_t current=armGetSystemTick();
    uint64_t elapsed=current>=tick?armTicksToNs(current-tick)/1000000000ull:0;
    if(now<=0||(uint64_t)now<946684800ull+elapsed)return;
    if(__atomic_exchange_n(&fx_history_written,1,__ATOMIC_ACQ_REL))return;
    /* Existing log flusher (or exit) owns SD I/O; Present only stores a tick. */
    if(!fx_last_played_save(RUNTIME_DIR,(uint64_t)now-elapsed))
        log_line("[FEXTENDO] last-played history could not be saved");
}
static void fx_native_error(const char *message) {
    ErrorApplicationConfig c;
    if(R_SUCCEEDED(errorApplicationCreate(&c,message,"Check the installation and SD card. Relaunch to retry. Debug launch can capture game startup errors.")))
        errorApplicationShow(&c);
}
static void fx_fail(const char *message) {
    if(!__atomic_load_n(&fx_boot_started,__ATOMIC_ACQUIRE)||__atomic_load_n(&fx_first_present,__ATOMIC_ACQUIRE))return;
    pthread_mutex_lock(&fx_ui_lock);
    if(__atomic_load_n(&fx_ui_owned,__ATOMIC_ACQUIRE)){
        snprintf(fx_ui_message,sizeof(fx_ui_message),"%s",message);
        fx_ui_view.message=fx_ui_message;fx_ui_view.screen=FX_FAILED;fx_ui_view.fatal=1;
        pthread_mutex_unlock(&fx_ui_lock);
    }else{pthread_mutex_unlock(&fx_ui_lock);fx_native_error(message);}
}
static void fx_exit_check(void) {
    fx_history_flush();
    if(__atomic_load_n(&fx_boot_started,__ATOMIC_ACQUIRE)&&!__atomic_load_n(&fx_first_present,__ATOMIC_ACQUIRE))
        fx_native_error("Launch failed. PES13 exited before its first frame.");
}
static int fx_owned(void) {return __atomic_load_n(&fx_ui_owned,__ATOMIC_ACQUIRE);}
static int fx_handoff(void) {
    int failed;
    pthread_mutex_lock(&fx_handoff_lock);
    pthread_mutex_lock(&fx_ui_lock);failed=fx_ui_view.screen==FX_FAILED;
    pthread_mutex_unlock(&fx_ui_lock);
    if(!failed && fx_ui_created){
        __atomic_store_n(&fx_ui_stop,1,__ATOMIC_RELEASE);
        pthread_join(fx_ui_thread,NULL);fx_ui_created=0;
#ifdef FX_SCREEN_DEBUG
        fx_launch_debug_handoff();
#endif
        log_line("[FEXTENDO] launcher stopped and framebuffer released before 3D handoff");
        if(!fx_pads_begin_game()){
            pthread_mutex_lock(&fx_ui_lock);fx_ui_view.screen=FX_FAILED;fx_ui_view.fatal=1;
            pthread_mutex_unlock(&fx_ui_lock);
            fx_native_error("Controller recovery could not start. Close and relaunch.");failed=1;
        }else fx_timestamp_start();
    }
    pthread_mutex_unlock(&fx_handoff_lock);return !failed;
}
static void fx_stage(const char *text) {
    if(!fx_owned())return;
    pthread_mutex_lock(&fx_ui_lock);
    if(fx_ui_view.screen==FX_LOADING){snprintf(fx_ui_message,sizeof(fx_ui_message),"%s",text);fx_ui_view.message=fx_ui_message;}
    pthread_mutex_unlock(&fx_ui_lock);
}
static void fx_ui_preferences(void){
    fx_ui_view.screen=FX_HOME;fx_ui_view.fatal=0;fx_ui_view.message=NULL;
    if(!fx_renderer_recover(RUNTIME_DIR)||!fx_recover(RUNTIME_DIR)){
        fx_ui_view.screen=FX_FAILED;fx_ui_view.fatal=1;
        fx_ui_view.message="Settings recovery failed. Check SD card space.";
    }
    fx_ui_view.selected=fx_selected(RUNTIME_DIR);
    fx_ui_view.boot_patch=fx_boot_patch_active;
    if(!fx_high_allowed(fx_boot_patch_active,fx_ui_view.selected)){
        fx_ui_view.selected=0; /* Medium for this session; do not rewrite preferences. */
        if(!fx_ui_view.fatal){fx_ui_view.screen=FX_FAILED;fx_ui_view.message=FX_HIGH_LOCK_MESSAGE;}
    }
    fx_ui_view.renderer=fx_renderer_selected(RUNTIME_DIR);
    fx_keyboard_options=fx_keyboard_options_load(RUNTIME_DIR);
    fx_ui_view.timestamp=fx_debug_timestamp(RUNTIME_DIR);
#ifdef FX_SCREEN_DEBUG
    fx_ui_view.debug_launch=fx_debug_launch(RUNTIME_DIR);
#endif
    fx_ui_view.last_played=fx_last_played(RUNTIME_DIR);
    fx_ui_view.sound=fx_menu_sound(RUNTIME_DIR);
    fx_ui_view.music=fx_background_music(RUNTIME_DIR);fx_music_set(fx_ui_view.music);
}
static void *fx_ui_main(void *arg) {
    struct fx_art art;Framebuffer fb;Result rc;uint64_t previous_buttons=0;int input_drain=0;
    int pending=0,last_dir=0,psm_ready=0,splash_done=0,check_requested=0;u64 repeat=0,started=0,last_frame=0,battery_due=0,ui_origin=0;
    u64 render_sum=0,render_max=0,render_frames=0;
    (void)arg;
    if(!fx_boot_art_load(&art)){
        fx_native_error("Unable to prepare the launcher display.");
        __atomic_store_n(&fx_ui_command,-1,__ATOMIC_RELEASE);return NULL;
    }
    rc=framebufferCreate(&fb,nwindowGetDefault(),FX_W,FX_H,PIXEL_FORMAT_RGBA_8888,2);
    if(R_FAILED(rc))goto failed_fb;
    rc=framebufferMakeLinear(&fb);
    if(R_FAILED(rc)){framebufferClose(&fb);goto failed_fb;}
    fx_pads_init();fx_ui_view.players=fx_pads_players();
    fx_ui_view.check=(struct fx_check_view){.visible=1,.percent=-1};
    __atomic_store_n(&fx_ui_owned,1,__ATOMIC_RELEASE);
    psm_ready=R_SUCCEEDED(psmInitialize());
    ui_origin=armGetSystemTick();
    while(!__atomic_load_n(&fx_ui_stop,__ATOMIC_ACQUIRE)){
        u64 frame_start=armGetSystemTick(),down,held;int dir=0,confirm;
        if(!appletMainLoop()){
            __atomic_store_n(&fx_boot_started,0,__ATOMIC_RELEASE);
            __atomic_store_n(&fx_ui_command,-1,__ATOMIC_RELEASE);break;
        }
        fx_pads_snapshot(fx_ui_view.pads);fx_ui_view.players=fx_pads_players();
        held=fx_pad_navigation(&fx_ui_view.pads[0])|fx_pad_navigation(&fx_ui_view.pads[1]);
        down=held&~previous_buttons;previous_buttons=held;
        if(input_drain){
            if(fx_pad_neutral(&fx_ui_view.pads[0])&&fx_pad_neutral(&fx_ui_view.pads[1]))input_drain=0;
            down=held=0;
        }
        if(!splash_done){
            u64 elapsed_ms=armTicksToNs(frame_start-ui_origin)/1000000;
            if(elapsed_ms>=FX_SPLASH_MS)splash_done=1;
            else if(down){splash_done=1;down=held=0;input_drain=1;}
            fx_ui_view.splash_ms=splash_done?0:FX_SPLASH_MS-(unsigned)elapsed_ms;
        }
        if(held&(HidNpadButton_Left|HidNpadButton_StickLLeft|HidNpadButton_Up|HidNpadButton_StickLUp))dir=-1;
        else if(held&(HidNpadButton_Right|HidNpadButton_StickLRight|HidNpadButton_Down|HidNpadButton_StickLDown))dir=1;
        if(dir!=last_dir){last_dir=dir;repeat=frame_start+armNsToTicks(300000000);}
        else if(dir&&frame_start>=repeat)repeat=frame_start+armNsToTicks(130000000);
        else dir=0;
        if(frame_start>=battery_due){
            time_t now=time(NULL);fx_ui_view.wall_time=now>0?(uint64_t)now:0;
            if(psm_ready){
            u32 percent;PsmChargerType charger;
            fx_ui_view.battery=R_SUCCEEDED(psmGetBatteryChargePercentage(&percent))?(int)(percent>100?100:percent):-1;
            fx_ui_view.charging=R_SUCCEEDED(psmGetChargerType(&charger))&&charger!=PsmChargerType_Unconnected;
            }
            battery_due=frame_start+armNsToTicks(10000000000ull);
        }
        confirm=(down&HidNpadButton_A)!=0;
        pthread_mutex_lock(&fx_ui_lock);
        if(splash_done&&!check_requested){fx_check_request(0);check_requested=1;}
        if(fx_ui_view.check.complete){
            fx_art_free(&art);art=fx_check_art;memset(&fx_check_art,0,sizeof(fx_check_art));
            fx_ui_view.check=(struct fx_check_view){0};
            fx_ui_preferences();fx_sfx_init(RUNTIME_DIR);
            down=held=0;confirm=dir=0;input_drain=1;
        }
        int old_tile=fx_ui_view.tile,old_row=fx_ui_view.row,old_page=fx_ui_view.credit_page;
        if(!fx_ui_view.check.visible&&(fx_ui_view.screen==FX_HOME||fx_ui_view.screen==FX_SETTINGS||fx_ui_view.screen==FX_CREDITS)){
            if(down&HidNpadButton_Plus){
                __atomic_store_n(&fx_ui_command,-1,__ATOMIC_RELEASE);
                pthread_mutex_unlock(&fx_ui_lock);break;
            }
        }
        if(fx_ui_view.check.visible){
            /* There is no route around this modal into Play or Settings. */
            if(fx_ui_view.check.failed&&confirm){fx_check_request(1);input_drain=1;}
            else if(fx_ui_view.check.failed&&(down&(HidNpadButton_B|HidNpadButton_Plus))){
                __atomic_store_n(&fx_ui_command,-1,__ATOMIC_RELEASE);
                pthread_mutex_unlock(&fx_ui_lock);break;
            }
        }else if(fx_ui_view.screen==FX_HOME){
            int tiles=fx_ui_view.debug_launch?5:4;
            if(dir)fx_ui_view.tile=(fx_ui_view.tile+dir+tiles)%tiles;
            if(down&HidNpadButton_B)fx_ui_view.tile=0;
            if(confirm&&fx_ui_view.tile==3){fx_ui_view.screen=FX_CREDITS;fx_ui_view.credit_page=0;}
            else if(confirm&&fx_ui_view.tile==2){fx_ui_view.screen=FX_GAMEPAD;fx_ui_view.row=0;fx_ui_view.message=NULL;fx_ui_view.pad_test=0;}
            else if(confirm&&fx_ui_view.tile==1){fx_ui_view.screen=FX_SETTINGS;fx_settings_enter(&fx_ui_view,FX_SETTINGS_ROOT,0);}
            else if(confirm&&!fx_pads_ready()){
                fx_ui_view.screen=FX_GAMEPAD;fx_ui_view.row=0;fx_ui_view.pad_test=0;
                fx_ui_view.message="Connect a Player 1 controller before Play.";
            }
            else if(confirm){
                if(!fx_boot_launch_ready){
                    fx_ui_view.screen=FX_FAILED;fx_ui_view.fatal=0;
                    fx_ui_view.message="Incompatible launch mode. Boot FEXTendo Patch and use the updated PES13-FEXTendo HOME tile. The legacy 32-bit no-alias tile supports Medium/Low.";
                    pthread_mutex_unlock(&fx_ui_lock);continue;
                }
                if(!fx_high_allowed(fx_boot_patch_active,fx_ui_view.selected)){
                    fx_ui_view.screen=FX_FAILED;fx_ui_view.fatal=0;fx_ui_view.message=FX_HIGH_LOCK_MESSAGE;
                    pthread_mutex_unlock(&fx_ui_lock);continue;
                }
                FILE *game=fopen(DEFAULT_TARGET,"rb");
                if(!game){fx_ui_view.screen=FX_FAILED;fx_ui_view.fatal=0;fx_ui_view.message="PES13 was not found. Check the game folder.";}
                else{
                    fclose(game);
                    if(!fx_pads_capture_session()){
                        fx_ui_view.screen=FX_GAMEPAD;fx_ui_view.row=0;fx_ui_view.pad_test=0;
                        fx_ui_view.message="Controller disconnected. Select Change Controller.";
                        pthread_mutex_unlock(&fx_ui_lock);continue;
                    }
                    fx_timestamp_arm(fx_ui_view.timestamp,frame_start);
#ifdef FX_SCREEN_DEBUG
                    fx_debug_file_begin(fx_ui_view.tile==4);
                    fx_launch_debug_log("[STARTUP] FEXTendo 0.4.2 fastest-default / startup console / debug files enabled");
#endif
                    fx_ui_view.screen=FX_LOADING;fx_ui_view.message="Preparing your game...";pending=1;started=frame_start;
                }
            }
        }else if(fx_ui_view.screen==FX_SETTINGS){
            int rows=fx_settings_rows(fx_ui_view.settings_page);
            if(dir){fx_ui_view.row=(fx_ui_view.row+dir+rows)%rows;fx_ui_view.saved=0;}
            if(down&HidNpadButton_B)fx_settings_back(&fx_ui_view);
            else if(confirm){
                if(fx_ui_view.settings_page==FX_SETTINGS_MAINTENANCE){
                    fx_sfx_close();fx_ui_view.screen=FX_HOME;fx_check_request(1);input_drain=1;
                    pthread_mutex_unlock(&fx_ui_lock);continue;
                }
                if(fx_ui_view.settings_page==FX_SETTINGS_GRAPHICS&&!fx_high_allowed(fx_boot_patch_active,fx_ui_view.row)){
                    fx_ui_view.screen=FX_FAILED;fx_ui_view.fatal=0;fx_ui_view.message=FX_HIGH_LOCK_MESSAGE;
                    pthread_mutex_unlock(&fx_ui_lock);continue;
                }
                int music=fx_ui_view.music;
                if(!fx_settings_choose(&fx_ui_view,RUNTIME_DIR)){
                    fx_ui_view.screen=FX_FAILED;fx_ui_view.fatal=0;
                    fx_ui_view.message="Could not save settings. Check the SD card.";
                }
                if(music!=fx_ui_view.music)fx_music_set(fx_ui_view.music);
            }
        }else if(fx_ui_view.screen==FX_GAMEPAD){
            if(fx_ui_view.pad_test){
                if(down&(HidNpadButton_Plus|HidNpadButton_Minus)){fx_ui_view.pad_test=0;input_drain=1;}
            }else if(down&(HidNpadButton_B|HidNpadButton_Plus))fx_ui_view.screen=FX_HOME;
            else if(confirm){
                if(fx_ui_view.row==0){
                    pthread_mutex_unlock(&fx_ui_lock);
                    int connected=fx_pads_connect();
                    pthread_mutex_lock(&fx_ui_lock);
                    fx_ui_view.message=connected?"Controller setup closed. Check both slots above.":"Controller setup cancelled or unavailable. Please retry.";
                    input_drain=1;last_dir=0;previous_buttons=0;
                }else{fx_ui_view.pad_test=1;fx_ui_view.message=NULL;input_drain=1;}
            }else if(dir)fx_ui_view.row=(fx_ui_view.row+dir+2)%2;
        }else if(fx_ui_view.screen==FX_CREDITS){
            if(down&HidNpadButton_B)fx_ui_view.screen=FX_HOME;
            else if(dir||(down&(HidNpadButton_L|HidNpadButton_R)))fx_ui_view.credit_page=1-fx_ui_view.credit_page;
        }else if(fx_ui_view.screen==FX_FAILED&&(confirm||(!fx_ui_view.fatal&&(down&HidNpadButton_B)))){
            if(fx_ui_view.fatal){
                __atomic_store_n(&fx_boot_started,0,__ATOMIC_RELEASE);
                __atomic_store_n(&fx_ui_command,-1,__ATOMIC_RELEASE);
                pthread_mutex_unlock(&fx_ui_lock);
                fx_sfx_close();if(psm_ready)psmExit();
                framebufferClose(&fb);fx_art_free(&art);__atomic_store_n(&fx_ui_owned,0,__ATOMIC_RELEASE);exit(0);
            }else fx_ui_view.screen=FX_HOME;
        }
        if(fx_ui_view.check.visible||(fx_ui_view.screen==FX_GAMEPAD&&fx_ui_view.pad_test)){}
        else if(confirm)fx_sfx_play(fx_ui_view.screen==FX_FAILED?FX_ERROR:FX_CONFIRM,fx_ui_view.sound);
        else if(down&HidNpadButton_B)fx_sfx_play(FX_BACK,fx_ui_view.sound);
        else if(fx_ui_view.tile!=old_tile||fx_ui_view.row!=old_row||fx_ui_view.credit_page!=old_page)fx_sfx_play(FX_NAV,fx_ui_view.sound);
        if(fx_ui_view.screen==FX_LOADING&&pending&&!(held&HidNpadButton_A)&&armTicksToNs(frame_start-started)>=120000000){
            fx_sfx_close(); /* never overlap the game's audout session */
            pending=0;__atomic_store_n(&fx_boot_started,1,__ATOMIC_RELEASE);
            __atomic_store_n(&fx_ui_command,1,__ATOMIC_RELEASE);
        }
        if(fx_ui_view.screen==FX_LOADING&&started&&armTicksToNs(frame_start-started)>180000000000ull){
            fx_ui_view.screen=FX_FAILED;fx_ui_view.fatal=1;fx_ui_view.message="Startup timed out. Close and relaunch to retry.";
        }
        fx_motion_step(&fx_ui_view,last_frame?armTicksToNs(frame_start-last_frame)/1000000.f:33.f);
        last_frame=frame_start;fx_ui_view.frame=(unsigned)(armTicksToNs(frame_start-ui_origin)/33333333);
        u64 render_start=armGetSystemTick();
        u32 stride;uint32_t *pixels=framebufferBegin(&fb,&stride);
        if(pixels){struct fx_canvas c={pixels,(int)stride/4,&art};
#ifdef FX_SCREEN_DEBUG
            if(fx_ui_view.screen==FX_LOADING&&fx_launch_debug_startup()){
                struct fx_debug_snapshot snap={0};fx_launch_debug_snapshot(&snap);fx_debug_draw(&c,&snap);
            }else
#endif
            fx_render(&c,&fx_ui_view);
            framebufferEnd(&fb);
        }
        u64 render_ns=armTicksToNs(armGetSystemTick()-render_start);
        render_sum+=render_ns;render_frames++;if(render_ns>render_max)render_max=render_ns;
        pthread_mutex_unlock(&fx_ui_lock);
        u64 elapsed=armTicksToNs(armGetSystemTick()-frame_start);
        u64 interval=FX_UI_FRAME_NS;
#ifdef FX_SCREEN_DEBUG
        if(fx_launch_debug_startup())interval=200000000ull;
#endif
        if(elapsed<interval)svcSleepThread(interval-elapsed);
    }
    if(render_frames)log_line("[FEXTENDO] menu frames=%llu mean_draw_present_us=%llu max_draw_present_us=%llu target_hz=60",
        (unsigned long long)render_frames,(unsigned long long)(render_sum/render_frames/1000),(unsigned long long)(render_max/1000));
    fx_sfx_close();if(psm_ready)psmExit();
    framebufferClose(&fb);fx_art_free(&art);__atomic_store_n(&fx_ui_owned,0,__ATOMIC_RELEASE);return NULL;
failed_fb:
    fx_art_free(&art);fx_native_error("Launcher display initialization failed.");
    __atomic_store_n(&fx_ui_command,-1,__ATOMIC_RELEASE);return NULL;
}
static int fx_launcher_start(void) {
    int command,rc;pthread_attr_t attr;
    if(pthread_attr_init(&attr)){
        fx_native_error("Unable to prepare the launcher thread.");return 0;
    }
    /* Preset staging has bounded local buffers. Do not depend on the SDK's
     * default pthread stack size; all UI memory is released at handoff. */
    rc=pthread_attr_setstacksize(&attr,256*1024);
    if(!rc)rc=pthread_create(&fx_ui_thread,&attr,fx_ui_main,NULL);
    pthread_attr_destroy(&attr);
    if(rc){
        fx_native_error("Unable to start the launcher.");return 0;
    }
    fx_ui_created=1;
    for(;;){
        while(!(command=__atomic_load_n(&fx_ui_command,__ATOMIC_ACQUIRE)))svcSleepThread(10000000);
        if(command<0){pthread_join(fx_ui_thread,NULL);fx_ui_created=0;fx_art_free(&fx_check_art);return 0;}
        if(command==2){
            int expected=2;
            if(!__atomic_compare_exchange_n(&fx_ui_command,&expected,0,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))continue;
            fx_startup_switch();continue;
        }
        /* Main thread performs SD I/O while the UI keeps the loading spinner moving.
         * No guest can load either D3D9 copy until the complete transaction succeeds. */
        int renderer=fx_ui_view.renderer,selected=fx_ui_view.selected;
#ifdef FX_SCREEN_DEBUG
        fx_debug_file_prepare(RUNTIME_DIR);
        if(wine_nx_launch_debug_active()){
            if(!__atomic_load_n(&fx_crash_ready,__ATOMIC_ACQUIRE))fx_crash_bootstrap();
            fx_crash_settings(selected,renderer);
            fx_launch_debug_log("[CRASH] capture_ready=%u",__atomic_load_n(&fx_crash_ready,__ATOMIC_ACQUIRE));
            fx_launch_debug_log("[MEMORY] mode=%s base=%llx span=%llx alias=%llx",
                fx_memory_mode_name(fx_memory_mode(&fx_startup_memory)),
                (unsigned long long)fx_startup_memory.base,(unsigned long long)fx_startup_memory.size,
                (unsigned long long)fx_startup_memory.alias);
            u64 total=0,used=0;Result tr=svcGetInfo(&total,InfoType_TotalMemorySize,CUR_PROCESS_HANDLE,0);
            Result ur=svcGetInfo(&used,InfoType_UsedMemorySize,CUR_PROCESS_HANDLE,0);
            fx_launch_debug_log("[STARTUP] applet_type=%d total_mb=%llu used_mb=%llu query_rc=%x/%x",
                (int)appletGetAppletType(),(unsigned long long)(total>>20),(unsigned long long)(used>>20),tr,ur);
            fx_launch_debug_log("[STARTUP] preset=%s renderer=%s",fx_preset_names[selected],fx_renderer_names[renderer]);
        }
#endif
        log_line("[STARTUP] verifying renderer files...");
        int ready=fx_boot_launch_ready&&fx_high_allowed(fx_boot_patch_active,selected)&&fx_apply_renderer(RUNTIME_DIR,renderer);
        log_line("[STARTUP] renderer ready=%d; verifying game settings...",ready);
        if(ready)ready=fx_apply_preset(RUNTIME_DIR,selected);
        log_line("[STARTUP] game settings ready=%d",ready);
        if(__atomic_load_n(&fx_ui_command,__ATOMIC_ACQUIRE)<0){
            __atomic_store_n(&fx_boot_started,0,__ATOMIC_RELEASE);
            pthread_join(fx_ui_thread,NULL);fx_ui_created=0;return 0;
        }
        if(ready){log_line("[FEXTENDO-RENDERER] selected=%s verified=1",fx_renderer_ids[renderer]);break;}
        pthread_mutex_lock(&fx_ui_lock);
        fx_ui_view.screen=FX_FAILED;fx_ui_view.fatal=0;
        fx_ui_view.message="Could not prepare the renderer. Copy both renderer folders and check SD space.";
        __atomic_store_n(&fx_boot_started,0,__ATOMIC_RELEASE);
        __atomic_store_n(&fx_ui_command,0,__ATOMIC_RELEASE);
        pthread_mutex_unlock(&fx_ui_lock);
    }
    atexit(fx_exit_check);
    log_line("[FEXTENDO] launch requested; canonical settings=C:\\KONAMI\\Pro Evolution Soccer 2013\\settings.dat; VSync=on");
    return 1;
}
#endif

#include "/home/blekjek/pes13-build/production-input-fix/approved/source/src/runtime/fex_yield_runtime.h"
#include "/home/blekjek/pes13-build/production-input-fix/approved/source/src/runtime/fex_jit_log_queue.h"
static int fex_jitlog_sync;
static void fex_jitlog_drain(void)
{
    char line[FEX_JITLOG_BYTES];
    for (unsigned i = 0; i < FEX_JITLOG_SLOTS && fex_jitlog_pop(line); ++i) {
        log_line("%s", line);
        __atomic_add_fetch(&fex_jitlog.written, 1, __ATOMIC_RELAXED);
    }
}
static void fex_jitlog_report(void)
{
    log_line("[FEX3-JITLOG] queued=%llu written=%llu dropped=%llu; cumulative statistics only",
             (unsigned long long)__atomic_load_n(&fex_jitlog.queued, __ATOMIC_RELAXED),
             (unsigned long long)__atomic_load_n(&fex_jitlog.written, __ATOMIC_RELAXED),
             (unsigned long long)__atomic_load_n(&fex_jitlog.dropped, __ATOMIC_RELAXED));
}
/* LGPL-2.1-or-later. Bounded records, no file I/O or thread pausing on Present.
 * CPU tick deltas concern only the presenting thread, not a whole core. */
int wine_nx_fex_memory_budget_enabled = 0;
static int fex_gap_probe_enabled = 1;
struct fex_gap_sample {
    uint64_t tick, wall_us, cpu_us, pipeline_us[4];
    unsigned handle, cpu_valid;
};
static struct {
    pthread_mutex_t mutex;
    unsigned count;
    struct fex_gap_sample rows[32];
    uint64_t dropped;
} fex_gaps = {.mutex = PTHREAD_MUTEX_INITIALIZER};
static __thread uint64_t fex_gap_pipeline_us[4];

static void fex_gap_pipeline_note(unsigned stage, uint64_t elapsed_us)
{
    if (fex_gap_probe_enabled && stage < 4) fex_gap_pipeline_us[stage] += elapsed_us;
}

static void fex_gap_present(uint64_t queue, uint64_t swapchain, int valid)
{
    static __thread uint64_t previous_wall, previous_cpu, previous_queue, previous_swapchain;
    static __thread unsigned previous_valid;
    uint64_t cpu = 0, now;
    unsigned cpu_valid;
    struct fex_gap_sample sample = {0};
    if (!fex_gap_probe_enabled) return;
    if (!valid) {
        previous_wall = previous_valid = 0;
        memset(fex_gap_pipeline_us, 0, sizeof(fex_gap_pipeline_us));
        return;
    }
    fex_short_present_map();
    /* Existing profiler uses the same kernel counter, in system-tick units. */
    cpu_valid = R_SUCCEEDED(svcGetInfo(&cpu, InfoType_ThreadTickCount, threadGetCurHandle(), UINT64_MAX));
    now = armGetSystemTick();
    if (previous_wall && now >= previous_wall && queue == previous_queue && swapchain == previous_swapchain) {
        sample.wall_us = armTicksToNs(now - previous_wall) / 1000;
        if (sample.wall_us > 50000) {
            sample.tick = now;
            sample.handle = threadGetCurHandle();
            sample.cpu_valid = cpu_valid && previous_valid && cpu >= previous_cpu;
            if (sample.cpu_valid) sample.cpu_us = armTicksToNs(cpu - previous_cpu) / 1000;
            if (sample.cpu_us > sample.wall_us + 1000) sample.cpu_valid = 0;
            memcpy(sample.pipeline_us, fex_gap_pipeline_us, sizeof(sample.pipeline_us));
            if (pthread_mutex_trylock(&fex_gaps.mutex)) {
                __atomic_add_fetch(&fex_gaps.dropped, 1, __ATOMIC_RELAXED);
            } else {
                if (fex_gaps.count < 32) fex_gaps.rows[fex_gaps.count++] = sample;
                else __atomic_add_fetch(&fex_gaps.dropped, 1, __ATOMIC_RELAXED);
                pthread_mutex_unlock(&fex_gaps.mutex);
            }
        }
    }
    previous_wall = now; previous_cpu = cpu; previous_valid = cpu_valid;
    previous_queue = queue; previous_swapchain = swapchain;
    memset(fex_gap_pipeline_us, 0, sizeof(fex_gap_pipeline_us));
}

static void fex_gap_report(void)
{
    struct fex_gap_sample rows[32];
    unsigned count;
    uint64_t dropped;
    if (!fex_gap_probe_enabled || pthread_mutex_trylock(&fex_gaps.mutex)) return;
    count = fex_gaps.count;
    memcpy(rows, fex_gaps.rows, count * sizeof(*rows));
    fex_gaps.count = 0;
    pthread_mutex_unlock(&fex_gaps.mutex);
    dropped = __atomic_exchange_n(&fex_gaps.dropped, 0, __ATOMIC_RELAXED);
    for (unsigned i = 0; i < count; ++i) {
        const struct fex_gap_sample *s = &rows[i];
        log_line("[FEX3-GAP] tick=%llu handle=%u end_gap_us=%llu cpu_valid=%u thread_cpu_us=%llu acquire_us=%llu submit_us=%llu fence_us=%llu semaphore_us=%llu",
                 (unsigned long long)s->tick, s->handle, (unsigned long long)s->wall_us,
                 s->cpu_valid, (unsigned long long)s->cpu_us,
                 (unsigned long long)s->pipeline_us[0], (unsigned long long)s->pipeline_us[1],
                 (unsigned long long)s->pipeline_us[2], (unsigned long long)s->pipeline_us[3]);
    }
    if (count || dropped) log_line("[FEX3-GAP] recorded=%u dropped=%llu; present-thread only, intervals end after Present, waits include scheduling",
                                  count, (unsigned long long)dropped);
}

static struct fex_frame_hist fex_frame_stats[4];
static uint64_t fex_frame_ok, fex_frame_errors, fex_frame_bursts, fex_frame_last;

uint64_t wine_nx_fex_frame_tick(void)
{
    return armGetSystemTick();
}

void wine_nx_fex_frame_note(uint64_t queue, uint64_t swapchain, uint64_t begin,
                           uint64_t lock_begin, uint64_t host_begin,
                           uint64_t host_end, int result)
{
    static __thread uint64_t last_queue, last_swapchain, last_begin, last_gap_us;
    uint64_t end = armGetSystemTick();
    uint64_t gap_us = 0;
    int ordered = end >= begin && (!host_begin ||
                  (lock_begin >= begin && host_begin >= lock_begin &&
                   host_end >= host_begin && end >= host_end));
    if (result < 0 || !swapchain || !ordered) {
        __atomic_add_fetch(&fex_frame_errors, 1, __ATOMIC_RELAXED);
        last_begin = last_gap_us = 0;
        fex_gap_present(queue, swapchain, 0);
        return;
    }
    if (last_begin && begin >= last_begin && queue == last_queue && swapchain == last_swapchain) {
        gap_us = armTicksToNs(begin - last_begin) / 1000;
        fex_frame_add(&fex_frame_stats[0], gap_us);
        if (last_gap_us >= 50000 && gap_us < 8000)
            __atomic_add_fetch(&fex_frame_bursts, 1, __ATOMIC_RELAXED);
    }
    fex_frame_add(&fex_frame_stats[1], armTicksToNs(end - begin) / 1000);
    if (host_begin) {
        fex_frame_add(&fex_frame_stats[2], armTicksToNs(host_begin - lock_begin) / 1000);
        fex_frame_add(&fex_frame_stats[3], armTicksToNs(host_end - host_begin) / 1000);
    }
    last_queue = queue;
    last_swapchain = swapchain;
    last_begin = begin;
    last_gap_us = gap_us;
    __atomic_add_fetch(&fex_frame_ok, 1, __ATOMIC_RELAXED);
    __atomic_store_n(&fex_frame_last, end, __ATOMIC_RELAXED);
    fex_gap_present(queue, swapchain, 1);
    fx_record_first_present();
}

/* Called only by log_flusher, every ~10s throughout the run. Formatting and
 * SD writes never run inside vkQueuePresentKHR. No thread sampling/pausing. */
static void fex_frame_report(void)
{
    fx_history_flush();
    static struct fex_frame_hist previous[4];
    static uint64_t start, last_report, last_ok, last_errors, last_bursts;
    static const char *names[4] = {"entry_gap", "native_total", "present_lock", "driver_call"};
    uint64_t now = armGetSystemTick();
    uint64_t ok = __atomic_load_n(&fex_frame_ok, __ATOMIC_RELAXED);
    uint64_t errors = __atomic_load_n(&fex_frame_errors, __ATOMIC_RELAXED);
    uint64_t bursts = __atomic_load_n(&fex_frame_bursts, __ATOMIC_RELAXED);
    uint64_t last = __atomic_load_n(&fex_frame_last, __ATOMIC_RELAXED);
    unsigned i;
    if (!start) start = now;
    log_line("[FEX3-PACE] elapsed_ms=%llu window_ms=%llu ok=%llu errors=%llu gap50_then_lt8=%llu age_ms=%llu",
             (unsigned long long)(armTicksToNs(now - start) / 1000000),
             (unsigned long long)(last_report ? armTicksToNs(now - last_report) / 1000000 : 0),
             (unsigned long long)(ok - last_ok), (unsigned long long)(errors - last_errors),
             (unsigned long long)(bursts - last_bursts),
             (unsigned long long)(last && now >= last ? armTicksToNs(now - last) / 1000000 : 0));
    last_report = now; last_ok = ok; last_errors = errors; last_bursts = bursts;
    for (i = 0; i < 4; ++i) {
        struct fex_frame_hist d = fex_frame_delta(&fex_frame_stats[i], &previous[i]);
        uint64_t n = 0;
        unsigned b;
        for (b = 0; b < FEX_FRAME_BINS; ++b) n += d.bins[b];
        log_line("[FEX3-PACE] %s n=%llu avg_us=%llu peak_since_launch_us=%llu bins=%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu",
                 names[i], (unsigned long long)n, (unsigned long long)(n ? d.sum_us / n : 0),
                 (unsigned long long)d.peak_us,
                 (unsigned long long)d.bins[0], (unsigned long long)d.bins[1],
                 (unsigned long long)d.bins[2], (unsigned long long)d.bins[3],
                 (unsigned long long)d.bins[4], (unsigned long long)d.bins[5],
                 (unsigned long long)d.bins[6], (unsigned long long)d.bins[7],
                 (unsigned long long)d.bins[8]);
    }
}

/* LGPL-2.1-or-later. Passive CPU wall-time measurements, not GPU timestamps.
 * Called after existing driver calls or USD clock updates. No allocation,
 * sleeping, guest-clock writes, or logging on these paths. */
#define FEX_PIPE_STAGES 5
static struct fex_frame_hist fex_pipeline_stats[FEX_PIPE_STAGES];
static uint64_t fex_pipeline_timeouts[FEX_PIPE_STAGES], fex_pipeline_errors[FEX_PIPE_STAGES];
static uint64_t fex_pipeline_invalid;

void wine_nx_fex_pipeline_note(unsigned stage, uint64_t begin, int result)
{
    uint64_t end = armGetSystemTick();
    if (stage >= FEX_PIPE_STAGES - 1 || end < begin) {
        __atomic_add_fetch(&fex_pipeline_invalid, 1, __ATOMIC_RELAXED);
        return;
    }
    fex_frame_add(&fex_pipeline_stats[stage], armTicksToNs(end - begin) / 1000);
    fex_gap_pipeline_note(stage, armTicksToNs(end - begin) / 1000);
    wine_nx_fex_short_stage(stage, begin, end, 0, result);
    /* VK_TIMEOUT=2. A failed/timeout call still consumed wall time. */
    if (result == 2) __atomic_add_fetch(&fex_pipeline_timeouts[stage], 1, __ATOMIC_RELAXED);
    if (result < 0) __atomic_add_fetch(&fex_pipeline_errors[stage], 1, __ATOMIC_RELAXED);
}

void wine_nx_fex_shared_clock_note(uint64_t interrupt_time)
{
    /* One producer: usd_clock_thread (plus its synchronous initialization).
     * This is the existing, unscaled 100-ns InterruptTime value. */
    static uint64_t previous;
    if (previous && interrupt_time >= previous)
        fex_frame_add(&fex_pipeline_stats[4], (interrupt_time - previous) / 10);
    else if (previous)
        __atomic_add_fetch(&fex_pipeline_invalid, 1, __ATOMIC_RELAXED);
    previous = interrupt_time;
}

static void fex_pipeline_report(void)
{
    static struct fex_frame_hist previous[FEX_PIPE_STAGES];
    static uint64_t timeouts[FEX_PIPE_STAGES], errors[FEX_PIPE_STAGES];
    static const char *names[FEX_PIPE_STAGES] = {
        "acquire_driver", "submit_driver", "fence_wait", "semaphore_wait", "shared_clock_gap"
    };
    unsigned i, b;
    for (i = 0; i < FEX_PIPE_STAGES; ++i) {
        struct fex_frame_hist d = fex_frame_delta(&fex_pipeline_stats[i], &previous[i]);
        uint64_t t = __atomic_load_n(&fex_pipeline_timeouts[i], __ATOMIC_RELAXED);
        uint64_t e = __atomic_load_n(&fex_pipeline_errors[i], __ATOMIC_RELAXED), n = 0;
        for (b = 0; b < FEX_FRAME_BINS; ++b) n += d.bins[b];
        log_line("[FEX3-PIPE] %s n=%llu avg_us=%llu peak_since_launch_us=%llu timeout=%llu errors=%llu bins=%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu",
                 names[i], (unsigned long long)n, (unsigned long long)(n ? d.sum_us / n : 0),
                 (unsigned long long)d.peak_us, (unsigned long long)(t - timeouts[i]),
                 (unsigned long long)(e - errors[i]),
                 (unsigned long long)d.bins[0], (unsigned long long)d.bins[1],
                 (unsigned long long)d.bins[2], (unsigned long long)d.bins[3],
                 (unsigned long long)d.bins[4], (unsigned long long)d.bins[5],
                 (unsigned long long)d.bins[6], (unsigned long long)d.bins[7],
                 (unsigned long long)d.bins[8]);
        timeouts[i] = t; errors[i] = e;
    }
    log_line("[FEX3-PIPE] invalid_since_launch=%llu; wait times include parking/scheduling, not GPU execution",
             (unsigned long long)__atomic_load_n(&fex_pipeline_invalid, __ATOMIC_RELAXED));
}

/* LGPL-2.1-or-later. Bounded synchronization diagnostics; no hot-path I/O. */
/* Device regression in sync-pacing: keep selective routing opt-in only. */
int wine_nx_fex_targeted_wake = 0;
extern void wine_nx_fex_sync_snapshot(uint64_t out[7]);
#define FEX_DELAY_ROWS 64
struct fex_delay_row {
    unsigned tid;
    uint64_t yields, yield_us, sleeps, requested_us, actual_us, excess_us;
    uint64_t excess_peak_us, late20, other;
};
static struct fex_delay_row fex_delay_rows[FEX_DELAY_ROWS];
static uint64_t fex_delay_overflow;

static void fex_delay_note_elapsed(unsigned tid, int alertable, int has_timeout,
                                   int64_t timeout, uint64_t elapsed, int status)
{
    struct fex_delay_row *r = NULL;
    unsigned i;
    /* IDs stay stable for a connection. Open addressing bounds the observer
     * even if a future game creates more sleeping threads than fit here. */
    if (!tid) return;
    for (i = 0; i < FEX_DELAY_ROWS; ++i) {
        struct fex_delay_row *p = &fex_delay_rows[((tid >> 2) + i) % FEX_DELAY_ROWS];
        unsigned key = __atomic_load_n(&p->tid, __ATOMIC_RELAXED);
        if (key == tid || (!key && __atomic_compare_exchange_n(&p->tid, &key, tid, 0,
                                                              __ATOMIC_RELAXED, __ATOMIC_RELAXED))) {
            r = p; break;
        }
    }
    if (!r) { __atomic_add_fetch(&fex_delay_overflow, 1, __ATOMIC_RELAXED); return; }
    if (!alertable && has_timeout && !timeout) {
        __atomic_add_fetch(&r->yields, 1, __ATOMIC_RELAXED);
        __atomic_add_fetch(&r->yield_us, elapsed, __ATOMIC_RELAXED);
    } else if (!alertable && has_timeout && timeout < 0 && !status) {
        uint64_t requested = (0ULL - (uint64_t)timeout) / 10;
        uint64_t excess = elapsed > requested ? elapsed - requested : 0;
        uint64_t peak = __atomic_load_n(&r->excess_peak_us, __ATOMIC_RELAXED);
        __atomic_add_fetch(&r->sleeps, 1, __ATOMIC_RELAXED);
        __atomic_add_fetch(&r->requested_us, requested, __ATOMIC_RELAXED);
        __atomic_add_fetch(&r->actual_us, elapsed, __ATOMIC_RELAXED);
        __atomic_add_fetch(&r->excess_us, excess, __ATOMIC_RELAXED);
        if (excess >= 20000) __atomic_add_fetch(&r->late20, 1, __ATOMIC_RELAXED);
        while (excess > peak && !__atomic_compare_exchange_n(&r->excess_peak_us, &peak, excess, 1,
                                                            __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {}
    } else __atomic_add_fetch(&r->other, 1, __ATOMIC_RELAXED);
}

void wine_nx_fex_delay_note(unsigned tid, int alertable, int has_timeout,
                          int64_t timeout, uint64_t begin, int status)
{
    uint64_t elapsed = armTicksToNs(armGetSystemTick() - begin) / 1000;
    fex_delay_note_elapsed(tid, alertable, has_timeout, timeout, elapsed, status);
}

void wine_nx_fex_delay_zero_note(unsigned tid, uint64_t elapsed_us)
{
    fex_delay_note_elapsed(tid, 0, 1, 0, elapsed_us, 0);
}

static void fex_sync_report(void)
{
    static uint64_t previous[7], previous_overflow;
    static struct fex_delay_row prev[FEX_DELAY_ROWS];
    uint64_t now[7], d[7], overflow;
    unsigned i;
    wine_nx_fex_sync_snapshot(now);
    for (i = 0; i < 7; ++i) { d[i] = now[i] - previous[i]; previous[i] = now[i]; }
    log_line("[FEX3-SYNC] targeted=%llu notices=%llu broad=%llu candidates=%llu notified=%llu filtered=%llu sleeps=%llu",
             (unsigned long long)now[0], (unsigned long long)d[1], (unsigned long long)d[2],
             (unsigned long long)d[3], (unsigned long long)d[4], (unsigned long long)d[5], (unsigned long long)d[6]);
    for (i = 0; i < FEX_DELAY_ROWS; ++i) {
        struct fex_delay_row *r = &fex_delay_rows[i], cur, delta;
        cur.tid = __atomic_load_n(&r->tid, __ATOMIC_RELAXED);
        if (!cur.tid) continue;
#define FEX_DELAY_COPY(field) cur.field = __atomic_load_n(&r->field, __ATOMIC_RELAXED); \
        delta.field = cur.field - prev[i].field
        FEX_DELAY_COPY(yields); FEX_DELAY_COPY(yield_us); FEX_DELAY_COPY(sleeps);
        FEX_DELAY_COPY(requested_us); FEX_DELAY_COPY(actual_us); FEX_DELAY_COPY(excess_us);
        FEX_DELAY_COPY(late20); FEX_DELAY_COPY(other);
#undef FEX_DELAY_COPY
        cur.excess_peak_us = __atomic_load_n(&r->excess_peak_us, __ATOMIC_RELAXED);
        prev[i] = cur;
        if (!delta.yields && !delta.sleeps && !delta.other) continue;
        log_line("[FEX3-DELAY] tid=%u yields=%llu yield_us=%llu sleeps=%llu requested_us=%llu actual_us=%llu excess_us=%llu excess_peak_us=%llu late20=%llu other=%llu",
                 cur.tid, (unsigned long long)delta.yields, (unsigned long long)delta.yield_us,
                 (unsigned long long)delta.sleeps, (unsigned long long)delta.requested_us,
                 (unsigned long long)delta.actual_us, (unsigned long long)delta.excess_us,
                 (unsigned long long)cur.excess_peak_us, (unsigned long long)delta.late20,
                 (unsigned long long)delta.other);
    }
    overflow = __atomic_load_n(&fex_delay_overflow, __ATOMIC_RELAXED);
    if (overflow != previous_overflow) log_line("[FEX3-DELAY] overflow=%llu", (unsigned long long)(overflow - previous_overflow));
    previous_overflow = overflow;
}

extern void wine_nx_fex_resume_report(void);

/* LGPL-2.1-or-later. Read-only snapshots of the supported PES13 image.
 * Addresses are not used until three code signatures match. The reader must
 * validate VM permissions and hold the VM lock while copying; no raw guest
 * pointer dereferences, writes, executable hooks or thread suspension here. */
#ifndef PES13_FEX_GAME_TIMING_H
#define PES13_FEX_GAME_TIMING_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>

typedef int (*fex_game_reader)(uint32_t, void *, size_t);
struct fex_game_timing {
    uint32_t object_address, object[17], display[11], pacer[56];
    uint16_t settings;
};

static uint64_t fex_game_u64(const uint32_t *p)
{
    return (uint64_t)p[0] | (uint64_t)p[1] << 32;
}

/* Check every snapshot: do not retain a validated pointer across guest frees
 * or resets. These reads do not constitute a coherent multi-thread snapshot. */
static int fex_game_snapshot(fex_game_reader read, struct fex_game_timing *out)
{
    static const struct { uint32_t address; unsigned char bytes[16]; } signatures[] = {
        {0x01119a60, {0x55,0x8b,0xec,0x83,0xe4,0xf8,0x83,0xec,0x38,0xa1,0x40,0x41,0x5b,0x01,0x33,0xc4}},
        {0x01118170, {0x6a,0xff,0x68,0x4b,0xc9,0x33,0x01,0x64,0xa1,0x00,0x00,0x00,0x00,0x50,0x53,0x55}},
        {0x0113ee10, {0x51,0xd9,0xee,0xd8,0x1d,0xc8,0xe5,0x8a,0x01,0xdf,0xe0,0xf6,0xc4,0x41,0x7a,0x07}},
    };
    struct fex_game_timing s = {0};
    unsigned char code[16];
    uint32_t after = 0;
    unsigned i;
    for (i = 0; i < sizeof(signatures) / sizeof(signatures[0]); ++i) {
        if (!read(signatures[i].address, code, sizeof(code))) return 0;
        if (memcmp(code, signatures[i].bytes, sizeof(code))) return -1;
    }
    if (!read(0x019bd154, &s.object_address, sizeof(s.object_address))) return 0;
    if (s.object_address < 0x10000 || (s.object_address & 3) ||
        s.object_address > UINT32_MAX - sizeof(s.object)) return 0;
    if (!read(s.object_address, s.object, sizeof(s.object))) return 0;
    if (s.object[0] != 0x01503540) return -2;
    if (!read(0x018ae358, s.display, sizeof(s.display)) ||
        !read(0x018ae4f8, s.pacer, sizeof(s.pacer)) ||
        !read(0x019bc826, &s.settings, sizeof(s.settings)) ||
        !read(0x019bd154, &after, sizeof(after))) return 0;
    if (after != s.object_address) return -3;
    *out = s;
    return 1;
}

/* Timestamps written by the game's own QPC -> microseconds conversion.
 * This is a last-frame timestamp, NOT a fresh QPC read or a simulation tick.
 * Readiness and bounds checks prevent interpreting uninitialized ring data. */
static uint64_t fex_game_ring_time(const struct fex_game_timing *s)
{
    uint32_t last = s->pacer[0x84 / 4], count = s->pacer[0x88 / 4];
    if (last >= 16 || !count || count > 16) return 0;
    return fex_game_u64(s->pacer + last * 2);
}

static uint64_t fex_game_ring_gap(const struct fex_game_timing *s)
{
    uint32_t last = s->pacer[0x84 / 4], count = s->pacer[0x88 / 4];
    uint64_t sum = 0;
    unsigned i;
    if (last >= 16 || count < 2 || count > 16) return 0;
    for (i = 0; i < count - 1; ++i) {
        uint64_t a = fex_game_u64(s->pacer + ((last - i) & 15) * 2);
        uint64_t b = fex_game_u64(s->pacer + ((last - i - 1) & 15) * 2);
        if (!b || a < b || a - b > 1000000) return 0;
        sum += a - b;
    }
    return sum / (count - 1);
}
#endif

/* Included in runtime.c before log_flusher. One reader, every five seconds.
 * No timer scaling, frame caps, game-data writes, or thread suspension. */
static int fex_game_timing_enabled;
extern int wine_nx_fex_timing_read(uint32_t address, void *out, size_t size);

static void fex_game_timing_report(void)
{
    static uint64_t previous_tick, previous_ring, previous_fixed;
    static uint32_t previous_object;
    static int previous_status = -99;
    struct fex_game_timing s;
    uint64_t begin, now, ring, fixed, host_us, ring_delta = 0, fixed_delta = 0;
    int status;
    if (!fex_game_timing_enabled) return;
    begin = armGetSystemTick();
    status = fex_game_snapshot(wine_nx_fex_timing_read, &s);
    now = armGetSystemTick();
    if (status != 1) {
        if (status != previous_status)
            log_line("[FEX3-GAME] snapshot=%d (0=unmapped,-1=unknown-image,-2=object,-3=changed); read-only", status);
        previous_tick = previous_ring = previous_fixed = 0;
        previous_status = status;
        return;
    }
    previous_status = status;
    ring = fex_game_ring_time(&s);
    fixed = fex_game_u64(s.pacer + 0xd8 / 4);
    host_us = previous_tick && now >= previous_tick ? armTicksToNs(now - previous_tick) / 1000 : 0;
    if (previous_object == s.object_address && host_us) {
        if (previous_ring && ring >= previous_ring) ring_delta = ring - previous_ring;
        if (previous_fixed && fixed >= previous_fixed) fixed_delta = fixed - previous_fixed;
    }
    log_line("[FEX3-GAME] object=%08x flags=%04x vsync=%u settings_skip=%u object_skip=%u refresh_index=%u mode=%u state=%u interval=%d scale_bits=%08x read_us=%llu",
             s.object_address, s.settings, s.settings & 1, (s.settings >> 1) & 1,
             s.object[5] & 255, s.object[1], s.object[6], s.object[7],
             (int32_t)s.object[4], s.object[8],
             (unsigned long long)(armTicksToNs(now - begin) / 1000));
    log_line("[FEX3-GCLOCK] host_delta_us=%llu ring_us=%llu ring_delta_us=%llu fixed_us=%llu fixed_delta_us=%llu ring_gap_us=%llu count=%u; last-frame timestamps, not simulation rate",
             (unsigned long long)host_us, (unsigned long long)ring, (unsigned long long)ring_delta,
             (unsigned long long)fixed, (unsigned long long)fixed_delta,
             (unsigned long long)fex_game_ring_gap(&s), s.pacer[0x88 / 4]);
    log_line("[FEX3-PACER] refresh=%u interval=%u flags=%08x fixed_hz_bits=%08x quantum_us=%u pattern_index=%u table_index=%u accumulated=%u last_step=%u display_hz=%u display_interval=%u display_rate_bits=%08x display_fixed_bits=%08x",
             s.pacer[0x90 / 4], s.pacer[0x8c / 4], s.pacer[0x94 / 4], s.pacer[0xd0 / 4],
             s.pacer[0xa0 / 4], s.pacer[0xa8 / 4], s.pacer[0xac / 4],
             s.pacer[0xb0 / 4], s.pacer[0xb4 / 4] & 255,
             s.display[2], s.display[3], s.display[4], s.display[5]);
    previous_tick = now; previous_ring = ring; previous_fixed = fixed;
    previous_object = s.object_address;
}

/* FEX3 event diagnostic: one reader on existing log thread, no guest writes.
 * At one-second cadence, bracket video-visible kickoff and replay transitions.
 * Raw object/scale are not scene labels or proven simulation progress. */
static void fex_event_report(unsigned elapsed_s)
{
    static unsigned previous_presents;
    struct fex_game_timing s;
    uint64_t begin = armGetSystemTick();
    int status = fex_game_snapshot(wine_nx_fex_timing_read, &s);
    extern unsigned int wine_nx_vk_presents __attribute__((weak));
    unsigned presents = &wine_nx_vk_presents ?
        __atomic_load_n(&wine_nx_vk_presents, __ATOMIC_RELAXED) : 0;
    unsigned present_delta = presents - previous_presents;
    if (status != 1)
        log_line("[FEX3-EVENT] elapsed_s=%u snapshot=%d presents=%u present_delta=%u read_us=%llu",
                 elapsed_s, status, presents, present_delta,
                 (unsigned long long)(armTicksToNs(armGetSystemTick() - begin) / 1000));
    else
        log_line("[FEX3-EVENT] elapsed_s=%u object=%08x state=%u mode=%u scale_bits=%08x presents=%u present_delta=%u ring_count=%u read_us=%llu",
                 elapsed_s, s.object_address, s.object[7], s.object[6], s.object[8],
                 presents, present_delta, s.pacer[0x88 / 4],
                 (unsigned long long)(armTicksToNs(armGetSystemTick() - begin) / 1000));
    previous_presents = presents;
}

/* LGPL-2.1-or-later. CPU wall times, not GPU timestamps. No hot-path logging,
 * allocation, sleep, thread suspension, or changes to driver/cache results. */
static struct fex_frame_hist fex_warm_stats[3];
static uint64_t fex_warm_hits, fex_warm_misses, fex_warm_errors[2];
struct disk_cache;
extern void *__real_disk_cache_get(struct disk_cache *, const unsigned char *, size_t *);

void *__wrap_disk_cache_get(struct disk_cache *cache, const unsigned char *key, size_t *size)
{
    uint64_t begin = armGetSystemTick();
    void *result = __real_disk_cache_get(cache, key, size);
    fex_frame_add(&fex_warm_stats[2], armTicksToNs(armGetSystemTick() - begin) / 1000);
    if (result) __atomic_add_fetch(&fex_warm_hits, 1, __ATOMIC_RELAXED);
    else __atomic_add_fetch(&fex_warm_misses, 1, __ATOMIC_RELAXED);
    return result;
}

void wine_nx_fex_compile_note(unsigned stage, uint64_t begin, int result)
{
    uint64_t end = armGetSystemTick();
    if (stage >= 2 || end < begin) return;
    fex_frame_add(&fex_warm_stats[stage], armTicksToNs(end - begin) / 1000);
    if (result < 0) __atomic_add_fetch(&fex_warm_errors[stage], 1, __ATOMIC_RELAXED);
}

/* Existing log thread, once per ten-second frame report. Completed calls
 * may overlap on different threads, so summed time is not a frame budget. */
static void fex_warm_report(void)
{
    static struct fex_frame_hist previous[3];
    static uint64_t old_hits, old_misses, old_deferred, old_errors[2];
    static const char *const names[] = {"graphics_pipeline", "compute_pipeline", "driver_cache_get"};
    unsigned i, b;
    uint64_t hits = __atomic_load_n(&fex_warm_hits, __ATOMIC_RELAXED);
    uint64_t misses = __atomic_load_n(&fex_warm_misses, __ATOMIC_RELAXED);
    uint64_t deferred = __atomic_load_n(&fex_warm_deferred, __ATOMIC_RELAXED);
    for (i = 0; i < 3; ++i) {
        struct fex_frame_hist d = fex_frame_delta(&fex_warm_stats[i], &previous[i]);
        uint64_t n = 0, slow50 = 0;
        uint64_t errors = i < 2 ? __atomic_load_n(&fex_warm_errors[i], __ATOMIC_RELAXED) : 0;
        for (b = 0; b < FEX_FRAME_BINS; ++b) n += d.bins[b];
        for (b = 5; b < FEX_FRAME_BINS; ++b) slow50 += d.bins[b];
        log_line("[FEX3-WARM] %s n=%llu total_us=%llu avg_us=%llu peak_since_launch_us=%llu over50ms=%llu errors=%llu",
                 names[i], (unsigned long long)n, (unsigned long long)d.sum_us,
                 (unsigned long long)(n ? d.sum_us / n : 0), (unsigned long long)d.peak_us,
                 (unsigned long long)slow50,
                 (unsigned long long)(i < 2 ? errors - old_errors[i] : 0));
        if (i < 2) old_errors[i] = errors;
    }
    log_line("[FEX3-WARM] driver_cache_hits=%llu misses=%llu routine_flushes_deferred=%llu; CPU wall time, cache hits can include this run",
             (unsigned long long)(hits - old_hits), (unsigned long long)(misses - old_misses),
             (unsigned long long)(deferred - old_deferred));
    old_hits = hits; old_misses = misses; old_deferred = deferred;
}

/* LGPL-2.1-or-later. Observe native memory-properties queries, including
 * VK_EXT_memory_budget. No allocation, file I/O, or blocking producer lock.
 * This does not cache budgets or alter driver results. */
struct fex_memory_sample {
    uint64_t begin, end, wall_us, cpu_us;
    unsigned handle, cpu_valid;
};
struct fex_memory_batch {
    uint64_t calls, wall_us, cpu_us, cpu_valid_calls, peak_us;
    unsigned count;
    struct fex_memory_sample rows[32];
};
static pthread_mutex_t fex_memory_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct fex_memory_batch fex_memory_batch;
static uint64_t fex_memory_dropped;

uint64_t wine_nx_fex_memory_begin(uint64_t *cpu)
{
    *cpu = UINT64_MAX;
    if (!fex_gap_probe_enabled) return 0;
    if (R_FAILED(svcGetInfo(cpu, InfoType_ThreadTickCount, threadGetCurHandle(), UINT64_MAX)))
        *cpu = UINT64_MAX;
    return armGetSystemTick();
}

void wine_nx_fex_memory_end(uint64_t begin, uint64_t cpu_begin)
{
    struct fex_memory_sample s = {0};
    uint64_t cpu = 0;
    if (!begin) return;
    s.end = armGetSystemTick();
    s.begin = begin;
    s.handle = threadGetCurHandle();
    s.cpu_valid = R_SUCCEEDED(svcGetInfo(&cpu, InfoType_ThreadTickCount, s.handle, UINT64_MAX))
                  && cpu_begin != UINT64_MAX && cpu >= cpu_begin;
    if (s.end < begin) return;
    s.wall_us = armTicksToNs(s.end - begin) / 1000;
    if (s.cpu_valid) s.cpu_us = armTicksToNs(cpu - cpu_begin) / 1000;
    if (s.cpu_us > s.wall_us + 1000) s.cpu_valid = 0;
    if (pthread_mutex_trylock(&fex_memory_mutex)) {
        __atomic_add_fetch(&fex_memory_dropped, 1, __ATOMIC_RELAXED);
        return;
    }
    fex_memory_batch.calls++;
    fex_memory_batch.wall_us += s.wall_us;
    if (s.wall_us > fex_memory_batch.peak_us) fex_memory_batch.peak_us = s.wall_us;
    if (s.cpu_valid) {
        fex_memory_batch.cpu_valid_calls++;
        fex_memory_batch.cpu_us += s.cpu_us;
    }
    if (s.wall_us >= 1000) {
        if (fex_memory_batch.count < 32) fex_memory_batch.rows[fex_memory_batch.count++] = s;
        else __atomic_add_fetch(&fex_memory_dropped, 1, __ATOMIC_RELAXED);
    }
    pthread_mutex_unlock(&fex_memory_mutex);
}

static void fex_memory_report(void)
{
    struct fex_memory_batch b;
    uint64_t dropped;
    if (!fex_gap_probe_enabled || pthread_mutex_trylock(&fex_memory_mutex)) return;
    b = fex_memory_batch;
    memset(&fex_memory_batch, 0, sizeof(fex_memory_batch));
    pthread_mutex_unlock(&fex_memory_mutex);
    dropped = __atomic_exchange_n(&fex_memory_dropped, 0, __ATOMIC_RELAXED);
    if (b.calls || dropped)
        log_line("[FEX3-MEMQUERY] calls=%llu wall_us=%llu cpu_us=%llu cpu_valid_calls=%llu peak_us=%llu recorded=%u dropped=%llu",
                 (unsigned long long)b.calls, (unsigned long long)b.wall_us,
                 (unsigned long long)b.cpu_us, (unsigned long long)b.cpu_valid_calls,
                 (unsigned long long)b.peak_us, b.count, (unsigned long long)dropped);
    for (unsigned i = 0; i < b.count; ++i) {
        const struct fex_memory_sample *s = &b.rows[i];
        log_line("[FEX3-MEMQUERY] begin_tick=%llu end_tick=%llu handle=%u wall_us=%llu cpu_valid=%u thread_cpu_us=%llu",
                 (unsigned long long)s->begin, (unsigned long long)s->end, s->handle,
                 (unsigned long long)s->wall_us, s->cpu_valid, (unsigned long long)s->cpu_us);
    }
}

/* Registry persistence and CPU balancing also lived in the logger.
 * Keep their cadence, without diagnostic sampling, queue draining or SD logs. */
void __attribute__((noinline)) fx_production_maintenance_tick(unsigned ticks)
{
    extern int horizon_registry_flush(void);
    if (ticks % 5 == 0) horizon_registry_flush();
    if (ticks % 10 == 0) wine_nx_thread_balance();
    runtime_alternate_clean();
}


static void *log_flusher( void *arg )
{
    unsigned ticks = 0;
    (void)arg;
    for (;;) {
        svcSleepThread(200000000LL);
        fx_production_maintenance_tick(++ticks);
        if(ticks%5==0)fx_debug_file_tick();

    }
    return NULL;
}

static void log_line( const char *fmt, ... )
{
    if(!wine_nx_launch_debug_active())return;
    int saved=errno;char line[768];va_list args;va_start(args,fmt);
    int n=vsnprintf(line,sizeof(line)-1,fmt,args);va_end(args);
    if(n>0){size_t len=(unsigned)n<sizeof(line)-1?(size_t)n:sizeof(line)-2;
        line[len++]='\n';wine_nx_launch_debug_write(line,len);}
    errno=saved;
}

void wine_nx_runtime_trace( const char *msg )
{
    fx_crash_failure_line(msg);
    fx_launch_debug_log("%s",msg?msg:"");
}

/* Per-operation traces (system calls, server requests, fonts, window painting)
 * are formatted and written to the SD card as they happen, which slows the
 * whole program down. Their call sites check this first; it is set from
 * sdmc:/switch/pes13-fex/verbose.txt containing 1. */
int wine_nx_runtime_verbose;
/* The sampling profiler's [PROF] lines (thread_profile.c): sdmc:/switch/pes13-fex/profile.txt
 * containing 1, which the launcher's X toggles like Y does verbose.txt. */
static int runtime_profile;
/* Set by d3d9=dxvk in the program's own settings (launcher_settings.h): its DLL
 * path looks in C:\dxvk before system32, so DXVK's d3d9.dll loads in place of Wine's. */
static int runtime_d3d9_dxvk;

/* libdrm_nouveau's switch for CPU-cacheable pinned GPU memory, cleared by
 * sdmc:/switch/pes13-fex/gl-uncached.txt containing 1. */
extern int wine_nx_nouveau_pin_cached __attribute__((weak));
/* Set by sdmc:/switch/pes13-fex/gl-noclean.txt containing 1: submissions skip the CPU
 * cache clean of pinned GPU buffers, to see whether the GPU needs it. */
extern int wine_nx_nouveau_skip_clean __attribute__((weak));

/* Whether the display driver registers its GPU, source and monitor with
 * win32u's device manager, which programs enumerate and wined3d insists on.
 * sdmc:/switch/pes13-fex/no-display-devices.txt containing 1 goes back to the
 * forced virtual screen, in case that walk of the registry misbehaves. */
int wine_nx_display_devices = 1;

/***********************************************************************
 * Framebuffer platform hooks used by the win32u Switch display driver
 * (dlls/win32u/winnx_drv.c).  The driver renders into ordinary DIB memory;
 * these present the dirty pixels to the libnx framebuffer.
 */
#define WINE_NX_FB_W 1280
#define WINE_NX_FB_H 720

/* The drawn cursor, guarded by wine_nx_fb_mutex. */
static struct pointer_cursor wine_nx_cursor =
    { .x = WINE_NX_FB_W / 2, .y = WINE_NX_FB_H / 2, .width = WINE_NX_FB_W, .height = WINE_NX_FB_H };
static int wine_nx_cursor_moved;
static int wine_nx_cursor_visible = 1;  /* 0 while the program hides the mouse cursor */
static int wine_nx_gl_window;  /* an OpenGL window surface owns the screen's NWindow */
/* Controller and touchscreen state, guarded by wine_nx_pointer_mutex. */
static pthread_mutex_t wine_nx_pointer_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct pointer_cursor wine_nx_pointer =
    { .x = WINE_NX_FB_W / 2, .y = WINE_NX_FB_H / 2, .width = WINE_NX_FB_W, .height = WINE_NX_FB_H };
static PadState wine_nx_pad;
static u64 wine_nx_pointer_tick;
static int wine_nx_pointer_ready;
/* What the polls saw since the last wine_nx_pointer_take(). */
static struct pointer_buttons wine_nx_pointer_buttons;
static int wine_nx_pointer_moved;
/* The position Wine last had, from a take or the program's SetCursorPos. */
static int wine_nx_pointer_sent_x = WINE_NX_FB_W / 2, wine_nx_pointer_sent_y = WINE_NX_FB_H / 2;

/* Take the screen from the text console and bring up a linear framebuffer. */
int wine_nx_fb_init(void)
{
    Result rc;
    if (fx_owned()) return -1;
    if (wine_nx_fb_ready) return 0;
    if (wine_nx_gl_window) return -1;  /* an OpenGL surface has the screen */
    log_line( "[NXFB] fb_init: taking screen from console" );
    if (wine_nx_console_active)
    {
        consoleExit( NULL );
        wine_nx_console_active = 0;
    }
    rc = framebufferCreate( &wine_nx_fb, nwindowGetDefault(),
                            WINE_NX_FB_W, WINE_NX_FB_H, PIXEL_FORMAT_RGBA_8888, 3 );
    if (R_FAILED( rc ))
    {
        log_line( "[NXFB] framebufferCreate FAILED rc=0x%x", rc );
        return -1;
    }
    framebufferMakeLinear( &wine_nx_fb );
    wine_nx_fb_ready = 1;
    log_line( "[NXFB] framebuffer ready %dx%d", WINE_NX_FB_W, WINE_NX_FB_H );
    return 0;
}

/* Acquire the back buffer for writing; returns linear RGBA8888 pixels. */
void *wine_nx_fb_lock( int *width, int *height, int *stride_px )
{
    if (fx_owned()) return NULL; /* suppress intermediate desktop/GDI windows */
    u32 stride = 0;
    void *bits = NULL;

    pthread_mutex_lock( &wine_nx_fb_mutex );
    if (!wine_nx_fb_ready && wine_nx_fb_init())
    {
        pthread_mutex_unlock( &wine_nx_fb_mutex );
        return NULL;
    }
    if (!wine_nx_fb_pending_bits)
    {
        wine_nx_fb_pending_bits = framebufferBegin( &wine_nx_fb, &stride );
        wine_nx_fb_pending_stride = (int)(stride / 4);
    }
    bits = wine_nx_fb_pending_bits;
    if (!bits)
    {
        pthread_mutex_unlock( &wine_nx_fb_mutex );
        return NULL;
    }
    wine_nx_fb_lock_depth++;
    if (width)     *width     = WINE_NX_FB_W;
    if (height)    *height    = WINE_NX_FB_H;
    if (stride_px) *stride_px = wine_nx_fb_pending_stride;
    return bits;
}

void wine_nx_fb_unlock(void)
{
    wine_nx_fb_pending_dirty = 1;
    if (wine_nx_fb_lock_depth > 0) wine_nx_fb_lock_depth--;
    pthread_mutex_unlock( &wine_nx_fb_mutex );
}

/* The OpenGL compositor (compositor.c) presents the screen, unless
 * sdmc:/switch/pes13-fex/framebuffer.txt containing 1 keeps the framebuffer. */
static int wine_nx_compositor_mode = 1;
extern const struct compositor_backend wine_nx_compositor_egl_backend;

/* Stop driving the text console, which shares the NWindow; for the compositor. */
void wine_nx_screen_leave_console(void)
{
    pthread_mutex_lock( &wine_nx_fb_mutex );
    if (wine_nx_console_active)
    {
        consoleExit( NULL );
        wine_nx_console_active = 0;
    }
    pthread_mutex_unlock( &wine_nx_fb_mutex );
}

/* Whether the compositor presents the screen, starting it on the first call.
 * The display driver asks before giving a window surface a layer, and an
 * OpenGL surface asks before it takes the screen, so the compositor never
 * starts, and never draws, while a program's OpenGL has the screen. */
int wine_nx_compositor_enabled(void)
{
    static int cursor_synced;
    int x, y, visible;

    if (fx_owned() || !wine_nx_compositor_mode) return 0;
    /* The console shares the NWindow. Leave it from this Wine thread, as the
     * framebuffer does, not from the presenter. */
    if (!wine_nx_compositor_running()) wine_nx_screen_leave_console();
    if (wine_nx_compositor_start( &wine_nx_compositor_egl_backend, WINE_NX_FB_W, WINE_NX_FB_H )) return 0;
    if (!__atomic_exchange_n( &cursor_synced, 1, __ATOMIC_ACQ_REL ))
    {
        pthread_mutex_lock( &wine_nx_fb_mutex );
        x = (int)wine_nx_cursor.x;
        y = (int)wine_nx_cursor.y;
        visible = wine_nx_cursor_visible;
        pthread_mutex_unlock( &wine_nx_fb_mutex );
        wine_nx_compositor_cursor( x, y, visible );
    }
    return 1;
}

/* An OpenGL window surface takes the screen. libnx's framebuffer and EGL cannot
 * both queue buffers to the default NWindow, so the framebuffer is closed, or
 * the compositor gives the screen up, while the surface exists; GDI keeps
 * drawing into window surfaces, shown again once the surface is gone. Returns
 * NULL while another surface has the screen or the framebuffer is being drawn. */
void *wine_nx_gl_acquire_window(void)
{
    if (!fx_handoff()) return NULL;
    int compositor = wine_nx_compositor_enabled();
    NWindow *window = NULL;

    pthread_mutex_lock( &wine_nx_fb_mutex );
    if (!wine_nx_gl_window && !wine_nx_fb_lock_depth)
    {
        if (compositor)
            ;  /* suspended below, without this lock, as it waits for the presenter */
        else if (wine_nx_fb_ready)
        {
            framebufferClose( &wine_nx_fb );
            wine_nx_fb_ready = 0;
            wine_nx_fb_pending_bits = NULL;
            wine_nx_fb_pending_stride = 0;
            wine_nx_fb_pending_dirty = 0;
        }
        else if (wine_nx_console_active)
        {
            consoleExit( NULL );
            wine_nx_console_active = 0;
        }
        window = nwindowGetDefault();
        wine_nx_gl_window = 1;
    }
    pthread_mutex_unlock( &wine_nx_fb_mutex );
    if (window && compositor) wine_nx_compositor_suspend();
    if (window) nwindowSetDimensions( window, WINE_NX_FB_W, WINE_NX_FB_H );
    log_line( "[NXGL] %s", window ? "screen handed to an OpenGL surface" : "screen busy; OpenGL surface refused" );
    return window;
}

/* The OpenGL surface is destroyed; the framebuffer or the compositor may take
 * the screen back. */
void wine_nx_gl_release_window(void)
{
    int compositor = wine_nx_compositor_running();

    pthread_mutex_lock( &wine_nx_fb_mutex );
    wine_nx_gl_window = 0;
    pthread_mutex_unlock( &wine_nx_fb_mutex );
    log_line( "[NXGL] screen returned to the %s", compositor ? "compositor" : "framebuffer" );
    if (compositor) wine_nx_compositor_resume();
}

/* Each present converts the whole screen, so frames that only move the
 * cursor are held to the display rate. */
#define WINE_NX_CURSOR_FRAME_NS 16666667ull

void wine_nx_fb_present(void)
{
    u64 now = armGetSystemTick();

    pthread_mutex_lock( &wine_nx_fb_mutex );
    if (wine_nx_fb_ready && !wine_nx_fb_lock_depth &&
        ((wine_nx_fb_pending_bits && wine_nx_fb_pending_dirty) ||
         (wine_nx_cursor_moved && armTicksToNs( now - wine_nx_fb_last_present ) >= WINE_NX_CURSOR_FRAME_NS)))
    {
        if (!wine_nx_fb_pending_bits)
        {
            u32 stride = 0;

            wine_nx_fb_pending_bits = framebufferBegin( &wine_nx_fb, &stride );
            wine_nx_fb_pending_stride = (int)(stride / 4);
        }
        if (wine_nx_fb_pending_bits)
        {
            if (wine_nx_cursor_visible)
                pointer_cursor_paint( &wine_nx_cursor, wine_nx_fb_pending_bits, wine_nx_fb_pending_stride, 1 );
            framebufferEnd( &wine_nx_fb );
            if (wine_nx_cursor_visible)
                pointer_cursor_paint( &wine_nx_cursor, wine_nx_fb_pending_bits, wine_nx_fb_pending_stride, 0 );
            wine_nx_fb_pending_bits = NULL;
            wine_nx_fb_pending_stride = 0;
            wine_nx_fb_pending_dirty = 0;
            wine_nx_cursor_moved = 0;
            wine_nx_fb_last_present = now;
            __atomic_add_fetch( &wine_nx_fb_frames, 1, __ATOMIC_RELAXED );
        }
    }
    pthread_mutex_unlock( &wine_nx_fb_mutex );
}

static void wine_nx_cursor_move( int x, int y )
{
    pthread_mutex_lock( &wine_nx_fb_mutex );
    if (x != (int)wine_nx_cursor.x || y != (int)wine_nx_cursor.y)
    {
        pointer_cursor_place( &wine_nx_cursor, x, y );
        if (wine_nx_cursor_visible) wine_nx_cursor_moved = 1;
    }
    x = (int)wine_nx_cursor.x;
    y = (int)wine_nx_cursor.y;
    int visible = wine_nx_cursor_visible;
    pthread_mutex_unlock( &wine_nx_fb_mutex );
    wine_nx_compositor_cursor( x, y, visible );
}

/* The program showed or hid the mouse cursor. Programs that draw their own,
 * like OpenTTD, hide it; the arrow must not be drawn over theirs. */
void wine_nx_cursor_show( int visible )
{
    pthread_mutex_lock( &wine_nx_fb_mutex );
    if (wine_nx_cursor_visible != !!visible)
    {
        wine_nx_cursor_visible = !!visible;
        wine_nx_cursor_moved = 1;  /* present the change */
    }
    int x = (int)wine_nx_cursor.x, y = (int)wine_nx_cursor.y;
    pthread_mutex_unlock( &wine_nx_fb_mutex );
    wine_nx_compositor_cursor( x, y, visible );
}

/* Buttons reported by wine_nx_pointer_poll(). */
#define WINE_NX_POINTER_LEFT  0x1
#define WINE_NX_POINTER_RIGHT 0x2

/* The console has no keyboard, so the controller stands in for one. These are
 * the controls that send keys, in the order of the bits in
 * wine_nx_pad_key_state. A and B are the mouse buttons unless given a key.
 * sdmc:/switch/pes13-fex/keys.txt overrides the virtual-key codes, one NAME=code
 * line each, and a program's own NAME.keys.txt next to it overrides those, so
 * a game that wants other keys needs no new build. */
enum
{
    WINE_NX_KEY_UP, WINE_NX_KEY_DOWN, WINE_NX_KEY_LEFT, WINE_NX_KEY_RIGHT,
    WINE_NX_KEY_X, WINE_NX_KEY_Y, WINE_NX_KEY_L, WINE_NX_KEY_R,
    WINE_NX_KEY_ZL, WINE_NX_KEY_ZR, WINE_NX_KEY_PLUS, WINE_NX_KEY_MINUS,
    WINE_NX_KEY_STICKL, WINE_NX_KEY_STICKR, WINE_NX_KEY_A, WINE_NX_KEY_B, WINE_NX_KEY_COUNT
};

static const char *const wine_nx_pad_key_names[WINE_NX_KEY_COUNT] =
{
    "UP", "DOWN", "LEFT", "RIGHT", "X", "Y", "L", "R",
    "ZL", "ZR", "PLUS", "MINUS", "STICKL", "STICKR", "A", "B"
};

/* PES defaults, with native XInput still taking priority when the game polls it. */
unsigned short wine_nx_pad_keys[WINE_NX_KEY_COUNT] = PES13_KEY_DEFAULTS;
int wine_nx_pes13_keyboard_only;
int wine_nx_pes13_gamepad_only;
static int pes13_controller_trace_enabled;
static pthread_mutex_t pes13_controller_trace_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct pes13_input_trace_state pes13_controller_trace_states[PES13_INPUT_TRACE_SOURCES];

/* Native input, XInput replies and delivered keyboard events each get a
 * separate fixed budget. No verbose tracing and no axis-per-frame logging. */
void wine_nx_pes13_input_trace(unsigned int source, uint64_t raw, unsigned int value, unsigned int mode)
{
    static const char *const names[] = { "pad", "xinput", "key" };
    struct pes13_input_trace_state *state;
    if (!pes13_controller_trace_enabled || source >= PES13_INPUT_TRACE_SOURCES) return;
    pthread_mutex_lock(&pes13_controller_trace_mutex);
    state = &pes13_controller_trace_states[source];
    if (pes13_input_trace_changed(state, raw, value, mode))
    {
        log_line("[PES13-INPUT] %s #%u raw=%04llx value=%08x mode=%u", names[source],
                 state->count, (unsigned long long)raw, value, mode);
        if (state->count == PES13_INPUT_TRACE_LIMIT)
            log_line("[PES13-INPUT] %s trace limit reached; further events suppressed", names[source]);
    }
    pthread_mutex_unlock(&pes13_controller_trace_mutex);
}

/* Which of those controls are held, read by the display driver's ProcessEvents
 * (dlls/win32u/winnx_drv.c), which turns the changes into key events. */
unsigned int wine_nx_pad_key_state;

/* When a program last read the controller through XInput (xinput_unix.c). */
extern u64 wine_nx_xinput_last_poll;

/* One mouse for win32u, in native 1280x720 display coordinates: the right
 * analog stick moves the cursor, A holds the left button and B the right,
 * and a touchscreen contact puts the cursor under the finger with the left
 * button held.  Returns nonzero when the position changed. */
int wine_nx_pointer_poll( int *x, int *y, unsigned int *buttons )
{
    HidTouchScreenState touch = {0};
    HidAnalogStickState stick;
    unsigned int pressed = 0;
    u64 now, held, xinput_poll;
    int moved, gamepad;

    pthread_mutex_lock( &wine_nx_pointer_mutex );
    if (!wine_nx_pointer_ready)
    {
        hidInitializeTouchScreen();
        fx_pads_init();
        wine_nx_pointer_tick = armGetSystemTick();
        wine_nx_pointer_ready = 1;
        if (wine_nx_runtime_verbose)
            log_line( "[NXINPUT] pointer ready: touchscreen; controller uses PES keys unless XInput is active" );
    }
    struct fx_pad_sample pads[2];
    fx_pads_snapshot(pads);
    if (fx_pads_paused() || fx_keyboard_input_blocked()) memset(pads, 0, sizeof(pads));
    now = armGetSystemTick();
    held = pads[0].buttons;
    stick = (HidAnalogStickState){pads[0].rx, pads[0].ry};
    /* A program reading the controller through XInput gets it whole: no keys,
     * clicks or cursor come from it meanwhile. The touchscreen still points. */
    xinput_poll = __atomic_load_n(&wine_nx_xinput_last_poll, __ATOMIC_RELAXED);
    gamepad = pes13_input_uses_xinput(now, xinput_poll, armNsToTicks(1000000000ull),
                                     wine_nx_pes13_keyboard_only, wine_nx_pes13_gamepad_only);
    if (!fx_pads_paused() && !fx_keyboard_input_blocked() && hidGetTouchScreenStates( &touch, 1 ) && touch.count > 0)
    {
        int old_x = (int)wine_nx_pointer.x, old_y = (int)wine_nx_pointer.y;

        pointer_cursor_place( &wine_nx_pointer, touch.touches[0].x, touch.touches[0].y );
        moved = (int)wine_nx_pointer.x != old_x || (int)wine_nx_pointer.y != old_y;
        pressed |= WINE_NX_POINTER_LEFT;
    }
    else moved = gamepad ? 0 : pointer_cursor_step( &wine_nx_pointer, stick.x, stick.y,
                                                    armTicksToNs( now - wine_nx_pointer_tick ) );
    wine_nx_pointer_tick = now;
    if (!gamepad && (held & HidNpadButton_A) && !wine_nx_pad_keys[WINE_NX_KEY_A]) pressed |= WINE_NX_POINTER_LEFT;
    if (!gamepad && (held & HidNpadButton_B) && !wine_nx_pad_keys[WINE_NX_KEY_B]) pressed |= WINE_NX_POINTER_RIGHT;
    {
        /* The left stick steers as well as the d-pad, past a dead zone. */
        HidAnalogStickState steer = {pads[0].lx, pads[0].ly};
        static const struct { u64 button; int key; } buttons[] =
        {
            { HidNpadButton_X, WINE_NX_KEY_X }, { HidNpadButton_Y, WINE_NX_KEY_Y },
            { HidNpadButton_L, WINE_NX_KEY_L }, { HidNpadButton_R, WINE_NX_KEY_R },
            { HidNpadButton_ZL, WINE_NX_KEY_ZL }, { HidNpadButton_ZR, WINE_NX_KEY_ZR },
            { HidNpadButton_Plus, WINE_NX_KEY_PLUS }, { HidNpadButton_Minus, WINE_NX_KEY_MINUS },
            { HidNpadButton_StickL, WINE_NX_KEY_STICKL }, { HidNpadButton_StickR, WINE_NX_KEY_STICKR },
            { HidNpadButton_Up, WINE_NX_KEY_UP }, { HidNpadButton_Down, WINE_NX_KEY_DOWN },
            { HidNpadButton_Left, WINE_NX_KEY_LEFT }, { HidNpadButton_Right, WINE_NX_KEY_RIGHT },
            { HidNpadButton_A, WINE_NX_KEY_A }, { HidNpadButton_B, WINE_NX_KEY_B },  /* sent only if given a key */
        };
        unsigned int keys = 0, i;

        for (i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++)
            if (held & buttons[i].button) keys |= 1u << buttons[i].key;
        if (steer.y >  12000) keys |= 1u << WINE_NX_KEY_UP;
        if (steer.y < -12000) keys |= 1u << WINE_NX_KEY_DOWN;
        if (steer.x < -12000) keys |= 1u << WINE_NX_KEY_LEFT;
        if (steer.x >  12000) keys |= 1u << WINE_NX_KEY_RIGHT;
        if (gamepad) keys = 0;
        __atomic_store_n( &wine_nx_pad_key_state, keys, __ATOMIC_RELAXED );
        wine_nx_pes13_input_trace(0, held & 0xffff, keys, gamepad);
    }
    *x = (int)wine_nx_pointer.x;
    *y = (int)wine_nx_pointer.y;
    *buttons = pressed;
    pointer_buttons_update( &wine_nx_pointer_buttons, pressed );
    wine_nx_pointer_moved |= moved;
    pthread_mutex_unlock( &wine_nx_pointer_mutex );

    wine_nx_cursor_move( *x, *y );
    return moved;
}

/* Hand over what the polls saw since the previous take: the position, whether
 * it changed, the buttons held now, and those pressed or released in between.
 * The display driver polls from a background thread, which has no TEB and
 * must not call into Wine, and delivers the input from a Wine thread. */
int wine_nx_pointer_take( int *x, int *y, unsigned int *buttons, unsigned int *pressed, unsigned int *released )
{
    struct pointer_buttons taken;
    int moved;

    pthread_mutex_lock( &wine_nx_pointer_mutex );
    *x = wine_nx_pointer_sent_x = (int)wine_nx_pointer.x;
    *y = wine_nx_pointer_sent_y = (int)wine_nx_pointer.y;
    taken = pointer_buttons_take( &wine_nx_pointer_buttons );
    moved = wine_nx_pointer_moved;
    wine_nx_pointer_moved = 0;
    pthread_mutex_unlock( &wine_nx_pointer_mutex );

    *buttons = taken.held;
    *pressed = taken.pressed;
    *released = taken.released;
    return moved;
}

/* Follow a position set by the application (SetCursorPos), keeping the stick
 * motion Wine has not been handed yet (pointer_cursor_warp). */
void wine_nx_pointer_set_pos( int x, int y )
{
    pthread_mutex_lock( &wine_nx_pointer_mutex );
    wine_nx_pointer_moved = pointer_cursor_warp( &wine_nx_pointer, wine_nx_pointer_sent_x,
                                                 wine_nx_pointer_sent_y, x, y );
    wine_nx_pointer_sent_x = x;
    wine_nx_pointer_sent_y = y;
    x = (int)wine_nx_pointer.x;
    y = (int)wine_nx_pointer.y;
    pthread_mutex_unlock( &wine_nx_pointer_mutex );
    wine_nx_cursor_move( x, y );
}

static int call_pe_entry_point( void *entry )
{
    extern void wine_nx_set_active_pe_teb( TEB *teb );
    uintptr_t ret;
    uintptr_t teb = (uintptr_t)NtCurrentTeb();

    wine_nx_set_active_pe_teb( (TEB *)teb );
    __asm__ volatile(
        "mov x16, %[entry]\n\t"
        "mov x17, %[teb]\n\t"
        "mov x20, x18\n\t"
        "mov x18, x17\n\t"
        "blr x16\n\t"
        "mov x18, x20\n\t"
        "mov %[ret], x0\n\t"
        : [ret] "=r"(ret)
        : [entry] "r"(entry), [teb] "r"(teb)
        : "x0", "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x9",
          "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x20",
          "x30", "memory", "cc" );

    return (int)ret;
}

static void park_forever(void)
{
    fx_fail("PES13 could not start. Check the game and runtime files.");
    log_line( "[EXIT] parked after runtime handoff; close from HOME" );
    for (;;) svcSleepThread( 1000000000LL );
}

static void trim_line( char *line )
{
    size_t len = strlen( line );

    while (len && (line[len - 1] == '\n' || line[len - 1] == '\r' ||
                   line[len - 1] == ' ' || line[len - 1] == '\t'))
        line[--len] = 0;
}

/* The program's standard output and error are files (see
 * runtime_open_std_file). NtWriteFile hands every write to them to
 * wine_nx_runtime_std_write, which copies it into this log line by line. */
struct std_stream
{
    const char *path;
    const char *tag;
    struct std_stream_lines lines;
};

static struct std_stream std_streams[] =
{
    { .path = RUNTIME_DIR "/stdout.txt", .tag = "STDOUT" },
    { .path = RUNTIME_DIR "/stderr.txt", .tag = "STDERR" },
};
static pthread_mutex_t std_stream_mutex = PTHREAD_MUTEX_INITIALIZER;

#define STD_STREAM_LOG_LINES 2000
#define STD_STREAM_IDLE_TICKS 5  /* flusher ticks (1 s) before a partial line is shown */

static void std_stream_log( void *ctx, const char *line )
{
    struct std_stream *stream = ctx;

    if (stream->lines.lines < STD_STREAM_LOG_LINES) log_line( "[%s] %s", stream->tag, line );
    else if (stream->lines.lines == STD_STREAM_LOG_LINES)
        log_line( "[%s] (further output only in %s)", stream->tag, stream->path );
}

/* stream: 1 standard output, 2 standard error (horizon_mark_std_stream). */
void wine_nx_runtime_std_write( int stream, const char *data, size_t size )
{
    (void)stream; wine_nx_launch_debug_write(data,size);
}

static void runtime_tick_std_streams(void)
{
    unsigned int i;

    pthread_mutex_lock( &std_stream_mutex );
    for (i = 0; i < sizeof(std_streams) / sizeof(std_streams[0]); i++)
        std_stream_lines_tick( &std_streams[i].lines, STD_STREAM_IDLE_TICKS, std_stream_log, &std_streams[i] );
    pthread_mutex_unlock( &std_stream_mutex );
}

/* Called from NtTerminateProcess before the final lifecycle report. */
void wine_nx_runtime_dump_std_streams(void)
{
    /* No diagnostics or inspection of old stdio log files on exit. */
}

/* Present only in runtimes linked with the Box64 interpreter. */
extern ULONGLONG wine_nx_box64_executed_total __attribute__((weak));
extern ULONGLONG wine_nx_box64_runs_total __attribute__((weak));

/* Guest instruction throughput since the previous report. */
static void runtime_report_interpreter(void)
{
    pes13_fex_report_heap();
    static ULONGLONG last_executed, last_runs;
    static u64 last_tick;
    ULONGLONG executed, runs;
    u64 now = armGetSystemTick();
    double seconds;

    if (!wine_nx_runtime_verbose)
    {
        /* Without verbose traces a white screen says nothing about whether a
         * program is still loading, computing or drawing. Every 10 seconds,
         * including during stalls: completed file reads and time in NtReadFile,
         * read requests to the SD card, their time and the reads the cache
         * served, system calls, frames shown and dynarec entries. */
        extern unsigned int wine_nx_file_reads __attribute__((weak));
        extern unsigned long long wine_nx_file_read_100ns __attribute__((weak));
        extern unsigned int wine_nx_syscalls __attribute__((weak));
        extern unsigned int wine_nx_audio_underruns __attribute__((weak));
        extern unsigned int wine_nx_sd_reads, wine_nx_sd_hits;
        extern unsigned long long wine_nx_sd_read_ns;
        extern unsigned int wine_nx_gl_swaps __attribute__((weak)), wine_nx_gl_calls __attribute__((weak));
        extern unsigned int wine_nx_vk_presents __attribute__((weak));
        extern unsigned int wine_nx_gl_persistent_failures __attribute__((weak));
        extern unsigned long long wine_nx_gl_swap_time __attribute__((weak)), wine_nx_gl_call_time __attribute__((weak));
        extern unsigned long long wine_nx_gl_copy_bytes __attribute__((weak));
        extern void wine_nx_gl_profile( char *buffer, size_t size ) __attribute__((weak));
        extern unsigned long long wine_nx_nouveau_fence_wait_ns __attribute__((weak));
        extern unsigned int wine_nx_nouveau_tex_direct __attribute__((weak)), wine_nx_nouveau_tex_staging __attribute__((weak));
        extern unsigned int wine_nx_nouveau_buf_readback __attribute__((weak)), wine_nx_nouveau_fence_waits __attribute__((weak));
        extern unsigned int wine_nx_nouveau_pinned_buffers __attribute__((weak));
        extern unsigned int wine_nx_nouveau_wrap_result __attribute__((weak));
        extern unsigned int wine_nx_nouveau_bo_new __attribute__((weak)), wine_nx_nouveau_bo_reused __attribute__((weak));
        extern unsigned int wine_nx_nouveau_bo_evicted __attribute__((weak));
        extern unsigned long long wine_nx_nouveau_bo_new_ns __attribute__((weak));
        extern unsigned int wine_nx_nouveau_cache_cleans __attribute__((weak));
        extern unsigned long long wine_nx_nouveau_cache_clean_ns __attribute__((weak));
        extern unsigned long long wine_nx_nouveau_cache_clean_bytes __attribute__((weak));
        extern unsigned int wine_nx_gl_explicit_flushes __attribute__((weak));
        extern int wine_nx_gl_pinned_memory __attribute__((weak));
        extern unsigned int wine_nx_syscall_counts[] __attribute__((weak));
        static unsigned int calls;
        static u64 start;
        unsigned int reads = &wine_nx_file_reads ? __atomic_load_n( &wine_nx_file_reads, __ATOMIC_RELAXED ) : 0;
        unsigned int gl_frames = &wine_nx_gl_swaps ? __atomic_load_n( &wine_nx_gl_swaps, __ATOMIC_RELAXED ) : 0;
        unsigned int frames = __atomic_load_n( &wine_nx_fb_frames, __ATOMIC_RELAXED ) + gl_frames +
                              wine_nx_compositor_frames() +
                              (&wine_nx_vk_presents ? __atomic_load_n( &wine_nx_vk_presents, __ATOMIC_RELAXED ) : 0);
        unsigned long long read_ms = &wine_nx_file_read_100ns
                                     ? __atomic_load_n( &wine_nx_file_read_100ns, __ATOMIC_RELAXED ) / 10000 : 0;
        unsigned int syscalls = &wine_nx_syscalls ? __atomic_load_n( &wine_nx_syscalls, __ATOMIC_RELAXED ) : 0;
        char native[256] = "", gl[512] = "", audio[32] = "", systop[64] = "";

        if (!start) start = now;
        /* Keep a low-rate heartbeat even when asset reads and frames stall. */
        if (++calls % 2) return;
        extern void wine_nx_fex_poll_totals(unsigned out[2]);
        unsigned poll_counts[2];
        wine_nx_fex_poll_totals(poll_counts);
        extern void wine_nx_fex_fast_api_totals(unsigned out[2]);
        unsigned fast_counts[2];
        wine_nx_fex_fast_api_totals(fast_counts);
        log_line("[FEX3-FASTAPI] qpc=%u delay=%u cumulative registered-slot calls", fast_counts[0], fast_counts[1]);
        syscalls += poll_counts[0] + poll_counts[1];
        /* The three system calls made most since the last line, as id:calls: a
         * program's busy loop shows here without verbose traces. */
        if (wine_nx_syscall_counts)
        {
            static unsigned int last_counts[0x2000];
            unsigned int best_id[3] = {0}, best_n[3] = {0}, id, k, j;
            int len;

            for (id = 0; id < 0x2000; id++)
            {
                unsigned int count = __atomic_load_n( &wine_nx_syscall_counts[id], __ATOMIC_RELAXED );
                if (id == 0x31) count += poll_counts[0];
                if (id == 0x34) count += poll_counts[1];
                unsigned int n = count - last_counts[id];

                last_counts[id] = count;
                for (k = 0; k < 3; k++)
                {
                    if (n <= best_n[k]) continue;
                    for (j = 2; j > k; j--)
                    {
                        best_n[j] = best_n[j - 1];
                        best_id[j] = best_id[j - 1];
                    }
                    best_n[k] = n;
                    best_id[k] = id;
                    break;
                }
            }
            len = snprintf( systop, sizeof(systop), " sys_top=" );
            for (k = 0; k < 3 && best_n[k] && len > 0 && len < (int)sizeof(systop); k++)
                len += snprintf( systop + len, sizeof(systop) - len, "%s%x:%u", k ? "," : "", best_id[k], best_n[k] );
            if (!best_n[0]) systop[0] = 0;
        }
#ifdef WINE_NX_BOX64_DYNAREC
        {
            extern unsigned long long wine_nx_box64_native_entries;
            extern unsigned int wine_nx_box64_block_tests;
            extern unsigned int wine_nx_box64_invalidations, wine_nx_box64_marked_lookups;
            extern unsigned int wine_nx_box64_callret_clean, wine_nx_box64_callret_dirty;
            extern unsigned int wine_nx_box64_translator_locks, wine_nx_box64_inline_unix_calls;
            extern uint64_t wine_nx_box64_dynarec_bytes, wine_nx_box64_arena_bytes;
            snprintf( native, sizeof(native), " native_entries=%llu block_tests=%u invalidations=%u marked_lookups=%u"
                      " callret_clean=%u callret_dirty=%u translator_locks=%u inline_unix=%u code_mb=%llu/%llu",
                      __atomic_load_n( &wine_nx_box64_native_entries, __ATOMIC_RELAXED ),
                      __atomic_load_n( &wine_nx_box64_block_tests, __ATOMIC_RELAXED ),
                      __atomic_load_n( &wine_nx_box64_invalidations, __ATOMIC_RELAXED ),
                      __atomic_load_n( &wine_nx_box64_marked_lookups, __ATOMIC_RELAXED ),
                      __atomic_load_n( &wine_nx_box64_callret_clean, __ATOMIC_RELAXED ),
                      __atomic_load_n( &wine_nx_box64_callret_dirty, __ATOMIC_RELAXED ),
                      __atomic_load_n( &wine_nx_box64_translator_locks, __ATOMIC_RELAXED ),
                      __atomic_load_n( &wine_nx_box64_inline_unix_calls, __ATOMIC_RELAXED ),
                      (unsigned long long)(__atomic_load_n( &wine_nx_box64_dynarec_bytes, __ATOMIC_RELAXED ) >> 20),
                      (unsigned long long)(wine_nx_box64_arena_bytes >> 20) );
        }
#endif
        /* OpenGL: frames swapped and the time in eglSwapBuffers, calls into opengl32's unix
         * side and their time, megabytes copied to 32-bit buffer mappings, persistent
         * mappings refused, whether pinned memory works (1), was refused (-1) or is not
         * needed because a 32-bit address space keeps every mapping below 4 GB (2),
         * and the slowest opengl32 functions of the last 10 seconds. */
        if (gl_frames || (&wine_nx_gl_calls && wine_nx_gl_calls))
        {
            int len = snprintf( gl, sizeof(gl), " gl_frames=%u swap_ms=%llu gl_calls=%u gl_ms=%llu copy_mb=%llu persistent_fail=%u pinned=%d",
                                gl_frames, __atomic_load_n( &wine_nx_gl_swap_time, __ATOMIC_RELAXED ) / 10000,
                                __atomic_load_n( &wine_nx_gl_calls, __ATOMIC_RELAXED ),
                                __atomic_load_n( &wine_nx_gl_call_time, __ATOMIC_RELAXED ) / 10000,
                                (&wine_nx_gl_copy_bytes ? __atomic_load_n( &wine_nx_gl_copy_bytes, __ATOMIC_RELAXED ) : 0) >> 20,
                                &wine_nx_gl_persistent_failures ? wine_nx_gl_persistent_failures : 0,
                                &wine_nx_gl_pinned_memory ? wine_nx_gl_pinned_memory : 0 );
            /* Mesa's nouveau: texture transfers mapped in place or through staging
             * buffers, buffer reads through a GPU copy, waits for the GPU with their
             * time, pinned buffers created and nvservices' last refusal to pin. */
            if (&wine_nx_nouveau_tex_direct && len > 0 && len < (int)sizeof(gl))
                len += snprintf( gl + len, sizeof(gl) - len,
                                 " tex_direct=%u tex_staging=%u buf_readback=%u fence_waits=%u fence_ms=%llu pinned_bufs=%u pin_rc=%#x",
                                 wine_nx_nouveau_tex_direct, wine_nx_nouveau_tex_staging,
                                 wine_nx_nouveau_buf_readback, wine_nx_nouveau_fence_waits,
                                 wine_nx_nouveau_fence_wait_ns / 1000000,
                                 &wine_nx_nouveau_pinned_buffers ? wine_nx_nouveau_pinned_buffers : 0,
                                 &wine_nx_nouveau_wrap_result ? wine_nx_nouveau_wrap_result : 0 );
            /* Buffer objects created for the GPU, taken from the reuse cache instead,
             * destroyed to make room in it, and the time creating them (each costs a
             * heap block and nvservices calls). */
            if (&wine_nx_nouveau_bo_new && len > 0 && len < (int)sizeof(gl))
                len += snprintf( gl + len, sizeof(gl) - len,
                                 " bo_new=%u bo_reuse=%u bo_evict=%u bo_ms=%llu pin_cached=%d cleans=%u clean_ms=%llu clean_mb=%llu range_flushes=%u",
                                 wine_nx_nouveau_bo_new, wine_nx_nouveau_bo_reused,
                                 &wine_nx_nouveau_bo_evicted ? wine_nx_nouveau_bo_evicted : 0,
                                 wine_nx_nouveau_bo_new_ns / 1000000,
                                 &wine_nx_nouveau_pin_cached ? wine_nx_nouveau_pin_cached : 0,
                                 &wine_nx_nouveau_cache_cleans ? wine_nx_nouveau_cache_cleans : 0,
                                 &wine_nx_nouveau_cache_clean_ns ? wine_nx_nouveau_cache_clean_ns / 1000000 : 0,
                                 &wine_nx_nouveau_cache_clean_bytes ? wine_nx_nouveau_cache_clean_bytes / (1024 * 1024) : 0,
                                 &wine_nx_gl_explicit_flushes ? wine_nx_gl_explicit_flushes : 0 );
            if (&wine_nx_gl_profile && len > 0 && len < (int)sizeof(gl)) wine_nx_gl_profile( gl + len, sizeof(gl) - len );
        }
        /* Gaps in playback: audout ran out of queued frames. */
        if (&wine_nx_audio_underruns && wine_nx_audio_underruns)
            snprintf( audio, sizeof(audio), " audio_under=%u",
                      __atomic_load_n( &wine_nx_audio_underruns, __ATOMIC_RELAXED ) );
        /* The libnx heap backs everything: Wine's guest memory, the GPU's
         * buffers and translated code. Under a 32-bit address space it is only
         * the heap region (1 GiB, or 2 GiB without the alias region). Free is
         * what malloc holds unused plus what it has not taken from the heap. */
        struct mallinfo heap = mallinfo();
        extern char *fake_heap_start, *fake_heap_end;
        unsigned long long heap_size = (unsigned long long)(fake_heap_end - fake_heap_start);
        unsigned long long heap_free = heap.fordblks + (heap_size > heap.arena ? heap_size - heap.arena : 0);

        log_line( "[PROGRESS] %llus reads=%u read_ms=%llu sd_reads=%u sd_ms=%llu cache_hits=%u syscalls=%u "
                  "frames=%u heap_used_mb=%llu heap_free_mb=%llu%s%s%s%s",
                  (unsigned long long)(armTicksToNs( now - start ) / 1000000000ull), reads, read_ms,
                  __atomic_load_n( &wine_nx_sd_reads, __ATOMIC_RELAXED ),
                  __atomic_load_n( &wine_nx_sd_read_ns, __ATOMIC_RELAXED ) / 1000000,
                  __atomic_load_n( &wine_nx_sd_hits, __ATOMIC_RELAXED ), syscalls, frames,
                  (unsigned long long)heap.uordblks >> 20, heap_free >> 20, systop, native, gl, audio );
        {
            extern void wine_nx_thread_report( void );
            extern void horizon_memory_pool_stats( char *buffer, size_t size );
            char pool_stats[192];
            horizon_memory_pool_stats( pool_stats, sizeof(pool_stats) );
            log_line( "%s", pool_stats );
            wine_nx_thread_report();
        }
        return;
    }

#ifdef WINE_NX_BOX64_DYNAREC
    {
        extern unsigned long long wine_nx_box64_native_entries;
        extern uint64_t wine_nx_box64_dynarec_bytes;
        static unsigned long long last_entries = ~0ull;
        unsigned long long entries = __atomic_load_n( &wine_nx_box64_native_entries, __ATOMIC_RELAXED );

        /* Nothing to report in the launcher or once the program has parked. */
        if (entries != last_entries)
            log_line( "[DYNAREC] native_entries=%llu emitted_bytes=%llu", entries,
                      (unsigned long long)__atomic_load_n( &wine_nx_box64_dynarec_bytes, __ATOMIC_RELAXED ) );
        last_entries = entries;
    }
#endif
    if (!&wine_nx_box64_executed_total || !&wine_nx_box64_runs_total) return;
    executed = __atomic_load_n( &wine_nx_box64_executed_total, __ATOMIC_RELAXED );
    runs = __atomic_load_n( &wine_nx_box64_runs_total, __ATOMIC_RELAXED );
    if (last_tick && executed != last_executed)
    {
        seconds = armTicksToNs( now - last_tick ) / 1e9;
        log_line( "[BOX64] instructions=%llu (%.2fM/s) runs=%llu (%.0f/s)",
                  executed, (executed - last_executed) / seconds / 1e6,
                  runs, (runs - last_runs) / seconds );
    }
    last_executed = executed;
    last_runs = runs;
    last_tick = now;
}

static int read_first_line( const char *path, char *line, size_t size )
{
    FILE *file = fopen( path, "r" );

    if (!file) return 0;
    if (!fgets( line, size, file ))
    {
        fclose( file );
        return 0;
    }
    fclose( file );
    trim_line( line );
    return line[0] != 0;
}

static int read_bool_file( const char *path )
{
    char line[32];

    if (!read_first_line( path, line, sizeof(line) )) return 0;
    return !strcmp( line, "1" ) || !strcasecmp( line, "true" ) ||
           !strcasecmp( line, "yes" ) || !strcasecmp( line, "run" );
}

#include "/home/blekjek/pes13-build/production-input-fix/approved/source/src/runtime/pes13_config.h"

struct wine_nx_config_entry
{
    char key[64];
    int value;
};

static struct wine_nx_config_entry wine_nx_config_entries[96];
static unsigned int wine_nx_config_count;
static int wine_nx_config_loaded;

static char *wine_nx_config_trim(char *text)
{
    char *end;
    while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n') text++;
    end = text + strlen(text);
    while (end > text && (end[-1] == ' ' || end[-1] == '\t' ||
                          end[-1] == '\r' || end[-1] == '\n')) *--end = 0;
    return text;
}

static int wine_nx_config_bool_text(const char *text, int *value)
{
    if (!strcasecmp(text, "1") || !strcasecmp(text, "true") ||
        !strcasecmp(text, "yes") || !strcasecmp(text, "on") ||
        !strcasecmp(text, "run") || !strcasecmp(text, "enabled"))
    {
        *value = 1;
        return 1;
    }
    if (!strcasecmp(text, "0") || !strcasecmp(text, "false") ||
        !strcasecmp(text, "no") || !strcasecmp(text, "off") ||
        !strcasecmp(text, "disabled"))
    {
        *value = 0;
        return 1;
    }
    return 0;
}

static void wine_nx_config_key(char *key, size_t size, const char *path)
{
    const char *base = strrchr(path, '/');
    size_t i = 0;
    if (base) path = base + 1;
    while (*path && *path != '.' && i + 1 < size)
    {
        unsigned char c = (unsigned char)*path++;
        if (c == '-') c = '_';
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + ('a' - 'A'));
        key[i++] = (char)c;
    }
    key[i] = 0;
}

static void wine_nx_config_load(void)
{
    FILE *file;
    char line[192];
    wine_nx_config_loaded = 1;
    file = fopen(RUNTIME_DIR "/configuration.ini", "r");
    if (!file)
    {
        log_line("[CONFIG] configuration.ini missing; legacy boolean files remain supported");
        return;
    }
    while (fgets(line, sizeof(line), file))
    {
        char *equals, *key, *value;
        int parsed;
        if (!strchr(line, '\n') && !feof(file))
        {
            int c;
            while ((c = fgetc(file)) != EOF && c != '\n') {}
        }
        key = wine_nx_config_trim(line);
        if (!*key || *key == '#' || *key == ';' || *key == '[') continue;
        equals = strchr(key, '=');
        if (!equals) continue;
        *equals++ = 0;
        key = wine_nx_config_trim(key);
        value = wine_nx_config_trim(equals);
        /* Inline comments are useful for a checked-in developer config. */
        equals = strpbrk(value, "#;");
        if (equals) *equals = 0;
        value = wine_nx_config_trim(value);
        if (!*key || !wine_nx_config_bool_text(value, &parsed)) continue;
        if (wine_nx_config_count >= sizeof(wine_nx_config_entries) /
                                      sizeof(wine_nx_config_entries[0]))
            continue;
        {
            size_t i;
            for (i = 0; key[i] && i + 1 < sizeof(wine_nx_config_entries[0].key); ++i)
            {
                unsigned char c = (unsigned char)key[i];
                if (c == '-') c = '_';
                if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + ('a' - 'A'));
                wine_nx_config_entries[wine_nx_config_count].key[i] = (char)c;
            }
            wine_nx_config_entries[wine_nx_config_count].key[i] = 0;
        }
        wine_nx_config_entries[wine_nx_config_count].value = parsed;
        wine_nx_config_count++;
    }
    fclose(file);
    log_line("[CONFIG] configuration.ini loaded entries=%u; legacy boolean fallback enabled",
             wine_nx_config_count);
}

int wine_nx_config_file_bool(const char *legacy_path, int fallback)
{
    char key[64];
    unsigned int i;
    int legacy;
    if (!wine_nx_config_loaded) wine_nx_config_load();
    wine_nx_config_key(key, sizeof(key), legacy_path);
    static const char *const disabled[] = {
        "run_guest_tests", "verbose", "profile", "controller_trace", "controller_test",
        "vulkan_probe", "fex_hot_profile", "fex_gap_probe", "fex_jitlog_sync",
        "fex_game_timing", "fex_event_diagnostic"
    };
    for (unsigned j = 0; j < sizeof(disabled) / sizeof(disabled[0]); ++j)
        if (!strcmp(key, disabled[j])) return 0;
    if (!strcmp(key, "fex_short_trace_off") || !strcmp(key, "production")) return 1;
    for (i = 0; i < wine_nx_config_count; ++i)
        if (!strcmp(key, wine_nx_config_entries[i].key))
            return wine_nx_config_entries[i].value;
    legacy = read_bool_file(legacy_path);
    return legacy_path && legacy ? 1 : fallback;
}

/* switch/wine/keys.txt: one NAME=code line for each control whose key should
 * differ from the default, where code is a Windows virtual-key code, decimal or
 * 0x-prefixed. Unknown names and malformed lines are reported and skipped, so a
 * typo costs one control rather than the file. */
static void read_key_map( const char *path )
{
    char line[80];
    FILE *file = fopen( path, "r" );
    unsigned int changed = 0;

    if (!file) return;
    while (fgets( line, sizeof(line), file ))
    {
        char *equals, *name = line, *value;
        unsigned int i;
        int c;

        /* Drop the rest of a line longer than the buffer: the tail of a long
         * comment must not be read as a control. */
        if (!strchr( line, '\n' ) && !feof( file ))
            while ((c = fgetc( file )) != EOF && c != '\n') {}
        trim_line( line );
        if (!line[0] || line[0] == '#') continue;
        if (!(equals = strchr( line, '=' )))
        {
            log_line( "[NXINPUT] %s: no '=' in '%s'", path, line );
            continue;
        }
        *equals = 0;
        value = equals + 1;
        while (*name == ' ') name++;
        while (*value == ' ') value++;
        for (i = 0; i < WINE_NX_KEY_COUNT; i++)
            if (!strcasecmp( name, wine_nx_pad_key_names[i] ))
            {
                wine_nx_pad_keys[i] = (unsigned short)strtoul( value, NULL, 0 );
                changed++;
                break;
            }
        if (i == WINE_NX_KEY_COUNT) log_line( "[NXINPUT] %s: unknown control '%s'", path, name );
    }
    fclose( file );
    log_line( "[NXINPUT] %s: %u controls remapped", path, changed );
}

static unsigned int close_handle_object( HANDLE handle )
{
    unsigned int status;

    SERVER_START_REQ( close_handle )
    {
        req->handle = wine_server_obj_handle( handle );
        status = wine_server_call( req );
    }
    SERVER_END_REQ;

    return status;
}

static unsigned int runtime_init_process_done(void)
{
    unsigned int status;

    SERVER_START_REQ( init_process_done )
    {
        req->teb = wine_server_client_ptr( NtCurrentTeb() );
        req->peb = wine_server_client_ptr( NtCurrentTeb()->Peb );
        status = wine_server_call( req );
    }
    SERVER_END_REQ;

    return status;
}

static unsigned int runtime_open_exe( const char *path, HANDLE *handle )
{
    OBJECT_ATTRIBUTES attr;

    memset( &attr, 0, sizeof(attr) );
    attr.Length = sizeof(attr);
    return open_unix_file( handle, path, FILE_READ_DATA | SYNCHRONIZE, &attr,
                           FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT, NULL, 0 );
}

static int file_exists( const char *path )
{
    struct stat st;

    return !stat( path, &st ) && S_ISREG( st.st_mode );
}

static const char *path_basename( const char *path )
{
    const char *slash = strrchr( path, '/' );
    const char *backslash = strrchr( path, '\\' );

    if (!slash || backslash > slash) slash = backslash;
    return slash ? slash + 1 : path;
}

static void path_dirname( const char *path, char *dir, size_t size )
{
    const char *base = path_basename( path );
    size_t len = base > path ? (size_t)(base - path - 1) : 0;

    if (!len)
    {
        snprintf( dir, size, "%s", WINE_DRIVE_C );
        return;
    }
    if (len >= size) len = size - 1;
    memcpy( dir, path, len );
    dir[len] = 0;
}

static int join_path( char *out, size_t size, const char *dir, const char *name )
{
    int ret = snprintf( out, size, "%s/%s", dir, name );

    return ret > 0 && (size_t)ret < size;
}

static void slash_to_backslash( char *path )
{
    for (; *path; path++) if (*path == '/') *path = '\\';
}

static int target_to_dos_path( const char *target, char *dos_path, size_t size )
{
    int ret;

    if (strlen( target ) > 2 && target[1] == ':')
    {
        ret = snprintf( dos_path, size, "%s", target );
        if (ret <= 0 || (size_t)ret >= size) return 0;
        slash_to_backslash( dos_path );
        return 1;
    }

    /* A file on the card: C: is drive_c and Z: the card's root, as file.c maps them. */
    if (!strncmp( target, "sdmc:", 5 )) return launcher_dos_path( target, dos_path, size );
    ret = snprintf( dos_path, size, "C:\\%s", path_basename( target ) );

    if (ret <= 0 || (size_t)ret >= size) return 0;
    slash_to_backslash( dos_path );
    return 1;
}

static void dos_dirname( const char *path, char *dir, size_t size )
{
    const char *slash = strrchr( path, '\\' );
    size_t len;

    if (!slash)
    {
        snprintf( dir, size, "C:\\" );
        return;
    }
    len = slash - path;
    if (len < 3) len = 3;
    if (len >= size) len = size - 1;
    memcpy( dir, path, len );
    dir[len] = 0;
}

static void put_process_string( WCHAR **cursor, UNICODE_STRING *string, const char *value )
{
    size_t i, len = value ? strlen( value ) : 0;

    string->Buffer = *cursor;
    string->Length = len * sizeof(WCHAR);
    string->MaximumLength = (len + 1) * sizeof(WCHAR);
    for (i = 0; i < len; i++) (*cursor)[i] = (unsigned char)value[i];
    (*cursor)[len] = 0;
    *cursor += len + 1;
}

/* Minimal environment (sorted, NUL-separated; the literal's own terminator
 * ends the block). Console programs and Wine's DLLs look these up. */
/* Startup-only cache directory preparation. DXVK owns all cache files. */
static void fex_cache_prepare_directory(void)
{
    struct stat info;
    const char *status = "created";
    int error = 0;

    if (mkdir(WINE_DRIVE_C "/dxvk-cache", 0777))
    {
        error = errno;
        status = "unavailable";
        if (error == EEXIST)
        {
            if (stat(WINE_DRIVE_C "/dxvk-cache", &info)) error = errno;
            else if (!S_ISDIR(info.st_mode)) error = ENOTDIR;
            else
            {
                status = "existing";
                error = 0;
            }
        }
    }
    /* Directory creation is not evidence of a usable or durable DXVK cache. */
    log_line("[FEX-CACHE] path=%s status=%s errno=%d persistence=unverified; continuing",
             WINE_DRIVE_C "/dxvk-cache", status, error);
}

static const char runtime_environment[] =
    "DXVK_CONFIG_FILE=C:\\PES13\\dxvk.conf\0"
    "DXVK_SHADER_CACHE_PATH=C:\\dxvk-cache\0"
    "FEX_DISKCACHE=0\0"
    "FEX_MAXINST=500\0"
    "PATH=C:\\windows\\system32;C:\\windows\0"
    "SystemDrive=C:\0"
    "SystemRoot=C:\\windows\0"
    "TEMP=C:\\windows\\temp\0"
    "TMP=C:\\windows\\temp\0"
    "windir=C:\\windows\0"
    "WINE_D3D_CONFIG=cs_spin_count=64,explicit_buffer_flush=1\0";

static const char runtime_environment_disk[] =
    "DXVK_CONFIG_FILE=C:\\PES13\\dxvk.conf\0"
    "DXVK_SHADER_CACHE_PATH=C:\\dxvk-cache\0"
    "FEX_APP_CACHE_LOCATION=C:\\fex-jit-cache\\\0"
    "FEX_DISKCACHE=1\0"
    "FEX_DISKCACHEANONCACHING=0\0"
    "FEX_DISKCACHEFILEMAPPING=0\0"
    "FEX_DISKCACHEMAXFILESIZE=67108864\0"
    "FEX_DISKCACHEMEMORYSIZE=0\0"
    "FEX_MAXINST=500\0"
    "PATH=C:\\windows\\system32;C:\\windows\0"
    "SystemDrive=C:\0"
    "SystemRoot=C:\\windows\0"
    "TEMP=C:\\windows\\temp\0"
    "TMP=C:\\windows\\temp\0"
    "windir=C:\\windows\0"
    "WINE_D3D_CONFIG=cs_spin_count=64,explicit_buffer_flush=1\0";

static const char fex_jit_large_environment[] =
    "DXVK_CONFIG_FILE=C:\\PES13\\dxvk.conf\0"
    "DXVK_SHADER_CACHE_PATH=C:\\dxvk-cache\0"
    "FEX_DISKCACHE=0\0"
    "FEX_MAXINST=5000\0"
    "PATH=C:\\windows\\system32;C:\\windows\0"
    "SystemDrive=C:\0"
    "SystemRoot=C:\\windows\0"
    "TEMP=C:\\windows\\temp\0"
    "TMP=C:\\windows\\temp\0"
    "windir=C:\\windows\0"
    "WINE_D3D_CONFIG=cs_spin_count=64,explicit_buffer_flush=1\0";

static const char fex_jit_large_environment_disk[] =
    "DXVK_CONFIG_FILE=C:\\PES13\\dxvk.conf\0"
    "DXVK_SHADER_CACHE_PATH=C:\\dxvk-cache\0"
    "FEX_APP_CACHE_LOCATION=C:\\fex-jit-cache\\\0"
    "FEX_DISKCACHE=1\0"
    "FEX_DISKCACHEANONCACHING=0\0"
    "FEX_DISKCACHEFILEMAPPING=0\0"
    "FEX_DISKCACHEMAXFILESIZE=67108864\0"
    "FEX_DISKCACHEMEMORYSIZE=0\0"
    "FEX_MAXINST=5000\0"
    "PATH=C:\\windows\\system32;C:\\windows\0"
    "SystemDrive=C:\0"
    "SystemRoot=C:\\windows\0"
    "TEMP=C:\\windows\\temp\0"
    "TMP=C:\\windows\\temp\0"
    "windir=C:\\windows\0"
    "WINE_D3D_CONFIG=cs_spin_count=64,explicit_buffer_flush=1\0";

static const char fex_jit_small_environment[] =
    "DXVK_CONFIG_FILE=C:\\PES13\\dxvk.conf\0"
    "DXVK_SHADER_CACHE_PATH=C:\\dxvk-cache\0"
    "FEX_DISKCACHE=0\0"
    "FEX_MAXINST=128\0"
    "PATH=C:\\windows\\system32;C:\\windows\0"
    "SystemDrive=C:\0"
    "SystemRoot=C:\\windows\0"
    "TEMP=C:\\windows\\temp\0"
    "TMP=C:\\windows\\temp\0"
    "windir=C:\\windows\0"
    "WINE_D3D_CONFIG=cs_spin_count=64,explicit_buffer_flush=1\0";

static const char fex_jit_small_environment_disk[] =
    "DXVK_CONFIG_FILE=C:\\PES13\\dxvk.conf\0"
    "DXVK_SHADER_CACHE_PATH=C:\\dxvk-cache\0"
    "FEX_APP_CACHE_LOCATION=C:\\fex-jit-cache\\\0"
    "FEX_DISKCACHE=1\0"
    "FEX_DISKCACHEANONCACHING=0\0"
    "FEX_DISKCACHEFILEMAPPING=0\0"
    "FEX_DISKCACHEMAXFILESIZE=67108864\0"
    "FEX_DISKCACHEMEMORYSIZE=0\0"
    "FEX_MAXINST=128\0"
    "PATH=C:\\windows\\system32;C:\\windows\0"
    "SystemDrive=C:\0"
    "SystemRoot=C:\\windows\0"
    "TEMP=C:\\windows\\temp\0"
    "TMP=C:\\windows\\temp\0"
    "windir=C:\\windows\0"
    "WINE_D3D_CONFIG=cs_spin_count=64,explicit_buffer_flush=1\0";

#include "pes13_graphics.h"

/* Horizon has no console device: the standard handles are files next to the
 * runtime, copied into this log when the process exits. */
static HANDLE runtime_open_std_file( const char *path, ACCESS_MASK access, ULONG disposition )
{
    OBJECT_ATTRIBUTES attr;
    HANDLE handle = 0;

    memset( &attr, 0, sizeof(attr) );
    attr.Length = sizeof(attr);
    attr.Attributes = OBJ_INHERIT;
    if (open_unix_file( &handle, path, access | SYNCHRONIZE, &attr, FILE_ATTRIBUTE_NORMAL,
                        FILE_SHARE_READ | FILE_SHARE_WRITE, disposition,
                        FILE_SYNCHRONOUS_IO_NONALERT | FILE_NON_DIRECTORY_FILE, NULL, 0 ))
        return 0;
    return handle;
}

static RTL_USER_PROCESS_PARAMETERS *runtime_create_process_params( const char *target,
                                                                   UNICODE_STRING *main_nt_name,
                                                                   char *dos_path, size_t dos_path_size )
{
    RTL_USER_PROCESS_PARAMETERS *params;
    char nt_path[640], dll_path[1024], current_dir[512];
    char cmdline[1024], args_buf[896], args_path[512];
    size_t chars, size, i;
    WCHAR *cursor;
    const char *cmdline_str, *environment;
    size_t environment_bytes;

    if (!target_to_dos_path( target, dos_path, dos_path_size )) return NULL;
    dos_dirname( dos_path, current_dir, sizeof(current_dir) );
    snprintf( nt_path, sizeof(nt_path), "\\??\\%s", dos_path );
    /* DXVK's d3d9.dll in C:\dxvk comes before Wine's in system32; one next to
     * the program still comes first. */
    snprintf( dll_path, sizeof(dll_path), "%s;%sC:\\windows\\system32;C:\\windows;C:\\",
              current_dir, runtime_d3d9_dxvk ? "C:\\dxvk;" : "" );
    /* The current directory ends in a backslash, as RtlSetCurrentDirectory_U
     * stores it; relative paths are appended to it directly. */
    if ((chars = strlen( current_dir )) && current_dir[chars - 1] != '\\' && chars + 1 < sizeof(current_dir))
        memcpy( current_dir + chars, "\\", 2 );

    /* Read args.txt next to the target NRO (sdmc:/switch/pes13-fex/args.txt).
     * Format expected: "<argv[0]> <args...>" — a full Win32 command line.
     * If present, use it verbatim as CommandLine so curl etc. see args via
     * GetCommandLineA/W. Otherwise fall back to the dos_path alone. */
    /* Its own Box64 options, read when its first x86 code runs: SPEED2.box64.txt. */
    {
        extern char wine_nx_box64_options_path[] __attribute__((weak));

        if (&wine_nx_box64_options_path && target[1] != ':')
            launcher_sibling_path( target, ".box64.txt", wine_nx_box64_options_path, 512 );
    }

    cmdline_str = dos_path;
    if (target[1] != ':' && launcher_args_path( target, args_path, sizeof(args_path) ) &&
        read_first_line( args_path, args_buf, sizeof(args_buf) ) &&
        launcher_command_line( dos_path, args_buf, cmdline, sizeof(cmdline) ))
    {
        cmdline_str = cmdline;
        log_line( "[ARGS] from %s; CommandLine='%s'", args_path, cmdline_str );
    }
    else if (!read_first_line( RUNTIME_DIR "/args.txt", args_buf, sizeof(args_buf) ) || !args_buf[0])
        log_line( "[ARGS] no args.txt; CommandLine='%s'", cmdline_str );
    else if (!launcher_args_match( args_buf, dos_path ))
        log_line( "[ARGS] args.txt is for another program; CommandLine='%s'", cmdline_str );
    else
    {
        snprintf( cmdline, sizeof(cmdline), "%s", args_buf );
        cmdline_str = cmdline;
        log_line( "[ARGS] CommandLine='%s'", cmdline_str );
    }

    chars = strlen( current_dir ) + 1;
    chars += strlen( dll_path ) + 1;
    chars += strlen( dos_path ) + 1;
    chars += strlen( cmdline_str ) + 1;
    chars += strlen( dos_path ) + 1;
    chars += strlen( nt_path ) + 1;
    if (runtime_d3d9_dxvk)
    {
        environment = runtime_environment;
        environment_bytes = sizeof(runtime_environment);
        if (wine_nx_config_file_bool(RUNTIME_DIR "/fex_jit_large", 0)) {
            environment = fex_jit_large_environment;
            environment_bytes = sizeof(fex_jit_large_environment);
        } else if (wine_nx_config_file_bool(RUNTIME_DIR "/fex_jit_small", 0)) {
            environment = fex_jit_small_environment;
            environment_bytes = sizeof(fex_jit_small_environment);
        }
        log_line("[FEX3-JIT-LAUNCH] maxinst=%u; small=128 baseline=500 large=5000",
                 environment == fex_jit_large_environment ? 5000u : environment == fex_jit_small_environment ? 128u : 500u);
        const int disk_cache = wine_nx_config_file_bool(RUNTIME_DIR "/fex_diskcache", 0);
        if (disk_cache) {
            const int large = environment == fex_jit_large_environment;
            const int small = environment == fex_jit_small_environment;
            environment = large ? fex_jit_large_environment_disk : small ? fex_jit_small_environment_disk : runtime_environment_disk;
            environment_bytes = large ? sizeof(fex_jit_large_environment_disk) : small ? sizeof(fex_jit_small_environment_disk) : sizeof(runtime_environment_disk);
        }
        log_line("[FEX3-DISKCACHE] requested=%d mapping=0 anonymous=0 memory_lru=0 main_file_limit_mb=64; actual cache use unverified", disk_cache);
        log_line("[PES13-GFX] DXVK Vulkan; WineD3D CSMT override inactive");
    }
    else environment = pes13_graphics_environment(target, &environment_bytes);
    {
        static char short_environment[8192];
        const char quiet_key[] = "FEXTENDO_TRACE=0\0DXVK_LOG_LEVEL=none\0DXVK_LOG_PATH=none\0WINEDEBUG=-all";
        const char debug_key[] = "FEXTENDO_TRACE=0\0DXVK_LOG_LEVEL=none\0DXVK_LOG_PATH=none\0WINEDEBUG=err+all,warn+all";
        const int screen_debug=wine_nx_launch_debug_active();
        const char *trace_key=screen_debug?debug_key:quiet_key;
        const size_t trace_bytes=screen_debug?sizeof(debug_key):sizeof(quiet_key);
        if (environment_bytes && environment_bytes + trace_bytes <= sizeof(short_environment)) {
            memcpy(short_environment, environment, environment_bytes);
            memcpy(short_environment + environment_bytes - 1, trace_key, trace_bytes);
            /* Production never enables guest diagnostics. */
            environment_bytes += trace_bytes;
            short_environment[environment_bytes - 1] = 0;
            environment = short_environment;
        }
    }
    chars += environment_bytes;
    size = sizeof(*params) + chars * sizeof(WCHAR);

    if (!(params = calloc( 1, size ))) return NULL;
    params->AllocationSize = size;
    params->Size = size;
    params->Flags = PROCESS_PARAMS_FLAG_NORMALIZED;
    /* The Switch runtime presents one foreground desktop application.  Use
     * the standard Win32 startup hint so applications maximize their own
     * top-level window while dialogs and child windows keep normal sizing. */
    params->dwFlags = STARTF_USESHOWWINDOW;
    params->wShowWindow = SW_SHOWMAXIMIZED;
    params->ProcessGroupId = GetCurrentProcessId();

    cursor = (WCHAR *)(params + 1);
    put_process_string( &cursor, &params->CurrentDirectory.DosPath, current_dir );
    put_process_string( &cursor, &params->DllPath, dll_path );
    put_process_string( &cursor, &params->ImagePathName, dos_path );
    put_process_string( &cursor, &params->CommandLine, cmdline_str );
    put_process_string( &cursor, &params->WindowTitle, dos_path );
    put_process_string( &cursor, main_nt_name, nt_path );
    params->Environment = cursor;
    for (i = 0; i < environment_bytes; i++)
        *cursor++ = (unsigned char)environment[i];
    params->EnvironmentSize = environment_bytes * sizeof(WCHAR);

    params->hStdInput = runtime_open_std_file( FX_NULL_PATH, GENERIC_READ, FILE_OPEN_IF );
    params->hStdOutput = runtime_open_std_file( FX_NULL_PATH, GENERIC_WRITE, FILE_OVERWRITE_IF );
    params->hStdError = runtime_open_std_file( FX_NULL_PATH, GENERIC_WRITE, FILE_OVERWRITE_IF );
    log_line( "[STDIO] stdin=%p stdout=%p stderr=%p (debug capture)",
              params->hStdInput, params->hStdOutput, params->hStdError );
    horizon_mark_std_stream( params->hStdOutput, 1 );
    horizon_mark_std_stream( params->hStdError, 2 );
    return params;
}

static void runtime_init_peb_process( TEB *teb, void *module,
                                      RTL_USER_PROCESS_PARAMETERS *params )
{
    PEB *peb = teb->Peb;

    peb->ImageBaseAddress           = module;
    peb->ProcessParameters          = params;
    peb->OSMajorVersion             = 10;
    peb->OSMinorVersion             = 0;
    peb->OSBuildNumber              = 19045;
    peb->OSPlatformId               = VER_PLATFORM_WIN32_NT;
    peb->ImageSubSystem             = main_image_info.SubSystemType;
    peb->ImageSubSystemMajorVersion = main_image_info.MajorSubsystemVersion;
    peb->ImageSubSystemMinorVersion = main_image_info.MinorSubsystemVersion;
}

static int dll_name_matches( const char *loaded, const char *wanted )
{
    return !strcasecmp( loaded, wanted );
}

static struct runtime_module *find_module_by_name( const char *name )
{
    unsigned int i;

    for (i = 0; i < module_count; i++)
        if (dll_name_matches( modules[i].name, name )) return &modules[i];
    return NULL;
}

static void *rva_ptr( const struct runtime_module *module, DWORD rva, SIZE_T bytes )
{
    if (!rva || rva >= module->size) return NULL;
    if (bytes > module->size - rva) return NULL;
    return (char *)module->base + rva;
}

static IMAGE_NT_HEADERS64 *runtime_nt_headers( void *module )
{
    IMAGE_DOS_HEADER *dos = module;

    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return NULL;
    return (IMAGE_NT_HEADERS64 *)((char *)module + dos->e_lfanew);
}

static unsigned int map_pe_image( const char *path, void **module, SIZE_T *view_size )
{
    HANDLE file = 0, section = 0;
    unsigned int status;

    *module = NULL;
    *view_size = 0;

    status = runtime_open_exe( path, &file );
    if (status) return status;

    status = NtCreateSection( &section, SECTION_MAP_READ | SECTION_MAP_EXECUTE | SECTION_QUERY,
                              NULL, NULL, PAGE_EXECUTE_READ, SEC_IMAGE, file );
    if (!status)
    {
        status = NtMapViewOfSection( section, NtCurrentProcess(), module, 0, 0, NULL,
                                     view_size, ViewShare, 0, PAGE_EXECUTE_READ );
        close_handle_object( section );
    }
    close_handle_object( file );
    return status;
}

static struct runtime_module *register_module( const char *path, void *base, SIZE_T size, int is_main )
{
    struct runtime_module *module;
    IMAGE_NT_HEADERS64 *nt;

    if (module_count >= MAX_RUNTIME_MODULES)
    {
        log_line( "[FAIL] module table full" );
        return NULL;
    }

    nt = runtime_nt_headers( base );
    if (!nt || nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        log_line( "[FAIL] %s mapped image does not look like PE32+", path );
        return NULL;
    }

    module = &modules[module_count++];
    memset( module, 0, sizeof(*module) );
    snprintf( module->path, sizeof(module->path), "%s", path );
    snprintf( module->name, sizeof(module->name), "%s", path_basename( path ) );
    path_dirname( path, module->dir, sizeof(module->dir) );
    module->base = base;
    module->size = size;
    module->nt = nt;
    module->is_main = is_main;

    log_line( "[LOAD] %s base=%p size=0x%lx entry=0x%x",
              module->name, module->base, (unsigned long)module->size,
              module->nt->OptionalHeader.AddressOfEntryPoint );
    return module;
}

static int find_dll_path( const struct runtime_module *parent, const char *dll, char *path, size_t size )
{
    if (parent && join_path( path, size, parent->dir, dll ) && file_exists( path )) return 1;
    if (join_path( path, size, WINE_SYSTEM_DIR, dll ) && file_exists( path )) return 1;
    if (join_path( path, size, WINE_DRIVE_C, dll ) && file_exists( path )) return 1;
    if (join_path( path, size, RUNTIME_DIR, dll ) && file_exists( path )) return 1;
    return 0;
}

static struct runtime_module *load_dll_module( const struct runtime_module *parent, const char *dll,
                                               struct import_stats *stats )
{
    char path[512];
    void *base;
    SIZE_T size;
    unsigned int status;
    struct runtime_module *module;

    if ((module = find_module_by_name( dll ))) return module;
    if (!find_dll_path( parent, dll, path, sizeof(path) ))
    {
        log_line( "[MISS] DLL %s not found in local runtime paths", dll );
        stats->missing_dlls++;
        return NULL;
    }

    status = map_pe_image( path, &base, &size );
    if (status)
    {
        log_line( "[FAIL] load DLL %s status=%08x", path, status );
        stats->missing_dlls++;
        return NULL;
    }

    module = register_module( path, base, size, 0 );
    if (module) stats->loaded_dlls++;
    return module;
}

static void *resolve_forwarder( const struct runtime_module *parent, const char *forwarder,
                                struct import_stats *stats, int depth );

static void *resolve_export( const struct runtime_module *module, const char *name, WORD ordinal,
                             const struct runtime_module *parent, struct import_stats *stats, int depth )
{
    const IMAGE_DATA_DIRECTORY *dir = &module->nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    IMAGE_EXPORT_DIRECTORY *exports;
    DWORD *functions, *names;
    WORD *ordinals;
    DWORD function_rva = 0;
    DWORD index;
    unsigned int i;

    if (!dir->VirtualAddress || !dir->Size) return NULL;
    exports = rva_ptr( module, dir->VirtualAddress, sizeof(*exports) );
    if (!exports) return NULL;

    functions = rva_ptr( module, exports->AddressOfFunctions, exports->NumberOfFunctions * sizeof(*functions) );
    names = rva_ptr( module, exports->AddressOfNames, exports->NumberOfNames * sizeof(*names) );
    ordinals = rva_ptr( module, exports->AddressOfNameOrdinals, exports->NumberOfNames * sizeof(*ordinals) );
    if (!functions || (!names && exports->NumberOfNames) || (!ordinals && exports->NumberOfNames)) return NULL;

    if (name)
    {
        for (i = 0; i < exports->NumberOfNames; i++)
        {
            const char *export_name = rva_ptr( module, names[i], 1 );

            if (!export_name || strcmp( export_name, name )) continue;
            index = ordinals[i];
            if (index >= exports->NumberOfFunctions) return NULL;
            function_rva = functions[index];
            break;
        }
        if (!function_rva) return NULL;
    }
    else
    {
        if (ordinal < exports->Base) return NULL;
        index = ordinal - exports->Base;
        if (index >= exports->NumberOfFunctions) return NULL;
        function_rva = functions[index];
    }

    if (function_rva >= dir->VirtualAddress && function_rva < dir->VirtualAddress + dir->Size)
    {
        const char *forwarder = rva_ptr( module, function_rva, 1 );

        if (!forwarder) return NULL;
        stats->forwarded++;
        return resolve_forwarder( parent, forwarder, stats, depth + 1 );
    }

    return rva_ptr( module, function_rva, 1 );
}

static void *resolve_forwarder( const struct runtime_module *parent, const char *forwarder,
                                struct import_stats *stats, int depth )
{
    char dll[128], name[128];
    const char *dot = strrchr( forwarder, '.' );
    struct runtime_module *module;

    if (!dot || dot == forwarder || depth > MAX_IMPORT_DEPTH) return NULL;
    if ((size_t)(dot - forwarder) >= sizeof(dll)) return NULL;
    memcpy( dll, forwarder, dot - forwarder );
    dll[dot - forwarder] = 0;
    if (!strchr( dll, '.' )) strncat( dll, ".dll", sizeof(dll) - strlen(dll) - 1 );
    snprintf( name, sizeof(name), "%s", dot + 1 );

    module = load_dll_module( parent, dll, stats );
    if (!module) return NULL;
    if (name[0] == '#') return resolve_export( module, NULL, (WORD)strtoul( name + 1, NULL, 10 ),
                                               parent, stats, depth + 1 );
    return resolve_export( module, name, 0, parent, stats, depth + 1 );
}

static int write_iat_entry( ULONGLONG *slot, void *value )
{
    void *protect_base = (void *)((uintptr_t)slot & ~(uintptr_t)0xfff);
    SIZE_T protect_size = ((uintptr_t)slot - (uintptr_t)protect_base) + sizeof(*slot);
    ULONG old_protect = 0;
    unsigned int status;

    status = NtProtectVirtualMemory( NtCurrentProcess(), &protect_base, &protect_size,
                                     PAGE_READWRITE, &old_protect );
    if (status)
    {
        log_line( "[FAIL] NtProtectVirtualMemory(IAT) status=%08x", status );
        return 0;
    }

    *slot = (ULONGLONG)(uintptr_t)value;

    status = NtProtectVirtualMemory( NtCurrentProcess(), &protect_base, &protect_size,
                                     old_protect, &old_protect );
    if (status) log_line( "[WARN] restore IAT protection status=%08x", status );
    return 1;
}

static void __attribute__((unused)) resolve_module_imports( struct runtime_module *module,
                                                            struct import_stats *stats, int depth )
{
    const IMAGE_DATA_DIRECTORY *dir = &module->nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    IMAGE_IMPORT_DESCRIPTOR *desc;
    unsigned int desc_count = 0;

    if (module->imports_scanned || module->resolving_imports) return;
    if (depth > MAX_IMPORT_DEPTH)
    {
        log_line( "[MISS] import recursion limit at %s", module->name );
        stats->unresolved++;
        return;
    }

    module->resolving_imports = 1;
    if (!dir->VirtualAddress || !dir->Size)
    {
        module->imports_scanned = 1;
        module->resolving_imports = 0;
        return;
    }

    desc = rva_ptr( module, dir->VirtualAddress, sizeof(*desc) );
    if (!desc)
    {
        log_line( "[FAIL] invalid import directory in %s", module->name );
        stats->unresolved++;
        module->resolving_imports = 0;
        return;
    }

    for (; desc->Name || desc->FirstThunk || desc->OriginalFirstThunk; desc++, desc_count++)
    {
        const char *dll_name;
        IMAGE_THUNK_DATA64 *lookup, *iat;
        DWORD lookup_rva;
        struct runtime_module *dll_module;
        unsigned int thunk_count = 0;

        if (desc_count > 512)
        {
            log_line( "[FAIL] too many import descriptors in %s", module->name );
            stats->unresolved++;
            break;
        }

        dll_name = rva_ptr( module, desc->Name, 1 );
        if (!dll_name)
        {
            log_line( "[FAIL] invalid import DLL name in %s", module->name );
            stats->unresolved++;
            continue;
        }

        stats->dlls++;
        log_line( "[IMPORT] %s -> %s", module->name, dll_name );
        dll_module = load_dll_module( module, dll_name, stats );
        if (!dll_module)
        {
            stats->unresolved++;
            continue;
        }

        resolve_module_imports( dll_module, stats, depth + 1 );

        lookup_rva = desc->OriginalFirstThunk ? desc->OriginalFirstThunk : desc->FirstThunk;
        lookup = rva_ptr( module, lookup_rva, sizeof(*lookup) );
        iat = rva_ptr( module, desc->FirstThunk, sizeof(*iat) );
        if (!lookup || !iat)
        {
            log_line( "[FAIL] invalid thunk table for %s in %s", dll_name, module->name );
            stats->unresolved++;
            continue;
        }

        for (; lookup->u1.AddressOfData; lookup++, iat++, thunk_count++)
        {
            const char *import_name = NULL;
            WORD ordinal = 0;
            void *target;

            if (thunk_count > 8192)
            {
                log_line( "[FAIL] too many thunks for %s in %s", dll_name, module->name );
                stats->unresolved++;
                break;
            }

            stats->imports++;
            if (IMAGE_SNAP_BY_ORDINAL64( lookup->u1.Ordinal ))
            {
                ordinal = IMAGE_ORDINAL64( lookup->u1.Ordinal );
                target = resolve_export( dll_module, NULL, ordinal, module, stats, depth + 1 );
            }
            else
            {
                IMAGE_IMPORT_BY_NAME *by_name = rva_ptr( module, (DWORD)lookup->u1.AddressOfData,
                                                          sizeof(*by_name) );

                if (!by_name)
                {
                    log_line( "[MISS] invalid import name rva=0x%llx in %s",
                              (unsigned long long)lookup->u1.AddressOfData, module->name );
                    stats->unresolved++;
                    continue;
                }
                import_name = by_name->Name;
                target = resolve_export( dll_module, import_name, 0, module, stats, depth + 1 );
            }

            if (!target)
            {
                if (import_name) log_line( "[MISS] %s!%s", dll_name, import_name );
                else log_line( "[MISS] %s ordinal %u", dll_name, ordinal );
                stats->unresolved++;
                continue;
            }

            if (write_iat_entry( &iat->u1.Function, target ))
            {
                stats->bound++;
                if (import_name) log_line( "[BIND] %s!%s -> %p", dll_name, import_name, target );
                else log_line( "[BIND] %s ordinal %u -> %p", dll_name, ordinal, target );
            }
            else stats->unresolved++;
        }
    }

    module->imports_scanned = 1;
    module->resolving_imports = 0;
}

/* Establish the process machine before server initialization and SEC_IMAGE. */
static NTSTATUS runtime_target_machine( const char *path, USHORT *machine )
{
    IMAGE_DOS_HEADER dos;
    struct { DWORD signature; IMAGE_FILE_HEADER file; WORD magic; } nt;
    FILE *file = fopen( path, "rb" );
    NTSTATUS status = STATUS_INVALID_IMAGE_FORMAT;
    if (!file) return STATUS_OBJECT_NAME_NOT_FOUND;
    if (fread( &dos, sizeof(dos), 1, file ) == 1 && dos.e_magic == IMAGE_DOS_SIGNATURE &&
        dos.e_lfanew >= sizeof(dos) && !fseek( file, dos.e_lfanew, SEEK_SET ) &&
        fread( &nt, sizeof(nt), 1, file ) == 1 && nt.signature == IMAGE_NT_SIGNATURE)
    {
        if ((nt.file.Machine == IMAGE_FILE_MACHINE_ARM64 && nt.magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
#if defined(WINE_NX_FEX) || defined(WINE_NX_BOX64_INTERPRETER)
            || (nt.file.Machine == IMAGE_FILE_MACHINE_I386 && nt.magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
#endif
           ) { *machine = nt.file.Machine; status = STATUS_SUCCESS; }
    }
    fclose( file );
    return status;
}

#if defined(WINE_NX_FEX) || defined(WINE_NX_BOX64_INTERPRETER)
extern NTSTATUS wine_nx_init_wow64_peb( RTL_USER_PROCESS_PARAMETERS *, void * );
extern NTSTATUS wine_nx_prepare_wow64_ntdll( HMODULE, HMODULE );
extern NTSTATUS wine_nx_loader_prepare_wow64( HMODULE *, void ** );

static void *runtime_wow64_initialize;
extern void (*wine_nx_wow64_thread_start)( PRTL_THREAD_START_ROUTINE, void *, BOOL, TEB * );

static NTSTATUS runtime_init_x86_context( TEB *teb, void *entry, void *arg )
{
    I386_CONTEXT *ctx = get_cpu_area( IMAGE_FILE_MACHINE_I386 );
    XMM_SAVE_AREA32 fx = {0};
    if (!ctx || !get_wow_teb(teb) || !pLdrSystemDllInitBlock ||
        !pLdrSystemDllInitBlock->pRtlUserThreadStart || (ULONG_PTR)entry > 0xffffffff ||
        (ULONG_PTR)arg > 0xffffffff) return STATUS_INVALID_PARAMETER;
    memset( ctx, 0, sizeof(*ctx) );
    ctx->ContextFlags = CONTEXT_I386_ALL;
    ctx->Eax = PtrToUlong(entry); ctx->Ebx = PtrToUlong(arg);
    ctx->Esp = get_wow_teb(teb)->Tib.StackBase - 16;
    ctx->Eip = pLdrSystemDllInitBlock->pRtlUserThreadStart;
    ctx->SegCs = 0x23; ctx->SegDs = ctx->SegEs = ctx->SegGs = ctx->SegSs = 0x2b;
    ctx->SegFs = 0x53; ctx->EFlags = 0x202;
    ctx->FloatSave.ControlWord = 0x27f; ctx->FloatSave.TagWord = 0xffff;
    fx.ControlWord = 0x27f; fx.MxCsr = 0x1f80;
    memcpy( ctx->ExtendedRegisters, &fx, sizeof(fx) );
    return STATUS_SUCCESS;
}

static void runtime_start_x86_thread( PRTL_THREAD_START_ROUTINE entry, void *arg, BOOL suspend, TEB *teb )
{
    NTSTATUS status;
    if (suspend || !runtime_wow64_initialize) status = STATUS_NOT_SUPPORTED;
    else status = runtime_init_x86_context( teb, (void *)entry, arg );
    log_line( "[WOW64 THREAD] entry=%p TEB32=%p status=%08x", entry, get_wow_teb(teb), status );
    if (!status) call_pe_entry_point( runtime_wow64_initialize );
}

extern void wine_nx_load_apiset_dll(void);

static NTSTATUS runtime_start_wow64( void *module, void *entry,
                                     RTL_USER_PROCESS_PARAMETERS *params,
                                     const UNICODE_STRING *main_nt_name, BOOL autorun )
{
    HMODULE native, guest = NULL;
    void *initialize = NULL;
    SIZE_T size;
    NTSTATUS status;
    I386_CONTEXT *ctx;
    TEB *teb = NtCurrentTeb();
    status = wine_nx_init_wow64_peb( params, module );
    log_line( "[WOW64] PEB32 status=%08x", status );
    if (status) return status;
    /* Both PEBs point at the one schema, so it goes after the 32-bit PEB. */
    wine_nx_load_apiset_dll();
    log_line( "[WOW64] api set schema=%p", teb->Peb->ApiSetMap );
    status = wine_nx_loader_bootstrap( main_nt_name );
    log_line( "[WOW64] native loader bootstrap status=%08x", status );
    if (status) return status;
    status = wine_nx_loader_prepare_wow64( &native, &initialize );
    log_line( "[WOW64] native DLLs status=%08x", status );
    if (status) return status;
    status = map_pe_image( WINE_DRIVE_C "/windows/syswow64/ntdll.dll", (void **)&guest, &size );
    if (status) return status;
    /* ntdll cannot relocate itself (cf. load_wow64_ntdll); the main image is
     * relocated by the x86 loader because it is the PEB's ImageBaseAddress. */
    if ((status = virtual_relocate_module( guest ))) return status;
    if ((ULONG_PTR)guest > 0xffffffff || size > 0x100000000ULL - (ULONG_PTR)guest)
        return STATUS_INVALID_ADDRESS;
    status = wine_nx_prepare_wow64_ntdll( native, guest );
    log_line( "[WOW64] guest ntdll=%p init block status=%08x", guest, status );
    if (status) return status;
    status = init_thread_stack( teb, 0x7fffffff, main_image_info.MaximumStackSize,
                                 main_image_info.CommittedStackSize );
    if (status) return status;
    status = runtime_init_x86_context( teb, entry, wow_peb );
    if (status) return status;
    ctx = get_cpu_area( IMAGE_FILE_MACHINE_I386 );
    runtime_wow64_initialize = initialize;
    wine_nx_wow64_thread_start = runtime_start_x86_thread;
    log_line( "[WOW64] loader ready: TEB32=%p stack=%08x entry=%08x", get_wow_teb(teb), ctx->Esp, ctx->Eax );
    if (autorun)
    {
        s32 priority = -1;
        Result rc;

        /* Horizon round-robins only priority 59 on cores 0-2 (every 10 ms);
         * libnx creates every worker at 59. Left at hbloader's higher priority,
         * a main thread spinning on a lock (e.g. an RtlWaitOnAddress bucket)
         * never lets a worker holding it on the same core run. */
        svcGetThreadPriority( &priority, CUR_THREAD_HANDLE );
        rc = svcSetThreadPriority( CUR_THREAD_HANDLE, 0x3b );
        log_line( "[WOW64] main thread priority %d -> 59 rc=%x", (int)priority, rc );

        /* Wow64LdrpInitialize currently ignores its native context argument.
         * It changes the saved x86 PC to LdrInitializeThunk and never returns. */
        log_line( "[WOW64] entering Wine's x86 LdrInitializeThunk via ARM64 wow64.dll" );
        wine_nx_thread_register( 'w', HandleToULong( teb->ClientId.UniqueThread ), teb );
        call_pe_entry_point( initialize );
        return STATUS_UNSUCCESSFUL;
    }
    return STATUS_SUCCESS;
}
#endif

static int runtime_describe_image( void *module, SIZE_T size, void **entry )
{
    IMAGE_NT_HEADERS64 *nt = runtime_nt_headers( module );
    IMAGE_NT_HEADERS32 *nt32 = (IMAGE_NT_HEADERS32 *)nt;
    IMAGE_DATA_DIRECTORY *imports;
    BOOL guest32;

    if (!nt || nt->Signature != IMAGE_NT_SIGNATURE ||
        (nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC &&
         nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC))
    {
        log_line( "[FAIL] mapped image has no recognized PE optional header" );
        return 0;
    }

    guest32 = nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC;
#define IMAGE_FIELD(name) (guest32 ? nt32->OptionalHeader.name : nt->OptionalHeader.name)
    imports = guest32 ? &nt32->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT] :
                        &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    *entry = (char *)module + IMAGE_FIELD(AddressOfEntryPoint);

    main_image_info.TransferAddress = *entry;
    main_image_info.MaximumStackSize = IMAGE_FIELD(SizeOfStackReserve);
    main_image_info.CommittedStackSize = IMAGE_FIELD(SizeOfStackCommit);
    main_image_info.SubSystemType = IMAGE_FIELD(Subsystem);
    main_image_info.MajorSubsystemVersion = IMAGE_FIELD(MajorSubsystemVersion);
    main_image_info.MinorSubsystemVersion = IMAGE_FIELD(MinorSubsystemVersion);
    main_image_info.MajorOperatingSystemVersion = IMAGE_FIELD(MajorOperatingSystemVersion);
    main_image_info.MinorOperatingSystemVersion = IMAGE_FIELD(MinorOperatingSystemVersion);
    main_image_info.ImageCharacteristics = nt->FileHeader.Characteristics;
    main_image_info.DllCharacteristics = IMAGE_FIELD(DllCharacteristics);
    main_image_info.Machine = nt->FileHeader.Machine;
    main_image_info.ImageContainsCode = TRUE;
    main_image_info.ImageFlags = 0;
    if (IMAGE_FIELD(DllCharacteristics) & IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE)
        main_image_info.ImageDynamicallyRelocated = 1;
    main_image_info.LoaderFlags = IMAGE_FIELD(LoaderFlags);
    main_image_info.ImageFileSize = IMAGE_FIELD(SizeOfImage);
    main_image_info.CheckSum = IMAGE_FIELD(CheckSum);

    log_line( "[IMAGE] base=%p size=0x%lx preferred=0x%llx entry_rva=0x%x machine=0x%x",
              module, (unsigned long)size,
              (unsigned long long)IMAGE_FIELD(ImageBase),
              IMAGE_FIELD(AddressOfEntryPoint), nt->FileHeader.Machine );
    log_line( "[IMAGE] subsystem=%u dll_char=0x%x imports=0x%x/0x%x sections=%u",
              IMAGE_FIELD(Subsystem), IMAGE_FIELD(DllCharacteristics),
              imports->VirtualAddress, imports->Size, nt->FileHeader.NumberOfSections );
    return 1;
#undef IMAGE_FIELD
}

/* Controller diagnostics are owned by the FEXTendo Gamepad tile. */

int wine_nx_pes13_registry_enabled;

int main( int argc, char **argv )
{
    char target[512] = DEFAULT_TARGET;
    TEB *teb;
    void *module = NULL;
    void *entry = NULL;
    SIZE_T view_size = 0;
    struct runtime_module *main_module;
    RTL_USER_PROCESS_PARAMETERS *params;
    UNICODE_STRING main_nt_name;
    char dos_path[512];
    unsigned int status;
    unsigned int ldr_status = STATUS_INVALID_IMAGE_FORMAT;
    unsigned int attach_status = STATUS_INVALID_IMAGE_FORMAT;
    const int autorun = 1;
    USHORT target_machine;
    fx_launch_memory_read(); /* Startup checker owns admission before Wine. */
    if (!fx_silent_io_init()) return 1;
    setenv("WINEDEBUG", "-all", 1);
    int sd_cache = wine_nx_sd_cache_install();  /* before any file on the card is opened */

    /* A forwarder only needs this NRO path; no target argument or next-load. */
    (void)argc;
    (void)argv;

    log_main_thread = pthread_self();
    log_main_thread_set = 1;
    /* Fextendo owns the initial display; debug output remains in the log. */
    mkdir( "sdmc:/switch", 0777 );
    mkdir( RUNTIME_DIR, 0777 );

    fx_thread_stack_init();
    mkdir( WINE_DRIVE_C, 0777 );
    mkdir( WINE_DRIVE_C "/windows", 0777 );
    mkdir( WINE_DRIVE_C "/windows/temp", 0777 );
    mkdir( WINE_SYSTEM_DIR, 0777 );
    /* Start required maintenance independently of a log file. */
    pthread_t maintenance;
    if (pthread_create(&maintenance, NULL, log_flusher, NULL)) {
        fx_native_error("Unable to start runtime maintenance. Close and relaunch.");
        return 1;
    }
    pthread_detach(maintenance);

    const int guest_tests = wine_nx_config_file_bool(RUNTIME_DIR "/run-guest-tests.txt", 0);
    __atomic_store_n(&fex_short_enabled, !guest_tests && log_flusher_running &&
        !wine_nx_config_file_bool(RUNTIME_DIR "/fex_short_trace_off", 0), __ATOMIC_RELEASE);
    log_line("[FEX3-SHORT] v1 enabled=%d threshold_us=20000 rows=256 jit_rows=128; fex_short_trace_off=1 disables; kinds 0=acquire 1=submit 2=fence 3=semaphore 5=alert_wait 6=present_map", fex_short_enabled);
    if (guest_tests) { if (!fx_launch_memory_validate()) return 0; consoleInit(NULL); wine_nx_console_active = 1; }
    else if (!fx_launcher_start()) return 0;


    fxt_low_window_report();
    const unsigned fex_profile = pes13_fex_select_performance_profile(guest_tests,
        wine_nx_config_file_bool(RUNTIME_DIR "/fex-fast.txt", 1),
        wine_nx_config_file_bool(RUNTIME_DIR "/fex-fastest.txt", 1),
        wine_nx_config_file_bool(RUNTIME_DIR "/fex-relaxed-vectors.txt", 0));
    pes13_fex_set_performance_profile(fex_profile);
    fex_game_timing_enabled = !guest_tests &&
        wine_nx_config_file_bool(RUNTIME_DIR "/fex-game-timing.txt", 0);
    log_line("[FEX3-GAME] enabled=%d; read-only 5s snapshots, periodic log batching", fex_game_timing_enabled);
    wine_nx_fex_targeted_wake = wine_nx_config_file_bool(RUNTIME_DIR "/fex-targeted-wake.txt", 0);
    log_line("[FEX3-SYNC] startup targeted=%d; shared start gates preserved; self-suspend isolated", wine_nx_fex_targeted_wake);
    log_line("[FEX3-RESUME] isolated self-suspend wake; final start-gate broadcast; 20ms recheck");
    log_line("[FEX3-SCALED] no diagnostic readback; blit submit failures propagate");
    log_line("[FEX3-SLEEP] v1 monotonic relative deadlines; no pre-sleep yield; zero/APC waits preserved");
    log_line("[FEX3-WARM] v1 routine FEX flush batching; pipeline CPU and driver-cache counters; no persistent FEX cache change");
    log_line("[FEX3-HANG] v2 capture after 3s no presents; includes idle workers, max 3 captures");
    if (guest_tests) snprintf(target, sizeof(target), "%s/fex-stress.exe", WINE_DRIVE_C);
    wine_nx_runtime_trace("[FEX3-MEM] v1 reserved-range recovery and self-thread cleanup query");
    wine_nx_runtime_trace("[FEX3-FD] v1 startup descriptors matched by original fd; keyed wakeups");
    wine_nx_runtime_trace("[FEX3-SUSPEND] Box64-style status passthrough; no injected 1ms delay");
    wine_nx_runtime_trace("[FEX3] isolated exception context preflight");
    wine_nx_runtime_trace("[FEX3-YIELD] same-core Sleep(0) experiment");
    fx_stage("Preparing your game...");
    if (!pes13_fex_context_preflight()) park_forever();
    if (guest_tests && !pes13_fex_fault_stress()) park_forever();
    if (setenv("WINEPREFIX", "/switch/pes13-fex", 1))
    { wine_nx_runtime_trace("[FEX2] environment setup failed"); park_forever(); }
    wine_nx_runtime_verbose = 0;
    wine_nx_production = wine_nx_config_file_bool(RUNTIME_DIR "/production.txt", 0);
    /* Pinned GPU buffers are CPU-cacheable unless gl-uncached.txt asks for the
     * old mapping, which is there to compare the two. */
    if (&wine_nx_nouveau_pin_cached && wine_nx_config_file_bool(RUNTIME_DIR "/gl-uncached.txt", 0))
        wine_nx_nouveau_pin_cached = 0;
    if (&wine_nx_nouveau_skip_clean && wine_nx_config_file_bool(RUNTIME_DIR "/gl-noclean.txt", 0))
        wine_nx_nouveau_skip_clean = 1;
    else if (&wine_nx_nouveau_skip_clean && wine_nx_config_file_bool(RUNTIME_DIR "/gl-clean-test.txt", 0))
        clean_alternates = 1;
    if (&wine_nx_nouveau_pin_cached && &wine_nx_nouveau_skip_clean)
        log_line( "[INIT] pinned GPU buffers %s, cache clean before submissions %s (gl-uncached.txt, gl-noclean.txt, gl-clean-test.txt)",
                  wine_nx_nouveau_pin_cached ? "cacheable" : "uncached",
                  wine_nx_nouveau_skip_clean ? "off" : clean_alternates ? "alternating from 60 s, 30 s off/30 s on" : "on" );
    wine_nx_fex_memory_budget_enabled = wine_nx_config_file_bool(RUNTIME_DIR "/fex_memory_budget", 0);
    log_line("[FEX3-MEMBUDGET] client_extension=%d; 0 uses standard DXVK no-budget fallback, 1 restores driver queries", wine_nx_fex_memory_budget_enabled);
    fex_gap_probe_enabled = wine_nx_config_file_bool(RUNTIME_DIR "/fex_gap_probe", 1);
    log_line("[FEX3-GAP] v1 enabled=%d threshold_us=50000 capacity=32; one thread tick query per Present", fex_gap_probe_enabled);
    log_line("[FEX3-MEMQUERY] v1 enabled=%d threshold_us=1000 capacity=32; native memory-properties2 queries, two CPU queries per call", fex_gap_probe_enabled);
    wine_nx_fex_yield_backoff = wine_nx_config_file_bool(RUNTIME_DIR "/fex_yield_backoff", 1);
    log_line("[FEX3-YIELD] v1 enabled=%d burst=64 window_us=2000 ineffective_us=2 pause_us=50",
             wine_nx_fex_yield_backoff);
    fex_jitlog_sync = wine_nx_config_file_bool(RUNTIME_DIR "/fex_jitlog_sync", 0);
    log_line("[FEX3-JITLOG] v1 mode=%s; bounded statistics queue; faults keep original path",
             fex_jitlog_sync ? "synchronous-control" : "async");
    wine_nx_fex_auto_core3 = wine_nx_config_file_bool(RUNTIME_DIR "/fex_auto_core3", 0);
    log_line("[FEX3-CORES] v1 automatic=%s; explicit guest affinity preserved",
             wine_nx_fex_auto_core3 ? "all granted cores (control)" : "prefer 0-2 (fallback if unavailable)");
    wine_nx_fex_balance_stable = wine_nx_config_file_bool(RUNTIME_DIR "/fex_balance_stable", 1);
    log_line("[FEX3-BALANCE] v1 stable=%d max_moves=1 pair_gain_gt_permille=50; projected registered loads only",
             wine_nx_fex_balance_stable);
    extern void wine_nx_fex_dxvk_configure(int requested,int automatic_core3);
    extern int wine_nx_fex_fast_api;
    wine_nx_fex_fast_api = !guest_tests && wine_nx_config_file_bool(RUNTIME_DIR "/fex_fast_api", 1);
    log_line("[FEX3-FASTAPI] v1 enabled=%d QPC/delay native gateway; live handler check; original clock, APC and deadlines", wine_nx_fex_fast_api);
    extern int wine_nx_fex_polling;
    wine_nx_fex_polling = !guest_tests && wine_nx_config_file_bool(RUNTIME_DIR "/fex_polling", 1);
    log_line("[FEX3-POLL] v1 enabled=%d counters=256 retained per-thread slots; yield shares 100ns monotonic samples; no clock scaling", wine_nx_fex_polling);
    const int fex_dxvk_balance = wine_nx_config_file_bool(RUNTIME_DIR "/fex_dxvk_balance", 1);
    const int fex_dxvk_legacy = wine_nx_config_file_bool(RUNTIME_DIR "/fex_dxvk_core3", 0);
    wine_nx_fex_dxvk_configure(!guest_tests && !fex_dxvk_balance && fex_dxvk_legacy, wine_nx_fex_auto_core3);
    log_line("[FEX3-DXVKPOLICY] v2 balance=%d legacy_core3=%d effective_offload=%d; balanced uses ordinary application worker placement and priority",
             fex_dxvk_balance, fex_dxvk_legacy, !guest_tests && !fex_dxvk_balance && fex_dxvk_legacy);
    if (wine_nx_config_file_bool(RUNTIME_DIR "/no-balance.txt", 0)) wine_nx_balance_enabled = 0;
    log_line( "[INIT] core balancing %s (no-balance.txt)", wine_nx_balance_enabled ? "on" : "off" );
    runtime_profile = wine_nx_config_file_bool(RUNTIME_DIR "/profile.txt", 0);
    read_key_map( RUNTIME_DIR "/keys.txt" );
    read_key_map( WINE_DRIVE_C "/PES13/pes2013.keys.txt" );
    wine_nx_pes13_keyboard_only = wine_nx_config_file_bool(RUNTIME_DIR "/controller-keyboard.txt", 0);
    wine_nx_pes13_gamepad_only = wine_nx_config_file_bool(RUNTIME_DIR "/controller-gamepad.txt", 0);
    if (wine_nx_pes13_keyboard_only) wine_nx_pes13_gamepad_only = 0;
    pes13_controller_trace_enabled = wine_nx_config_file_bool(RUNTIME_DIR "/controller-trace.txt", 0);
    log_line("[PES13-INPUT] policy=%s trace=%s production=%s (max 128 changes per source)",
             wine_nx_pes13_keyboard_only ? "keyboard-only" :
             wine_nx_pes13_gamepad_only ? "gamepad-only" : "auto-xinput",
             pes13_controller_trace_enabled ? "on" : "off",
             wine_nx_production ? "on" : "off");
    log_line("[PES13-INPUT] keyboard VK: B=%02x A=%02x Y=%02x X=%02x Plus=%02x Minus=%02x",
             wine_nx_pad_keys[WINE_NX_KEY_B], wine_nx_pad_keys[WINE_NX_KEY_A],
             wine_nx_pad_keys[WINE_NX_KEY_Y], wine_nx_pad_keys[WINE_NX_KEY_X],
             wine_nx_pad_keys[WINE_NX_KEY_PLUS], wine_nx_pad_keys[WINE_NX_KEY_MINUS]);
    /* Preserve the launcher's two-controller HID configuration throughout Wine startup. */
    if (wine_nx_config_file_bool(RUNTIME_DIR "/no-display-devices.txt", 0)) wine_nx_display_devices = 0;
    log_line( "[INIT] display devices %s (no-display-devices.txt)",
              wine_nx_display_devices ? "registered" : "off" );
    wine_nx_compositor_mode = 0;
    log_line( "[INIT] windows shown by %s (framebuffer.txt)",
              wine_nx_compositor_mode ? "the OpenGL compositor" : "the framebuffer" );
#ifdef WINE_NX_MESA_SWITCH
    /* This runtime links mesa-switch (build-mesa-switch.sh); vulkan-probe.txt
     * reports what its NVK offers, for Vulkan and DXVK (vulkan_probe.c). */
    {
        int vulkan_probe = wine_nx_config_file_bool(RUNTIME_DIR "/vulkan-probe.txt", 0);
        log_line("[PES13-VK] build=%s Mesa=26.2.2 commit=b297e230ef88c6c88df2561becf864f979f494a6", WINE_NX_RUNTIME_BUILD);

        log_line( "[INIT] Mesa from mesa-switch: OpenGL through nvc0, Vulkan through NVK; Vulkan probe %s (vulkan-probe.txt)",
                  vulkan_probe ? "on" : "off" );
        if (vulkan_probe)
        {
            extern void wine_nx_vulkan_probe( void );

            wine_nx_vulkan_probe();
        }
    }
#endif
    /* Launch PES directly, keeping the same console and GPU ownership as
     * the previously tested argv[1] startup path. Do not enter the SDL menu. */
    log_line("[FEX3] mode=%s; one NRO; target=%s", guest_tests ? "guest-stress" : "PES13", target);

    /* The program's own settings, written by the launcher next to it, over the global files. */
    {
        struct launcher_settings settings;
        struct launcher_kv kv;
        char settings_path[520];

        if (target[1] != ':' && launcher_settings_path( target, settings_path, sizeof(settings_path) ) &&
            launcher_kv_load( &kv, settings_path ) && kv.size)
        {
            launcher_settings_read( &kv, &settings );
            wine_nx_runtime_verbose = 0;
            runtime_profile = 0;
            if (settings.framebuffer >= 0) wine_nx_compositor_mode = !settings.framebuffer;
#ifdef WINE_NX_MESA_SWITCH
            runtime_d3d9_dxvk = settings.dxvk;
#endif
            log_line( "[SETTINGS] %s: verbose %s, profiler %s, windows %s, Direct3D 9 %s", settings_path,
                      settings.verbose < 0 ? "global" : settings.verbose ? "on" : "off",
                      settings.profile < 0 ? "global" : settings.profile ? "on" : "off",
                      settings.framebuffer < 0 ? "global" : settings.framebuffer ? "framebuffer" : "compositor",
#ifdef WINE_NX_MESA_SWITCH
                      settings.dxvk ? "DXVK from C:\\dxvk" : "Wine" );
#else
                      settings.dxvk ? "Wine (DXVK needs the Vulkan runtime)" : "Wine" );
#endif
        }
    }

    log_line( "wine-nx-runtime: generic Wine ntdll PE loader path" );
    log_line( "[BUILD] %s", WINE_NX_RUNTIME_BUILD );
    {
        extern int wine_nx_pes13_preload_report(void);
        if (!wine_nx_pes13_preload_report()) park_forever();
        /* Keep Wine's own unconstrained bootstrap allocations out as well. */
        if (setenv( "WINEPRELOADRESERVE", "400000-1c9a000", 1 ))
        {
            log_line( "[PES13-VA] could not set Wine preload exclusion" );
            park_forever();
        }
        log_line( "[PES13-VA] Wine preload exclusion=400000-1c9a000" );
    }
    log_line( "[SDCACHE] %s", sd_cache ? "sdmc reads cached: 128 KB chunks, 8 per file, 32 MB in all"
                                      : "no sdmc device; reads are not cached" );
    log_line( "[INIT] verbose traces %s (verbose.txt)", wine_nx_runtime_verbose ? "on" : "off" );
    /* Dedicated FEX sampler opt-in overrides inherited Box64 profile flags. */
    runtime_profile = !guest_tests && wine_nx_config_file_bool(RUNTIME_DIR "/fex_hot_profile", 0);
    log_line("[FEX3-HOT] enabled=%d sample_period_ms=50 targets=2; sampled residency includes waits; diagnostic only", runtime_profile);
    log_line( "[INIT] profiler %s (profile.txt)", runtime_profile ? "on" : "off" );
    log_line( "[INIT] windows shown by %s", wine_nx_compositor_mode ? "the OpenGL compositor" : "the framebuffer" );
    /* Start profiling only when enabled in the PES configuration. */
    if (runtime_profile)
    {
        extern void wine_nx_profile_start( void );
        wine_nx_profile_start();
    }
    log_line( "[TARGET] %s", target );
    wine_nx_pes13_registry_enabled = !guest_tests;
    log_line( "[PES13-REG] installation metadata %s", wine_nx_pes13_registry_enabled ? "enabled" : "disabled" );

    status = runtime_target_machine( target, &target_machine );
    if (status || (status = horizon_set_process_machine( target_machine )))
    {
        log_line( "[FAIL] target machine status=%08x", status );
        park_forever();
    }
    main_image_info.Machine = target_machine;
    fex_cache_prepare_directory();
    fx_stage("Loading game files...");
    wine_nx_runtime_platform_init();
    log_line( "[INIT] Wine paths/unix bridge ready" );
    virtual_init();
    log_line( "[INIT] virtual memory ready" );

    /* TEMPORARY: verify __libnx_exception_handler wiring. Set to 0 to disable. */
#define WINE_NX_TEST_FAULT 0
#if WINE_NX_TEST_FAULT
    log_line( "[TEST] about to deliberately deref NULL to verify exception handler" );
    fflush( log_file );
    {
        volatile int *null_ptr = (volatile int *)(uintptr_t)0;
        volatile int observed = *null_ptr;
        log_line( "[TEST] NULL deref did NOT fault, value=%d (handler not wired correctly)", observed );
    }
#endif
    wine_nx_runtime_environment_init();
    log_line( "[INIT] Wine NLS/environment ready" );
    teb = virtual_alloc_first_teb();
    if (!teb || NtCurrentTeb() != teb || !teb->Peb)
    {
        log_line( "[FAIL] virtual_alloc_first_teb" );
        park_forever();
    }
    /* Upstream's start_main_thread does this; without it the PEB (and the
     * WoW64 PEB copied from it) reports zero processors to GetSystemInfo. */
    init_cpu_info();
    /* Upstream's dbg_init also copies the debug channels to the page after
     * the WoW64 PEB, where the Windows-side ntdlls look them up. Left zeroed,
     * every channel is off there, so loader errors such as a missing DLL never
     * reach the log. Only the default entry is written: errors, and fixmes
     * with verbose traces. dbg_init itself is not called because it moves the
     * unix-side debug buffers into TEBs, which the runtime's threads lack. */
    {
        struct __wine_debug_channel *options = (void *)((char *)teb->Peb + 2 * page_size);

        options[0].name[0] = 0;
        /* Wine reports a good deal at warning level and returns quietly after
         * it, which is where wined3d refuses to start, so verbose runs want it. */
        options[0].flags = wine_nx_launch_debug_flags(NULL);
    }
    {
        unsigned long long total, used;

        horizon_get_memory_info( &total, &used );
        log_line( "[INIT] processors=%u memory=%llu MB used=%llu MB", (unsigned int)teb->Peb->NumberOfProcessors,
                  total >> 20, used >> 20 );
    }
    wine_nx_start_user_shared_data_clock();
    log_line( "[INIT] shared data clock initialized" );

    server_init_process();
    log_line( "[INIT] server process initialized" );
    status = runtime_init_process_done();
    if (status)
    {
        log_line( "[FAIL] init_process_done status=%08x", status );
        park_forever();
    }

    fx_stage("Starting PES13...");
    status = map_pe_image( target, &module, &view_size );
    if (status)
    {
        log_line( "[FAIL] map target status=%08x", status );
        park_forever();
    }

    if (runtime_describe_image( module, view_size, &entry ))
    {
        params = runtime_create_process_params( target, &main_nt_name, dos_path, sizeof(dos_path) );
        if (!params)
        {
            log_line( "[FAIL] process parameter allocation" );
            park_forever();
        }
        runtime_init_peb_process( teb, module, params );
        log_line( "[PEB] image=%s nt=\\??\\%s", dos_path, dos_path );

#if defined(WINE_NX_FEX) || defined(WINE_NX_BOX64_INTERPRETER)
        if (target_machine == IMAGE_FILE_MACHINE_I386)
        {
            status = runtime_start_wow64( module, entry, params, &main_nt_name, autorun );
            log_line( "[WOW64] startup status=%08x", status );
            park_forever();
        }
#endif
        main_module = register_module( target, module, view_size, 1 );
        if (main_module)
        {
            status = wine_nx_loader_bootstrap( &main_nt_name );
            log_line( "[LDR] bootstrap status=%08x", status );
            if (!status)
            {
                ldr_status = wine_nx_loader_fixup_main_imports();
                log_line( "[LDR] fixup_imports status=%08x", ldr_status );
                if (ldr_status && wine_nx_loader_last_import_dll()[0])
                    log_line( "[LDR] last failed import=%s status=%08x",
                              wine_nx_loader_last_import_dll(),
                              wine_nx_loader_last_import_status() );
                if (ldr_status && wine_nx_loader_last_open_path()[0])
                    log_line( "[LDR] last dll open=%s status=%08x",
                              wine_nx_loader_last_open_path(),
                              wine_nx_loader_last_open_status() );
                if (ldr_status && wine_nx_loader_last_export_diag()[0])
                    log_line( "[LDR] export diag=%s", wine_nx_loader_last_export_diag() );
                if (!ldr_status)
                {
                    attach_status = wine_nx_loader_attach_main();
                    log_line( "[LDR] process_attach status=%08x", attach_status );
                }
            }
        }
        log_line( "[READY] PE image is mapped by Wine ntdll; entry=%p", entry );
        if (autorun && !ldr_status && !attach_status)
        {
            log_line( "[RUN] run-entry.txt enabled; jumping to PE entry after Wine loader attach" );
            log_line( "[RUN] entry returned %d", call_pe_entry_point( entry ) );
        }
        else if (autorun)
            log_line( "[BLOCK] run-entry.txt enabled, but loader status import=%08x attach=%08x",
                      ldr_status, attach_status );
    }

    park_forever();
    return 0;
}

#include "fextendo_mesa_heap.h"
