//
// SPDX-FileCopyrightText: 2026 Betterr <51264180+Star-caorui@users.noreply.github.com>
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Boot Loader Specification Type #1 entries (UAPI.1), what kernel-install
// writes on Fedora and other systemd distributions:
//
//   $BOOT/loader/entries/<id>[+<left>[-<done>]].conf
//
// $BOOT is the partition the entries are on. When /boot is only a
// directory of the root file system, kernel-install treats it as $BOOT,
// so, as U-Boot's BLS bootmeth does, entries are looked for under both /
// and /boot/, and the paths in an entry are taken from the prefix it was
// found under.
//
// Each file is lines of "key value"; "#" starts a comment line. Read:
//
//   title          the entry's name in logs (as MENU LABEL)
//   version        for sorting
//   machine-id     for sorting
//   sort-key       for sorting
//   linux          the kernel
//   initrd         may repeat: all are loaded, in order
//   options        may repeat: joined with spaces, the command line
//   devicetree     the tree; without it the board's FDTFILE is looked for
//                  in the directories distributions install trees to
//                  (dtb-<version>/, /usr/lib/modules/<version>/dtb/,
//                  /usr/lib/linux-image-<version>/, dtb/, dtbs/)
//   devicetree-overlay  not supported, only noted (as FDTOVERLAYS)
//   architecture   an entry for another one than AA64 is skipped
//   efi, uki, uki-url   entries for EFI programs are skipped
//
// Other keys are ignored. The entries are sorted as the specification
// says, and the first is the default:
//
//   1. entries whose boot counter is at zero tries left ("bad") go last;
//   2. two with sort-key: by sort-key, then machine-id (both ascending, as
//      strcmp), then version (descending, UAPI.10 comparison);
//   3. one with sort-key goes first;
//   4. else by the file name without .conf (descending, UAPI.10).
//
// An entry's label (for 'oem boot-once linux <label>') is its file name
// without .conf and without the boot counter. The counters are only read:
// a read-only bootloader cannot count tries down.
//

#include <lib/boot/bls.h>
#include <lib/common.h>
#include <lib/string.h>
#include <stage1/memory.h>

#define BLS_LIST_MAX (2 * EXTLINUX_MAX_ENTRIES)
#define BLS_FILE_MAX 255
#define BLS_FIELD_MAX 64
#define BLS_ID_MAX (32 + 1)

struct bls_meta {
    char file[BLS_FILE_MAX + 1]; // Without .conf, the counter kept (rule 4)
    char sort_key[BLS_FIELD_MAX];
    char machine_id[BLS_ID_MAX];
    char version[BLS_FIELD_MAX];
    uint8_t has_sort_key;
    uint8_t bad;
};

struct bls_listing {
    int prefix; // Index for prefix()
    int count;
    uint8_t prefix_of[BLS_LIST_MAX]; // Index into the prefixes
    char names[BLS_LIST_MAX][BLS_FILE_MAX + 1];
    int dropped;
};

// Not a table of pointers: stage 2 runs where it was not linked, and only
// its GOT is relocated, so a pointer stored in data would point into the
// link-time address space (on MT6833, the boot ROM).
static const char* prefix(int i) {
    return i ? "/boot/" : "/";
}

static void say(bls_log_t log, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
static void say(bls_log_t log, const char* fmt, ...) {
    char line[60];
    va_list ap;

    if (!log)
        return;
    va_start(ap, fmt);
    npf_vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    log(line);
}

// ---------------------------------------------------------------------------
// UAPI.10 version comparison

// Byte at a time on purpose: kaeru builds with -mno-unaligned-access, its
// memcpy faults on unaligned pointers, and values start anywhere in an
// entry. No struct assignment either: the compiler makes it a memcpy.
static void copy(void* dst, const void* src, size_t n) {
    uint8_t* d = dst;
    const uint8_t* s = src;

    while (n--)
        *d++ = *s++;
}

static void swap(void* a, void* b, size_t n) {
    uint8_t* x = a;
    uint8_t* y = b;

    while (n--) {
        uint8_t t = *x;

        *x++ = *y;
        *y++ = t;
    }
}

static int is_digit(char c) {
    return c >= '0' && c <= '9';
}

static int is_alpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static int is_valid(char c) {
    return is_digit(c) || is_alpha(c) || c == '-' || c == '.' || c == '~' || c == '^';
}

int bls_vercmp(const char* a, const char* b) {
    static const char marks[] = "-^.";

    for (;;) {
        while (*a && !is_valid(*a))
            a++;
        while (*b && !is_valid(*b))
            b++;

        // "~" sorts before anything, even the end of the string.
        if (*a == '~' || *b == '~') {
            if (*a != '~')
                return 1;
            if (*b != '~')
                return -1;
            a++, b++;
            continue;
        }

        // The one with more left sorts later.
        if (!*a || !*b)
            return (*a != 0) - (*b != 0);

        // "-", then "^", then ".": the one that has it sorts earlier.
        for (const char* m = marks; *m; m++) {
            if (*a == *m || *b == *m) {
                if (*a != *m)
                    return 1;
                if (*b != *m)
                    return -1;
                a++, b++;
                goto next;
            }
        }

        if (is_digit(*a) || is_digit(*b)) {
            const char *ea, *eb;
            size_t la, lb;

            while (*a == '0')
                a++;
            while (*b == '0')
                b++;
            for (ea = a; is_digit(*ea); ea++)
                ;
            for (eb = b; is_digit(*eb); eb++)
                ;
            la = (size_t)(ea - a);
            lb = (size_t)(eb - b);
            if (la != lb)
                return la < lb ? -1 : 1;
            for (; a < ea; a++, b++)
                if (*a != *b)
                    return *a < *b ? -1 : 1;
            continue;
        }

        // Letters, in ASCII order (capitals first); a longer run sorts later.
        while (is_alpha(*a) && is_alpha(*b)) {
            if (*a != *b)
                return *a < *b ? -1 : 1;
            a++, b++;
        }
        if (is_alpha(*a) != is_alpha(*b))
            return is_alpha(*a) ? 1 : -1;
    next:;
    }
}

// ---------------------------------------------------------------------------
// Sorting

static int cmp_meta(const struct bls_meta* x, const struct bls_meta* y) {
    int r;

    if (x->bad != y->bad)
        return x->bad ? 1 : -1;
    if (x->has_sort_key && y->has_sort_key) {
        r = strcmp(x->sort_key, y->sort_key);
        if (!r)
            r = strcmp(x->machine_id, y->machine_id);
        if (!r)
            r = -bls_vercmp(x->version, y->version);
        if (r)
            return r;
    } else if (x->has_sort_key != y->has_sort_key) {
        return x->has_sort_key ? -1 : 1;
    }
    return -bls_vercmp(x->file, y->file);
}

// ---------------------------------------------------------------------------
// Parsing

static int ends_with(const char* s, size_t n, const char* suffix) {
    size_t k = strlen(suffix);

    return n >= k && !memcmp(s + n - k, suffix, k);
}

// The file name without .conf into meta->file, and the label: that without
// the "+<left>[-<done>]" counter. Sets meta->bad for zero tries left.
static int name_entry(const char* name, struct bls_meta* meta, char* label, size_t label_len) {
    size_t n = strlen(name) - 5, i, plus = n;

    copy(meta->file, name, n);
    meta->file[n] = '\0';

    // A counter is "+" digits, optionally "-" digits, right before .conf.
    for (i = n; i > 0; i--) {
        char c = name[i - 1];

        if (c == '+') {
            plus = i - 1;
            break;
        }
        if (!is_digit(c) && c != '-')
            break;
    }
    if (plus < n && plus + 1 < n && is_digit(name[plus + 1])) {
        size_t j = plus + 1;
        unsigned long left = 0;
        int dashes = 0;

        for (; j < n; j++) {
            if (name[j] == '-') {
                if (++dashes > 1 || j + 1 >= n || !is_digit(name[j + 1]))
                    break;
            } else if (!dashes) {
                left = left * 10 + (unsigned long)(name[j] - '0');
            }
        }
        if (j == n) {
            meta->bad = left == 0;
            n = plus;
        }
    }
    if (n >= label_len)
        return -1;
    copy(label, name, n);
    label[n] = '\0';
    return 0;
}

// Copies the value, at most len - 1 bytes; -1 if it does not fit.
static int set_field(char* dst, size_t len, const char* v, size_t n) {
    if (n >= len)
        return -1;
    copy(dst, v, n);
    dst[n] = '\0';
    return 0;
}

// prefix and path joined into dst: one "/" between them, none doubled.
static int set_path(char* dst, size_t len, const char* prefix, const char* v, size_t n) {
    size_t p = strlen(prefix);

    while (n && *v == '/')
        v++, n--;
    if (!n || p + n >= len)
        return -1;
    copy(dst, prefix, p);
    copy(dst + p, v, n);
    dst[p + n] = '\0';
    return 0;
}

// Adds a line to a "\n" separated list.
static int add_line(char* dst, size_t len, const char* line) {
    size_t have = strlen(dst), n = strlen(line);

    if (have + (have ? 1 : 0) + n >= len)
        return -1;
    if (have)
        dst[have++] = '\n';
    copy(dst + have, line, n + 1);
    return 0;
}

struct entry_state {
    uint8_t skip;       // For EFI, or for another architecture
    uint8_t has_linux;
    uint8_t too_long;
    uint8_t has_dt;
};

static void parse_line(const char* key, size_t klen, const char* v, size_t n, const char* prefix,
                       struct extlinux_entry* e, struct bls_meta* m, struct entry_state* st) {
    char path[EXTLINUX_PATH_MAX];

#define KEY(s) (klen == sizeof(s) - 1 && !memcmp(key, s, klen))
    if (KEY("title")) {
        // Shortened rather than refused: it only names the entry in logs.
        size_t k = n < sizeof(e->menu_label) - 1 ? n : sizeof(e->menu_label) - 1;
        set_field(e->menu_label, sizeof(e->menu_label), v, k);
    } else if (KEY("version")) {
        st->too_long |= set_field(m->version, sizeof(m->version), v, n) != 0;
    } else if (KEY("machine-id")) {
        st->too_long |= set_field(m->machine_id, sizeof(m->machine_id), v, n) != 0;
    } else if (KEY("sort-key")) {
        st->too_long |= set_field(m->sort_key, sizeof(m->sort_key), v, n) != 0;
        m->has_sort_key = n != 0;
    } else if (KEY("linux")) {
        st->too_long |= set_path(e->kernel, sizeof(e->kernel), prefix, v, n) != 0;
        st->has_linux = 1;
    } else if (KEY("initrd")) {
        if (set_path(path, sizeof(path), prefix, v, n) ||
            add_line(e->initrd, sizeof(e->initrd), path))
            st->too_long = 1;
    } else if (KEY("options")) {
        size_t have = strlen(e->append);

        if (have + (have ? 1 : 0) + n >= sizeof(e->append)) {
            st->too_long = 1;
        } else {
            if (have)
                e->append[have++] = ' ';
            copy(e->append + have, v, n);
            e->append[have + n] = '\0';
            e->has_append = 1;
        }
    } else if (KEY("devicetree")) {
        st->too_long |= set_path(e->fdt, sizeof(e->fdt), prefix, v, n) != 0;
        st->has_dt = 1;
    } else if (KEY("devicetree-overlay")) {
        e->has_overlays = 1;
    } else if (KEY("architecture")) {
        if (n != 4 || strncasecmp(v, "aa64", 4))
            st->skip = 1;
    } else if (KEY("efi") || KEY("uki") || KEY("uki-url")) {
        st->skip = 1;
    }
#undef KEY
}

// Parses one entry file. Returns 0, or -1 for one to leave out.
static int parse_entry(const char* buf, size_t len, const char* prefix, struct extlinux_entry* e,
                       struct bls_meta* m, struct entry_state* st) {
    size_t pos = 0;

    while (pos < len) {
        size_t end = pos, k, v;

        while (end < len && buf[end] != '\n')
            end++;
        // Tolerate CRLF, though the specification asks for LF.
        size_t stop = end;
        if (stop > pos && buf[stop - 1] == '\r')
            stop--;

        k = pos;
        while (k < stop && (buf[k] == ' ' || buf[k] == '\t'))
            k++;
        if (k < stop && buf[k] != '#') {
            size_t kend = k;

            while (kend < stop && buf[kend] != ' ' && buf[kend] != '\t')
                kend++;
            v = kend;
            while (v < stop && (buf[v] == ' ' || buf[v] == '\t'))
                v++;
            while (stop > v && (buf[stop - 1] == ' ' || buf[stop - 1] == '\t'))
                stop--;
            parse_line(buf + k, kend - k, buf + v, stop - v, prefix, e, m, st);
        }
        pos = end + 1;
    }
    return st->skip || !st->has_linux || st->too_long ? -1 : 0;
}

static int read_file(struct ext4_fs* fs, const char* path, char** out, size_t* len) {
    struct ext4_file* file = NULL;
    uint64_t size;
    uint32_t pos = 0;
    char* buf;

    if (ext4_open(fs, path, &file))
        return -1;
    size = ext4_file_size(file);
    if (size > EXTLINUX_FILE_MAX) {
        ext4_close(file);
        return -1;
    }
    buf = malloc(size ? (size_t)size : 1);
    if (!buf) {
        ext4_close(file);
        return -1;
    }
    while (pos < size) {
        long r = ext4_read(file, pos, buf + pos, (uint32_t)size - pos);

        if (r <= 0) {
            free(buf);
            ext4_close(file);
            return -1;
        }
        pos += (uint32_t)r;
    }
    ext4_close(file);
    *out = buf;
    *len = (size_t)size;
    return 0;
}

static int exists(struct ext4_fs* fs, const char* path) {
    struct ext4_file* file = NULL;

    if (ext4_open(fs, path, &file))
        return 0;
    ext4_close(file);
    return 1;
}

// For an entry without devicetree: the first directory distributions
// install trees to that has the board's FDTFILE, as an FDTDIR.
static void find_dtb_dir(struct ext4_fs* fs, const char* prefix, const char* version,
                         struct extlinux_entry* e) {
    char dir[EXTLINUX_PATH_MAX], path[EXTLINUX_PATH_MAX];
    const char* fdtfile = CONFIG_BOOT_LINUX_FDTFILE;
    int i;

    if (!fdtfile[0])
        return;
    for (i = 0; i < 5; i++) {
        int n;

        if (i < 3 && !version[0])
            continue;
        switch (i) {
            case 0:
                n = npf_snprintf(dir, sizeof(dir), "%sdtb-%s/", prefix, version);
                break;
            case 1:
                n = npf_snprintf(dir, sizeof(dir), "/usr/lib/modules/%s/dtb/", version);
                break;
            case 2:
                n = npf_snprintf(dir, sizeof(dir), "/usr/lib/linux-image-%s/", version);
                break;
            case 3:
                n = npf_snprintf(dir, sizeof(dir), "%sdtb/", prefix);
                break;
            default:
                n = npf_snprintf(dir, sizeof(dir), "%sdtbs/", prefix);
                break;
        }
        if (n <= 0 || (size_t)n >= sizeof(dir))
            continue;
        if (npf_snprintf(path, sizeof(path), "%s%s", dir, fdtfile) >= (int)sizeof(path))
            continue;
        if (exists(fs, path)) {
            copy(e->fdtdir, dir, (size_t)n + 1);
            return;
        }
    }
}

static int collect(void* p, const char* name, int type) {
    struct bls_listing* l = p;
    size_t n = strlen(name);

    // Only files: directories and other inodes are ignored.
    if (type == EXT4_TYPE_DIR || type == EXT4_TYPE_OTHER || name[0] == '.' ||
        !ends_with(name, n, ".conf") || n == 5 || n > BLS_FILE_MAX)
        return 0;
    if (l->count >= BLS_LIST_MAX) {
        l->dropped++;
        return 0;
    }
    copy(l->names[l->count], name, n + 1);
    l->prefix_of[l->count] = (uint8_t)l->prefix;
    l->count++;
    return 0;
}

int bls_read(struct ext4_fs* fs, struct extlinux_config* cfg, bls_log_t log) {
    struct bls_listing* listing;
    struct bls_meta* meta;
    char path[EXTLINUX_PATH_MAX];
    int i, j, count = 0, ret = 0;

    memset(cfg, 0, sizeof(*cfg));
    listing = malloc(sizeof(*listing));
    meta = malloc(sizeof(*meta) * EXTLINUX_MAX_ENTRIES);
    if (!listing || !meta) {
        ret = EXTLINUX_ETOOMANY;
        say(log, "BLS: out of memory");
        goto out;
    }
    memset(listing, 0, sizeof(*listing));

    for (i = 0; i < 2; i++) {
        listing->prefix = i;
        npf_snprintf(path, sizeof(path), "%sloader/entries", prefix(i));
        ext4_list(fs, path, collect, listing);
    }
    if (listing->dropped)
        say(log, "BLS: %d entries over %d ignored", listing->dropped, BLS_LIST_MAX);

    for (i = 0; i < listing->count; i++) {
        const char* pre = prefix(listing->prefix_of[i]);
        struct extlinux_entry* e;
        struct bls_meta* m;
        struct entry_state st;
        char* buf = NULL;
        size_t len;

        if (count >= EXTLINUX_MAX_ENTRIES) {
            say(log, "BLS: more than %d entries", EXTLINUX_MAX_ENTRIES);
            break;
        }
        e = &cfg->entries[count];
        m = &meta[count];
        memset(e, 0, sizeof(*e));
        memset(m, 0, sizeof(*m));
        memset(&st, 0, sizeof(st));

        npf_snprintf(path, sizeof(path), "%sloader/entries/%s", pre, listing->names[i]);
        if (name_entry(listing->names[i], m, e->label, sizeof(e->label))) {
            say(log, "BLS: %.40s: name too long", listing->names[i]);
            continue;
        }
        if (read_file(fs, path, &buf, &len)) {
            say(log, "BLS: %.40s: cannot read", listing->names[i]);
            continue;
        }
        if (parse_entry(buf, len, pre, e, m, &st)) {
            free(buf);
            say(log, "BLS: %.30s: %s", e->label,
                st.skip ? "not for this machine" : st.too_long ? "value too long" : "no linux");
            continue;
        }
        free(buf);
        if (!e->menu_label[0])
            set_field(e->menu_label, sizeof(e->menu_label), e->label,
                      strnlen(e->label, sizeof(e->menu_label) - 1));
        if (!st.has_dt)
            find_dtb_dir(fs, pre, m->version, e);
        count++;
    }

    // Insertion sort: a handful of entries.
    for (i = 1; i < count; i++) {
        for (j = i; j > 0 && cmp_meta(&meta[j], &meta[j - 1]) < 0; j--) {
            swap(&meta[j], &meta[j - 1], sizeof(meta[j]));
            swap(&cfg->entries[j], &cfg->entries[j - 1], sizeof(cfg->entries[j]));
        }
    }
    cfg->count = count;
    cfg->default_index = 0;
    ret = count;

out:
    if (meta)
        free(meta);
    if (listing)
        free(listing);
    return ret;
}
