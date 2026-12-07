// SPDX-FileCopyrightText: 2026 Betterr <51264180+Star-caorui@users.noreply.github.com>
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Stand-in for the Linux header of this name, for lib/zstd (see its README).
#pragma once
#define swab32(x) __builtin_bswap32(x)
#define swab64(x) __builtin_bswap64(x)
