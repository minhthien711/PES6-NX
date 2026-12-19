/* LGPL-2.1-or-later. Offline PES6 runtime verification. */
#include "fextendo_runtime_fixer.h"
int fx_runtime_check(struct fxr_job *job){return fxr_check(job);}
unsigned fx_runtime_file_count(void){return FXR_COUNT;}
const char *fx_runtime_catalog_id(void){return FXR_CATALOG_ID;}
