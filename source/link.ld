OUTPUT_ARCH(aarch64)
PHDRS { code PT_LOAD FLAGS(5); rodata PT_LOAD FLAGS(4); data PT_LOAD FLAGS(6); dyn PT_DYNAMIC; }
SECTIONS
{
  . = 0;
  .text : { KEEP(*(.crt0)) *(.text .text.*) . = ALIGN(8); } :code
  .plt : { *(.plt) *(.iplt) } :code
  . = ALIGN(0x1000);
  .nx-module-name : { KEEP(*(.nx-module-name)) } :rodata
  .rela.dyn : { *(.rela.dyn) *(.rela.data*) *(.rela.got) } :rodata
  .rela.plt : { *(.rela.plt) } :rodata
  .hash : { *(.hash) } :rodata
  .gnu.hash : { *(.gnu.hash) } :rodata
  .dynsym : { *(.dynsym) } :rodata
  .dynstr : { *(.dynstr) } :rodata
  .rodata : { *(.rodata .rodata.*) . = ALIGN(8); } :rodata
  . = ALIGN(0x1000);
  .data : { *(.data .data.*) . = ALIGN(8); } :data
  .dynamic : { *(.dynamic) } :data :dyn
  .got : { *(.got) *(.igot) } :data
  .got.plt : { *(.got.plt) *(.igot.plt) } :data
  . = ALIGN(16);
  PROVIDE_HIDDEN(__bss_start__ = .);
  .bss : { *(.dynbss) *(.bss .bss.*) *(COMMON) . = ALIGN(16); } :data
  PROVIDE_HIDDEN(__bss_end__ = .);
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) *(.gnu.version*) }
}
