#!/bin/sh
#
# SPDX-FileCopyrightText: 2026 Betterr <51264180+Star-caorui@users.noreply.github.com>
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# check-relocs.sh <readelf> <object or archive>...: fail if anything but the
# fastboot command table and start.S holds an absolute address.
#
# Stage 2 runs where stage 1 put it, not where it was linked, and start.S
# relocates only the GOT; the fastboot command table is relocated when the
# commands are registered (kaeru_reloc_delta), and start.S's own literals
# are how it finds the delta. Any other R_ARM_ABS32, such as a static table
# of string pointers, would still point into the link-time address space,
# which on MediaTek SoCs is the boot ROM: the read goes unnoticed in LK,
# but the device APC records it, and Android's kernel then stops with BUG()
# at boot.

readelf=$1
shift

"$readelf" -rW "$@" 2>/dev/null | awk '
    /^File: / { file = $2 }
    /^Relocation section/ { sec = $3; gsub(/\047/, "", sec) }
    /R_ARM_ABS32/ && sec != ".rel.fastboot_cmds" && sec != ".rel.text.start" {
        if (!((file " " sec) in bad))
            n++
        bad[file " " sec]++
    }
    END {
        for (k in bad)
            printf "%s: %d absolute address(es) in %s\n", substr(k, 1, index(k, " ") - 1),
                bad[k], substr(k, index(k, " ") + 1) > "/dev/stderr"
        exit n > 0
    }' && exit 0

echo "Stage 2 is not relocated but for its GOT: keep pointers out of data" \
    "(see scripts/check-relocs.sh)." >&2
exit 1
