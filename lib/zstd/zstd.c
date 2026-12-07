//
// SPDX-FileCopyrightText: 2026 Betterr <51264180+Star-caorui@users.noreply.github.com>
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Linux's zstd decompressor as one unit, as lib/zstd/decompress_sources.h
// builds it, without the module glue (see README), and kaeru's interface
// to it (include/lib/zstd.h).
//

#define ZSTD_DISABLE_ASM 1
#define ZSTD_STATIC_LINKING_ONLY

#include "common/debug.c"
#include "common/entropy_common.c"
#include "common/error_private.c"
#include "common/fse_decompress.c"
#include "common/zstd_common.c"
#include "decompress/huf_decompress.c"
#include "decompress/zstd_ddict.c"
#include "decompress/zstd_decompress.c"
#include "decompress/zstd_decompress_block.c"

#include <lib/zstd.h>

size_t kaeru_zstd_workspace_size(void) {
    return (ZSTD_estimateDCtxSize() + 7) & ~(size_t)7;
}

long kaeru_zstd_unpack(void* dst, size_t dst_cap, const void* src, size_t src_len, void* ws,
                       size_t ws_len, const char** err) {
    ZSTD_DCtx* dctx = ZSTD_initStaticDCtx(ws, ws_len);
    size_t r;

    if (!dctx) {
        *err = "workspace too small";
        return -1;
    }
    r = ZSTD_decompressDCtx(dctx, dst, dst_cap, src, src_len);
    if (ZSTD_isError(r)) {
        *err = ZSTD_getErrorName(r);
        return -1;
    }
    return (long)r;
}
