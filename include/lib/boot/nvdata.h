//
// SPDX-FileCopyrightText: 2026 Betterr <51264180+Star-caorui@users.noreply.github.com>
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The device's own data from MediaTek's nvdata partition, for Linux's
// devicetree: what Android's NVRAM daemon hands its Wi-Fi and Bluetooth
// drivers, passed the way a bootloader passes such data to mainline
// drivers. See lib/boot/nvdata.c.
//

#pragma once

#include <stdint.h>

#include <lib/boot/linux.h>

// Room nvdata_load() needs, page aligned.
#define NVDATA_SIZE 0x1000

// What nvdata_load() found and nvdata_fixup() passed on.
#define NVDATA_WIFI 0x1 // Wi-Fi NVRAM (calibration and MAC address)
#define NVDATA_BT 0x2   // Bluetooth address

// Reads the records from CONFIG_BOOT_LINUX_NVDATA_PARTITION into page
// (NVDATA_SIZE bytes), read only, without replaying the journal. Logs what
// it found; a missing partition or record only leaves it out.
void nvdata_load(void* page, linux_log_t log);

// Puts the records into the tree in buf, on the nodes with the configured
// compatibles. Sets *done to the NVDATA_* bits passed on. Returns 0 or a
// libfdt error. Safe with the MMU and caches off.
int nvdata_fixup(void* buf, const void* page, uint32_t* done);
