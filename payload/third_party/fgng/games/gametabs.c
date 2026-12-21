/* gametabs.c - the list of NG tabs for games' own Settings menus (common/ng_gametab.h).
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include "../common/ng_gametab.h"

extern const struct ng_gametab ng_gametab_gta6;

const struct ng_gametab *const ng_gametabs[] = { &ng_gametab_gta6 };
const unsigned ng_gametab_count = sizeof ng_gametabs / sizeof ng_gametabs[0];
