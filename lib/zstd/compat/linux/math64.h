// SPDX-FileCopyrightText: 2026 Betterr <51264180+Star-caorui@users.noreply.github.com>
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Stand-in for the Linux header of this name, for lib/zstd (see its README).
#pragma once
#include <linux/types.h>
static inline u64 div_u64(u64 dividend, u32 divisor) { return dividend / divisor; }
