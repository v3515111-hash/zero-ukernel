OUTPUT_FORMAT(elf64-x86-64)
OUTPUT_ARCH(i386:x86-64)
ENTRY(_start)

PHDRS
{
    limine_requests PT_LOAD FLAGS(6); /* R + W */
    text            PT_LOAD FLAGS(5); /* R + X */
    rodata          PT_LOAD FLAGS(4); /* R */
    data            PT_LOAD FLAGS(6); /* R + W */
}

SECTIONS
{
    /* Базовый адрес ядра в высшем полупространстве x86_64 */
    . = 0xffffffff80000000;
    __kernel_start = .;

    /* Секция заголовков и запросов для загрузчика Limine */
    .limine_requests : {
        KEEP(*(.limine_requests_start))
        KEEP(*(.limine_requests))
        KEEP(*(.limine_requests_end))
    } :limine_requests

    . = ALIGN(CONSTANT(MAXPAGESIZE));

    /* Исполняемый код ядра */
    .text : {
        *(.text .text.*)
    } :text

    . = ALIGN(CONSTANT(MAXPAGESIZE));

    /* Константы и данные только для чтения */
    .rodata : {
        *(.rodata .rodata.*)
    } :rodata

    . = ALIGN(CONSTANT(MAXPAGESIZE));

    /* Инициализированные данные и BSS */
    .data : {
        *(.data .data.*)
    } :data

    . = ALIGN(8);
    __bss_start = .;
    .bss : {
        *(.bss .bss.*)
        *(COMMON)
    } :data
    __bss_end = .;

    . = ALIGN(CONSTANT(MAXPAGESIZE));
    __kernel_end = .;

    /* Отбрасываем секции, не нужные в бинарнике ядра */
    /DISCARD/ : {
        *(.eh_frame*)
        *(.note .note.*)
        *(.comment)
    }
}