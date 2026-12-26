/* cnid_metad with a lock file of its own, so that it can run beside the
 * installed one */
#include "config.h"
#include <atalk/paths.h>
#undef _PATH_CNID_METAD_LOCK
#define _PATH_CNID_METAD_LOCK getenv("CNID_METAD_LOCK")
#include "../src/cnid_dbd/cnid_metad.c"
