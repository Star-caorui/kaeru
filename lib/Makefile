lib-y += debug.o
lib-y += common.o bootargs.o bootmode.o recovery.o
lib-y += libc/string.o

lib-$(CONFIG_THREAD_SUPPORT) += thread.o
lib-$(CONFIG_ENVIRONMENT_SUPPORT) += environment.o
lib-$(CONFIG_SPOOF_SUPPORT) += spoof.o

lib-$(CONFIG_FRAMEBUFFER_SUPPORT) += framebuffer/framebuffer.o
lib-$(CONFIG_FRAMEBUFFER_SUPPORT) += framebuffer/fonts/font_8x8_basic.o
lib-$(CONFIG_FONT_8X8_CALSTONE) += framebuffer/fonts/font_8x8_calstone.o
lib-$(CONFIG_FONT_8X8_COMIC_FANS) += framebuffer/fonts/font_8x8_comic_fans.o

lib-$(CONFIG_AMZN_BCB_SUPPORT) += bcb_amzn/bcblib.o
lib-$(CONFIG_IDMELIB_SUPPORT) += idme/idmelib.o

lib-$(CONFIG_SEJ_SUPPORT) += crypto/xor.o crypto/sha256.o
lib-$(CONFIG_SEJ_SUPPORT) += security/sej/sej.o security/sej/sej_hk.o security/sej/sej_sk.o
lib-$(CONFIG_SEJ_SUPPORT) += security/seccfg.o

lib-$(CONFIG_STORAGE_SUPPORT) += storage/storage.o storage/gpt.o

lib-$(CONFIG_EXT4_SUPPORT) += fs/ext4.o fs/ext4_part.o libc/memory.o

lib-$(CONFIG_BOOT_TARGET_SUPPORT) += boot/target.o
lib-$(CONFIG_EXTLINUX_SUPPORT) += boot/extlinux.o boot/linux.o crypto/sha256.o
lib-$(CONFIG_EXTLINUX_SUPPORT) += libfdt/fdt.o libfdt/fdt_ro.o libfdt/fdt_rw.o libfdt/fdt_wip.o
lib-$(CONFIG_EXTLINUX_SUPPORT) += tinf/tinflate.o tinf/tinfgzip.o tinf/crc32.o
lib-$(CONFIG_BOOT_LINUX_SUPPORT) += boot/linux_boot.o boot/lk_find.o
lib-$(CONFIG_BOOT_LINUX_AB_CHECK) += boot/ab.o
lib-$(CONFIG_BOOT_LINUX_NVDATA) += boot/nvdata.o
lib-$(CONFIG_BLS_SUPPORT) += boot/bls.o
lib-$(CONFIG_BOOT_LINUX_ZSTD) += zstd/zstd.o zstd/xxhash.o

ccflags-y += -I$(srctree)/lib/libfdt
ccflags-y += -I$(srctree)/lib/tinf
# tinf asserts its invariants; kaeru has no C library to report them.
CFLAGS_tinflate.o += -DNDEBUG
# Linux's zstd (lib/zstd/README): its few Linux headers come from compat/.
ZSTD_CFLAGS := -I$(srctree)/lib/zstd/compat -I$(srctree)/lib/zstd/include -Wno-undef
# One Huffman decoder and the short sequence decoder: 12 KB smaller, slower,
# and any zstd frame still decodes.
ZSTD_CFLAGS += -DHUF_FORCE_DECOMPRESS_X1 -DZSTD_FORCE_DECOMPRESS_SEQUENCES_SHORT
CFLAGS_zstd.o += $(ZSTD_CFLAGS)
CFLAGS_xxhash.o += $(ZSTD_CFLAGS)

lib-$(CONFIG_BOOTLOADER_MESSAGE_SUPPORT) += bootloader_message.o
