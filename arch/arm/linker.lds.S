OUTPUT_FORMAT("elf32-littlearm", "elf32-bigarm", "elf32-littlearm")
OUTPUT_ARCH(arm)

ENTRY(main)

SECTIONS
{
    .text :
    {
        *(.text.start)
        *(.text.main)
        *(.text .text.* .gnu.linkonce.t.*)
    }

    .rodata :
    {
        *(.rodata .rodata.* .gnu.linkonce.r.*)
    }

    .fastboot_cmds ALIGN(4) :
    {
        __fastboot_cmds_start = .;
        KEEP(*(.fastboot_cmds))
        __fastboot_cmds_end = .;
    }

    .got :
    {
        __got_start = .;
        *(.got .got.*)
        __got_end = .;
    }

    .data :
    {
        *(.data .data.* .gnu.linkonce.d.*)
    }

    .bss ALIGN(4) : {
        __bss_start = .;
        *(.bss)
        *(.bss.*)
        *(COMMON)
        __bss_end = .;
    }

    /*
     * Stage 1 loads stage 2 into a CONFIG_STAGE2_MAX_SIZE buffer, and
     * start.S clears .bss in it, past the end of the binary. Stage 1
     * itself is far smaller.
     */
    ASSERT(__bss_end - ADDR(.text) <= CONFIG_STAGE2_MAX_SIZE,
           "stage 2 and its .bss do not fit CONFIG_STAGE2_MAX_SIZE")

    /DISCARD/ :
    {
        *(.ARM.exidx*)
        *(.ARM.attributes*)
        *(.interp)
        *(.dynsym)
        *(.dynstr)
        *(.hash)
        *(.dynamic)
        *(.comment)
    }
}