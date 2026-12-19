/* Copyright 2026 Wine-NX contributors. LGPL-2.1-or-later.
 * The Switch controller behind Wine's XInput DLLs (dlls/xinput1_3/main.c) for
 * the 32-bit programs the runtime runs: player 1's pad, handheld or docked. */
#include <pthread.h>
#include <string.h>
#include <switch.h>
#include "fextendo_gamepad.h"
#include "ntstatus.h"
#define WIN32_NO_STATUS
#include "windef.h"
#include "winternl.h"
#include "xinput.h"
#include "wine/unixlib.h"
#include "../../dlls/xinput1_3/nx_pad.h"

_Static_assert( NX_PAD_A == HidNpadButton_A && NX_PAD_B == HidNpadButton_B && NX_PAD_X == HidNpadButton_X &&
                NX_PAD_Y == HidNpadButton_Y && NX_PAD_STICKL == HidNpadButton_StickL &&
                NX_PAD_STICKR == HidNpadButton_StickR && NX_PAD_L == HidNpadButton_L &&
                NX_PAD_R == HidNpadButton_R && NX_PAD_ZL == HidNpadButton_ZL && NX_PAD_ZR == HidNpadButton_ZR &&
                NX_PAD_PLUS == HidNpadButton_Plus && NX_PAD_MINUS == HidNpadButton_Minus &&
                NX_PAD_LEFT == HidNpadButton_Left && NX_PAD_UP == HidNpadButton_Up &&
                NX_PAD_RIGHT == HidNpadButton_Right && NX_PAD_DOWN == HidNpadButton_Down,
                "nx_pad.h button bits match libnx" );

/* When a program last read the pad through XInput, in system ticks. While it is
 * recent the runtime stops turning the pad into keys and mouse clicks
 * (wine_nx_pointer_poll in runtime.c), so the program does not get both. */
u64 wine_nx_xinput_last_poll;
extern int wine_nx_pes13_keyboard_only;
extern void wine_nx_pes13_input_trace(unsigned int source, uint64_t raw, unsigned int value, unsigned int mode);

static NTSTATUS nx_xinput_get_state_unix( void *args )
{
    struct nx_xinput_state_params *params = args;
    struct fx_pad_sample sample;
    params->connected = 0;
    memset(&params->state, 0, sizeof(params->state));
    if (wine_nx_pes13_keyboard_only || !fx_pads_game_state(params->index, &sample)) return STATUS_SUCCESS;
    nx_xinput_map(sample.buttons, sample.lx, sample.ly, sample.rx, sample.ry, &params->state.Gamepad);
    params->connected = 1;
    params->state.dwPacketNumber = sample.packet;
    __atomic_store_n(&wine_nx_xinput_last_poll, armGetSystemTick(), __ATOMIC_RELAXED);
    return STATUS_SUCCESS;
}

/* Rumble is not sent yet; the pad just has to be there. */
static NTSTATUS nx_xinput_set_state_unix( void *args )
{
    struct nx_xinput_vibration_params *params = args;
    struct nx_xinput_state_params state = { params->index };

    nx_xinput_get_state_unix( &state );
    params->connected = state.connected;
    return STATUS_SUCCESS;
}

const unixlib_entry_t wine_nx_xinput_wow64_unix_funcs[] =
{
    nx_xinput_get_state_unix,
    nx_xinput_set_state_unix,
};
C_ASSERT( ARRAY_SIZE(wine_nx_xinput_wow64_unix_funcs) == nx_xinput_funcs_count );
const unsigned int wine_nx_xinput_wow64_unix_count = ARRAY_SIZE(wine_nx_xinput_wow64_unix_funcs);
