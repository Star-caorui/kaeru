//
// SPDX-FileCopyrightText: 2026 Betterr <51264180+Star-caorui@users.noreply.github.com>
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Boot Loader Specification Type #1 entries (loader/entries/*.conf), read
// into the structures extlinux.conf fills. See lib/boot/bls.c.
//

#pragma once

#include <lib/boot/extlinux.h>
#include <lib/fs/ext4.h>

// One line of progress, as linux_log_t.
typedef void (*bls_log_t)(const char* line);

// Reads the entries under /loader/entries and /boot/loader/entries of fs
// into cfg, sorted as the specification says, the first being the
// default. Paths are made absolute. Returns the number of entries (0 if
// there are none), or a negative extlinux_err.
int bls_read(struct ext4_fs* fs, struct extlinux_config* cfg, bls_log_t log);

// UAPI.10 version comparison (systemd-analyze compare-versions): <0, 0 or
// >0 as a sorts before, with or after b.
int bls_vercmp(const char* a, const char* b);
