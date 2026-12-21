/* patch_sets.c - the list of game patch tables (common/ng_patch.h). SPDX-License-Identifier: GPL-3.0-or-later */
#include "../common/ng_patch.h"

extern const struct ng_patch_set ng_patch_set_gta6;

const struct ng_patch_set *const ng_patch_sets[] = { &ng_patch_set_gta6 };
const unsigned ng_patch_set_count = sizeof ng_patch_sets / sizeof ng_patch_sets[0];
