// SPDX-License-Identifier: MIT
#include "co/flag.h"

DEF_bool(sync_enabled, true, "Enable sync");
DEF_int32(sync_offset, 3, "Offset");
DEF_int64(sync_epoch, 7, "Epoch");
DEF_uint32(sync_batch, 8, "Batch");
DEF_uint64(sync_total, 12, "Total");
DEF_double(sync_ratio, 0.5, "Ratio");
// tag::definition[]
DEF_string(sync_label, "night shift", "Job label");
// end::definition[]
