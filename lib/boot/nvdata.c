//
// SPDX-FileCopyrightText: 2026 Betterr <51264180+Star-caorui@users.noreply.github.com>
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The device's own data from MediaTek's nvdata partition, for Linux.
//
// nvdata is an ext4 file system Android's NVRAM daemon keeps; the records
// it hands the connectivity drivers sit under /APCFG/APRDEB:
//
//   WIFI     the Wi-Fi NVRAM: 2048 bytes the Wi-Fi firmware takes whole
//            (calibration, the MAC address at offset 4 after two version
//            words), then the record's 2-byte checksum
//   BT_Addr  the Bluetooth address in its first 6 bytes, most significant
//            first
//
// nvdata_load() reads them while the bootloader's storage works, into a
// page of the load region; nvdata_fixup() puts them into the tree Linux
// boots with, as a bootloader passes such data to mainline drivers:
//
//   Wi-Fi node      mediatek,nvram-data = the 2048 bytes (as mt76 takes
//                   mediatek,eeprom-data), and local-mac-address from
//                   them when it is a unicast address
//   Bluetooth node  local-bd-address, least significant byte first (the
//                   Bluetooth controller binding)
//
// The nodes are found by CONFIG_BOOT_LINUX_NVDATA_WIFI_COMPATIBLE and
// CONFIG_BOOT_LINUX_NVDATA_BT_COMPATIBLE; an empty one leaves that record
// out. nvdata is never written, and its journal is not replayed: a record
// changed since its last checkpoint may be read stale.
//

#include <lib/boot/nvdata.h>
#include <lib/common.h>
#include <lib/debug.h>
#include <lib/fs/ext4.h>
#include <lib/fs/ext4_part.h>
#include <lib/string.h>

// After kaeru's headers: it maps the string helpers to byte-wise ones.
#include <libfdt.h>

#define NVDATA_MAGIC 0x6E766474 // "nvdt"
#define WIFI_SIZE 2048
#define WIFI_RECORD (WIFI_SIZE + 2)
#define WIFI_MAC 4
#define ADDR_SIZE 6

struct nvdata_page {
    uint32_t magic;
    uint32_t found; // NVDATA_* bits
    uint8_t bt[8];  // As read: most significant byte first
    uint8_t wifi[WIFI_SIZE];
};

_Static_assert(sizeof(struct nvdata_page) <= NVDATA_SIZE, "nvdata page too small");

static void say(linux_log_t log, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
static void say(linux_log_t log, const char* fmt, ...) {
    char line[60];
    va_list ap;

    va_start(ap, fmt);
    npf_vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    log(line);
}

// Reads the first len bytes of path, which has to be size bytes long, or
// at least len bytes with size 0.
static int read_record(struct ext4_fs* fs, const char* path, void* out, uint32_t len,
                       uint64_t size, linux_log_t log) {
    struct ext4_file* file = NULL;
    uint64_t have;
    long n;
    int err;

    err = ext4_open(fs, path, &file);
    if (err) {
        say(log, "nvdata: %.30s: %s", path, ext4_strerror(err));
        return -1;
    }
    have = ext4_file_size(file);
    if (size ? have != size : have < len) {
        ext4_close(file);
        say(log, "nvdata: %.30s: %u bytes", path, (unsigned)have);
        return -1;
    }
    n = ext4_read(file, 0, out, len);
    ext4_close(file);
    if (n != (long)len) {
        say(log, "nvdata: %.30s: read failed", path);
        return -1;
    }
    return 0;
}

// Neither all zeros nor all ones, what an unset record holds.
static int is_set(const uint8_t* a) {
    uint8_t all_ones = 0xFF, any_one = 0;

    for (int i = 0; i < ADDR_SIZE; i++) {
        all_ones &= a[i];
        any_one |= a[i];
    }
    return any_one != 0 && all_ones != 0xFF;
}

void nvdata_load(void* page, linux_log_t log) {
    struct nvdata_page* p = page;
    struct ext4_dev dev;
    struct ext4_fs* fs = NULL;
    int err;

    memset(p, 0, sizeof(*p));
    p->magic = NVDATA_MAGIC;

    if (ext4_part_open(CONFIG_BOOT_LINUX_NVDATA_PARTITION, &dev)) {
        say(log, "nvdata: no partition %.20s", CONFIG_BOOT_LINUX_NVDATA_PARTITION);
        return;
    }
    err = ext4_mount(&dev, &fs);
    if (err) {
        say(log, "nvdata: %s", ext4_strerror(err));
        return;
    }
    if (ext4_needs_recovery(fs))
        say(log, "nvdata: journal not replayed, data may be stale");

    if (CONFIG_BOOT_LINUX_NVDATA_WIFI_COMPATIBLE[0] &&
        !read_record(fs, "/APCFG/APRDEB/WIFI", p->wifi, WIFI_SIZE, WIFI_RECORD, log))
        p->found |= NVDATA_WIFI;
    if (CONFIG_BOOT_LINUX_NVDATA_BT_COMPATIBLE[0] &&
        !read_record(fs, "/APCFG/APRDEB/BT_Addr", p->bt, ADDR_SIZE, 0, log)) {
        if (is_set(p->bt))
            p->found |= NVDATA_BT;
        else
            say(log, "nvdata: BT_Addr holds no address");
    }
    ext4_umount(fs);

    say(log, "nvdata: Wi-Fi NVRAM %s, Bluetooth address %s",
         p->found & NVDATA_WIFI ? "yes" : "no", p->found & NVDATA_BT ? "yes" : "no");
}

int nvdata_fixup(void* buf, const void* page, uint32_t* done) {
    const struct nvdata_page* p = page;
    const uint8_t* mac = p->wifi + WIFI_MAC;
    uint8_t addr[ADDR_SIZE];
    int node, err;

    *done = 0;
    if (p->magic != NVDATA_MAGIC)
        return 0;

    if (p->found & NVDATA_WIFI) {
        node = fdt_node_offset_by_compatible(buf, -1, CONFIG_BOOT_LINUX_NVDATA_WIFI_COMPATIBLE);
        if (node >= 0) {
            err = fdt_setprop(buf, node, "mediatek,nvram-data", p->wifi, WIFI_SIZE);
            // A unicast address that is set; the bit is the multicast one.
            if (!err && is_set(mac) && !(mac[0] & 1))
                err = fdt_setprop(buf, node, "local-mac-address", mac, ADDR_SIZE);
            if (err)
                return err;
            *done |= NVDATA_WIFI;
        }
    }

    if (p->found & NVDATA_BT) {
        node = fdt_node_offset_by_compatible(buf, -1, CONFIG_BOOT_LINUX_NVDATA_BT_COMPATIBLE);
        if (node >= 0) {
            for (int i = 0; i < ADDR_SIZE; i++)
                addr[i] = p->bt[ADDR_SIZE - 1 - i];
            err = fdt_setprop(buf, node, "local-bd-address", addr, ADDR_SIZE);
            if (err)
                return err;
            *done |= NVDATA_BT;
        }
    }
    return 0;
}
