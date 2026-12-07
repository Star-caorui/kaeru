//
// SPDX-FileCopyrightText: 2026 Betterr <51264180+Star-caorui@users.noreply.github.com>
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// One-shot zstd decompression (lib/zstd: Linux's zstd, decompression
// only). No allocation: the caller hands over the workspace.
//

#pragma once

#include <stddef.h>

// Bytes of workspace kaeru_zstd_unpack() needs, 8 bytes aligned.
size_t kaeru_zstd_workspace_size(void);

// Unpacks the zstd frames at src (src_len bytes) into dst (at most
// dst_cap bytes), verifying their checksums. Returns the unpacked size, or
// -1 with *err set to zstd's reason.
long kaeru_zstd_unpack(void* dst, size_t dst_cap, const void* src, size_t src_len, void* ws,
                       size_t ws_len, const char** err);
