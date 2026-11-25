/* Multiboot 2 header + entry point untuk kernel Sawit/S++.
 * Dirakit oleh gcc -m32 (GAS), bukan NASM. NASM dipakai nanti untuk boot sector. */
.extern main

.section .multiboot, "a"
.align 4
/* Multiboot 1: dikenali QEMU -kernel dan GRUB "multiboot".
   flags=0 → tidak butuh field tambahan; entry diambil dari ELF. */
.long 0x1BADB002
.long 0
.long -(0x1BADB002)

/* Multiboot 2: dipakai GRUB "multiboot2" bila diinginkan. */
.balign 8
multiboot_header_start:
    .long 0xE85250D6                                  /* magic Multiboot 2 */
    .long 0                                           /* arsitektur i386 */
    .long multiboot_header_end - multiboot_header_start /* panjang header */
    .long -(0xE85250D6 + (multiboot_header_end - multiboot_header_start)) /* checksum */
    /* RHC 1.1b: tag flags console. Bit 1 = kernel mendukung EGA text.
       Bit 0 sengaja tidak dinyalakan: kami tidak memaksa GRUB menyediakan
       console. Tag ini 12 byte, lalu padding 4 byte ke alignment 8. */
    .short 4                                      /* flags header tag */
    .short 0                                      /* flags = 0 */
    .long 12                                      /* tag size */
    .long 2                                       /* console_flags: EGA only */
    .long 0                                       /* padding ke alignment 8 */
    /* Minta framebuffer grafis; flags=1 berarti mode ini opsional.
       GRUB boleh memilih mode lain bila 800x600x32 tidak tersedia. */
    .short 5                                      /* framebuffer header tag */
    .short 1                                      /* optional */
    .long 20                                      /* tag size */
    .long 800                                     /* width */
    .long 600                                     /* height */
    .long 32                                      /* depth */
    .long 0                                       /* padding ke alignment 8 */
    /* tag akhir */
    .short 0
    .short 0
    .long 8
multiboot_header_end:

.section .text
.global _start
.type _start, @function
_start:
    mov $stack_top, %esp
    /* GRUB mengirim magic di EAX dan pointer info di EBX. Simpan dulu
       sebelum caller apa pun mengubah register ini. */
    mov %eax, sawit_mb_magic
    mov %ebx, sawit_mb_info
    call main
1:
    cli
    hlt
    jmp 1b
.size _start, . - _start

/* Tahap 4c: panggil BIOS VBE dari protected mode.
   C writer menaruh argumen di memori rendah:
     0x6000 mode VBE (u16), 0x6002 hasil (u16),
     0x6004 offset resume 32-bit (u32), 0x6008 selector resume (u16),
     0x600C CR0 lama, 0x6010 CR3 lama, 0x6014 ESP lama,
     0x6018 far pointer ke code16 (offset, selector 0x30),
     0x6200 VBE mode info block 512 byte. */
.global sawit_vbe_call
.type sawit_vbe_call, @function
sawit_vbe_call:
    pushf
    pusha
    cli
    movl %esp, 0x6014
    movl %cr3, %eax
    movl %eax, 0x6010
    movl %cr0, %eax
    movl %eax, 0x600C
    ljmpl *0x6018                   /* offset 16-bit relatif base GDT 0x30 */

.global sawit_vbe_rm_entry
sawit_vbe_rm_entry:
    .code16
    movl 0x600C, %eax
    andl $0x7FFFFFFF, %eax          /* matikan paging dulu */
    movl %eax, %cr0
    andl $0xFFFFFFFE, %eax          /* lalu matikan protected mode */
    movl %eax, %cr0
    movw $0x38, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw %ax, %fs
    movw %ax, %gs
    movl $0x7000, %esp
    ljmp $0x0500, $0x0000           /* ke blob real-mode di 0x5000 */

.global sawit_vbe_resume
sawit_vbe_resume:
    .code32
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw $0x10, %ax
    movw %ax, %ss
    movl 0x6010, %eax
    movl %eax, %cr3
    movl 0x600C, %eax
    movl %eax, %cr0
    movl 0x6014, %eax
    movl %eax, %esp
    popa
    popf
    ret

/* Blob 16-bit position-independent; disalin C ke alamat fisik 0x5000. */
.global sawit_vbe_blob_start
sawit_vbe_blob_start:
    .code16
    movw $0x0600, %ax
    movw %ax, %ds
    movw $0x0620, %ax
    movw %ax, %es
    xorw %di, %di
    movw 0x0000, %cx
    movw $0x4F01, %ax               /* VBE get mode info */
    int $0x10
    cmpb $0x4F, %al
    jne 1f
    movw 0x0000, %bx
    orw $0x4000, %bx                /* linear framebuffer */
    movw $0x4F02, %ax               /* VBE set mode */
    int $0x10
    cmpb $0x4F, %al
    jne 1f
    movw $0, 0x0002
    jmp 2f
1:
    movw $1, 0x0002
2:
    xorw %ax, %ax
    movw %ax, %ds
    movl 0x600C, %eax
    andl $0x7FFFFFFF, %eax          /* PG tetap off di real mode */
    orl $1, %eax                    /* PE on untuk far jump ke kernel */
    movl %eax, %cr0
    ljmpl *0x6004
.global sawit_vbe_blob_end
sawit_vbe_blob_end:
    .code32

.section .bss
.align 16
stack_bottom:
    .skip 16384
stack_top:

.align 4
.global sawit_mb_magic
sawit_mb_magic:
    .skip 4
.global sawit_mb_info
sawit_mb_info:
    .skip 4
