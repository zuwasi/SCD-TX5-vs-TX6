OUTPUT_ARCH("riscv")
ENTRY(__start)

PHDRS
{
  text PT_LOAD FLAGS(5);
  data PT_LOAD FLAGS(6);
}

SECTIONS
{
  . = 0x80000000;

  .text : {
    KEEP(*(.text.entry))
    *(.text .text.*)
    . = ALIGN(0x1000);
    PROVIDE(etext = .);
  } :text

  .rodata : {
    . = ALIGN(16);
    *(.srodata .srodata.*)
    . = ALIGN(16);
    *(.rodata .rodata.*)
  } :text

  . = ALIGN(0x1000);
  .data : {
    . = ALIGN(16);
    PROVIDE(__global_pointer$ = . + 0x800);
    *(.sdata .sdata.*)
    . = ALIGN(16);
    *(.data .data.*)
  } :data

  .bss (NOLOAD) : {
    . = ALIGN(16);
    _bss_start = .;
    *(.sbss .sbss.* .scommon)
    . = ALIGN(16);
    *(.bss .bss.* COMMON)
    . = ALIGN(16);
    _bss_end = .;
  } :data

  .stack (NOLOAD) : {
    . = ALIGN(16);
    _stack_bottom = .;
    . += 0x2000;
    _stack_top = .;
  } :data

  . = ALIGN(16);
  PROVIDE(_free_memory = .);
  PROVIDE(end = .);
}
