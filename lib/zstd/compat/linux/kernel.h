// SPDX-FileCopyrightText: 2026 Betterr <51264180+Star-caorui@users.noreply.github.com>
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Stand-in for the Linux header of this name, for lib/zstd (see its README).
#pragma once
#include <linux/compiler.h>
#include <linux/types.h>
// zstd's asserts (ZSTD_DEPS_NEED_ASSERT) become WARN_ON(): nothing to warn on here.
#define WARN_ON(x) ((void)(x))
