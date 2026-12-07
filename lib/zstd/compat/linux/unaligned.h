// SPDX-FileCopyrightText: 2026 Betterr <51264180+Star-caorui@users.noreply.github.com>
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Stand-in for the Linux header of this name, for lib/zstd (see its README).
// As Linux does it: through packed structs, which the compiler reads and
// writes a byte at a time under -mno-unaligned-access. Little endian.
#pragma once
#include <linux/types.h>
#define __get_unaligned_t(type, ptr) \
    ({ const struct { type x; } __attribute__((__packed__)) *__pptr = (const void*)(ptr); __pptr->x; })
#define __put_unaligned_t(type, val, ptr) \
    do { struct { type x; } __attribute__((__packed__)) *__pptr = (void*)(ptr); __pptr->x = (val); } while (0)
#define get_unaligned(ptr) __get_unaligned_t(__typeof__(*(ptr)), (ptr))
#define put_unaligned(val, ptr) __put_unaligned_t(__typeof__(*(ptr)), (val), (ptr))
static inline u16 get_unaligned_le16(const void* p) { return __get_unaligned_t(u16, p); }
static inline u32 get_unaligned_le32(const void* p) { return __get_unaligned_t(u32, p); }
static inline u64 get_unaligned_le64(const void* p) { return __get_unaligned_t(u64, p); }
static inline u32 get_unaligned_be32(const void* p) { return __builtin_bswap32(__get_unaligned_t(u32, p)); }
static inline u64 get_unaligned_be64(const void* p) { return __builtin_bswap64(__get_unaligned_t(u64, p)); }
static inline void put_unaligned_le16(u16 v, void* p) { __put_unaligned_t(u16, v, p); }
static inline void put_unaligned_le32(u32 v, void* p) { __put_unaligned_t(u32, v, p); }
static inline void put_unaligned_le64(u64 v, void* p) { __put_unaligned_t(u64, v, p); }
static inline void put_unaligned_be32(u32 v, void* p) { __put_unaligned_t(u32, __builtin_bswap32(v), p); }
static inline void put_unaligned_be64(u64 v, void* p) { __put_unaligned_t(u64, __builtin_bswap64(v), p); }
