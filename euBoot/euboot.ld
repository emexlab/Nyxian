OUTPUT_ARCH(emex64)

SECTIONS
{
    . = 0;

    .text : {
        KEEP(*(.text.entry))
        *(.text .text.*)
    }

    .plt : {
        *(.plt .plt.*)
    }

    .rodata : {
        *(.rodata .rodata.*)
    }

    .dynsym   : { *(.dynsym) }
    .dynstr   : { *(.dynstr) }
    .hash     : { *(.hash) }
    .gnu.hash : { *(.gnu.hash) }

    .rela.dyn : { *(.rela.dyn) }
    .rela.plt : { *(.rela.plt) }

    . = ALIGN(0x2000);

    .data : {
        *(.data .data.*)
        *(.data.rel.ro .data.rel.ro.*)
    }

    .dynamic : { *(.dynamic) }
    .got     : { *(.got) }
    .got.plt : { *(.got.plt) }

    .bss (NOLOAD) : {
        *(.bss .bss.*)
        *(COMMON)
    }

    /DISCARD/ : {
        *(.comment)
        *(.note.GNU-stack)
    }
}
