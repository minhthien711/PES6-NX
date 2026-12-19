/* SPDX-License-Identifier: LGPL-2.1-or-later. Bounded startup work only. */
#ifndef FEXTENDO_STARTUP_CHECK_H
#define FEXTENDO_STARTUP_CHECK_H
#include "fextendo_install_check.h"
#include "fextendo_runtime_api.h"

/* Keep the same pinned catalog through recovery, repair and final recheck. */
static int fx_startup_check(struct fxr_job *job){
    if(!fx_install_check(job->root,job->error,sizeof(job->error)))return 0;
    if(!fx_runtime_check(job))return 0;
    if(!job->changed)return 1;
    snprintf(job->error,sizeof(job->error),"Runtime files are missing or changed. Recopy the verified PES6-Switch runtime.");
    return 0;
}

static int fx_high_allowed(int patch_active,int preset){return preset!=3||patch_active;}
#define FX_HIGH_LOCK_MESSAGE "High requires an active FEXTendo Patch and the updated PES13-FEXTendo HOME tile. Reboot into FEXTendo Patch, or select Medium/Low."
#endif
