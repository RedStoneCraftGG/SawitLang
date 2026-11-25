#ifndef SAWIT_KERNEL_H
#define SAWIT_KERNEL_H

/* Runtime freestanding Sawit/S++ — TANPA libc.
 * Ditujukan untuk kernel x86 32-bit: VGA text mode, port I/O, GDT/IDT,
 * PIC/PIT, serial COM1, keyboard IRQ1, dan heap free-list.
 * Helper bertema tetap bernama sawit_* agar hasil transpile identik.
 */

/* Tidak menyertakan <stdarg.h>/<stddef.h> sengaja: pada MinGW keduanya
 * menarik corecrt.h yang menabrak typedef freestanding di bawah. */
#if defined(__GNUC__) || defined(__clang__)
typedef __builtin_va_list sawit_va_list;
#define sawit_va_start(ap, last) __builtin_va_start(ap, last)
#define sawit_va_arg(ap, type)   __builtin_va_arg(ap, type)
#define sawit_va_end(ap)         __builtin_va_end(ap)
#else
typedef void *sawit_va_list;
#define sawit_va_start(ap, last) ((void)(last), (void)(ap))
#define sawit_va_arg(ap, type)   ((type)0)
#define sawit_va_end(ap)         ((void)(ap))
#endif

#define NULL ((void *)0)

/* Tipe lebar tetap tanpa <stdint.h>. */
#ifdef __UINT8_TYPE__
typedef __UINT8_TYPE__ uint8_t;
#else
typedef unsigned char uint8_t;
#endif
#ifdef __INT8_TYPE__
typedef __INT8_TYPE__ int8_t;
#else
typedef signed char int8_t;
#endif
#ifdef __UINT16_TYPE__
typedef __UINT16_TYPE__ uint16_t;
#else
typedef unsigned short uint16_t;
#endif
#ifdef __INT16_TYPE__
typedef __INT16_TYPE__ int16_t;
#else
typedef signed short int16_t;
#endif
#ifdef __UINT32_TYPE__
typedef __UINT32_TYPE__ uint32_t;
#else
typedef unsigned int uint32_t;
#endif
#ifdef __INT32_TYPE__
typedef __INT32_TYPE__ int32_t;
#else
typedef signed int int32_t;
#endif
#ifdef __UINT64_TYPE__
typedef __UINT64_TYPE__ uint64_t;
#else
typedef unsigned long long uint64_t;
#endif
#ifdef __INT64_TYPE__
typedef __INT64_TYPE__ int64_t;
#else
typedef signed long long int64_t;
#endif
#ifdef __UINTPTR_TYPE__
typedef __UINTPTR_TYPE__ uintptr_t;
#else
typedef unsigned long uintptr_t;
#endif

/* Nilai ini diisi start.S dari EAX/EBX saat GRUB memanggil _start.
 * Weak membuat freestanding build tanpa start.S tetap bisa ditaut. */
#ifdef __cplusplus
extern "C" {
#endif
unsigned int sawit_mb_magic __attribute__((weak)) = 0;
unsigned int sawit_mb_info  __attribute__((weak)) = 0;

/* Real-mode VBE trampoline dari boot/start.S. Eksperimen 4c sengaja
  DINONAKTIFKAN default; aktifkan hanya dengan -DSAWIT_ENABLE_VBE. */
#if defined(SAWIT_ENABLE_VBE) && defined(__ELF__) && defined(__i386__)
#ifdef __cplusplus
extern "C" {
#endif
void sawit_vbe_call(void);
extern unsigned char sawit_vbe_rm_entry[];
extern unsigned char sawit_vbe_resume[];
extern unsigned char sawit_vbe_blob_start[];
extern unsigned char sawit_vbe_blob_end[];
#ifdef __cplusplus
}
#endif
#endif /* __ELF__ && __i386__ */
#ifdef __cplusplus
}
#endif

/* Dipakai oleh cursor VGA sebelum definisi port I/O di bawah. */
static inline uint8_t sawit_inb(uint16_t port);
static inline void sawit_outb(uint16_t port, uint8_t value);

/* Console framebuffer: didefinisikan setelah font 5x7, dipakai lebih awal
   oleh sawit_kernel_putc supaya shell tetap terlihat saat VBE aktif. */
static int sawit_fb_console_putc(unsigned char c);
static void sawit_fb_console_clear(void);
static void sawit_fb_console_disable(void);
static void sawit_fb_console_enable(void);
static void sawit_fb_cursor_hide(void);
static void sawit_fb_cursor_show(void);
static void sawit_wm_stop(void);

/* D1: dispatcher terminal tipis. Implementasinya diletakkan setelah state
   framebuffer tersedia; deklarasi di sini dipakai API output lama. */
static void sawit_term_putc(unsigned char c);
static void sawit_term_putc_attr(unsigned char attr, unsigned char c);
static void sawit_term_clear(void);
static int sawit_term_backend_vbe(void);
/* Window-manager state dipakai sawit_mouse_poll sebelum implementasi WM. */
static int sawit_wm_ready = 0;
static int sawit_wm_drag = -1;
static void sawit_mouse_poll(void);
static void sawit_input_poll(void);
static void sawit_kbd_monitor_poll(void);
static inline void sawit_tunda(unsigned int ticks);

/* ---------- VGA text mode 0xB8000 ---------- */
#define SAWIT_VGA_BASE 0xB8000UL
#define SAWIT_VGA_COLS 80
#define SAWIT_VGA_ROWS 25
#define SAWIT_VGA_ATTR 0x07

static volatile unsigned short *sawit_vga =
    (volatile unsigned short *)SAWIT_VGA_BASE;
static unsigned int sawit_vga_pos = 0;

static inline void sawit_vga_cursor_update(void) {
    unsigned int pos = sawit_vga_pos;
    if (pos >= SAWIT_VGA_COLS * SAWIT_VGA_ROWS)
        pos = SAWIT_VGA_COLS * SAWIT_VGA_ROWS - 1;
    sawit_outb(0x3D4, 0x0E);
    sawit_outb(0x3D5, (uint8_t)((pos >> 8) & 0xFFu));
    sawit_outb(0x3D4, 0x0F);
    sawit_outb(0x3D5, (uint8_t)(pos & 0xFFu));
}

static inline void sawit_vga_scroll(void) {
    unsigned int i;
    for (i = 0; i < (SAWIT_VGA_ROWS - 1) * SAWIT_VGA_COLS; ++i)
        sawit_vga[i] = sawit_vga[i + SAWIT_VGA_COLS];
    sawit_vga_pos = (SAWIT_VGA_ROWS - 1) * SAWIT_VGA_COLS;
    for (i = 0; i < SAWIT_VGA_COLS; ++i)
        sawit_vga[sawit_vga_pos + i] = (SAWIT_VGA_ATTR << 8) | ' ';
    sawit_vga_cursor_update();
}

static inline void sawit_vga_putc_attr(unsigned char attr, unsigned char c) {
    if (c == '\b') {
        if (sawit_vga_pos > 0) {
            --sawit_vga_pos;
            sawit_vga[sawit_vga_pos] = (unsigned short)((SAWIT_VGA_ATTR << 8) | ' ');
        }
        sawit_vga_cursor_update();
        return;
    }
    if (c == '\n') {
        sawit_vga_pos = (sawit_vga_pos / SAWIT_VGA_COLS + 1) * SAWIT_VGA_COLS;
        if (sawit_vga_pos >= SAWIT_VGA_COLS * SAWIT_VGA_ROWS) sawit_vga_scroll();
        sawit_vga_cursor_update();
        return;
    }
    if (c == '\r') {
        sawit_vga_pos -= sawit_vga_pos % SAWIT_VGA_COLS;
        sawit_vga_cursor_update();
        return;
    }
    if (sawit_vga_pos >= SAWIT_VGA_COLS * SAWIT_VGA_ROWS) sawit_vga_scroll();
    sawit_vga[sawit_vga_pos++] = (unsigned short)((attr << 8) | c);
    sawit_vga_cursor_update();
}

static inline void sawit_kernel_putc(unsigned char c) {
    sawit_term_putc(c);
}

static inline void sawit_tulis_layar(const char *text) {
    if (!text) return;
    while (*text) sawit_kernel_putc((unsigned char)*text++);
}

static inline void sawit_tulis_warna(unsigned char attr, const char *text) {
    while (text && *text) sawit_term_putc_attr(attr, (unsigned char)*text++);
}

static inline void sawit_bersihkan_layar(void) {
    sawit_term_clear();
}

/* 32-bit saja: pembagian 64-bit butuh __udivdi3 yang tidak ada di -nostdlib. */
static inline void sawit_kernel_print_uint(unsigned int value,
                                           unsigned int base, int upper) {
    char digits[24];
    int used = 0;
    if (value == 0) {
        sawit_kernel_putc('0');
        return;
    }
    while (value) {
        unsigned int digit = value % base;
        digits[used++] = (char)(digit < 10
            ? '0' + digit
            : (upper ? 'A' : 'a') + digit - 10);
        value /= base;
    }
    while (used) sawit_kernel_putc((unsigned char)digits[--used]);
}

static inline void sawit_kernel_buzzer_va(const char *format, sawit_va_list args) {
    const char *p = format;
    if (!p) return;
    while (*p) {
        if (*p != '%') {
            sawit_kernel_putc((unsigned char)*p++);
            continue;
        }
        ++p;
        if (!*p) break;
        switch (*p) {
        case 's': {
            const char *text = sawit_va_arg(args, const char *);
            sawit_tulis_layar(text ? text : "(null)");
            break;
        }
        case 'c':
            sawit_kernel_putc((unsigned char)sawit_va_arg(args, int));
            break;
        case 'd':
        case 'i': {
            int value = sawit_va_arg(args, int);
            if (value < 0) {
                sawit_kernel_putc('-');
                sawit_kernel_print_uint((unsigned int)(-(value + 1)) + 1u, 10, 0);
            } else {
                sawit_kernel_print_uint((unsigned int)value, 10, 0);
            }
            break;
        }
        case 'u':
            sawit_kernel_print_uint(sawit_va_arg(args, unsigned int), 10, 0);
            break;
        case 'x':
            sawit_kernel_print_uint(sawit_va_arg(args, unsigned int), 16, 0);
            break;
        case 'X':
            sawit_kernel_print_uint(sawit_va_arg(args, unsigned int), 16, 1);
            break;
        case 'p':
            sawit_kernel_putc('0');
            sawit_kernel_putc('x');
            sawit_kernel_print_uint((unsigned int)(uintptr_t)sawit_va_arg(args, void *), 16, 0);
            break;
        case '%':
            sawit_kernel_putc('%');
            break;
        default:
            sawit_kernel_putc('%');
            sawit_kernel_putc((unsigned char)*p);
        }
        ++p;
    }
}

typedef int SawitStream;
#define stdout 1
#define stderr 2
static int sawit_stdout_bungkam = 0;
static int sawit_stderr_bungkam = 0;
static int sawit_stdin_bungkam = 0;

static inline void sawit_bungkam(SawitStream stream) {
    if (stream == stdout) sawit_stdout_bungkam = 1;
    if (stream == stderr) sawit_stderr_bungkam = 1;
}
static inline void sawit_buka_suara(SawitStream stream) {
    if (stream == stdout) sawit_stdout_bungkam = 0;
    if (stream == stderr) sawit_stderr_bungkam = 0;
}
static inline void sawit_tutup_telinga(void) { sawit_stdin_bungkam = 1; }
static inline void sawit_buka_telinga(void)  { sawit_stdin_bungkam = 0; }

static inline void sawit_buzzer(const char *format, ...) {
    if (sawit_stdout_bungkam) return;
    sawit_va_list args;
    sawit_va_start(args, format);
    sawit_kernel_buzzer_va(format, args);
    sawit_va_end(args);
}

/* Format minimal (%s/%d) ke buffer — dipakai label desktop tanpa libc. */
static void sawit_sedia_teks(char *dst, unsigned int size,
                             const char *format, ...) {
    sawit_va_list args;
    unsigned int i = 0u;
    const char *f;
    if (!dst || !size || !format) return;
    sawit_va_start(args, format);
    f = format;
    while (*f && i + 1u < size) {
        if (*f == '%' && f[1]) {
            ++f;
            if (*f == 's') {
                char *s = sawit_va_arg(args, char *);
                if (s) while (*s && i + 1u < size) dst[i++] = *s++;
            } else if (*f == 'd') {
                int v = sawit_va_arg(args, int);
                char tmp[12];
                unsigned int n = 0u;
                unsigned int mag;
                if (v < 0) { dst[i++] = '-'; v = -v; }
                mag = (unsigned int)v;
                do { tmp[n++] = (char)('0' + (mag % 10u)); mag /= 10u; } while (mag);
                while (n && i + 1u < size) dst[i++] = tmp[--n];
            } else {
                dst[i++] = '%';
                if (i + 1u < size) dst[i++] = *f;
            }
            ++f;
        } else {
            dst[i++] = *f++;
        }
    }
    dst[i] = '\0';
    sawit_va_end(args);
}

static inline void sawit_demo_masyarakat(const char *format, ...) {
    if (sawit_stderr_bungkam) return;
    sawit_tulis_layar("[DEMO MASYARAKAT] ");
    sawit_va_list args;
    sawit_va_start(args, format);
    sawit_kernel_buzzer_va(format, args);
    sawit_va_end(args);
    sawit_kernel_putc('\n');
}

/* ---------- String & konversi (tanpa string.h) ---------- */
static inline int sawit_sama_kata(const char *a, const char *b) {
    if (!a || !b) return a == b;
    while (*a && *b && *a == *b) { ++a; ++b; }
    return *a == *b;
}
static inline unsigned long sawit_panjang_kata(const char *text) {
    unsigned long n = 0;
    if (!text) return 0;
    while (text[n]) ++n;
    return n;
}
static inline void sawit_salin_kata(char *dst, const char *src) {
    if (!dst || !src) return;
    while ((*dst++ = *src++)) { }
}
static inline int sawit_terjemah_angka(const char *text) {
    int value = 0, sign = 1;
    if (!text) return 0;
    while (*text == ' ' || *text == '\t') ++text;
    if (*text == '-') { sign = -1; ++text; }
    else if (*text == '+') ++text;
    while (*text >= '0' && *text <= '9') value = value * 10 + (*text++ - '0');
    return value * sign;
}

/* ---------- Port I/O & kontrol CPU (x86, GCC/Clang) ---------- */
#if defined(__GNUC__) || defined(__clang__)
static inline uint8_t sawit_inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile ("in %%dx, %%al" : "=a"(value) : "d"(port));
    return value;
}
static inline void sawit_outb(uint16_t port, uint8_t value) {
    __asm__ volatile ("out %%al, %%dx" : : "a"(value), "d"(port));
}
static inline uint16_t sawit_inw(uint16_t port) {
    uint16_t value;
    __asm__ volatile ("in %%dx, %%ax" : "=a"(value) : "d"(port));
    return value;
}
static inline void sawit_outw(uint16_t port, uint16_t value) {
    __asm__ volatile ("out %%ax, %%dx" : : "a"(value), "d"(port));
}
static inline uint32_t sawit_inl(uint16_t port) {
    uint32_t value;
    __asm__ volatile ("in %%dx, %%eax" : "=a"(value) : "d"(port));
    return value;
}
static inline void sawit_outl(uint16_t port, uint32_t value) {
    __asm__ volatile ("out %%eax, %%dx" : : "a"(value), "d"(port));
}
static inline void sawit_cli(void) { __asm__ volatile ("cli"); }
static inline void sawit_sti(void) { __asm__ volatile ("sti"); }
static inline void sawit_hlt(void) { __asm__ volatile ("hlt"); }
#else
static inline uint8_t sawit_inb(uint16_t port) { (void)port; return 0; }
static inline void sawit_outb(uint16_t port, uint8_t value) { (void)port; (void)value; }
static inline uint16_t sawit_inw(uint16_t port) { (void)port; return 0; }
static inline void sawit_outw(uint16_t port, uint16_t value) { (void)port; (void)value; }
static inline uint32_t sawit_inl(uint16_t port) { (void)port; return 0; }
static inline void sawit_outl(uint16_t port, uint32_t value) { (void)port; (void)value; }
static inline void sawit_cli(void) { }
static inline void sawit_sti(void) { }
static inline void sawit_hlt(void) { }
#endif

/* ---------- Serial COM1: log debug untuk QEMU -serial ---------- */
#define SAWIT_COM1 0x3F8u
static inline void sawit_serial_init(void) {
    sawit_outb(SAWIT_COM1 + 1, 0x00);
    sawit_outb(SAWIT_COM1 + 3, 0x80);
    sawit_outb(SAWIT_COM1 + 0, 0x0C);
    sawit_outb(SAWIT_COM1 + 1, 0x00);
    sawit_outb(SAWIT_COM1 + 3, 0x03);
    sawit_outb(SAWIT_COM1 + 2, 0xC7);
    sawit_outb(SAWIT_COM1 + 4, 0x0B);
}
static inline void sawit_serial_putc(unsigned char c) {
    unsigned int guard = 0;
    while (!(sawit_inb(SAWIT_COM1 + 5) & 0x20u) && guard++ < 100000u) { }
    sawit_outb(SAWIT_COM1, c);
}
static inline void sawit_serial_write(const char *text) {
    while (text && *text) sawit_serial_putc((unsigned char)*text++);
}
static inline void sawit_serial_write_u32(unsigned int value) {
    char digits[10];
    unsigned int n = 0u;
    if (value == 0u) { sawit_serial_putc('0'); return; }
    while (value && n < sizeof(digits)) {
        digits[n++] = (char)('0' + (value % 10u));
        value /= 10u;
    }
    while (n) sawit_serial_putc((unsigned char)digits[--n]);
}

/* ---------- PCI config + USB host-controller discovery (Input 0.4 Stage 2) ----------
   Read-only discovery via PCI Configuration Mechanism #1. This stage does
   NOT enable bus mastering, map MMIO, reset controllers, or claim devices.
   Keeping it read-only avoids disturbing the already-working PS/2 path. */
#define SAWIT_PCI_CONFIG_ADDRESS 0x0CF8u
#define SAWIT_PCI_CONFIG_DATA    0x0CFCu
#define SAWIT_USB_MAX_CONTROLLERS 8u
#define SAWIT_PCI_CLASS_SERIAL   0x0Cu
#define SAWIT_PCI_SUBCLASS_USB   0x03u
#define SAWIT_USB_UHCI 0x00u
#define SAWIT_USB_OHCI 0x10u
#define SAWIT_USB_EHCI 0x20u
#define SAWIT_USB_XHCI 0x30u

struct sawit_usb_controller_info {
    uint8_t bus, device, function, prog_if;
    uint16_t vendor_id, device_id;
    uint32_t bar0;
    uint32_t bar4;
    uint8_t valid;
};
static struct sawit_usb_controller_info
    sawit_usb_controllers[SAWIT_USB_MAX_CONTROLLERS];
static unsigned int sawit_usb_controller_count = 0u;
static unsigned int sawit_usb_scan_done = 0u;

static inline uint32_t sawit_pci_config_address(uint8_t bus, uint8_t device,
                                                uint8_t function,
                                                uint8_t offset) {
    return 0x80000000u | ((uint32_t)bus << 16) |
           ((uint32_t)device << 11) | ((uint32_t)function << 8) |
           ((uint32_t)offset & 0xFCu);
}
static inline uint32_t sawit_pci_read32(uint8_t bus, uint8_t device,
                                        uint8_t function, uint8_t offset) {
    sawit_outl(SAWIT_PCI_CONFIG_ADDRESS,
               sawit_pci_config_address(bus, device, function, offset));
    return sawit_inl(SAWIT_PCI_CONFIG_DATA);
}
static inline uint16_t sawit_pci_read16(uint8_t bus, uint8_t device,
                                        uint8_t function, uint8_t offset) {
    uint32_t value = sawit_pci_read32(bus, device, function, offset & 0xFCu);
    return (uint16_t)(value >> ((offset & 2u) * 8u));
}
static inline uint8_t sawit_pci_read8(uint8_t bus, uint8_t device,
                                      uint8_t function, uint8_t offset) {
    uint32_t value = sawit_pci_read32(bus, device, function, offset & 0xFCu);
    return (uint8_t)(value >> ((offset & 3u) * 8u));
}
static inline void sawit_pci_write32(uint8_t bus, uint8_t device,
                                     uint8_t function, uint8_t offset,
                                     uint32_t value) {
    sawit_outl(SAWIT_PCI_CONFIG_ADDRESS,
               sawit_pci_config_address(bus, device, function, offset));
    sawit_outl(SAWIT_PCI_CONFIG_DATA, value);
}
static inline void sawit_pci_write16(uint8_t bus, uint8_t device,
                                     uint8_t function, uint8_t offset,
                                     uint16_t value) {
    uint32_t old = sawit_pci_read32(bus, device, function, offset & 0xFCu);
    unsigned int shift = (offset & 2u) * 8u;
    uint32_t mask = 0xFFFFu << shift;
    sawit_pci_write32(bus, device, function, offset & 0xFCu,
                      (old & ~mask) | ((uint32_t)value << shift));
}
static inline const char *sawit_usb_controller_name(uint8_t prog_if) {
    if (prog_if == SAWIT_USB_UHCI) return "UHCI";
    if (prog_if == SAWIT_USB_OHCI) return "OHCI";
    if (prog_if == SAWIT_USB_EHCI) return "EHCI";
    if (prog_if == SAWIT_USB_XHCI) return "xHCI";
    return "USB?";
}
static unsigned int sawit_usb_pci_total_found = 0u;
static inline void sawit_usb_pci_scan(void) {
    unsigned int bus, dev, fn;
    sawit_usb_controller_count = 0u;
    sawit_usb_pci_total_found = 0u;
    sawit_usb_scan_done = 1u;
    /* Exhaustive PCI bus scan: covers secondary buses even before bridge
       topology support exists. This is manual-only, never run at boot. */
    for (bus = 0u; bus < 256u; ++bus) {
        for (dev = 0u; dev < 32u; ++dev) {
            uint16_t vendor0 = sawit_pci_read16((uint8_t)bus, (uint8_t)dev, 0u, 0x00u);
            uint8_t header;
            unsigned int functions;
            if (vendor0 == 0xFFFFu || vendor0 == 0u) continue;
            header = sawit_pci_read8((uint8_t)bus, (uint8_t)dev, 0u, 0x0Eu);
            functions = (header & 0x80u) ? 8u : 1u;
            for (fn = 0u; fn < functions; ++fn) {
                uint32_t id = sawit_pci_read32((uint8_t)bus, (uint8_t)dev,
                                               (uint8_t)fn, 0x00u);
                uint32_t class_reg;
                uint8_t class_code, subclass, prog_if;
                uint16_t vendor, device_id;
                struct sawit_usb_controller_info *info;
                if ((uint16_t)id == 0xFFFFu || (uint16_t)id == 0u) continue;
                vendor = (uint16_t)id;
                device_id = (uint16_t)(id >> 16);
                class_reg = sawit_pci_read32((uint8_t)bus, (uint8_t)dev,
                                             (uint8_t)fn, 0x08u);
                class_code = (uint8_t)(class_reg >> 24);
                subclass = (uint8_t)(class_reg >> 16);
                prog_if = (uint8_t)(class_reg >> 8);
                /* VMware IDs are accepted as a fallback if virtual firmware
                   reports an unexpected class/prog-if value. */
                if (!((class_code == SAWIT_PCI_CLASS_SERIAL &&
                       subclass == SAWIT_PCI_SUBCLASS_USB) ||
                      (vendor == 0x15ADu &&
                       (device_id == 0x0770u || device_id == 0x0774u ||
                        (device_id >= 0x0778u && device_id <= 0x077Au)))))
                    continue;
                ++sawit_usb_pci_total_found;
                if (sawit_usb_controller_count >= SAWIT_USB_MAX_CONTROLLERS)
                    continue;
                info = &sawit_usb_controllers[sawit_usb_controller_count++];
                info->bus = (uint8_t)bus;
                info->device = (uint8_t)dev;
                info->function = (uint8_t)fn;
                info->prog_if = prog_if;
                info->vendor_id = vendor;
                info->device_id = device_id;
                info->bar0 = sawit_pci_read32((uint8_t)bus, (uint8_t)dev,
                                              (uint8_t)fn, 0x10u);
                info->bar4 = sawit_pci_read32((uint8_t)bus, (uint8_t)dev,
                                              (uint8_t)fn, 0x20u);
                info->valid = 1u;
            }
        }
    }
}
static inline unsigned int sawit_usb_pci_total(void) {
    return sawit_usb_pci_total_found;
}
static inline unsigned int sawit_usb_pci_uhci_count(void) {
    unsigned int i, count = 0u;
    for (i = 0u; i < sawit_usb_controller_count; ++i)
        if (sawit_usb_controllers[i].prog_if == SAWIT_USB_UHCI ||
            (sawit_usb_controllers[i].vendor_id == 0x15ADu &&
             sawit_usb_controllers[i].device_id == 0x0774u)) ++count;
    return count;
}
static inline void sawit_usb_pci_print_inventory(void) {
    unsigned int i;
    sawit_buzzer("PCI USB inventory: %d controller(s)\n", sawit_usb_pci_total_found);
    for (i = 0u; i < sawit_usb_controller_count; ++i) {
        const struct sawit_usb_controller_info *c = &sawit_usb_controllers[i];
        sawit_buzzer("[%d] %s BDF %d:%d.%d VID:%x DID:%x PI:%x BAR0:%x BAR4:%x\n",
            i, sawit_usb_controller_name(c->prog_if), c->bus, c->device,
            c->function, c->vendor_id, c->device_id, c->prog_if,
            c->bar0, c->bar4);
    }
    if (sawit_usb_pci_total_found > sawit_usb_controller_count)
        sawit_buzzer("Inventory capped at %d entries\n", SAWIT_USB_MAX_CONTROLLERS);
    if (!sawit_usb_pci_total_found)
        sawit_tulis_layar("Tidak ada controller USB pada PCI scan.\n");
}
static inline unsigned int sawit_usb_pci_count(void) {
    return sawit_usb_controller_count;
}
static inline const struct sawit_usb_controller_info *
sawit_usb_pci_get(unsigned int index) {
    if (index >= sawit_usb_controller_count) return (const struct sawit_usb_controller_info *)0;
    return &sawit_usb_controllers[index];
}

/* ---------- USB Stage 3: UHCI safe bring-up / root-port probe ----------
   Stage ini hanya menginisialisasi register dasar UHCI dan membaca status
   root port. Belum mengaktifkan bus mastering, frame-list DMA, schedule,
   transfer TD/QH, atau enumerasi perangkat. */
#define SAWIT_UHCI_MAX_PORTS 2u
#define SAWIT_UHCI_CMD       0x00u
#define SAWIT_UHCI_STS       0x02u
#define SAWIT_UHCI_INTR      0x04u
#define SAWIT_UHCI_FRNUM     0x06u
#define SAWIT_UHCI_FLBASE    0x08u
#define SAWIT_UHCI_SOFMOD    0x0Cu
#define SAWIT_UHCI_PORTSC1   0x10u
#define SAWIT_UHCI_PORTSC2   0x12u
#define SAWIT_UHCI_CMD_HCRESET 0x0002u
#define SAWIT_UHCI_STS_HALTED  0x0020u
struct sawit_uhci_state {
    uint16_t io_base;
    uint16_t port_status[SAWIT_UHCI_MAX_PORTS];
    uint32_t frame_list_phys;
    uint8_t pci_index;
    uint8_t initialized;
    uint8_t port_count;
    uint8_t schedule_prepared;
};
static struct sawit_uhci_state sawit_uhci[SAWIT_USB_MAX_CONTROLLERS];
static unsigned int sawit_uhci_count = 0u;
static inline uint16_t sawit_uhci_read16(uint16_t base, uint16_t reg) {
    return sawit_inw((uint16_t)(base + reg));
}
static inline void sawit_uhci_write16(uint16_t base, uint16_t reg, uint16_t v) {
    sawit_outw((uint16_t)(base + reg), v);
}
static inline int sawit_usb_uhci_probe(void) {
    unsigned int i;
    sawit_uhci_count = 0u;
    for (i = 0u; i < sawit_usb_controller_count; ++i) {
        const struct sawit_usb_controller_info *c = &sawit_usb_controllers[i];
        uint32_t bar = c->bar4;
        uint16_t base, command;
        unsigned int wait;
        struct sawit_uhci_state *u;
        if (!c->valid || c->prog_if != SAWIT_USB_UHCI || (bar & 1u) == 0u)
            continue;
        base = (uint16_t)(bar & 0xFFFCu);
        if (!base || sawit_uhci_count >= SAWIT_USB_MAX_CONTROLLERS) continue;
        command = sawit_pci_read16(c->bus, c->device, c->function, 0x04u);
        if (!(command & 1u))
            sawit_pci_write16(c->bus, c->device, c->function, 0x04u,
                              (uint16_t)(command | 1u)); /* I/O decode only */
        sawit_uhci_write16(base, SAWIT_UHCI_CMD, SAWIT_UHCI_CMD_HCRESET);
        wait = 100000u;
        while (wait-- && (sawit_uhci_read16(base, SAWIT_UHCI_CMD) &
                          SAWIT_UHCI_CMD_HCRESET)) { }
        if (sawit_uhci_read16(base, SAWIT_UHCI_CMD) & SAWIT_UHCI_CMD_HCRESET) {
            sawit_serial_write("[usb/uhci] controller reset timeout\n");
            continue;
        }
        /* Keep controller halted and interrupts disabled; no DMA is started. */
        sawit_uhci_write16(base, SAWIT_UHCI_CMD, 0u);
        sawit_uhci_write16(base, SAWIT_UHCI_INTR, 0u);
        u = &sawit_uhci[sawit_uhci_count++];
        u->io_base = base;
        u->pci_index = (uint8_t)i;
        u->port_count = SAWIT_UHCI_MAX_PORTS;
        u->port_status[0] = sawit_uhci_read16(base, SAWIT_UHCI_PORTSC1);
        u->port_status[1] = sawit_uhci_read16(base, SAWIT_UHCI_PORTSC2);
        u->initialized = 1u;
        sawit_serial_write("[usb/uhci] reset OK; controller halted; root ports sampled\n");
    }
    if (!sawit_uhci_count)
        sawit_serial_write("[usb/uhci] no usable UHCI controller; other HC drivers deferred\n");
    return (int)sawit_uhci_count;
}
static inline unsigned int sawit_usb_uhci_count(void) { return sawit_uhci_count; }
static inline int sawit_usb_uhci_port_connected(unsigned int controller,
                                                unsigned int port) {
    if (controller >= sawit_uhci_count || port >= SAWIT_UHCI_MAX_PORTS) return 0;
    return (sawit_uhci[controller].port_status[port] & 0x0001u) != 0u;
}

/* ---------- USB Stage 4: UHCI schedule memory preparation ----------
   Frame List/QH/TD berada di image kernel yang identity-mapped pada 4 MiB
   pertama. Schedule disiapkan dan FLBASE diprogram saat controller HALTED;
   Bus Mastering dan RUN sengaja tetap nonaktif sampai transfer engine siap. */
#define SAWIT_UHCI_FRAME_COUNT 1024u
#define SAWIT_UHCI_LINK_TERMINATE 0x00000001u
#define SAWIT_UHCI_LINK_QH        0x00000002u
struct sawit_uhci_qh {
    uint32_t horizontal;
    uint32_t element;
    uint32_t reserved[2];
} __attribute__((aligned(16)));
struct sawit_uhci_td {
    uint32_t link;
    uint32_t status;
    uint32_t token;
    uint32_t buffer;
} __attribute__((aligned(16)));
static uint32_t sawit_uhci_frame_list[SAWIT_USB_MAX_CONTROLLERS]
    [SAWIT_UHCI_FRAME_COUNT] __attribute__((aligned(4096)));
static struct sawit_uhci_qh sawit_uhci_qh_pool[SAWIT_USB_MAX_CONTROLLERS]
    __attribute__((aligned(16)));
static struct sawit_uhci_td sawit_uhci_td_pool[SAWIT_USB_MAX_CONTROLLERS]
    __attribute__((aligned(16)));
static unsigned int sawit_uhci_schedule_count = 0u;
static unsigned int sawit_uhci_schedule_started_count = 0u;
static unsigned int sawit_uhci_schedule_failed_count = 0u;
static inline int sawit_usb_uhci_schedule_prepare(void) {
    unsigned int i, frame;
    sawit_uhci_schedule_count = 0u;
    for (i = 0u; i < sawit_uhci_count && i < SAWIT_USB_MAX_CONTROLLERS; ++i) {
        struct sawit_uhci_state *u = &sawit_uhci[i];
        uint32_t fl_phys = (uint32_t)(uintptr_t)&sawit_uhci_frame_list[i][0];
        uint32_t qh_phys = (uint32_t)(uintptr_t)&sawit_uhci_qh_pool[i];
        struct sawit_uhci_qh *qh = &sawit_uhci_qh_pool[i];
        struct sawit_uhci_td *td = &sawit_uhci_td_pool[i];
        if (!u->initialized || !u->io_base) continue;
        uint32_t td_phys = (uint32_t)(uintptr_t)td;
        if ((fl_phys & 0xFFFu) || (qh_phys & 0xFu) || (td_phys & 0xFu) ||
            fl_phys >= 0x00400000u ||
            (fl_phys + sizeof(sawit_uhci_frame_list[i])) > 0x00400000u ||
            (qh_phys + sizeof(*qh)) > 0x00400000u ||
            (td_phys + sizeof(*td)) > 0x00400000u) {
            sawit_serial_write("[usb/uhci] schedule memory alignment/range invalid\n");
            continue;
        }
        qh->horizontal = SAWIT_UHCI_LINK_TERMINATE;
        qh->element = SAWIT_UHCI_LINK_TERMINATE;
        qh->reserved[0] = 0u;
        qh->reserved[1] = 0u;
        td->link = SAWIT_UHCI_LINK_TERMINATE;
        td->status = 0u; /* inactive: no transaction is queued */
        td->token = 0u;
        td->buffer = 0u;
        for (frame = 0u; frame < SAWIT_UHCI_FRAME_COUNT; ++frame)
            sawit_uhci_frame_list[i][frame] = qh_phys | SAWIT_UHCI_LINK_QH;
        /* Keep controller halted; FLBASE points at a valid, empty schedule. */
        sawit_uhci_write16(u->io_base, SAWIT_UHCI_CMD, 0u);
        sawit_outl((uint16_t)(u->io_base + SAWIT_UHCI_FLBASE), fl_phys);
        sawit_uhci_write16(u->io_base, SAWIT_UHCI_FRNUM, 0u);
        u->frame_list_phys = fl_phys;
        u->schedule_prepared = 1u;
        ++sawit_uhci_schedule_count;
    }
    return (int)sawit_uhci_schedule_count;
}
static inline unsigned int sawit_usb_uhci_schedule_count(void) {
    return sawit_uhci_schedule_count;
}
static inline int sawit_usb_uhci_initialize_manual(void) {
    sawit_usb_pci_scan();
    (void)sawit_usb_uhci_probe();
    (void)sawit_usb_uhci_schedule_prepare();
    return (int)sawit_uhci_count;
}

/* ---------- USB Stage 5: bounded UHCI schedule activation ----------
   Stage ini hanya menjalankan schedule kosong (QH element=TERMINATE),
   memverifikasi frame counter bergerak, lalu menghentikan controller.
   Belum ada TD aktif, USB transaction, enumeration, atau HID transfer. */
#define SAWIT_UHCI_CMD_RUN       0x0001u
#define SAWIT_UHCI_CMD_CF        0x0040u
#define SAWIT_UHCI_CMD_MAXP      0x0080u
#define SAWIT_UHCI_STS_W1C       0x003Fu
#define SAWIT_PCI_COMMAND_BUSMASTER 0x0004u
static inline int sawit_usb_uhci_schedule_smoke_test(unsigned int controller) {
    struct sawit_uhci_state *u;
    const struct sawit_usb_controller_info *pci;
    uint16_t pci_command, before, after, status;
    unsigned int wait;
    int advanced = 0;
    if (controller >= sawit_uhci_count || controller >= SAWIT_USB_MAX_CONTROLLERS)
        return 0;
    u = &sawit_uhci[controller];
    if (!u->initialized || !u->schedule_prepared || !u->io_base ||
        !u->frame_list_phys || u->frame_list_phys >= 0x00400000u)
        return 0;
    if (u->pci_index >= sawit_usb_controller_count) return 0;
    pci = &sawit_usb_controllers[u->pci_index];
    if (!pci->valid) return 0;

    /* Clear stale UHCI status before enabling DMA. */
    sawit_uhci_write16(u->io_base, SAWIT_UHCI_CMD, 0u);
    sawit_uhci_write16(u->io_base, SAWIT_UHCI_INTR, 0u);
    sawit_uhci_write16(u->io_base, SAWIT_UHCI_STS, SAWIT_UHCI_STS_W1C);
    sawit_outl((uint16_t)(u->io_base + SAWIT_UHCI_FLBASE), u->frame_list_phys);
    sawit_uhci_write16(u->io_base, SAWIT_UHCI_FRNUM, 0u);

    pci_command = sawit_pci_read16(pci->bus, pci->device, pci->function, 0x04u);
    sawit_pci_write16(pci->bus, pci->device, pci->function, 0x04u,
                      (uint16_t)(pci_command | 0x0001u | SAWIT_PCI_COMMAND_BUSMASTER));

    before = sawit_uhci_read16(u->io_base, SAWIT_UHCI_FRNUM) & 0x07FFu;
    sawit_uhci_write16(u->io_base, SAWIT_UHCI_CMD,
                       SAWIT_UHCI_CMD_RUN | SAWIT_UHCI_CMD_CF | SAWIT_UHCI_CMD_MAXP);
    wait = 2000000u;
    while (wait--) {
        after = sawit_uhci_read16(u->io_base, SAWIT_UHCI_FRNUM) & 0x07FFu;
        if (after != before) { advanced = 1; break; }
        status = sawit_uhci_read16(u->io_base, SAWIT_UHCI_STS);
        if (status & 0x0020u) break; /* controller unexpectedly halted */
    }

    /* Always stop the controller before returning; no live TDs exist. */
    sawit_uhci_write16(u->io_base, SAWIT_UHCI_CMD, 0u);
    wait = 200000u;
    while (wait-- && !(sawit_uhci_read16(u->io_base, SAWIT_UHCI_STS) &
                       SAWIT_UHCI_STS_HALTED)) { }
    status = sawit_uhci_read16(u->io_base, SAWIT_UHCI_STS);
    if (!(status & SAWIT_UHCI_STS_HALTED)) {
        /* Fail closed: prevent further DMA if the controller did not halt. */
        pci_command = sawit_pci_read16(pci->bus, pci->device, pci->function, 0x04u);
        sawit_pci_write16(pci->bus, pci->device, pci->function, 0x04u,
                          (uint16_t)(pci_command & ~SAWIT_PCI_COMMAND_BUSMASTER));
        ++sawit_uhci_schedule_failed_count;
        return 0;
    }
    pci_command = sawit_pci_read16(pci->bus, pci->device, pci->function, 0x04u);
    sawit_pci_write16(pci->bus, pci->device, pci->function, 0x04u,
                      (uint16_t)(pci_command & ~SAWIT_PCI_COMMAND_BUSMASTER));
    if (!advanced) {
        ++sawit_uhci_schedule_failed_count;
        return 0;
    }
    ++sawit_uhci_schedule_started_count;
    return 1;
}
static inline int sawit_usb_uhci_schedule_smoke_test_all(void) {
    unsigned int i;
    int passed = 0;
    for (i = 0u; i < sawit_uhci_count; ++i)
        if (sawit_usb_uhci_schedule_smoke_test(i)) ++passed;
    return passed;
}
static inline unsigned int sawit_usb_uhci_schedule_started_count(void) {
    return sawit_uhci_schedule_started_count;
}
static inline unsigned int sawit_usb_uhci_schedule_failed_count(void) {
    return sawit_uhci_schedule_failed_count;
}

/* ---------- USB Stage 6: UHCI control-transfer descriptor preparation ----------
   This stage constructs a bounded GET_DESCRIPTOR(Device, first 8 bytes)
   control-transfer chain (SETUP -> IN -> OUT status). It deliberately does
   NOT mark TDs active or start the controller: actual USB traffic is deferred
   until root-port reset/enumeration and runtime diagnostics are available. */
#define SAWIT_UHCI_TD_ACTIVE       0x00800000u
#define SAWIT_UHCI_TD_ERROR_COUNT 0x0C000000u
#define SAWIT_UHCI_TD_MAXLEN(n)   ((((uint32_t)((n) ? ((n)-1u) : 0x7FFu)) & 0x7FFu) << 21)
#define SAWIT_UHCI_PID_SETUP       0x2Du
#define SAWIT_UHCI_PID_IN          0x69u
#define SAWIT_UHCI_PID_OUT         0xE1u
#define SAWIT_UHCI_TD_TOKEN(pid,addr,ep,toggle,len) \
    ((uint32_t)(pid) | (((uint32_t)(addr) & 0x7Fu) << 8) | \
     (((uint32_t)(ep) & 0x0Fu) << 15) | (((uint32_t)(toggle) & 1u) << 19) | \
     SAWIT_UHCI_TD_MAXLEN(len))
struct sawit_usb_setup_packet {
    uint8_t request_type;
    uint8_t request;
    uint16_t value;
    uint16_t index;
    uint16_t length;
} __attribute__((packed));
struct sawit_uhci_control_chain {
    struct sawit_uhci_td td[3];
    struct sawit_usb_setup_packet setup;
    uint8_t descriptor_prefix[8];
    uint8_t prepared;
} __attribute__((aligned(16)));
static struct sawit_uhci_control_chain
    sawit_uhci_control_pool[SAWIT_USB_MAX_CONTROLLERS] __attribute__((aligned(16)));
static unsigned int sawit_uhci_control_prepared_count = 0u;
static inline int sawit_usb_uhci_control_prepare_device_descriptor(
    unsigned int controller, unsigned int device_address) {
    struct sawit_uhci_state *u;
    struct sawit_uhci_qh *qh;
    struct sawit_uhci_control_chain *c;
    uint32_t qh_phys, td0_phys, td1_phys, td2_phys, setup_phys, data_phys;
    uint32_t end;
    if (controller >= sawit_uhci_count || controller >= SAWIT_USB_MAX_CONTROLLERS ||
        device_address > 127u) return 0;
    u = &sawit_uhci[controller];
    if (!u->initialized || !u->schedule_prepared || !u->frame_list_phys) return 0;
    qh = &sawit_uhci_qh_pool[controller];
    c = &sawit_uhci_control_pool[controller];
    qh_phys = (uint32_t)(uintptr_t)qh;
    td0_phys = (uint32_t)(uintptr_t)&c->td[0];
    td1_phys = (uint32_t)(uintptr_t)&c->td[1];
    td2_phys = (uint32_t)(uintptr_t)&c->td[2];
    setup_phys = (uint32_t)(uintptr_t)&c->setup;
    data_phys = (uint32_t)(uintptr_t)&c->descriptor_prefix[0];
    end = (uint32_t)(uintptr_t)(c + 1);
    if ((qh_phys & 0xFu) || (td0_phys & 0xFu) || (td1_phys & 0xFu) ||
        (td2_phys & 0xFu) || end > 0x00400000u || setup_phys >= 0x00400000u ||
        data_phys >= 0x00400000u) return 0;

    c->setup.request_type = 0x80u; /* device-to-host, standard, device */
    c->setup.request = 0x06u;      /* GET_DESCRIPTOR */
    c->setup.value = 0x0100u;      /* DEVICE descriptor, index 0 */
    c->setup.index = 0u;
    c->setup.length = 8u;          /* first 8 bytes reveal bMaxPacketSize0 */
    for (unsigned int i = 0u; i < 8u; ++i) c->descriptor_prefix[i] = 0u;

    c->td[0].link = td1_phys; /* SETUP -> DATA */
    c->td[0].status = 0u;     /* inactive until Stage 7 execution */
    c->td[0].token = SAWIT_UHCI_TD_TOKEN(SAWIT_UHCI_PID_SETUP,
                                         device_address, 0u, 0u, 8u);
    c->td[0].buffer = setup_phys;
    c->td[1].link = td2_phys; /* DATA -> STATUS */
    c->td[1].status = 0u;
    c->td[1].token = SAWIT_UHCI_TD_TOKEN(SAWIT_UHCI_PID_IN,
                                         device_address, 0u, 1u, 8u);
    c->td[1].buffer = data_phys;
    c->td[2].link = SAWIT_UHCI_LINK_TERMINATE;
    c->td[2].status = 0u;
    c->td[2].token = SAWIT_UHCI_TD_TOKEN(SAWIT_UHCI_PID_OUT,
                                         device_address, 0u, 1u, 0u);
    c->td[2].buffer = 0u;
    qh->element = td0_phys; /* QH points to prepared, inactive SETUP TD */
    c->prepared = 1u;
    ++sawit_uhci_control_prepared_count;
    return 1;
}
static inline unsigned int sawit_usb_uhci_control_prepared_count(void) {
    return sawit_uhci_control_prepared_count;
}
static inline const uint8_t *sawit_usb_uhci_device_descriptor_prefix(
    unsigned int controller) {
    if (controller >= SAWIT_USB_MAX_CONTROLLERS ||
        !sawit_uhci_control_pool[controller].prepared) return
        (const uint8_t *)0;
    return sawit_uhci_control_pool[controller].descriptor_prefix;
}

/* ---------- USB Stage 7: bounded UHCI port reset + first control transfer ----------
   Eksperimen eksplisit untuk satu perangkat pada address 0. Tidak dipanggil
   otomatis saat boot. Menggunakan port root pertama yang terdeteksi connected.
   Hasil disimpan agar dapat ditampilkan oleh shell/desktop. */
#define SAWIT_UHCI_PORTSC_CCS   0x0001u
#define SAWIT_UHCI_PORTSC_CSC   0x0002u
#define SAWIT_UHCI_PORTSC_PE    0x0004u
#define SAWIT_UHCI_PORTSC_PEC   0x0008u
#define SAWIT_UHCI_PORTSC_PR    0x0200u
#define SAWIT_UHCI_TD_ACTLEN_MASK 0x000007FFu
#define SAWIT_UHCI_TD_STS_ACTIVE   0x00800000u
#define SAWIT_UHCI_TD_STS_STALLED  0x00400000u
#define SAWIT_UHCI_TD_STS_DBUF     0x00200000u
#define SAWIT_UHCI_TD_STS_BABBLE   0x00100000u
#define SAWIT_UHCI_TD_STS_NAK      0x00080000u
#define SAWIT_UHCI_TD_STS_CRC      0x00040000u
#define SAWIT_UHCI_TD_STS_BITSTUFF 0x00020000u
#define SAWIT_UHCI_TD_STS_ERROR    0x007E0000u
#define SAWIT_UHCI_TD_ERROR3       0x18000000u
#define SAWIT_UHCI_TD_ACTLEN(n)    ((uint32_t)(((n) ? ((n)-1u) : 0x7FFu) & 0x7FFu))
#define SAWIT_UHCI_PORTSC_OFFSET(p) ((p) == 0u ? SAWIT_UHCI_PORTSC1 : SAWIT_UHCI_PORTSC2)

struct sawit_uhci_stage7_result {
    uint8_t attempted;
    uint8_t port;
    uint8_t success;
    uint8_t error;
    uint16_t port_status;
    uint16_t td_status[3];
};
static struct sawit_uhci_stage7_result sawit_uhci_stage7_results[SAWIT_USB_MAX_CONTROLLERS];
static unsigned int sawit_uhci_stage7_success_count = 0u;
static unsigned int sawit_uhci_stage7_fail_count = 0u;

/* Port reset timing uses PIT ticks; expected PIT base is 100 Hz. */
static inline int sawit_usb_uhci_port_reset(unsigned int controller,
                                            unsigned int port) {
    struct sawit_uhci_state *u;
    uint16_t reg, ps;
    if (controller >= sawit_uhci_count || port >= SAWIT_UHCI_MAX_PORTS) return 0;
    u = &sawit_uhci[controller];
    if (!u->initialized || !u->io_base) return 0;
    reg = SAWIT_UHCI_PORTSC_OFFSET(port);
    ps = sawit_uhci_read16(u->io_base, reg);
    if (!(ps & SAWIT_UHCI_PORTSC_CCS)) return 0;
    /* Clear only write-one-to-clear change bits, preserve port control bits. */
    sawit_uhci_write16(u->io_base, reg,
        (uint16_t)((ps & (SAWIT_UHCI_PORTSC_PE | SAWIT_UHCI_PORTSC_PR)) |
                   SAWIT_UHCI_PORTSC_CSC | SAWIT_UHCI_PORTSC_PEC));
    sawit_tunda(5u); /* settle before reset */
    sawit_uhci_write16(u->io_base, reg, SAWIT_UHCI_PORTSC_PR |
                       SAWIT_UHCI_PORTSC_CSC | SAWIT_UHCI_PORTSC_PEC);
    sawit_tunda(5u); /* USB root-port reset >= 50 ms */
    ps = sawit_uhci_read16(u->io_base, reg);
    sawit_uhci_write16(u->io_base, reg,
        (uint16_t)((ps & SAWIT_UHCI_PORTSC_PE) |
                   SAWIT_UHCI_PORTSC_CSC | SAWIT_UHCI_PORTSC_PEC));
    sawit_tunda(1u); /* recovery */
    ps = sawit_uhci_read16(u->io_base, reg);
    if (!(ps & SAWIT_UHCI_PORTSC_CCS)) return 0;
    sawit_uhci_write16(u->io_base, reg,
        (uint16_t)(SAWIT_UHCI_PORTSC_PE | SAWIT_UHCI_PORTSC_CSC |
                   SAWIT_UHCI_PORTSC_PEC));
    sawit_tunda(1u);
    ps = sawit_uhci_read16(u->io_base, reg);
    u->port_status[port] = ps;
    return (ps & SAWIT_UHCI_PORTSC_CCS) && (ps & SAWIT_UHCI_PORTSC_PE);
}

/* Executes GET_DESCRIPTOR(Device, first 8 bytes) at USB address 0.
   Requires a connected low/full-speed device on the selected root port.
   Controller is halted and Bus Mastering is disabled on every return path. */
static inline int sawit_usb_uhci_control_execute_device_prefix(
    unsigned int controller, unsigned int port) {
    struct sawit_uhci_state *u;
    const struct sawit_usb_controller_info *pci;
    struct sawit_uhci_control_chain *c;
    struct sawit_uhci_qh *qh;
    uint16_t pci_cmd, status;
    uint32_t qh_phys, td_phys[3], setup_phys, data_phys;
    unsigned int i, wait;
    int completed = 0, stopped = 0;
    struct sawit_uhci_stage7_result *r;
    if (controller >= sawit_uhci_count || controller >= SAWIT_USB_MAX_CONTROLLERS ||
        port >= SAWIT_UHCI_MAX_PORTS) return 0;
    u = &sawit_uhci[controller];
    if (!u->initialized || !u->schedule_prepared || u->pci_index >= sawit_usb_controller_count)
        return 0;
    pci = &sawit_usb_controllers[u->pci_index];
    if (!pci->valid) return 0;
    r = &sawit_uhci_stage7_results[controller];
    r->attempted = 1u; r->port = (uint8_t)port; r->success = 0u; r->error = 1u;
    if (!sawit_usb_uhci_port_reset(controller, port)) { r->error = 2u; goto cleanup; }
    c = &sawit_uhci_control_pool[controller];
    qh = &sawit_uhci_qh_pool[controller];
    if (!c->prepared && !sawit_usb_uhci_control_prepare_device_descriptor(controller, 0u)) {
        r->error = 3u; goto cleanup;
    }
    qh_phys = (uint32_t)(uintptr_t)qh;
    td_phys[0] = (uint32_t)(uintptr_t)&c->td[0];
    td_phys[1] = (uint32_t)(uintptr_t)&c->td[1];
    td_phys[2] = (uint32_t)(uintptr_t)&c->td[2];
    setup_phys = (uint32_t)(uintptr_t)&c->setup;
    data_phys = (uint32_t)(uintptr_t)&c->descriptor_prefix[0];
    if ((qh_phys & 0xFu) || (td_phys[0] & 0xFu) || (td_phys[1] & 0xFu) ||
        (td_phys[2] & 0xFu) || (setup_phys + sizeof(c->setup)) > 0x00400000u ||
        (data_phys + sizeof(c->descriptor_prefix)) > 0x00400000u) {
        r->error = 4u; goto cleanup;
    }
    for (i = 0u; i < 8u; ++i) c->descriptor_prefix[i] = 0u;
    /* Rebuild chain with ACTIVE + three retries and correct initial actual length. */
    c->td[0].link = td_phys[1];
    c->td[0].status = SAWIT_UHCI_TD_STS_ACTIVE | SAWIT_UHCI_TD_ERROR3 | SAWIT_UHCI_TD_ACTLEN(8u);
    c->td[0].token = SAWIT_UHCI_TD_TOKEN(SAWIT_UHCI_PID_SETUP, 0u, 0u, 0u, 8u);
    c->td[0].buffer = setup_phys;
    c->td[1].link = td_phys[2];
    c->td[1].status = SAWIT_UHCI_TD_STS_ACTIVE | SAWIT_UHCI_TD_ERROR3 | SAWIT_UHCI_TD_ACTLEN(8u);
    c->td[1].token = SAWIT_UHCI_TD_TOKEN(SAWIT_UHCI_PID_IN, 0u, 0u, 1u, 8u);
    c->td[1].buffer = data_phys;
    c->td[2].link = SAWIT_UHCI_LINK_TERMINATE;
    c->td[2].status = SAWIT_UHCI_TD_STS_ACTIVE | SAWIT_UHCI_TD_ERROR3 | SAWIT_UHCI_TD_ACTLEN(0u);
    c->td[2].token = SAWIT_UHCI_TD_TOKEN(SAWIT_UHCI_PID_OUT, 0u, 0u, 1u, 0u);
    c->td[2].buffer = 0u;
    qh->horizontal = SAWIT_UHCI_LINK_TERMINATE;
    qh->element = td_phys[0];
    /* Make the prepared QH reachable from every frame. */
    for (i = 0u; i < SAWIT_UHCI_FRAME_COUNT; ++i)
        sawit_uhci_frame_list[controller][i] = qh_phys | SAWIT_UHCI_LINK_QH;
    sawit_uhci_write16(u->io_base, SAWIT_UHCI_CMD, 0u);
    sawit_uhci_write16(u->io_base, SAWIT_UHCI_INTR, 0u);
    sawit_uhci_write16(u->io_base, SAWIT_UHCI_STS, SAWIT_UHCI_STS_W1C);
    sawit_outl((uint16_t)(u->io_base + SAWIT_UHCI_FLBASE), u->frame_list_phys);
    sawit_uhci_write16(u->io_base, SAWIT_UHCI_FRNUM, 0u);
    pci_cmd = sawit_pci_read16(pci->bus, pci->device, pci->function, 0x04u);
    sawit_pci_write16(pci->bus, pci->device, pci->function, 0x04u,
        (uint16_t)(pci_cmd | 0x0001u | SAWIT_PCI_COMMAND_BUSMASTER));
    sawit_uhci_write16(u->io_base, SAWIT_UHCI_CMD,
        SAWIT_UHCI_CMD_RUN | SAWIT_UHCI_CMD_CF | SAWIT_UHCI_CMD_MAXP);
    wait = 10000000u;
    while (wait--) {
        if (!(c->td[0].status & SAWIT_UHCI_TD_STS_ACTIVE) &&
            !(c->td[1].status & SAWIT_UHCI_TD_STS_ACTIVE) &&
            !(c->td[2].status & SAWIT_UHCI_TD_STS_ACTIVE)) { completed = 1; break; }
        if (c->td[0].status & SAWIT_UHCI_TD_STS_ERROR) break;
        if (c->td[1].status & SAWIT_UHCI_TD_STS_ERROR) break;
        if (c->td[2].status & SAWIT_UHCI_TD_STS_ERROR) break;
    }
    r->td_status[0] = (uint16_t)(c->td[0].status >> 16);
    r->td_status[1] = (uint16_t)(c->td[1].status >> 16);
    r->td_status[2] = (uint16_t)(c->td[2].status >> 16);
    r->port_status = sawit_uhci_read16(u->io_base, SAWIT_UHCI_PORTSC_OFFSET(port));
    r->error = completed ? 0u : 5u;
    if (completed) {
        /* A valid device descriptor begins with bLength=18, bDescriptorType=1. */
        if (c->descriptor_prefix[0] == 18u && c->descriptor_prefix[1] == 1u) {
            r->success = 1u;
            ++sawit_uhci_stage7_success_count;
        } else r->error = 6u;
    }
cleanup:
    /* Stop first, then remove bus mastering regardless of transaction outcome. */
    sawit_uhci_write16(u->io_base, SAWIT_UHCI_CMD, 0u);
    wait = 500000u;
    while (wait-- && !(sawit_uhci_read16(u->io_base, SAWIT_UHCI_STS) & SAWIT_UHCI_STS_HALTED)) { }
    status = sawit_uhci_read16(u->io_base, SAWIT_UHCI_STS);
    stopped = (status & SAWIT_UHCI_STS_HALTED) != 0u;
    pci_cmd = sawit_pci_read16(pci->bus, pci->device, pci->function, 0x04u);
    if (stopped) {
        sawit_pci_write16(pci->bus, pci->device, pci->function, 0x04u,
                          (uint16_t)(pci_cmd & ~SAWIT_PCI_COMMAND_BUSMASTER));
    } else {
        /* Fail closed: if HC won't halt, disable DMA and report hard failure. */
        sawit_pci_write16(pci->bus, pci->device, pci->function, 0x04u,
                          (uint16_t)(pci_cmd & ~SAWIT_PCI_COMMAND_BUSMASTER));
        r->success = 0u; r->error = 7u;
    }
    if (!r->success) ++sawit_uhci_stage7_fail_count;
    sawit_tulis_layar(r->success ? "\n[USB] Stage 7: device descriptor OK\n" :
                                  "\n[USB] Stage 7: transfer failed; PS/2 unchanged\n");
    return r->success ? 1 : 0;
}
static inline int sawit_usb_uhci_stage7_test_first_device(unsigned int controller) {
    unsigned int port;
    if (controller >= sawit_uhci_count) return 0;
    for (port = 0u; port < SAWIT_UHCI_MAX_PORTS; ++port) {
        if (sawit_usb_uhci_port_connected(controller, port))
            return sawit_usb_uhci_control_execute_device_prefix(controller, port);
    }
    sawit_tulis_layar("\n[USB] Stage 7: no connected root port\n");
    return 0;
}
static inline unsigned int sawit_usb_uhci_stage7_success_count(void) {
    return sawit_uhci_stage7_success_count;
}
static inline unsigned int sawit_usb_uhci_stage7_fail_count(void) {
    return sawit_uhci_stage7_fail_count;
}
static inline const struct sawit_uhci_stage7_result *
sawit_usb_uhci_stage7_result(unsigned int controller) {
    if (controller >= SAWIT_USB_MAX_CONTROLLERS) return
        (const struct sawit_uhci_stage7_result *)0;
    return &sawit_uhci_stage7_results[controller];
}

/* ---------- Panic ---------- */
static inline void sawit_panic(const char *message) {
    sawit_cli();
    sawit_serial_write("[PANIC] ");
    sawit_serial_write(message ? message : "unknown");
    sawit_serial_write("\n");
    sawit_tulis_layar("[PANIC] ");
    sawit_tulis_layar(message ? message : "unknown");
    sawit_tulis_layar("\n");
    for (;;) sawit_hlt();
}

/* ---------- PIC, PIT, GDT, IDT ---------- */
static inline void sawit_pic_remap(void) {
    sawit_outb(0x20, 0x11); sawit_outb(0x21, 0x20);
    sawit_outb(0x21, 0x04); sawit_outb(0x21, 0x01); sawit_outb(0x21, 0xFF);
    sawit_outb(0xA0, 0x11); sawit_outb(0xA1, 0x28);
    sawit_outb(0xA1, 0x02); sawit_outb(0xA1, 0x01); sawit_outb(0xA1, 0xFF);
    sawit_outb(0x21, 0xF8);   /* IRQ0, IRQ1, IRQ2 cascade */
    sawit_outb(0xA1, 0xEF);   /* IRQ12 mouse */
}
static inline void sawit_pic_eoi(unsigned int irq) {
    if (irq >= 8u) sawit_outb(0xA0, 0x20);
    sawit_outb(0x20, 0x20);
}

/* RHC 1.2a instrumentation. Counter aman inkremen dari IRQ/safe context. */
static volatile unsigned int sawit_mouse_packets = 0u;
static volatile unsigned int sawit_mouse_events_dropped = 0u;
static volatile int sawit_mouse_dx_min = 127;
static volatile int sawit_mouse_dx_max = -128;
static volatile int sawit_mouse_dy_min = 127;
static volatile int sawit_mouse_dy_max = -128;
static volatile unsigned int sawit_mouse_delta_samples = 0u;
static volatile unsigned int sawit_mouse_overflow_packets = 0u;
static volatile unsigned int sawit_mouse_clamped_events = 0u;
static volatile unsigned int sawit_mouse_cursor_redraws = 0u;
static volatile unsigned int sawit_mouse_wm_redraws = 0u;
static volatile unsigned int sawit_mouse_queue_high_watermark = 0u;
static volatile unsigned int sawit_mouse_cursor_redraw_ticks = 0u;
static volatile unsigned int sawit_mouse_cursor_redraw_max_ticks = 0u;
static volatile unsigned int sawit_mouse_last_source = 0u;
/* RHC 1.2a coordinate/delta diagnostics. Instrumentation only. */
static volatile unsigned char sawit_mouse_last_raw_packet[3];
static volatile unsigned char sawit_mouse_last_raw_flags = 0u;
static volatile unsigned char sawit_mouse_last_raw_x = 0u;
static volatile unsigned char sawit_mouse_last_raw_y = 0u;
static volatile int sawit_mouse_last_raw_dx = 0;
static volatile int sawit_mouse_last_raw_dy = 0;
static volatile int sawit_mouse_last_x_before = 0;
static volatile int sawit_mouse_last_x_after = 0;
static volatile int sawit_mouse_last_y_before = 0;
static volatile int sawit_mouse_last_y_after = 0;
static volatile unsigned int sawit_mouse_last_overflow_rejected = 0u;
static volatile unsigned int sawit_mouse_packet_start_invalid = 0u;
static volatile unsigned int sawit_mouse_apply_calls = 0u;
static volatile unsigned int sawit_mouse_applied_this_poll = 0u;
static volatile unsigned int sawit_mouse_applied_last_poll = 0u;
static volatile unsigned int sawit_mouse_applied_max_poll = 0u;
static volatile unsigned int sawit_mouse_clamp_x_count = 0u;
static volatile unsigned int sawit_mouse_clamp_y_count = 0u;
static volatile int sawit_mouse_x_min = 0;
static volatile int sawit_mouse_x_max = 0;
static volatile int sawit_mouse_y_min = 0;
static volatile int sawit_mouse_y_max = 0;
static volatile unsigned int sawit_mouse_pos_samples = 0u;
static volatile int sawit_mouse_dx_sum = 0;
static volatile int sawit_mouse_dy_sum = 0;
static volatile int sawit_mouse_cursor_draw_x = 0;
static volatile int sawit_mouse_cursor_draw_y = 0;
/* RHC 1.2a overflow audit: sequence tags link ISR packet fields to the
   safe-context event that applied or rejected them. */
static volatile unsigned int sawit_mouse_next_seq = 0u;
static volatile unsigned int sawit_mouse_last_packet_seq = 0u;
static volatile unsigned int sawit_mouse_last_applied_seq = 0u;
static volatile unsigned int sawit_mouse_current_seq = 0u;
static volatile unsigned int sawit_mouse_x_overflow_count = 0u;
static volatile unsigned int sawit_mouse_y_overflow_count = 0u;
static volatile unsigned int sawit_mouse_last_x_overflow = 0u;
static volatile unsigned int sawit_mouse_last_y_overflow = 0u;
static volatile unsigned int sawit_mouse_large_delta_count = 0u;
/* RHC 1.2a Stage A: read-only Get Device ID probe state. */
static volatile unsigned int sawit_mouse_id_status = 0u; /* 0=none 1=ok 2-5=error */
static volatile unsigned char sawit_mouse_id_ack = 0u;
static volatile unsigned char sawit_mouse_id_value = 0u;
static volatile unsigned int sawit_mouse_id_probe_count = 0u;
/* RHC 1.2a Stage B: linear sensitivity with carried fractional movement. */
static volatile int sawit_mouse_sensitivity_num = 1;
static volatile int sawit_mouse_sensitivity_den = 1;
static volatile int sawit_mouse_frac_x = 0;
static volatile int sawit_mouse_frac_y = 0;
static volatile int sawit_mouse_last_sign_x = 0;
static volatile int sawit_mouse_last_sign_y = 0;
static volatile int sawit_mouse_last_move_dx = 0;
static volatile int sawit_mouse_last_move_dy = 0;
/* RHC 1.2a timing audit. 100 Hz sawit_tick() only; no processor timestamp counter. */
static volatile uint32_t sawit_mouse_irq_arrival_tick = 0u;
static volatile uint32_t sawit_mouse_last_packet_tick = 0u;
static volatile uint32_t sawit_mouse_ipkt_min = 0xFFFFFFFFu;
static volatile uint32_t sawit_mouse_ipkt_max = 0u;
static volatile uint32_t sawit_mouse_qwait_min = 0xFFFFFFFFu;
static volatile uint32_t sawit_mouse_qwait_max = 0u;
static volatile uint32_t sawit_mouse_lat_min = 0xFFFFFFFFu;
static volatile uint32_t sawit_mouse_lat_max = 0u;
static volatile uint32_t sawit_mouse_last_latency = 0u;
static volatile uint32_t sawit_mouse_last_apply_tick = 0u;
static volatile uint32_t sawit_mouse_current_dequeue_tick = 0u;
static volatile uint32_t sawit_mouse_batch_last = 0u;
static volatile uint32_t sawit_mouse_batch_max = 0u;
static volatile uint32_t sawit_mouse_tick_bucket = 0u;
static volatile uint32_t sawit_mouse_packets_this_tick = 0u;
static volatile uint32_t sawit_mouse_packets_per_tick_max = 0u;
static volatile uint32_t sawit_mouse_same_tick_packets = 0u;
static volatile uint32_t sawit_mouse_idle_start_tick = 0u;
static volatile uint32_t sawit_mouse_idle_start_packets = 0u;

/* ---------- Input event queue (IRQ -> queue -> display/server) ----------
   ISR hanya boleh menaruh byte/scancode ke queue. Semua interpretasi dan
   penggambaran terjadi di sawit_input_poll() / sawit_mouse_poll() dari
   konteks aman, supaya keyboard tidak tercampur dengan paket mouse. */
#define SAWIT_INPUT_QUEUE 128u
#define SAWIT_INPUT_KEY   1u
#define SAWIT_INPUT_MOUSE 2u       /* PS/2 relative movement */
#define SAWIT_INPUT_MOUSE_ABS 3u   /* absolute tablet / HID backend */
#define SAWIT_MOUSE_SOURCE_NONE 0u
#define SAWIT_MOUSE_SOURCE_PS2  1u
#define SAWIT_MOUSE_SOURCE_ABS  2u
struct sawit_input_event {
    unsigned char type;
    unsigned char a, b, c;
    uint32_t x, y;                 /* dipakai event absolute */
    uint32_t seq;                  /* RHC 1.2a diagnostic sequence */
    uint32_t irq_tick;             /* first PS/2 byte arrival */
    uint32_t packet_tick;          /* 3-byte packet completion */
    uint32_t enqueue_tick;
    uint32_t dequeue_tick;
    uint32_t depth_enqueue;
    uint32_t depth_dequeue;
};
static volatile unsigned int sawit_mouse_source = SAWIT_MOUSE_SOURCE_NONE;
static struct sawit_input_event sawit_input_events[SAWIT_INPUT_QUEUE];
static unsigned int sawit_input_head = 0u;
static unsigned int sawit_input_tail = 0u;
static inline unsigned int sawit_input_queue_used(void) {
    return (sawit_input_head + SAWIT_INPUT_QUEUE - sawit_input_tail)
           % SAWIT_INPUT_QUEUE;
}
static inline void sawit_mouse_timing_add(uint32_t v,
                                          volatile uint32_t *lo,
                                          volatile uint32_t *hi) {
    if (*lo == 0xFFFFFFFFu || v < *lo) *lo = v;
    if (v > *hi) *hi = v;
}

static inline void sawit_input_push(unsigned char type,
                                    unsigned char a,
                                    unsigned char b,
                                    unsigned char c) {
    unsigned int next = (sawit_input_head + 1u) % SAWIT_INPUT_QUEUE;
    if (next == sawit_input_tail) {  /* penuh: buang event terbaru */
        if (type == SAWIT_INPUT_MOUSE || type == SAWIT_INPUT_MOUSE_ABS)
            ++sawit_mouse_events_dropped;
        return;
    }
    sawit_input_events[sawit_input_head].type = type;
    sawit_input_events[sawit_input_head].a = a;
    sawit_input_events[sawit_input_head].b = b;
    sawit_input_events[sawit_input_head].c = c;
    sawit_input_events[sawit_input_head].x = 0u;
    sawit_input_events[sawit_input_head].y = 0u;
    sawit_input_events[sawit_input_head].seq =
        (type == SAWIT_INPUT_MOUSE || type == SAWIT_INPUT_MOUSE_ABS)
        ? (uint32_t)++sawit_mouse_next_seq : 0u;
    sawit_input_events[sawit_input_head].irq_tick =
        (type == SAWIT_INPUT_MOUSE) ? sawit_mouse_irq_arrival_tick : 0u;
    sawit_input_events[sawit_input_head].packet_tick =
        (type == SAWIT_INPUT_MOUSE) ? sawit_mouse_last_packet_tick : 0u;
    sawit_input_events[sawit_input_head].enqueue_tick = sawit_tick();
    {
        unsigned int slot = sawit_input_head;
        sawit_input_head = next;
        {
            unsigned int used = sawit_input_queue_used();
            sawit_input_events[slot].depth_enqueue = used;
            if (used > sawit_mouse_queue_high_watermark)
                sawit_mouse_queue_high_watermark = used;
        }
    }
}
/* Backend absolut (mis. USB HID Tablet) mengirim koordinat ternormalisasi
   0..32767. Fungsi ini aman dipanggil dari driver polling/IRQ. */
static inline void sawit_input_push_absolute(uint32_t x, uint32_t y,
                                             unsigned char buttons) {
    unsigned int next = (sawit_input_head + 1u) % SAWIT_INPUT_QUEUE;
    if (next == sawit_input_tail) return;
    sawit_input_events[sawit_input_head].type = SAWIT_INPUT_MOUSE_ABS;
    sawit_input_events[sawit_input_head].a = (unsigned char)(buttons & 7u);
    sawit_input_events[sawit_input_head].b = 0u;
    sawit_input_events[sawit_input_head].c = 0u;
    sawit_input_events[sawit_input_head].x = x > 32767u ? 32767u : x;
    sawit_input_events[sawit_input_head].y = y > 32767u ? 32767u : y;
    sawit_input_events[sawit_input_head].seq =
        (uint32_t)++sawit_mouse_next_seq;
    sawit_input_events[sawit_input_head].irq_tick = 0u;
    sawit_input_events[sawit_input_head].packet_tick = 0u;
    sawit_input_events[sawit_input_head].enqueue_tick = sawit_tick();
    {
        unsigned int slot = sawit_input_head;
        sawit_input_head = next;
        {
            unsigned int used = sawit_input_queue_used();
            sawit_input_events[slot].depth_enqueue = used;
            if (used > sawit_mouse_queue_high_watermark)
                sawit_mouse_queue_high_watermark = used;
        }
    }
}
static inline void sawit_pit_init(unsigned int hz) {
    unsigned int divisor = hz ? (1193180u / hz) : 1193180u;
    sawit_outb(0x43, 0x36);
    sawit_outb(0x40, (uint8_t)(divisor & 0xFFu));
    sawit_outb(0x40, (uint8_t)((divisor >> 8) & 0xFFu));
}

#if defined(__GNUC__) || defined(__clang__)
struct sawit_gdt_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_mid;
    uint8_t  access;
    uint8_t  granularity;
    uint8_t  base_high;
} __attribute__((packed));

struct sawit_idt_entry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t  zero;
    uint8_t  type_attr;
    uint16_t offset_high;
} __attribute__((packed));

struct sawit_ptr16 {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

struct sawit_tss {
    uint32_t prev;
    uint32_t esp0, ss0, esp1, ss1, esp2, ss2;
    uint32_t cr3, eip, eflags, eax, ecx, edx, ebx, esp, ebp, esi, edi;
    uint32_t es, cs, ss, ds, fs, gs, ldt;
    uint16_t trap, iomap;
} __attribute__((packed));

static struct sawit_gdt_entry sawit_gdt[9];
static struct sawit_idt_entry sawit_idt[256];
static struct sawit_ptr16 sawit_gdtr;
static struct sawit_ptr16 sawit_idtr;
static volatile unsigned int sawit_tick_counter = 0;
static inline unsigned int sawit_tick(void);
static volatile int sawit_preempt_enabled = 0;
static volatile unsigned int sawit_preempt_counter = 0;
static volatile int sawit_wm_drawing = 0;
static volatile int sawit_mouse_x = 0;
static volatile int sawit_mouse_y = 0;
static volatile unsigned char sawit_mouse_buttons = 0;
static unsigned char sawit_mouse_packet_bytes[3];
static unsigned int sawit_mouse_packet_index = 0;
static int sawit_mouse_pending = 0;
static int sawit_mouse_ready = 0;
static int sawit_tdesktop_ready = 0;
static int sawit_tdesktop_active(void) { return sawit_tdesktop_ready ? 1 : 0; }
static int sawit_tdesk_cx = 4;
static int sawit_tdesk_cy = 12;
static int sawit_tdesk_sel = 0;
static unsigned char sawit_tdesk_shadow[80u * 25u * 2u];
static int sawit_tdesk_shadow_ready = 0;
#define SAWIT_PREEMPT_INTERVAL 5u  /* 100 Hz -> switch tiap ~50 ms */
static void sawit_yield_internal(int from_isr);
static inline void sawit_preempt_start(void) { sawit_preempt_enabled = 1; }
static inline void sawit_preempt_stop(void) { sawit_preempt_enabled = 0; }
static inline int sawit_preempt_active(void) { return sawit_preempt_enabled; }
static struct sawit_tss sawit_tss;

static void sawit_gdt_set(int index, uint32_t base, uint32_t limit,
                          uint8_t access, uint8_t granularity) {
    sawit_gdt[index].limit_low = (uint16_t)(limit & 0xFFFFu);
    sawit_gdt[index].base_low = (uint16_t)(base & 0xFFFFu);
    sawit_gdt[index].base_mid = (uint8_t)((base >> 16) & 0xFFu);
    sawit_gdt[index].access = access;
    sawit_gdt[index].granularity = (uint8_t)(((limit >> 16) & 0x0Fu) | (granularity & 0xF0u));
    sawit_gdt[index].base_high = (uint8_t)((base >> 24) & 0xFFu);
}

static void sawit_gdt_install(void) {
    uint32_t tss_base = (uint32_t)(uintptr_t)&sawit_tss;
    uint32_t tss_limit = (uint32_t)sizeof(sawit_tss) - 1u;
    sawit_gdt_set(0, 0, 0, 0, 0);
    sawit_gdt_set(1, 0, 0xFFFFFu, 0x9A, 0xCF); /* kernel code */
    sawit_gdt_set(2, 0, 0xFFFFFu, 0x92, 0xCF); /* kernel data */
    sawit_gdt_set(3, 0, 0xFFFFFu, 0xFA, 0xCF); /* user code (siap ring3) */
    sawit_gdt_set(4, 0, 0xFFFFFu, 0xF2, 0xCF); /* user data */
    sawit_gdt_set(5, tss_base, tss_limit, 0x89, 0x40); /* TSS */
    /* 4c: 16-bit real-mode trampoline. Base entry 6 diubah saat dipanggil
       agar EIP 16-bit tetap di bawah 64 KB. */
    sawit_gdt_set(6, 0, 0xFFFFu, 0x9A, 0x00); /* 0x30: code16 base dinamis */
    sawit_gdt_set(7, 0, 0xFFFFu, 0x92, 0x00); /* 0x38: data16 base 0 */
    sawit_gdt_set(8, 0, 0xFFFFu, 0x9A, 0x00); /* 0x40: code16 base 0 */
    sawit_tss.ss0 = 0x10;
    sawit_tss.esp0 = 0;
    sawit_gdtr.limit = (uint16_t)(sizeof(sawit_gdt) - 1);
    sawit_gdtr.base = (uint32_t)(uintptr_t)&sawit_gdt[0];
#if defined(__ELF__)
    __asm__ volatile ("lgdt %0" : : "m"(sawit_gdtr));
    __asm__ volatile (
        "ljmp $0x08, $1f\n"
        "1:\n"
        "mov $0x10, %%ax\n"
        "mov %%ax, %%ds\n"
        "mov %%ax, %%es\n"
        "mov %%ax, %%fs\n"
        "mov %%ax, %%gs\n"
        "mov %%ax, %%ss\n"
        "mov $0x28, %%ax\n"
        "ltr %%ax\n"
        : : : "eax");
#else
    /* COFF/PE tidak mendukung ljmp; jalur ini hanya untuk compile-check Windows. */
    sawit_serial_write("[warn] GDT loader dilewati pada target non-ELF\n");
#endif
}

static void sawit_idt_set(unsigned int index, uint32_t offset) {
    sawit_idt[index].offset_low = (uint16_t)(offset & 0xFFFFu);
    sawit_idt[index].selector = 0x08;
    sawit_idt[index].zero = 0;
    sawit_idt[index].type_attr = 0x8E; /* present, DPL=0, interrupt gate */
    sawit_idt[index].offset_high = (uint16_t)(offset >> 16);
}

/* Gate syscall bisa dipanggil dari ring 3 (DPL=3). */
static void sawit_idt_set_user(unsigned int index, uint32_t offset) {
    sawit_idt_set(index, offset);
    sawit_idt[index].type_attr = 0xEE; /* present, DPL=3, interrupt gate */
}

static void __attribute__((interrupt)) sawit_isr_exception(void *frame) {
    (void)frame;
    sawit_panic("exception CPU");
}
static void __attribute__((interrupt)) sawit_isr_pagefault(void *frame) {
    (void)frame;
    sawit_panic("page fault");
}
static void __attribute__((interrupt)) sawit_isr_gpf(void *frame) {
    (void)frame;
    sawit_panic("general protection fault");
}
static void __attribute__((interrupt)) sawit_isr_default(void *frame) {
    (void)frame;
    sawit_panic("interupsi tak tertangani");
}

static void __attribute__((interrupt)) sawit_isr_timer(void *frame) {
    (void)frame;
    ++sawit_tick_counter;
    sawit_pic_eoi(0);
    if (sawit_preempt_enabled && !sawit_wm_drawing) {
        if (++sawit_preempt_counter >= SAWIT_PREEMPT_INTERVAL) {
            sawit_preempt_counter = 0u;
            sawit_yield_internal(1);
        }
    }
}

static void sawit_keyboard_push(unsigned char sc);
static void sawit_process_init(void);
static void sawit_yield(void);
static void sawit_yield_internal(int from_isr);
static void sawit_fb_init(void);
#if defined(SAWIT_ENABLE_VBE) && defined(__ELF__) && defined(__i386__)
static void sawit_vbe_init(void);
#endif
static void sawit_wm_draw(void);
static void sawit_wm_mouse_event(void);
static void sawit_tdesktop_draw(void);
static void sawit_mouse_packet(unsigned char b);
static unsigned int sawit_process_current_id(void);
static unsigned int sawit_current_ring(void);
static void sawit_process_exit(void);

/* Storage forward declarations (dipakai syscall & demo). */
static int sawit_fs_read(int fd, unsigned char *buf, unsigned int len);
static int sawit_fs_write(int fd, const unsigned char *buf, unsigned int len);
static int sawit_fs_open(const char *name);
static void sawit_fs_setname(char *dst, const char *src);
static void sawit_fs_list(void);

/* Userland forward declarations (dipakai dispatcher syscall). */
static int sawit_user_ptr_ok(uint32_t addr, uint32_t len);
static int sawit_user_cstr_ok(uint32_t addr, uint32_t max_len);
static int sawit_exec(const char *name);

struct sawit_syscall_frame {
    uint32_t gs, fs, es, ds;
    uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
    uint32_t int_no, err_code;
    uint32_t eip, cs, eflags, useresp, ss;
};

/* CS yang didorong CPU: 0x08 untuk syscall dari kernel, 0x1B dari ring 3. */
static inline int sawit_sys_from_user(const struct sawit_syscall_frame *f) {
    return f && (f->cs & 3u) != 0u;
}

/* Dispatcher dipanggil dari stub asm dengan frame register lengkap.
   extern "C" mencegah name-mangling saat header dipakai dari .sawitpp (C++). */
#ifdef __cplusplus
extern "C" {
#endif
static void __attribute__((used)) sawit_syscall_dispatch(struct sawit_syscall_frame *f) {
    if (!f) return;
    switch (f->eax) {
    case 0: /* yield */
        sawit_yield();
        f->eax = 0;
        break;
    case 1: /* getpid */
        f->eax = sawit_process_current_id();
        break;
    case 2: /* write(fd, buf, len) — buffer user divalidasi bila dari ring 3 */
        if (f->ecx && f->edx && f->edx <= 4096u &&
            (!sawit_sys_from_user(f) || sawit_user_ptr_ok(f->ecx, f->edx))) {
            const char *text = (const char *)(uintptr_t)f->ecx;
            unsigned int i;
            for (i = 0; i < f->edx && text[i]; ++i)
                sawit_kernel_putc((unsigned char)text[i]);
            f->eax = i;
        } else f->eax = 0;
        break;
    case 3: /* exit */
        sawit_process_exit();
        break;
    case 4: /* fs_read(fd, buf, len) */
        if (!sawit_sys_from_user(f) || sawit_user_ptr_ok(f->ecx, f->edx))
            f->eax = sawit_fs_read((int)f->ebx,
                (unsigned char *)(uintptr_t)f->ecx, f->edx);
        else f->eax = (uint32_t)-1;
        break;
    case 5: /* fs_write(fd, buf, len) */
        if (!sawit_sys_from_user(f) || sawit_user_ptr_ok(f->ecx, f->edx))
            f->eax = sawit_fs_write((int)f->ebx,
                (const unsigned char *)(uintptr_t)f->ecx, f->edx);
        else f->eax = (uint32_t)-1;
        break;
    case 6: /* fs_open(name) */
        if (!sawit_sys_from_user(f) || sawit_user_cstr_ok(f->ebx, 32u))
            f->eax = sawit_fs_open((const char *)(uintptr_t)f->ebx);
        else f->eax = (uint32_t)-1;
        break;
    case 7: /* fs_list */
        sawit_fs_list();
        f->eax = 0;
        break;
    case 8: /* exec(name) */
        if (!sawit_sys_from_user(f) || sawit_user_cstr_ok(f->ebx, 32u))
            f->eax = sawit_exec((const char *)(uintptr_t)f->ebx);
        else f->eax = (uint32_t)-1;
        break;
    default:
        f->eax = (uint32_t)-1;
        break;
    }
}
#ifdef __cplusplus
} /* extern "C" */
#endif

#if defined(__ELF__) && defined(__i386__)
/* Stub ring-0 untuk int 0x80.
 *
 * Atribut `interrupt` GCC TIDAK menaruh frame register lengkap: argumen
 * `void *raw` hanya menunjuk ke EIP yang didorong CPU. Akibatnya pembacaan
 * f->eax (offset 44) mengambil sampah dari stack pemanggil dan dispatch
 * bisa masuk ke case 0/3 (yield/exit) secara acak -> context switch merusak
 * frame interrupt -> "exception CPU".
 *
 * Stub ini menaruh sendiri int_no/err_code + pusha + segment, sehingga
 * tata letaknya persis struct sawit_syscall_frame:
 *   gs fs es ds | edi esi ebp esp ebx edx ecx eax | int_no err_code | eip cs eflags
 * Nilai balik ditulis lewat f->eax lalu popa mengembalikannya ke EAX.
 * Gate 0x8E adalah interrupt gate (DPL=0), jadi IF otomatis mati saat masuk
 * dan dikembalikan oleh iret. */
__attribute__((naked)) static void sawit_isr_syscall(void) {
    __asm__ volatile (
        "pushl $0\n\t"              /* err_code */
        "pushl $128\n\t"            /* int_no */
        "pusha\n\t"                 /* eax ecx edx ebx esp ebp esi edi */
        "pushl %%ds\n\t"
        "pushl %%es\n\t"
        "pushl %%fs\n\t"
        "pushl %%gs\n\t"
        "movl $0x10, %%eax\n\t"     /* selector data kernel */
        "movl %%eax, %%ds\n\t"
        "movl %%eax, %%es\n\t"
        "movl %%esp, %%eax\n\t"
        "pushl %%eax\n\t"           /* argumen: pointer ke frame */
        "call sawit_syscall_dispatch\n\t"
        "addl $4, %%esp\n\t"
        "popl %%gs\n\t"
        "popl %%fs\n\t"
        "popl %%es\n\t"
        "popl %%ds\n\t"
        "popa\n\t"
        "addl $8, %%esp\n\t"        /* buang int_no + err_code */
        "iret\n\t"
        : : : "memory");
}
#else
/* Compile-check Windows (COFF): tidak pernah dijalankan. */
static void __attribute__((interrupt)) sawit_isr_syscall(void *raw) {
    sawit_syscall_dispatch((struct sawit_syscall_frame *)raw);
}
#endif

/* Status 8042: bit0 = output buffer penuh, bit5 = data berasal dari mouse.
   Jangan pernah membaca 0x60 untuk data mouse sebagai scancode keyboard. */
static inline int sawit_kbc_key_pending(void) {
    unsigned char st = sawit_inb(0x64);
    return (st & 0x01u) && !(st & 0x20u);
}
static inline int sawit_kbc_mouse_pending(void) {
    unsigned char st = sawit_inb(0x64);
    return (st & 0x21u) == 0x21u;
}
/* Counter diagnostik dideklarasikan sebelum ISR karena dipakai langsung di IRQ1. */
static volatile unsigned int sawit_kbd_irq_count = 0u;
static volatile unsigned int sawit_kbd_byte_count = 0u;
static volatile unsigned int sawit_kbd_scancode_count = 0u;
static volatile unsigned int sawit_kbd_char_count = 0u;
static volatile unsigned int sawit_kbd_scancode_drop_count = 0u;
static volatile unsigned int sawit_kbd_char_drop_count = 0u;
static volatile unsigned int sawit_kbd_scancode_consume_count = 0u;
static volatile unsigned char sawit_kbd_cfg_snapshot = 0u;
static volatile unsigned char sawit_kbd_status_snapshot = 0u;
static volatile unsigned char sawit_kbd_cfg_snapshot_ready = 0u;
static unsigned char sawit_kbd_trace[64u];
static volatile unsigned int sawit_kbd_trace_head = 0u;
static unsigned int sawit_kbd_trace_tail = 0u;
static void __attribute__((interrupt)) sawit_isr_keyboard(void *frame) {
    unsigned int guard = 4u;
    (void)frame;
    /* Keyboard tetap masuk ring buffer sendiri. Antrean input dipakai mouse;
       memaksa keyboard lewat antrean yang sama membuatnya ikut tertunda. */
    ++sawit_kbd_irq_count;
    while (guard-- && sawit_kbc_key_pending()) {
        unsigned char sc = sawit_inb(0x60);
        ++sawit_kbd_byte_count;
        sawit_keyboard_push(sc);
    }
    sawit_pic_eoi(1);
}

/* IRQ12: paket tetikus PS/2 3 byte. */
static void __attribute__((interrupt)) sawit_isr_mouse(void *frame) {
    (void)frame;
    if (sawit_kbc_mouse_pending()) sawit_mouse_packet(sawit_inb(0x60));
    sawit_pic_eoi(12);
}

static void sawit_idt_install(void) {
    unsigned int i;
    for (i = 0; i < 256u; ++i)
        sawit_idt_set(i, (uint32_t)(uintptr_t)&sawit_isr_default);
    for (i = 0; i < 32u; ++i)
        sawit_idt_set(i, (uint32_t)(uintptr_t)&sawit_isr_exception);
    sawit_idt_set(13, (uint32_t)(uintptr_t)&sawit_isr_gpf);   /* GPF */
    sawit_idt_set(14, (uint32_t)(uintptr_t)&sawit_isr_pagefault);
    sawit_idt_set(32, (uint32_t)(uintptr_t)&sawit_isr_timer);
    sawit_idt_set(33, (uint32_t)(uintptr_t)&sawit_isr_keyboard);
    sawit_idt_set(44, (uint32_t)(uintptr_t)&sawit_isr_mouse);   /* IRQ12 */
    sawit_idt_set_user(128, (uint32_t)(uintptr_t)&sawit_isr_syscall);
    sawit_idtr.limit = (uint16_t)(sizeof(sawit_idt) - 1);
    sawit_idtr.base = (uint32_t)(uintptr_t)&sawit_idt[0];
#if defined(__ELF__)
    __asm__ volatile ("lidt %0" : : "m"(sawit_idtr));
#endif
}

static inline unsigned int sawit_tick(void) { return sawit_tick_counter; }
static inline void sawit_tunda(unsigned int ticks) {
    unsigned int target = sawit_tick_counter + ticks;
    while (sawit_tick_counter < target) {
        sawit_mouse_poll();
        sawit_hlt();
    }
}
static inline void sawit_pasang_mesin(unsigned int hz) {
    sawit_gdt_install();
    sawit_idt_install();
    sawit_serial_init();
    sawit_pit_init(hz);
    sawit_pic_remap();
    sawit_process_init();
    /* USB discovery/probe/schedule hanya dijalankan manual melalui cusb.
       Boot path tetap fokus pada subsistem legacy agar PS/2 terisolasi. */
    sawit_sti();
}
#else
static inline unsigned int sawit_tick(void) { return 0; }
static inline void sawit_tunda(unsigned int ticks) { (void)ticks; }
static inline void sawit_pasang_mesin(unsigned int hz) { (void)hz; sawit_serial_init(); }
#endif

/* ---------- Keyboard: scancode set 1 -> ASCII + ring buffer ---------- */
#define SAWIT_KB_BUFFER 256u
static char sawit_kb_buffer[SAWIT_KB_BUFFER];
static unsigned char sawit_sc_buffer[64u];
static unsigned int sawit_kb_head = 0;
static unsigned int sawit_kb_tail = 0;
static unsigned int sawit_sc_head = 0;
static unsigned int sawit_sc_tail = 0;
/* Trace scancode direkam di ISR, lalu dicetak dari konteks polling aman. */
static unsigned char sawit_kb_shift = 0;
static unsigned char sawit_kb_caps = 0;

static char sawit_sc_ascii[128];
static char sawit_sc_shift[128];
static int sawit_sc_tables_ready = 0;

static void sawit_sc_tables_init(void) {
    if (sawit_sc_tables_ready) return;
    sawit_sc_ascii[0x02]='1'; sawit_sc_ascii[0x03]='2'; sawit_sc_ascii[0x04]='3';
    sawit_sc_ascii[0x05]='4'; sawit_sc_ascii[0x06]='5'; sawit_sc_ascii[0x07]='6';
    sawit_sc_ascii[0x08]='7'; sawit_sc_ascii[0x09]='8'; sawit_sc_ascii[0x0A]='9';
    sawit_sc_ascii[0x0B]='0'; sawit_sc_ascii[0x0C]='-'; sawit_sc_ascii[0x0D]='=';
    sawit_sc_ascii[0x0E]='\b'; sawit_sc_ascii[0x0F]='\t';
    sawit_sc_ascii[0x10]='q'; sawit_sc_ascii[0x11]='w'; sawit_sc_ascii[0x12]='e';
    sawit_sc_ascii[0x13]='r'; sawit_sc_ascii[0x14]='t'; sawit_sc_ascii[0x15]='y';
    sawit_sc_ascii[0x16]='u'; sawit_sc_ascii[0x17]='i'; sawit_sc_ascii[0x18]='o';
    sawit_sc_ascii[0x19]='p'; sawit_sc_ascii[0x1A]='['; sawit_sc_ascii[0x1B]=']';
    sawit_sc_ascii[0x1C]='\n'; sawit_sc_ascii[0x1E]='a'; sawit_sc_ascii[0x1F]='s';
    sawit_sc_ascii[0x20]='d'; sawit_sc_ascii[0x21]='f'; sawit_sc_ascii[0x22]='g';
    sawit_sc_ascii[0x23]='h'; sawit_sc_ascii[0x24]='j'; sawit_sc_ascii[0x25]='k';
    sawit_sc_ascii[0x26]='l'; sawit_sc_ascii[0x27]=';'; sawit_sc_ascii[0x28]='\'';
    sawit_sc_ascii[0x29]='`'; sawit_sc_ascii[0x2B]='\\'; sawit_sc_ascii[0x2C]='z';
    sawit_sc_ascii[0x2D]='x'; sawit_sc_ascii[0x2E]='c'; sawit_sc_ascii[0x2F]='v';
    sawit_sc_ascii[0x30]='b'; sawit_sc_ascii[0x31]='n'; sawit_sc_ascii[0x32]='m';
    sawit_sc_ascii[0x33]=','; sawit_sc_ascii[0x34]='.'; sawit_sc_ascii[0x35]='/';
    sawit_sc_ascii[0x37]='*'; sawit_sc_ascii[0x39]=' ';
    sawit_sc_shift[0x02]='!'; sawit_sc_shift[0x03]='@'; sawit_sc_shift[0x04]='#';
    sawit_sc_shift[0x05]='$'; sawit_sc_shift[0x06]='%'; sawit_sc_shift[0x07]='^';
    sawit_sc_shift[0x08]='&'; sawit_sc_shift[0x09]='*'; sawit_sc_shift[0x0A]='(';
    sawit_sc_shift[0x0B]=')'; sawit_sc_shift[0x0C]='_'; sawit_sc_shift[0x0D]='+';
    sawit_sc_shift[0x1A]='{'; sawit_sc_shift[0x1B]='}'; sawit_sc_shift[0x27]=':';
    sawit_sc_shift[0x28]='"'; sawit_sc_shift[0x29]='~'; sawit_sc_shift[0x2B]='|';
    sawit_sc_shift[0x33]='<'; sawit_sc_shift[0x34]='>'; sawit_sc_shift[0x35]='?';
    sawit_sc_tables_ready = 1;
}

static inline int sawit_scancode_to_char(unsigned char sc) {
    unsigned char ch;
    sawit_sc_tables_init();
    if (sc >= 128u) return -1;
    ch = (unsigned char)sawit_sc_ascii[sc];
    if (!ch) return -1;
    if (ch >= 'a' && ch <= 'z' && (sawit_kb_shift ^ sawit_kb_caps))
        return (int)(ch - 32);
    if (sawit_kb_shift && sawit_sc_shift[sc]) return (int)sawit_sc_shift[sc];
    return (int)ch;
}

static void sawit_keyboard_push(unsigned char sc) {
    unsigned int next;
    int ch;
    next = (sawit_sc_head + 1u) % sizeof(sawit_sc_buffer);
    if (next != sawit_sc_tail) {
        sawit_sc_buffer[sawit_sc_head] = sc;
        sawit_sc_head = next;
        ++sawit_kbd_scancode_count;
    } else {
        ++sawit_kbd_scancode_drop_count;
    }
    {
        unsigned int trace_next = (sawit_kbd_trace_head + 1u) % 64u;
        if (trace_next != sawit_kbd_trace_tail) {
            sawit_kbd_trace[sawit_kbd_trace_head] = sc;
            sawit_kbd_trace_head = trace_next;
        }
    }
    if (sc == 0x2Au || sc == 0x36u) { sawit_kb_shift = 1; return; }
    if (sc == 0xAAu || sc == 0xB6u) { sawit_kb_shift = 0; return; }
    if (sc == 0x3Au) { sawit_kb_caps = (unsigned char)!sawit_kb_caps; return; }
    if (sc & 0x80u) return;
    ch = sawit_scancode_to_char(sc);
    if (ch < 0) return;
    next = (sawit_kb_head + 1u) % SAWIT_KB_BUFFER;
    if (next == sawit_kb_tail) {
        ++sawit_kbd_char_drop_count;
        return;
    }
    sawit_kb_buffer[sawit_kb_head] = (char)ch;
    sawit_kb_head = next;
    ++sawit_kbd_char_count;
}

/* Kompatibilitas: dump trace ke COM1 hanya dipanggil eksplisit. Dulu fungsi
   ini dipanggil tiap kali input dibaca; pada VM tanpa COM1, sawit_serial_putc
   bisa memutar guard 100000 x per karakter dan membuat shell terlihat mati
   walaupun scancode sudah masuk ring buffer. */
static inline void sawit_keyboard_debug_flush(void) {
    static const char hex[] = "0123456789ABCDEF";
    while (sawit_kbd_trace_tail != sawit_kbd_trace_head) {
        unsigned char sc = sawit_kbd_trace[sawit_kbd_trace_tail];
        sawit_kbd_trace_tail = (sawit_kbd_trace_tail + 1u) % 64u;
        sawit_serial_write("[kbd] sc=0x");
        sawit_serial_putc((unsigned char)hex[(sc >> 4) & 0x0Fu]);
        sawit_serial_putc((unsigned char)hex[sc & 0x0Fu]);
        sawit_serial_write("\n");
    }
}
static inline void sawit_keyboard_debug_dump(void) {
    sawit_serial_write("[kbd] cfg="); sawit_serial_write_u32(sawit_kbd_cfg_snapshot);
    sawit_serial_write(" st="); sawit_serial_write_u32(sawit_kbd_status_snapshot);
    sawit_serial_write(" kben="); sawit_serial_write_u32(sawit_kbd_cfg_snapshot & 1u);
    sawit_serial_write(" auxen="); sawit_serial_write_u32((sawit_kbd_cfg_snapshot >> 1u) & 1u);
    sawit_serial_write(" snap="); sawit_serial_write_u32(sawit_kbd_cfg_snapshot_ready);
    sawit_serial_write("\n");
    sawit_serial_write("[kbd] irq="); sawit_serial_write_u32(sawit_kbd_irq_count);
    sawit_serial_write(" bytes="); sawit_serial_write_u32(sawit_kbd_byte_count);
    sawit_serial_write(" scancode="); sawit_serial_write_u32(sawit_kbd_scancode_count);
    sawit_serial_write(" char="); sawit_serial_write_u32(sawit_kbd_char_count);
    sawit_serial_write(" drop="); sawit_serial_write_u32(sawit_kbd_scancode_drop_count);
    sawit_serial_write(" chardrop="); sawit_serial_write_u32(sawit_kbd_char_drop_count);
    sawit_serial_write(" scdone="); sawit_serial_write_u32(sawit_kbd_scancode_consume_count);
    sawit_serial_write("\n");
}
/* Diagnostik tanpa COM1: memakai backend terminal D1 yang aktif. */
static inline void sawit_keyboard_debug_dump_screen(void) {
    sawit_buzzer("[kbd] cfg=%x st=%x kben=%u auxen=%u snap=%u\n",
                 (unsigned int)sawit_kbd_cfg_snapshot,
                 (unsigned int)sawit_kbd_status_snapshot,
                 (unsigned int)(sawit_kbd_cfg_snapshot & 1u),
                 (unsigned int)((sawit_kbd_cfg_snapshot >> 1u) & 1u),
                 (unsigned int)sawit_kbd_cfg_snapshot_ready);
    sawit_buzzer("[kbd] irq=%u bytes=%u sc=%u chardrop=%u\n",
                 sawit_kbd_irq_count, sawit_kbd_byte_count,
                 sawit_kbd_scancode_count, sawit_kbd_char_drop_count);
    sawit_buzzer("[kbd] char=%u scdrop=%u scdone=%u\n",
                 sawit_kbd_char_count, sawit_kbd_scancode_drop_count,
                 sawit_kbd_scancode_consume_count);
    sawit_buzzer("[kbd] trace:");
    while (sawit_kbd_trace_tail != sawit_kbd_trace_head) {
        unsigned char sc = sawit_kbd_trace[sawit_kbd_trace_tail];
        sawit_kbd_trace_tail = (sawit_kbd_trace_tail + 1u) % 64u;
        sawit_buzzer(" %x", (unsigned int)sc);
    }
    sawit_buzzer("\n");
}
/* RHC 1.2a: diagnostic input mouse. Tanpa COM1, tanpa akses port. */
static inline void sawit_mouse_debug_dump_screen(void) {
    sawit_buzzer("[mouse] src=%u n=%u pkts=%u apply=%u badstart=%u\n",
                 sawit_mouse_last_source, sawit_mouse_delta_samples,
                 sawit_mouse_packets, sawit_mouse_apply_calls,
                 sawit_mouse_packet_start_invalid);
    sawit_buzzer("[mouse] seq=%u/%u xovf=%u yovf=%u lxo=%u lyo=%u\n",
                 sawit_mouse_last_packet_seq, sawit_mouse_last_applied_seq,
                 sawit_mouse_x_overflow_count, sawit_mouse_y_overflow_count,
                 sawit_mouse_last_x_overflow, sawit_mouse_last_y_overflow);
    sawit_buzzer("[mouse] drop=%u ovf=%u clamp=%u cx=%u cy=%u qmax=%u\n",
                 sawit_mouse_events_dropped, sawit_mouse_overflow_packets,
                 sawit_mouse_clamped_events, sawit_mouse_clamp_x_count,
                 sawit_mouse_clamp_y_count, sawit_mouse_queue_high_watermark);
    if (!sawit_mouse_delta_samples) {
        sawit_buzzer("[mouse] dx=-- dy=--\n");
    } else {
        sawit_buzzer("[mouse] dx=%d..%d dy=%d..%d\n",
                     sawit_mouse_dx_min, sawit_mouse_dx_max,
                     sawit_mouse_dy_min, sawit_mouse_dy_max);
    }
    sawit_buzzer("[mouse] sum=%d/%d x=%d..%d y=%d..%d\n",
                 sawit_mouse_dx_sum, sawit_mouse_dy_sum,
                 sawit_mouse_x_min, sawit_mouse_x_max,
                 sawit_mouse_y_min, sawit_mouse_y_max);
    sawit_buzzer("[mouse] raw=%x.%x.%x flags=%x rx=%x ry=%x\n",
                 (unsigned int)sawit_mouse_last_raw_packet[0],
                 (unsigned int)sawit_mouse_last_raw_packet[1],
                 (unsigned int)sawit_mouse_last_raw_packet[2],
                 (unsigned int)sawit_mouse_last_raw_flags,
                 (unsigned int)sawit_mouse_last_raw_x,
                 (unsigned int)sawit_mouse_last_raw_y);
    sawit_buzzer("[mouse] sdx=%d sdy=%d pre=%d,%d post=%d,%d\n",
                 sawit_mouse_last_raw_dx, sawit_mouse_last_raw_dy,
                 sawit_mouse_last_x_before, sawit_mouse_last_y_before,
                 sawit_mouse_last_x_after, sawit_mouse_last_y_after);
    sawit_buzzer("[mouse] ovf_rej=%u large=%u poll=%u/%u/%u draw=%d,%d\n",
                 sawit_mouse_last_overflow_rejected,
                 sawit_mouse_large_delta_count,
                 sawit_mouse_applied_last_poll, sawit_mouse_applied_max_poll,
                 sawit_mouse_applied_this_poll,
                 sawit_mouse_cursor_draw_x, sawit_mouse_cursor_draw_y);
    {
        uint32_t idle_ticks = 0u, idle_packets = 0u;
        if (sawit_mouse_idle_start_tick) {
            idle_ticks = sawit_tick() - sawit_mouse_idle_start_tick;
            idle_packets = sawit_mouse_packets - sawit_mouse_idle_start_packets;
        }
        sawit_buzzer("[time] SEQ=%u/%u QWAIT=%u/%u IPKT=%u/%u\n",
                     sawit_mouse_last_packet_seq,
                     sawit_mouse_last_applied_seq,
                     sawit_mouse_qwait_min, sawit_mouse_qwait_max,
                     sawit_mouse_ipkt_min, sawit_mouse_ipkt_max);
        sawit_buzzer("[time] BATCH=%u/%u QDEPTH=%u/%u PTICK=%u/%u\n",
                     sawit_mouse_batch_last, sawit_mouse_batch_max,
                     sawit_input_queue_used(), sawit_mouse_queue_high_watermark,
                     sawit_mouse_packets_this_tick,
                     sawit_mouse_packets_per_tick_max);
        sawit_buzzer("[time] LAT=%u/%u SAME=%u IDLE=%u/%u\n",
                     sawit_mouse_lat_min, sawit_mouse_lat_max,
                     sawit_mouse_same_tick_packets,
                     idle_ticks, idle_packets);
    }
    sawit_buzzer("[mouse] sens=%d/%d raw=%d,%d move=%d,%d frac=%d,%d\n",
                 sawit_mouse_sensitivity_num, sawit_mouse_sensitivity_den,
                 sawit_mouse_last_raw_dx, sawit_mouse_last_raw_dy,
                 sawit_mouse_last_move_dx, sawit_mouse_last_move_dy,
                 sawit_mouse_frac_x, sawit_mouse_frac_y);
    sawit_buzzer("[mouseid] st=%u ack=%x id=%x probes=%u\n",
                 sawit_mouse_id_status, (unsigned int)sawit_mouse_id_ack,
                 (unsigned int)sawit_mouse_id_value,
                 sawit_mouse_id_probe_count);
    sawit_buzzer("[mouse] redraw=%u wm=%u rt=%u rmax=%u\n",
                 sawit_mouse_cursor_redraws, sawit_mouse_wm_redraws,
                 sawit_mouse_cursor_redraw_ticks,
                 sawit_mouse_cursor_redraw_max_ticks);
}

static inline int sawit_sadap_scancode(void) {
    sawit_mouse_poll();  /* jalankan antrean input sebelum membaca buffer */
    if (sawit_stdin_bungkam) return -1;
    if (sawit_sc_tail != sawit_sc_head) {
        unsigned char sc = sawit_sc_buffer[sawit_sc_tail];
        sawit_sc_tail = (sawit_sc_tail + 1u) % sizeof(sawit_sc_buffer);
        ++sawit_kbd_scancode_consume_count;
        return (int)sc;
    }
    return -1;  /* jangan pernah membaca 0x60 langsung dari sini */
}

static inline int sawit_sadap_karakter(void) {
    sawit_mouse_poll();  /* antrean input diproses dulu, baru buffer dibaca */
    if (sawit_stdin_bungkam) return -1;
    if (sawit_kb_tail != sawit_kb_head) {
        int ch = (int)sawit_kb_buffer[sawit_kb_tail];
        sawit_kb_tail = (sawit_kb_tail + 1u) % SAWIT_KB_BUFFER;
        return ch;
    }
    return -1;  /* jangan pernah membaca 0x60 langsung dari sini */
}

static inline char *sawit_sadap_baris(char *buffer, unsigned long size) {
    unsigned long i = 0;
    if (!buffer || size == 0) return (char *)0;
    for (;;) {
        int ch;
        while ((ch = sawit_sadap_karakter()) < 0) sawit_hlt();
        if (ch == '\n' || ch == '\r') break;
        if (ch == '\b') {
            if (i > 0) {
                --i;
                sawit_kernel_putc('\b');
            }
            continue;
        }
        /* Buffer penuh: tetap konsumsi sampai Enter supaya sisa ketikan tidak
           bocor ke prompt berikutnya, tapi jangan ditulis ke layar. */
        if (ch >= 32 && i < size - 1u) {
            buffer[i++] = (char)ch;
            sawit_kernel_putc((unsigned char)ch);
        }
    }
    buffer[i] = '\0';
    sawit_kernel_putc('\n');
    return buffer;
}

static inline void sawit_sadap_sisa(void) {
    /* Buang input lintas-mode dan pulihkan modifier yang mungkin tertinggal
       bila key-release terjadi tepat saat desktop berganti. Jangan reset
       controller 8042: mouse PS/2 tetap aktif. */
    sawit_kb_head = sawit_kb_tail = 0u;
    sawit_sc_head = sawit_sc_tail = 0u;
    sawit_kb_shift = 0u;
}

static inline int sawit_sadap(const char *format, ...) {
    char line[256];
    const char *f;
    const char *p;
    sawit_va_list args;
    int count = 0;
    if (!format || sawit_stdin_bungkam) return -1;
    if (!sawit_sadap_baris(line, sizeof(line))) return -1;
    sawit_va_start(args, format);
    f = format;
    p = line;
    while (*f) {
        if (*f != '%') { ++f; continue; }
        ++f;
        if (!*f) break;
        switch (*f++) {
        case 's': {
            char *out = sawit_va_arg(args, char *);
            while (*p == ' ' || *p == '\t') ++p;
            if (out) {
                while (*p && *p != ' ' && *p != '\t') *out++ = *p++;
                *out = '\0';
            } else {
                while (*p && *p != ' ' && *p != '\t') ++p;
            }
            ++count;
            break;
        }
        case 'd':
        case 'i': {
            int *out = sawit_va_arg(args, int *);
            while (*p == ' ' || *p == '\t') ++p;
            if (out) *out = sawit_terjemah_angka(p);
            while (*p && *p != ' ' && *p != '\t') ++p;
            ++count;
            break;
        }
        case 'c': {
            char *out = sawit_va_arg(args, char *);
            if (out) *out = *p ? *p++ : '\0';
            ++count;
            break;
        }
        case '%':
            break;
        default:
            break;
        }
    }
    sawit_va_end(args);
    return count;
}

/* ---------- Multiboot info (dari EAX/EBX lewat start.S) ---------- */
#define SAWIT_MB_MAGIC      0x2BADB002u
#define SAWIT_MB2_MAGIC     0x36D76289u
#define SAWIT_MB_FLAG_MEM   0x1u
#define SAWIT_MB_FLAG_MMAP  0x40u

/* Tag Multiboot 2: 0=end, 4=basic mem, 6=mmap, 8=framebuffer. */
#define SAWIT_MB2_TAG_MEM       4u
#define SAWIT_MB2_TAG_FRAMEBUF  8u

static inline int sawit_mb_ok(void) {
    return ((sawit_mb_magic == SAWIT_MB_MAGIC) ||
            (sawit_mb_magic == SAWIT_MB2_MAGIC)) && sawit_mb_info != 0u;
}
static inline int sawit_mb2_ok(void) {
    return sawit_mb_magic == SAWIT_MB2_MAGIC && sawit_mb_info != 0u;
}
static inline unsigned int sawit_mb_flags(void) {
    return (sawit_mb_magic == SAWIT_MB_MAGIC && sawit_mb_info)
        ? *(const unsigned int *)(uintptr_t)sawit_mb_info : 0u;
}
/* Cari tag MB2; kembaliakan alamat tag atau 0 bila tidak ada. */
static unsigned int sawit_mb2_tag(unsigned int type, unsigned int *tag_size) {
    unsigned char *p, *end;
    if (!sawit_mb2_ok()) return 0u;
    p = (unsigned char *)(uintptr_t)sawit_mb_info;
    end = p + *(const unsigned int *)(void *)p;
    p += 8u;
    while (p + 8u <= end) {
        unsigned int t = *(const unsigned int *)(void *)p;
        unsigned int sz = *(const unsigned int *)(void *)(p + 4u);
        if (sz < 8u) break;
        if (t == type) {
            if (tag_size) *tag_size = sz;
            return (unsigned int)(uintptr_t)p;
        }
        if (t == 0u) break;
        p += (sz + 7u) & ~7u;
    }
    return 0u;
}
static inline unsigned int sawit_mb_ram_kb(void) {
    unsigned int tag, sz;
    if (sawit_mb2_ok()) {
        tag = sawit_mb2_tag(SAWIT_MB2_TAG_MEM, &sz);
        if (tag && sz >= 16u)
            return *(const unsigned int *)(uintptr_t)(tag + 12u); /* mem_upper */
        return 0u;
    }
    if (!sawit_mb_ok() || !(sawit_mb_flags() & SAWIT_MB_FLAG_MEM)) return 0u;
    return *(const unsigned int *)(uintptr_t)(sawit_mb_info + 8u);
}
static inline unsigned int sawit_mb_largest_usable(unsigned int *base,
                                                   unsigned int *size) {
    unsigned int addr, end, best = 0u, best_base = 0u, count = 0u;
    if (base) *base = 0u;
    if (size) *size = 0u;
    if (!sawit_mb_ok() || !(sawit_mb_flags() & SAWIT_MB_FLAG_MMAP)) return 0u;
    addr = *(const unsigned int *)(uintptr_t)(sawit_mb_info + 48u);
    end = addr + *(const unsigned int *)(uintptr_t)(sawit_mb_info + 44u);
    while (addr + 20u <= end) {
        const unsigned char *e = (const unsigned char *)(uintptr_t)addr;
        unsigned int esize = *(const unsigned int *)(const void *)e;
        unsigned int lo = *(const unsigned int *)(const void *)(e + 4);
        unsigned int hi = *(const unsigned int *)(const void *)(e + 8);
        unsigned int len = *(const unsigned int *)(const void *)(e + 12);
        unsigned int type = *(const unsigned int *)(const void *)(e + 20);
        if (esize < 20u) break;
        if (type == 1u && hi == 0u && len > 0u) {
            ++count;
            if (len > best) { best = len; best_base = lo; }
        }
        addr += esize;
    }
    if (base) *base = best_base;
    if (size) *size = best;
    return count;
}

/* ---------- Physical memory manager + paging 4 KB ---------- */
#define SAWIT_PAGE_SIZE    4096u
#define SAWIT_MAX_FRAMES   32768u  /* 128 MB */

static unsigned char sawit_frame_map[SAWIT_MAX_FRAMES / 8u];
static unsigned int sawit_frame_total = 0;
static unsigned int sawit_frame_used = 0;
static int sawit_pmm_ready = 0;

static void sawit_pmm_init(void) {
    unsigned int i, f, total;
    unsigned int addr, end;
    if (sawit_pmm_ready) return;
    total = 256u;
    /* sawit_mb_ram_kb() sudah menangani MB1 flag MEM dan MB2 tag 4. */
    if (sawit_mb_ok()) total += sawit_mb_ram_kb() / 4u;
    if (total > SAWIT_MAX_FRAMES) total = SAWIT_MAX_FRAMES;
    sawit_frame_total = total;
    /* Start conservatively: everything used; only free confirmed-usable RAM. */
    for (i = 0; i < sizeof(sawit_frame_map); ++i) sawit_frame_map[i] = 0xFFu;
    sawit_frame_used = total;
    /* 4 MB pertama dipakai kernel, stack, heap, page table, dan bitmap.
       Frame itu sudah bertanda terpakai dari pengisian 0xFF di atas, jadi
       jangan menambah sawit_frame_used untuk kedua kalinya. */
    for (f = 0; f < 1024u && f < total; ++f)
        sawit_frame_map[f >> 3] |= (unsigned char)(1u << (f & 7u));
    /* Fallback dari mem_upper: anggap RAM di atas 4 MB bisa dipakai. Ini
       memberi hasil wajar walau memory map GRUB hanya berisi region bawah 1 MB. */
    for (f = 1024u; f < total; ++f) {
        sawit_frame_map[f >> 3] &= (unsigned char)~(1u << (f & 7u));
        --sawit_frame_used;
    }
    /* Kalau memory map tersedia, pakai untuk menyempurnakan: tandai region
       reserved (type != 1) di atas 4 MB sebagai terpakai, dan pastikan region
       usable dibebaskan. */
    if (sawit_mb_ok() && (sawit_mb_flags() & SAWIT_MB_FLAG_MMAP)) {
        addr = *(const unsigned int *)(uintptr_t)(sawit_mb_info + 48u);
        end = addr + *(const unsigned int *)(uintptr_t)(sawit_mb_info + 44u);
        while (addr + 20u <= end) {
            const unsigned char *e = (const unsigned char *)(uintptr_t)addr;
            unsigned int esize = *(const unsigned int *)(const void *)e;
            unsigned int lo = *(const unsigned int *)(const void *)(e + 4);
            unsigned int hi = *(const unsigned int *)(const void *)(e + 8);
            unsigned int len = *(const unsigned int *)(const void *)(e + 12);
            unsigned int type = *(const unsigned int *)(const void *)(e + 20);
            unsigned int start, finish;
            unsigned char mask;
            if (esize < 20u) break;
            if (hi != 0u || len < SAWIT_PAGE_SIZE) { addr += esize; continue; }
            start = (lo + SAWIT_PAGE_SIZE - 1u) / SAWIT_PAGE_SIZE;
            finish = (lo + len) / SAWIT_PAGE_SIZE;
            if (start < 1024u) start = 1024u;
            if (finish > total) finish = total;
            for (f = start; f < finish; ++f) {
                mask = (unsigned char)(1u << (f & 7u));
                if (type == 1u) {
                    if (sawit_frame_map[f >> 3] & mask) {
                        sawit_frame_map[f >> 3] &= (unsigned char)~mask;
                        --sawit_frame_used;
                    }
                } else {
                    if (!(sawit_frame_map[f >> 3] & mask)) {
                        sawit_frame_map[f >> 3] |= mask;
                        ++sawit_frame_used;
                    }
                }
            }
            addr += esize;
        }
    }
    sawit_pmm_ready = 1;
}

static unsigned int sawit_pmm_alloc_frame(void) {
    unsigned int byte, bit;
    sawit_pmm_init();
    for (byte = 0; byte < sizeof(sawit_frame_map); ++byte) {
        if (sawit_frame_map[byte] == 0xFFu) continue;
        for (bit = 0; bit < 8u; ++bit) {
            unsigned int f = byte * 8u + bit;
            unsigned char mask = (unsigned char)(1u << bit);
            if (f < sawit_frame_total && !(sawit_frame_map[byte] & mask)) {
                sawit_frame_map[byte] |= mask;
                ++sawit_frame_used;
                return f * SAWIT_PAGE_SIZE;
            }
        }
    }
    return 0;
}

static void sawit_pmm_free_frame(unsigned int physical) {
    unsigned int f = physical / SAWIT_PAGE_SIZE;
    unsigned char mask;
    if (!physical || f >= sawit_frame_total) return;
    mask = (unsigned char)(1u << (f & 7u));
    if (sawit_frame_map[f >> 3] & mask) {
        sawit_frame_map[f >> 3] &= (unsigned char)~mask;
        if (sawit_frame_used) --sawit_frame_used;
    }
}

static inline unsigned int sawit_pmm_total(void) { sawit_pmm_init(); return sawit_frame_total; }
static inline unsigned int sawit_pmm_free(void) {
    sawit_pmm_init();
    return sawit_frame_total - sawit_frame_used;
}

#define SAWIT_MAX_PROCESSES 8u
#define SAWIT_ELF_USER_BASE 0x08048000u

static uint32_t sawit_page_dir[1024] __attribute__((aligned(4096)));
static uint32_t sawit_page_table_low[1024] __attribute__((aligned(4096)));
/* Page directory & page table per proses. Sengaja statis di memori rendah
   (identity-mapped) agar bisa ditulis langsung tanpa memetakan frame PMM. */
static uint32_t sawit_proc_pd[SAWIT_MAX_PROCESSES][1024]
    __attribute__((aligned(4096)));
static uint32_t sawit_proc_pt[SAWIT_MAX_PROCESSES][1024]
    __attribute__((aligned(4096)));
/* Dua halaman user per proses: kode/ELF dan stack. */
static unsigned char sawit_proc_user_pages[SAWIT_MAX_PROCESSES][2][4096]
    __attribute__((aligned(4096)));
/* Dua page table untuk linear framebuffer (maksimal 8 MB). */
static uint32_t sawit_fb_pt[2][1024] __attribute__((aligned(4096)));
static unsigned int sawit_fb_addr = 0u;
static unsigned int sawit_fb_pitch = 0u;
static unsigned int sawit_fb_width = 0u;
static unsigned int sawit_fb_height = 0u;
static unsigned char sawit_fb_bpp = 0u;
static unsigned char sawit_fb_type = 0u;
static unsigned int sawit_fb_addr_hi = 0u;
static unsigned int sawit_fb_tag_size = 0u;
/* RHC 1.1c: mask warna dari MB2 tag 8. Hanya dipakai bila valid. */
static int sawit_fb_masks_valid = 0;
static unsigned int sawit_fb_red_shift = 0u;
static unsigned int sawit_fb_red_mask = 0u;
static unsigned int sawit_fb_green_shift = 0u;
static unsigned int sawit_fb_green_mask = 0u;
static unsigned int sawit_fb_blue_shift = 0u;
static unsigned int sawit_fb_blue_mask = 0u;
static unsigned int sawit_fb_red_size = 0u;
static unsigned int sawit_fb_green_size = 0u;
static unsigned int sawit_fb_blue_size = 0u;
static int sawit_fb_ready = 0;
/* 0=boot bukan MB2, 1=tag fb tidak ada, 2=konfigurasi fb ditolak, 3=aktif. */
static int sawit_fb_status = 0;
/* Alasan penolakan saat status=2: 1=alamat>4GB, 2=alamat nol, 3=geometri,
   4=EGA text, 5=bpp belum didukung, 6=ukuran di atas 8 MB,
   7=mask RGB tidak valid, 8=pitch lebih kecil dari width*bpp,
   9=pitch*height overflow, 10=area tidak bisa dipetakan. */
static int sawit_fb_reason = 0;
/* 0=belum ada, 1=dari tag GRUB, 2=dari VBE int 0x10 kernel. */
static int sawit_fb_source = 0;
static int sawit_paging_ready = 0;

static unsigned int sawit_fb_mask_bits(unsigned int size) {
    if (!size || size > 32u) return 0u;
    return size >= 32u ? 0xFFFFFFFFu : ((1u << size) - 1u);
}
/* Skalakan 0..255 ke 0..(2^size - 1) dengan pembulatan. 64-bit menghindari
   overflow bila mask 32-bit; shift 32 tidak pernah dilakukan. */
static unsigned int sawit_fb_scale_channel(unsigned int value,
                                           unsigned int size) {
    unsigned int max = sawit_fb_mask_bits(size);
    if (value > 255u) value = 255u;
    if (!max) return 0u;
    return (unsigned int)(((unsigned long long)value * max + 127u) / 255u);
}
/* Helper murni untuk packing pixel dan pengujian numerik. */
static unsigned int sawit_fb_pack_rgb(unsigned int rgb,
                                      unsigned int rs, unsigned int rsz,
                                      unsigned int gs, unsigned int gsz,
                                      unsigned int bs, unsigned int bsz) {
    unsigned int r = (rgb >> 16) & 0xFFu;
    unsigned int g = (rgb >> 8) & 0xFFu;
    unsigned int b = rgb & 0xFFu;
    return (sawit_fb_scale_channel(r, rsz) << rs) |
           (sawit_fb_scale_channel(g, gsz) << gs) |
           (sawit_fb_scale_channel(b, bsz) << bs);
}
static unsigned int sawit_fb_pixel_offset(unsigned int x, unsigned int y,
                                          unsigned int pitch,
                                          unsigned int bpp) {
    unsigned int bytes = (bpp + 7u) >> 3u;
    return y * pitch + x * bytes;
}
static int sawit_fb_range_overlap(unsigned int a, unsigned int as,
                                  unsigned int b, unsigned int bs) {
    unsigned int ae = a + as, be = b + bs;
    return (a < be) && (b < ae);
}
static void sawit_fb_clear_masks(void) {
    sawit_fb_masks_valid = 0;
    sawit_fb_red_shift = 0u; sawit_fb_red_mask = 0u; sawit_fb_red_size = 0u;
    sawit_fb_green_shift = 0u; sawit_fb_green_mask = 0u; sawit_fb_green_size = 0u;
    sawit_fb_blue_shift = 0u; sawit_fb_blue_mask = 0u; sawit_fb_blue_size = 0u;
}

static void sawit_paging_init(void) {
    unsigned int i, p;
    if (sawit_paging_ready) return;
    sawit_pmm_init();
    for (i = 0; i < 1024u; ++i)
        sawit_page_table_low[i] = (i * SAWIT_PAGE_SIZE) | 3u;
    for (i = 0; i < 1024u; ++i) sawit_page_dir[i] = 0;
    /* PDE juga butuh bit U/S: tanpa ini, akses CPL 3 selalu page fault
       walau PTE-nya sudah bertanda user. PTE tetap 3 (supervisor) kecuali
       yang dibuka sawit_page_allow_user(). */
    sawit_page_dir[0] = (uint32_t)(uintptr_t)&sawit_page_table_low | 7u;
    /* Setiap proses mendapat PDE kernel yang sama; user PDE ditambahkan
       saat proses ELF dibuat. */
    for (p = 0u; p < SAWIT_MAX_PROCESSES; ++p) {
        for (i = 0u; i < 1024u; ++i) sawit_proc_pd[p][i] = 0u;
        sawit_proc_pd[p][0] = sawit_page_dir[0];
    }
#if defined(__ELF__)
    __asm__ volatile ("mov %0, %%cr3" : : "r"(&sawit_page_dir[0]) : "memory");
    __asm__ volatile (
        "mov %%cr0, %%eax\n"
        "or $0x80000000, %%eax\n"
        "mov %%eax, %%cr0\n"
        : : : "eax", "memory");
#endif
    sawit_paging_ready = 1;
    sawit_serial_write("[paging] identity 4MB aktif\n");
    sawit_fb_init();
    /* 4c VBE tetap eksperimen: hanya dipanggil eksplisit lewat cobaVbe(). */
}

static inline int sawit_paging_ok(void) { return sawit_paging_ready; }
static inline int sawit_fb_ok(void) { return sawit_fb_ready; }
static inline unsigned int sawit_fb_get_width(void) { return sawit_fb_width; }
static inline unsigned int sawit_fb_get_height(void) { return sawit_fb_height; }
static inline unsigned int sawit_fb_get_pitch(void) { return sawit_fb_pitch; }
static inline int sawit_fb_status_get(void) { return sawit_fb_status; }
static inline int sawit_fb_source_get(void) { return sawit_fb_source; }
static inline unsigned int sawit_fb_get_bpp(void) { return sawit_fb_bpp; }
static void sawit_fb_dump(char *dst, unsigned int size) {
    sawit_sedia_teks(dst, size,
        "s=%d src=%d why=%d %dx%d bpp=%d t=%d p=%d a=%x.%x",
        sawit_fb_status, sawit_fb_source, sawit_fb_reason,
        (int)sawit_fb_width,
        (int)sawit_fb_height, (int)sawit_fb_bpp, (int)sawit_fb_type,
        (int)sawit_fb_pitch, sawit_fb_addr_hi, sawit_fb_addr);
}

/* Petakan framebuffer linear ke kernel dan semua page directory proses. */
static void sawit_fb_commit(unsigned int phys, unsigned int pitch,
                            unsigned int width, unsigned int height,
                            unsigned char bpp, unsigned char type,
                            int source) {
    unsigned int bytes, span, p, i, pde, map_base, tables;
    uint32_t entry;
    /* Validasi perkalian sebelum menghitung ukuran framebuffer. */
    if (!phys || !pitch || !width || !height ||
        pitch > 0xFFFFFFFFu / height) return;
    bytes = pitch * height;
    if (!bytes || bytes > (8u * 1024u * 1024u)) return;

    /* Page directory memetakan blok 4 MiB. PTE harus dimulai dari
       batas 4 MiB, bukan dari alamat framebuffer yang mungkin offset. */
    map_base = phys & 0xFFC00000u;
    span = phys - map_base;
    if (bytes > 0xFFFFFFFFu - span) return;
    span += bytes;
    if (span > 8u * 1024u * 1024u) return;
    tables = (span + 0x003FFFFFu) >> 22;
    if (!tables || tables > 2u) return;
    pde = map_base >> 22;
    if (pde >= 1024u || tables > 1024u - pde) return;

    sawit_fb_addr = phys;
    sawit_fb_pitch = pitch;
    sawit_fb_width = width;
    sawit_fb_height = height;
    sawit_fb_bpp = bpp;
    sawit_fb_type = type;
    sawit_fb_addr_hi = 0u;
    sawit_fb_source = source;
    if (source == 1u) sawit_fb_tag_size = 32u;
    for (p = 0u; p < tables; ++p) {
        unsigned int base = map_base + p * (4u * 1024u * 1024u);
        for (i = 0u; i < 1024u; ++i)
            sawit_fb_pt[p][i] = (base + i * SAWIT_PAGE_SIZE) | 3u;
        entry = (uint32_t)(uintptr_t)&sawit_fb_pt[p][0] | 3u;
        sawit_page_dir[pde + p] = entry;
        for (i = 0u; i < SAWIT_MAX_PROCESSES; ++i)
            sawit_proc_pd[i][pde + p] = entry;
    }
#if defined(__ELF__) && defined(__i386__)
    __asm__ volatile (
        "mov %%cr3, %%eax\n\t"
        "mov %%eax, %%cr3\n\t"
        : : : "eax", "memory");
#endif
    sawit_fb_ready = 1;
    sawit_fb_status = 3;
    sawit_fb_reason = 0;
}

/* Ambil framebuffer linear dari tag Multiboot 2 dan petakan ke ruang kernel.
   GRUB harus memakai `set gfxpayload=1024x768x32` pada entri multiboot2. */
static void sawit_fb_init(void) {
    unsigned int tag, sz, lo, hi, bytes;
    unsigned int bpp_bytes, min_pitch, map_base, span, tables, pde;
    unsigned char fbtype, rp, rs, gp, gs, bp, bs;
    const unsigned char *color;
    char msg[128];
    if (sawit_fb_ready || !sawit_paging_ready) return;
    sawit_fb_clear_masks();
    if (!sawit_mb2_ok()) {
        sawit_fb_status = 0;
        sawit_serial_write("[fb] boot bukan Multiboot2; framebuffer tidak tersedia\n");
        return;
    }
    tag = sawit_mb2_tag(SAWIT_MB2_TAG_FRAMEBUF, &sz);
    if (!tag || sz < 32u) {
        sawit_fb_status = 1;
        sawit_serial_write("[fb] tag framebuffer tidak ada; cek menu GRUB Desktop\n");
        return;
    }
    sawit_fb_reason = 0;
    lo = *(const unsigned int *)(uintptr_t)(tag + 8u);
    hi = *(const unsigned int *)(uintptr_t)(tag + 12u);
    sawit_fb_pitch = *(const unsigned int *)(uintptr_t)(tag + 16u);
    sawit_fb_width = *(const unsigned int *)(uintptr_t)(tag + 20u);
    sawit_fb_height = *(const unsigned int *)(uintptr_t)(tag + 24u);
    sawit_fb_bpp = *(const unsigned char *)(uintptr_t)(tag + 28u);
    fbtype = *(const unsigned char *)(uintptr_t)(tag + 29u);
    sawit_fb_addr_hi = hi;
    sawit_fb_type = fbtype;
    sawit_fb_tag_size = sz;
    sawit_sedia_teks(msg, sizeof(msg),
        "[fb] tag addr=%d:%d pitch=%d %dx%d bpp=%d type=%d size=%d",
        (int)hi, (int)lo, (int)sawit_fb_pitch, (int)sawit_fb_width,
        (int)sawit_fb_height, (int)sawit_fb_bpp, (int)fbtype, (int)sz);
    sawit_serial_write(msg);
    sawit_serial_write("\n");
    if (hi) sawit_fb_reason = 1;
    else if (!lo) sawit_fb_reason = 2;
    else if (!sawit_fb_pitch || !sawit_fb_width || !sawit_fb_height)
        sawit_fb_reason = 3;
    else if (fbtype == 2u) sawit_fb_reason = 4;
    else if (sawit_fb_bpp != 32u && sawit_fb_bpp != 24u &&
             sawit_fb_bpp != 16u && sawit_fb_bpp != 15u)
        sawit_fb_reason = 5;
    else if (fbtype != 1u) sawit_fb_reason = 7;
    else if (sz < 38u) sawit_fb_reason = 7;
    else {
        color = (const unsigned char *)(uintptr_t)(tag + 32u);
        rp = color[0]; rs = color[1];
        gp = color[2]; gs = color[3];
        bp = color[4]; bs = color[5];
        if (!rs || !gs || !bs ||
            rp >= sawit_fb_bpp || rs > sawit_fb_bpp ||
            rp + rs > sawit_fb_bpp ||
            gp >= sawit_fb_bpp || gs > sawit_fb_bpp ||
            gp + gs > sawit_fb_bpp ||
            bp >= sawit_fb_bpp || bs > sawit_fb_bpp ||
            bp + bs > sawit_fb_bpp ||
            sawit_fb_range_overlap(rp, rs, gp, gs) ||
            sawit_fb_range_overlap(rp, rs, bp, bs) ||
            sawit_fb_range_overlap(gp, gs, bp, bs)) {
            sawit_fb_reason = 7;
        } else {
            sawit_fb_red_shift = rp;
            sawit_fb_red_mask = sawit_fb_mask_bits(rs) << rp;
            sawit_fb_red_size = rs;
            sawit_fb_green_shift = gp;
            sawit_fb_green_mask = sawit_fb_mask_bits(gs) << gp;
            sawit_fb_green_size = gs;
            sawit_fb_blue_shift = bp;
            sawit_fb_blue_mask = sawit_fb_mask_bits(bs) << bp;
            sawit_fb_blue_size = bs;
            sawit_fb_masks_valid = 1;
        }
    }
    if (!sawit_fb_reason) {
        bpp_bytes = (sawit_fb_bpp + 7u) >> 3u;
        if (sawit_fb_width > 0xFFFFFFFFu / bpp_bytes)
            sawit_fb_reason = 9;
        else {
            min_pitch = sawit_fb_width * bpp_bytes;
            if (sawit_fb_pitch < min_pitch) sawit_fb_reason = 8;
        }
    }
    if (!sawit_fb_reason) {
        if (sawit_fb_pitch > 0xFFFFFFFFu / sawit_fb_height)
            sawit_fb_reason = 9;
        else {
            bytes = sawit_fb_pitch * sawit_fb_height;
            if (!bytes || bytes > (8u * 1024u * 1024u)) sawit_fb_reason = 6;
        }
    }
    if (!sawit_fb_reason) {
        map_base = lo & 0xFFC00000u;
        span = lo - map_base;
        if (bytes > 0xFFFFFFFFu - span) sawit_fb_reason = 10;
        else {
            span += bytes;
            tables = (span + 0x003FFFFFu) >> 22;
            pde = map_base >> 22;
            if (span > (8u * 1024u * 1024u) || !tables || tables > 2u ||
                pde >= 1024u || tables > 1024u - pde)
                sawit_fb_reason = 10;
        }
    }
    if (sawit_fb_reason) {
        sawit_fb_status = 2;
        sawit_fb_clear_masks();
        sawit_serial_write("[fb] konfigurasi framebuffer tidak didukung\n");
        return;
    }
    sawit_fb_commit(lo, sawit_fb_pitch, sawit_fb_width,
                    sawit_fb_height, sawit_fb_bpp, fbtype, 1);
    sawit_serial_write("[fb] framebuffer Multiboot2 aktif\n");
}

#if defined(SAWIT_ENABLE_VBE) && defined(__ELF__) && defined(__i386__)
/* ---------- Tahap 4c: VBE dari kernel via real-mode BIOS ---------- */
static inline void sawit_low16(unsigned int addr, uint16_t v) {
    *(volatile uint16_t *)(uintptr_t)addr = v;
}
static inline void sawit_low32(unsigned int addr, uint32_t v) {
    *(volatile uint32_t *)(uintptr_t)addr = v;
}
static inline uint16_t sawit_low_get16(unsigned int addr) {
    return *(volatile uint16_t *)(uintptr_t)addr;
}
static inline uint8_t sawit_low_get8(unsigned int addr) {
    return *(volatile uint8_t *)(uintptr_t)addr;
}
static inline uint32_t sawit_low_get32(unsigned int addr) {
    return *(volatile uint32_t *)(uintptr_t)addr;
}

static int sawit_vbe_try(uint16_t mode) {
    unsigned int n, i, base;
    uint16_t attrs, pitch, width, height;
    uint8_t bpp, model;
    uint32_t phys;
    char msg[128];
    if (sawit_fb_ready) return 0;
    n = (unsigned int)(uintptr_t)sawit_vbe_blob_end -
        (unsigned int)(uintptr_t)sawit_vbe_blob_start;
    if (!n || n > 2048u) return -1;
    for (i = 0u; i < n; ++i)
        *(volatile unsigned char *)(uintptr_t)(0x5000u + i) =
            ((volatile unsigned char *)sawit_vbe_blob_start)[i];
    sawit_low16(0x6000u, mode);
    sawit_low16(0x6002u, 0xFFFFu);
    sawit_low32(0x6004u, (uint32_t)(uintptr_t)sawit_vbe_resume);
    sawit_low16(0x6008u, 0x08u);
    base = (uint32_t)(uintptr_t)sawit_vbe_rm_entry;
    if ((base & 0xFFFFu) > 0xF000u) return -1;
    /* Far jump 32-bit memakai offset relatif terhadap base descriptor 0x30,
       bukan alamat absolut label. */
    sawit_low32(0x6018u, base & 0xFFFFu);
    sawit_low16(0x601Cu, 0x30u);
    sawit_gdt_set(6, base & 0xFFFF0000u, 0xFFFFu, 0x9Au, 0x00u);
    sawit_vbe_call();
    if (sawit_low_get16(0x6002u) != 0u) return -1;
    attrs = sawit_low_get16(0x6200u);
    pitch = sawit_low_get16(0x6210u);
    width = sawit_low_get16(0x6212u);
    height = sawit_low_get16(0x6214u);
    bpp = sawit_low_get8(0x6219u);
    model = sawit_low_get8(0x621Bu);
    phys = sawit_low_get32(0x6228u);
    if (!(attrs & 0x10u) || !(attrs & 0x80u) || model != 6u ||
        !pitch || !width || !height || !phys ||
        (bpp != 15u && bpp != 16u && bpp != 24u && bpp != 32u))
        return -1;
    sawit_fb_clear_masks();  /* VBE memakai layout RGB lama, bukan MB2 tag 8 */
    sawit_fb_commit(phys, pitch, width, height, bpp, 1u, 2);
    if (!sawit_fb_ready) return -1;
    sawit_sedia_teks(msg, sizeof(msg),
        "[vbe] mode %d -> %dx%d bpp=%d pitch=%d lfb=%d",
        (int)mode, (int)width, (int)height, (int)bpp,
        (int)pitch, (int)phys);
    sawit_serial_write(msg);
    sawit_serial_write("\n");
    return 0;
}

static void sawit_vbe_init(void) {
    static const uint16_t modes[] = {
        0x0112u, /* 1024x768x32 */
        0x010Fu, /*  800x600x32 */
        0x0164u, /* 1280x720x32 */
        0x016Du, /* 1440x900x32 */
        0x0178u, /* 1280x768x32 */
        0x0176u, /*  800x600x32 (OEM) */
        0x0170u, /*  720x480x32 */
        0x0173u, /*  720x576x32 */
        0x0111u, /* 1024x768x24 */
        0x010Eu, /*  800x600x24 */
        0x0110u  /* 1024x768x16 */
    };
    unsigned int i;
    if (sawit_fb_ready) return;
    for (i = 0u; i < sizeof(modes) / sizeof(modes[0]); ++i)
        if (sawit_vbe_try(modes[i]) == 0) return;
    sawit_serial_write("[vbe] tidak ada mode VBE yang bisa dipakai\n");
}

#endif /* __ELF__ && __i386__ */

/* API eksplisit untuk mencoba VBE. Aman dipanggil dari shell; tidak
   dijalankan otomatis saat boot supaya terminal tetap stabil. */
static int sawit_vbe_start(void) {
#if defined(SAWIT_ENABLE_VBE) && defined(__ELF__) && defined(__i386__)
    if (sawit_fb_ready && sawit_fb_source == 2) return 0;
    sawit_vbe_init();
    return sawit_fb_ready ? 0 : -1;
#else
    return -1;
#endif
}

/* ---------- Primitive grafis framebuffer ---------- */
#define SAWIT_FB_TEXT_SCALE 2u

static inline unsigned int sawit_rgb(unsigned int r, unsigned int g,
                                     unsigned int b) {
    return ((r & 255u) << 16) | ((g & 255u) << 8) | (b & 255u);
}

static inline void sawit_fb_pixel(unsigned int x, unsigned int y,
                                  unsigned int rgb) {
    unsigned char *p;
    if (!sawit_fb_ready || x >= sawit_fb_width || y >= sawit_fb_height) return;
    if (sawit_fb_masks_valid) {
        unsigned int v = sawit_fb_pack_rgb(rgb,
            sawit_fb_red_shift, sawit_fb_red_size,
            sawit_fb_green_shift, sawit_fb_green_size,
            sawit_fb_blue_shift, sawit_fb_blue_size);
        p = (unsigned char *)(uintptr_t)
            (sawit_fb_addr + sawit_fb_pixel_offset(
                x, y, sawit_fb_pitch, sawit_fb_bpp));
        p[0] = (unsigned char)(v & 0xFFu);
        p[1] = (unsigned char)((v >> 8) & 0xFFu);
        if (sawit_fb_bpp != 15u && sawit_fb_bpp != 16u)
            p[2] = (unsigned char)((v >> 16) & 0xFFu);
        if (sawit_fb_bpp == 32u)
            p[3] = (unsigned char)((v >> 24) & 0xFFu);
        return;
    }
    if (sawit_fb_bpp == 15u || sawit_fb_bpp == 16u) {
        uint16_t v;
        p = (unsigned char *)(uintptr_t)
            (sawit_fb_addr + sawit_fb_pixel_offset(
                x, y, sawit_fb_pitch, sawit_fb_bpp));
        if (sawit_fb_bpp == 15u)
            v = (uint16_t)(((rgb >> 16) & 0x1Fu) << 10 |
                           ((rgb >> 8) & 0x1Fu) << 5 |
                           (rgb & 0x1Fu));
        else
            v = (uint16_t)(((rgb >> 16) & 0x1Fu) << 11 |
                           ((rgb >> 8) & 0x3Fu) << 5 |
                           (rgb & 0x1Fu));
        p[0] = (unsigned char)v;
        p[1] = (unsigned char)(v >> 8);
        return;
    }
    p = (unsigned char *)(uintptr_t)
        (sawit_fb_addr + sawit_fb_pixel_offset(
            x, y, sawit_fb_pitch, sawit_fb_bpp));
    p[0] = (unsigned char)(rgb >> 16);
    p[1] = (unsigned char)(rgb >> 8);
    p[2] = (unsigned char)rgb;
    if (sawit_fb_bpp == 32u) p[3] = 0u;
}
static void sawit_fb_rect(unsigned int x, unsigned int y,
                          unsigned int w, unsigned int h, unsigned int rgb) {
    unsigned int i, j;
    if (!sawit_fb_ready || !w || !h) return;
    for (j = 0u; j < h; ++j)
        for (i = 0u; i < w; ++i) sawit_fb_pixel(x + i, y + j, rgb);
}
static void sawit_fb_clear(unsigned int rgb) {
    if (!sawit_fb_ready) return;
    sawit_fb_rect(0u, 0u, sawit_fb_width, sawit_fb_height, rgb);
}

/* Font 5x7 untuk karakter yang dipakai desktop. Baris '#/.'; lebih mudah
   diaudit daripada tabel hex, dan tetap statis di image kernel. */
static const char *const sawit_font_glyphs[] = {
    "     " /* space: tidak ada piksel yang digambar */,
    ".###." "#...#" "#..##" "#.#.#" "##..#" "#...#" ".###." /* 0 */,
    "..#.." ".##.." "..#.." "..#.." "..#.." "..#.." ".###." /* 1 */,
    ".###." "#...#" "....#" "...#." "..#.." ".#..." "#####" /* 2 */,
    "####." "....#" "....#" ".###." "....#" "....#" "####." /* 3 */,
    "...#." "..##." ".#.#." "#..#." "#####" "...#." "...#." /* 4 */,
    "#####" "#...." "####." "....#" "....#" "#...#" ".###." /* 5 */,
    ".###." "#...." "#...." "####." "#...#" "#...#" ".###." /* 6 */,
    "#####" "....#" "...#." "..#.." ".#..." ".#..." ".#..." /* 7 */,
    ".###." "#...#" "#...#" ".###." "#...#" "#...#" ".###." /* 8 */,
    ".###." "#...#" "#...#" ".####" "....#" "...#." ".##.." /* 9 */,
    ".###." "#...#" "#...#" "#####" "#...#" "#...#" "#...#" /* A */,
    "####." "#...#" "#...#" "####." "#...#" "#...#" "####." /* B */,
    ".###." "#...#" "#...." "#...." "#...." "#...#" ".###." /* C */,
    "####." "#...#" "#...#" "#...#" "#...#" "#...#" "####." /* D */,
    "#####" "#...." "#...." "####." "#...." "#...." "#####" /* E */,
    "#####" "#...." "#...." "####." "#...." "#...." "#...." /* F */,
    ".###." "#...#" "#...." "#.###" "#...#" "#...#" ".###." /* G */,
    "#...#" "#...#" "#...#" "#####" "#...#" "#...#" "#...#" /* H */,
    ".###." "..#.." "..#.." "..#.." "..#.." "..#.." ".###." /* I */,
    "..###" "...#." "...#." "...#." "...#." "#..#." ".##.." /* J */,
    "#...#" "#..#." "#.#.." "##..." "#.#.." "#..#." "#...#" /* K */,
    "#...." "#...." "#...." "#...." "#...." "#...." "#####" /* L */,
    "#...#" "##.##" "#.#.#" "#.#.#" "#...#" "#...#" "#...#" /* M */,
    "#...#" "##..#" "#.#.#" "#..##" "#...#" "#...#" "#...#" /* N */,
    ".###." "#...#" "#...#" "#...#" "#...#" "#...#" ".###." /* O */,
    "####." "#...#" "#...#" "####." "#...." "#...." "#...." /* P */,
    ".###." "#...#" "#...#" "#...#" "#.#.#" "#..#." ".##.#" /* Q */,
    "####." "#...#" "#...#" "####." "#.#.." "#..#." "#...#" /* R */,
    ".####" "#...." "#...." ".###." "....#" "....#" "####." /* S */,
    "#####" "..#.." "..#.." "..#.." "..#.." "..#.." "..#.." /* T */,
    "#...#" "#...#" "#...#" "#...#" "#...#" "#...#" ".###." /* U */,
    "#...#" "#...#" "#...#" "#...#" "#...#" ".#.#." "..#.." /* V */,
    "#...#" "#...#" "#...#" "#.#.#" "#.#.#" "##.##" "#...#" /* W */,
    "#...#" "#...#" ".#.#." "..#.." ".#.#." "#...#" "#...#" /* X */,
    "#...#" "#...#" ".#.#." "..#.." "..#.." "..#.." "..#.." /* Y */,
    "#####" "....#" "...#." "..#.." ".#..." "#...." "#####" /* Z */,
    "....." "..#.." "..#.." "....." "..#.." "..#.." "....." /* : */,
    "....." "....." "....." "#####" "....." "....." "....." /* - */,
    "....#" "....#" "...#." "..#.." ".#..." "#...." "#...." /* / */,
    "#...." ".#..." "..#.." "...#." "..#.." ".#..." "#...." /* > */,
    "....." "....." "....." "....." "....." "....." "#####" /* _ */,
    "..#.." "..#.." "..#.." "..#.." "..#.." "....." "..#.." /* ! */,
    ".###." "#...#" "....#" "...#." "..#.." "....." "..#.." /* ? */,
    "....." "....." "....." "....." "....." "..#.." "..#.." /* . */,
    "..##." ".#..#" ".#..#" ".#..#" ".#..#" ".#..#" "..##." /* ( */,
    ".##.." "#..#." "#..#." "#..#." "#..#." "#..#." ".##.." /* ) */
};
static const char *sawit_font_lookup(unsigned char c) {
    if (c == ' ') return sawit_font_glyphs[0];
    if (c >= '0' && c <= '9') return sawit_font_glyphs[1u + (c - '0')];
    if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 'a' + 'A');
    if (c >= 'A' && c <= 'Z') return sawit_font_glyphs[11u + (c - 'A')];
    switch (c) {
    case ':': return sawit_font_glyphs[37];
    case '-': return sawit_font_glyphs[38];
    case '/': return sawit_font_glyphs[39];
    case '>': return sawit_font_glyphs[40];
    case '_': return sawit_font_glyphs[41];
    case '!': return sawit_font_glyphs[42];
    case '?': return sawit_font_glyphs[43];
    case '.': return sawit_font_glyphs[44];
    case '(': return sawit_font_glyphs[45];
    case ')': return sawit_font_glyphs[46];
    default: return 0;
    }
}
static void sawit_fb_text(unsigned int x, unsigned int y, const char *text,
                          unsigned int rgb) {
    unsigned int i, row, col;
    const char *glyph;
    if (!sawit_fb_ready || !text) return;
    for (i = 0u; text[i]; ++i) {
        glyph = sawit_font_lookup((unsigned char)text[i]);
        if (!glyph) continue;
        for (row = 0u; row < 7u; ++row) {
            for (col = 0u; col < 5u; ++col) {
                if (glyph[row * 5u + col] == '#')
                    sawit_fb_rect(x + (i * 6u + col) * SAWIT_FB_TEXT_SCALE,
                                  y + row * SAWIT_FB_TEXT_SCALE,
                                  SAWIT_FB_TEXT_SCALE, SAWIT_FB_TEXT_SCALE, rgb);
            }
        }
    }
}

/* ---------- Console teks di atas framebuffer ----------
   Saat GRUB menyalakan mode grafis, VGA text 0xB8000 tidak lagi terlihat.
   Shell tetap memakai API tulisLayar/tulisWarna, jadi karakternya dicerminkan
   ke framebuffer lewat font 5x7 yang sama dengan desktop. */
#define SAWIT_FB_CON_MAX_COLS 80u
#define SAWIT_FB_CON_MAX_ROWS 32u
static char sawit_fb_con_buf[SAWIT_FB_CON_MAX_ROWS][SAWIT_FB_CON_MAX_COLS + 1u];
static unsigned int sawit_fb_con_col = 0u;
static unsigned int sawit_fb_con_row = 0u;
static int sawit_fb_con_ready = 0;
static int sawit_fb_con_disabled = 0;

/* ---------- D1: terminal backend dispatcher ----------
   API lama (sawit_kernel_putc/tulisWarna/bersihkanLayar) tetap dipakai shell.
   Dispatcher hanya memilih backend; tidak ada backend yang memanggil API lama,
   jadi tidak ada jalur rekursif. Perilaku newline/scroll/cursor tetap berada
   di implementasi backend masing-masing. */
#define SAWIT_TERM_BACKEND_EGA 0
#define SAWIT_TERM_BACKEND_VBE 1

static int sawit_term_backend_vbe(void) {
    return sawit_fb_ready && !sawit_fb_con_disabled ? 1 : 0;
}
static void sawit_term_putc_attr(unsigned char attr, unsigned char c) {
    /* Fallback VGA dipertahankan persis seperti sebelum D1: bila backend VBE
       tidak bisa menulis (mis. console baru saja dinonaktifkan), char tetap
       dikirim ke VGA text. sawit_fb_console_putc() melakukan init malas,
       jadi sawit_fb_con_ready sengaja tidak dipakai sebagai syarat backend. */
    if (sawit_term_backend_vbe() && sawit_fb_console_putc(c)) {
        (void)attr;  /* VBE console memakai warna font tetap seperti sebelumnya */
        return;
    }
    sawit_vga_putc_attr(attr, c);
}
static void sawit_term_putc(unsigned char c) {
    sawit_term_putc_attr(SAWIT_VGA_ATTR, c);
}
static void sawit_term_clear(void) {
    unsigned int i;
    if (sawit_term_backend_vbe()) sawit_fb_console_clear();
    /* VGA text dan hardware cursor tetap direset seperti perilaku lama,
       termasuk saat VBE aktif. Ini port I/O ke CRTC, bukan perubahan state
       backend; mode aktif tidak diubah di sini. */
    for (i = 0u; i < SAWIT_VGA_COLS * SAWIT_VGA_ROWS; ++i)
        sawit_vga[i] = (SAWIT_VGA_ATTR << 8) | ' ';
    sawit_vga_pos = 0u;
    sawit_vga_cursor_update();
}

/* Eksperimen kursor tetikus di framebuffer (persiapan display server user). */
#define SAWIT_FB_CURSOR_W 12u
#define SAWIT_FB_CURSOR_H 16u
static unsigned char sawit_fb_cursor_backup[SAWIT_FB_CURSOR_W * SAWIT_FB_CURSOR_H * 4u];
static int sawit_fb_cursor_ready = 0;
static int sawit_fb_cursor_x = -1;
static int sawit_fb_cursor_y = -1;

static unsigned int sawit_fb_con_cols(void) {
    unsigned int c = sawit_fb_width / (6u * SAWIT_FB_TEXT_SCALE);
    if (!c) c = 1u;
    return c < SAWIT_FB_CON_MAX_COLS ? c : SAWIT_FB_CON_MAX_COLS;
}
static unsigned int sawit_fb_con_rows(void) {
    unsigned int r = sawit_fb_height / (8u * SAWIT_FB_TEXT_SCALE);
    if (!r) r = 1u;
    return r < SAWIT_FB_CON_MAX_ROWS ? r : SAWIT_FB_CON_MAX_ROWS;
}
static unsigned char *sawit_fb_cursor_addr(unsigned int x, unsigned int y) {
    unsigned int stride = sawit_fb_bpp >> 3u;
    if (stride < 2u || stride > 4u) return 0;
    if (x >= sawit_fb_width || y >= sawit_fb_height) return 0;
    return (unsigned char *)(uintptr_t)
        (sawit_fb_addr + y * sawit_fb_pitch + x * stride);
}
static void sawit_fb_cursor_copy(int save) {
    unsigned int i, j, stride = sawit_fb_bpp >> 3u;
    unsigned char *p;
    unsigned int x, y;
    if (stride < 2u || stride > 4u || sawit_fb_cursor_x < 0 ||
        sawit_fb_cursor_y < 0) return;
    for (j = 0u; j < SAWIT_FB_CURSOR_H; ++j) {
        y = (unsigned int)sawit_fb_cursor_y + j;
        for (i = 0u; i < SAWIT_FB_CURSOR_W; ++i) {
            x = (unsigned int)sawit_fb_cursor_x + i;
            p = sawit_fb_cursor_addr(x, y);
            if (!p) continue;
            if (save) {
                unsigned int k;
                for (k = 0u; k < stride; ++k)
                    sawit_fb_cursor_backup[(j * SAWIT_FB_CURSOR_W + i) * 4u + k] = p[k];
            } else {
                unsigned int k;
                for (k = 0u; k < stride; ++k)
                    p[k] = sawit_fb_cursor_backup[(j * SAWIT_FB_CURSOR_W + i) * 4u + k];
            }
        }
    }
}
static void sawit_fb_cursor_hide(void) {
    if (!sawit_fb_ready || !sawit_fb_cursor_ready) return;
    sawit_fb_cursor_copy(0);
    sawit_fb_cursor_ready = 0;
}
static void sawit_fb_cursor_show(void) {
    unsigned int x, y;
    if (!sawit_fb_ready) return;
    if ((sawit_fb_bpp >> 3u) < 2u || (sawit_fb_bpp >> 3u) > 4u) return;
    x = (unsigned int)sawit_mouse_x;
    y = (unsigned int)sawit_mouse_y;
    if (x + SAWIT_FB_CURSOR_W > sawit_fb_width)
        x = sawit_fb_width - SAWIT_FB_CURSOR_W;
    if (y + SAWIT_FB_CURSOR_H > sawit_fb_height)
        y = sawit_fb_height - SAWIT_FB_CURSOR_H;
    sawit_fb_cursor_x = (int)x;
    sawit_fb_cursor_y = (int)y;
    sawit_mouse_cursor_draw_x = (int)x;
    sawit_mouse_cursor_draw_y = (int)y;
    sawit_fb_cursor_copy(1);
    sawit_fb_rect(x, y, 2u, 12u, 0xFFFFFFu);
    sawit_fb_rect(x, y, 9u, 2u, 0xFFFFFFu);
    sawit_fb_rect(x + 2u, y + 2u, 5u, 5u, 0x202830u);
    sawit_fb_rect(x + 3u, y + 8u, 4u, 2u, 0xFFFFFFu);
    sawit_fb_cursor_ready = 1;
}
static void sawit_fb_cursor_move(void) {
    int drawing = sawit_wm_drawing;
    unsigned int start = sawit_tick();
    unsigned int elapsed;
    ++sawit_mouse_cursor_redraws;
    sawit_wm_drawing = 1;
    sawit_fb_cursor_hide();
    sawit_fb_cursor_show();
    sawit_wm_drawing = drawing;
    elapsed = sawit_tick() - start;
    sawit_mouse_cursor_redraw_ticks += elapsed;
    if (elapsed > sawit_mouse_cursor_redraw_max_ticks)
        sawit_mouse_cursor_redraw_max_ticks = elapsed;
}
/* RHC 1.2a: after a full WM redraw, rebuild the cursor backup from the
   freshly drawn desktop before drawing the cursor itself. No clamp change. */
static void sawit_fb_cursor_rebase(int x, int y) {
    unsigned int stride = sawit_fb_bpp >> 3u;
    if (!sawit_fb_ready || x < 0 || y < 0 ||
        stride < 2u || stride > 4u) {
        sawit_fb_cursor_ready = 0;
        return;
    }
    sawit_fb_cursor_ready = 0;
    sawit_fb_cursor_x = x;
    sawit_fb_cursor_y = y;
    sawit_fb_cursor_copy(1);
    sawit_fb_cursor_ready = 1;
}

static void sawit_fb_console_cell(unsigned int r, unsigned int c,
                                  char ch, int cursor) {
    unsigned int x = 8u + c * 6u * SAWIT_FB_TEXT_SCALE;
    unsigned int y = 8u + r * 8u * SAWIT_FB_TEXT_SCALE;
    char one[2];
    sawit_fb_rect(x, y, 6u * SAWIT_FB_TEXT_SCALE,
                  8u * SAWIT_FB_TEXT_SCALE, 0x081018u);
    one[0] = ch;
    one[1] = '\0';
    if (ch && ch != ' ')
        sawit_fb_text(x, y, one, 0xD8E4F0u);
    if (cursor)
        sawit_fb_rect(x, y + 7u * SAWIT_FB_TEXT_SCALE,
                      6u * SAWIT_FB_TEXT_SCALE, SAWIT_FB_TEXT_SCALE,
                      0x00E0A0u);
}
static void sawit_fb_console_redraw(void) {
    unsigned int r, c, cols, rows;
    int drawing;
    if (!sawit_fb_ready || sawit_fb_con_disabled) return;
    drawing = sawit_wm_drawing;
    sawit_wm_drawing = 1;
    sawit_fb_cursor_hide();
    cols = sawit_fb_con_cols();
    rows = sawit_fb_con_rows();
    sawit_fb_clear(0x081018u);
    for (r = 0u; r < rows; ++r)
        for (c = 0u; c < cols; ++c)
            if (sawit_fb_con_buf[r][c] != ' ')
                sawit_fb_console_cell(r, c, sawit_fb_con_buf[r][c], 0);
    if (sawit_fb_con_col < cols && sawit_fb_con_row < rows)
        sawit_fb_console_cell(sawit_fb_con_row, sawit_fb_con_col,
                              sawit_fb_con_buf[sawit_fb_con_row][sawit_fb_con_col], 1);
    sawit_fb_cursor_show();
    sawit_wm_drawing = drawing;
}
static void sawit_fb_console_scroll(void) {
    unsigned int r, c, rows = sawit_fb_con_rows();
    for (r = 1u; r < rows; ++r)
        for (c = 0u; c < SAWIT_FB_CON_MAX_COLS; ++c)
            sawit_fb_con_buf[r - 1u][c] = sawit_fb_con_buf[r][c];
    for (c = 0u; c < SAWIT_FB_CON_MAX_COLS; ++c)
        sawit_fb_con_buf[rows - 1u][c] = ' ';
    sawit_fb_con_row = rows - 1u;
}
static void sawit_fb_console_init(void) {
    unsigned int r, c;
    for (r = 0u; r < SAWIT_FB_CON_MAX_ROWS; ++r)
        for (c = 0u; c < SAWIT_FB_CON_MAX_COLS; ++c)
            sawit_fb_con_buf[r][c] = ' ';
    sawit_fb_con_col = 0u;
    sawit_fb_con_row = 0u;
    sawit_fb_con_ready = 1;
}
static int sawit_fb_console_putc(unsigned char c) {
    unsigned int cols, rows, old_r, old_c, r, col;
    int scrolled = 0;
    if (!sawit_fb_ready || sawit_fb_con_disabled) return 0;
    if (!sawit_fb_con_ready) sawit_fb_console_init();
    cols = sawit_fb_con_cols();
    rows = sawit_fb_con_rows();
    old_r = sawit_fb_con_row;
    old_c = sawit_fb_con_col;

    if (c == '\b') {
        if (sawit_fb_con_col > 0u) --sawit_fb_con_col;
        else if (sawit_fb_con_row > 0u) {
            --sawit_fb_con_row;
            sawit_fb_con_col = cols - 1u;
        }
        r = sawit_fb_con_row; col = sawit_fb_con_col;
        if (r < rows && col < cols) sawit_fb_con_buf[r][col] = ' ';
        sawit_fb_cursor_hide();
        if (old_r < rows && old_c < cols)
            sawit_fb_console_cell(old_r, old_c, sawit_fb_con_buf[old_r][old_c], 0);
        if (r < rows && col < cols)
            sawit_fb_console_cell(r, col, ' ', 1);
        sawit_fb_cursor_show();
        return 1;
    }
    if (c == '\r') {
        sawit_fb_con_col = 0u;
    } else if (c == '\n' || c == '\t') {
        if (c == '\t') sawit_fb_con_col = (sawit_fb_con_col + 4u) & ~3u;
        if (c == '\n' || sawit_fb_con_col >= cols) {
            ++sawit_fb_con_row;
            if (sawit_fb_con_row >= rows) {
                sawit_fb_console_scroll();
                scrolled = 1;
            }
            sawit_fb_con_col = 0u;
        }
    } else if (c >= 32u && c < 127u) {
        if (sawit_fb_con_col >= cols) {
            sawit_fb_con_col = 0u;
            ++sawit_fb_con_row;
            if (sawit_fb_con_row >= rows) {
                sawit_fb_console_scroll();
                scrolled = 1;
            }
        }
        r = sawit_fb_con_row; col = sawit_fb_con_col;
        if (r < rows && col < cols) {
            sawit_fb_con_buf[r][col] = (char)c;
            ++sawit_fb_con_col;
        }
        if (sawit_fb_con_col >= cols) {
            sawit_fb_con_col = 0u;
            ++sawit_fb_con_row;
            if (sawit_fb_con_row >= rows) {
                sawit_fb_console_scroll();
                scrolled = 1;
            }
        }
    } else return 1;

    if (scrolled) {
        sawit_fb_console_redraw();
        return 1;
    }
    sawit_fb_cursor_hide();
    if (old_r < rows && old_c < cols)
        sawit_fb_console_cell(old_r, old_c, sawit_fb_con_buf[old_r][old_c], 0);
    if (sawit_fb_con_row < rows && sawit_fb_con_col < cols)
        sawit_fb_console_cell(sawit_fb_con_row, sawit_fb_con_col,
            sawit_fb_con_buf[sawit_fb_con_row][sawit_fb_con_col], 1);
    sawit_fb_cursor_show();
    return 1;
}
static void sawit_fb_console_clear(void) {
    if (!sawit_fb_ready || sawit_fb_con_disabled) return;
    sawit_fb_console_init();
    sawit_fb_console_redraw();
}
static void sawit_fb_console_disable(void) {
    sawit_fb_cursor_hide();
    sawit_fb_con_disabled = 1;
}
static void sawit_fb_console_enable(void) {
    if (!sawit_fb_ready) return;
    sawit_fb_con_disabled = 0;
    sawit_fb_console_init();
    sawit_fb_console_redraw();
}

/* ---------- Tetikus PS/2 ---------- */
static void sawit_kbc_wait_clear(void) {
    unsigned int guard = 100000u;
    while (guard-- && (sawit_inb(0x64) & 2u)) { }
}
static int sawit_mouse_init(void) {
    unsigned char cfg, ack;
    unsigned int guard;
    if (sawit_mouse_ready) return 0;
    /* USB PCI discovery dilakukan terpisah oleh sawit_pasang_mesin(). */
    sawit_kbc_wait_clear(); sawit_outb(0x64, 0xA8u);       /* enable aux */
    sawit_kbc_wait_clear(); sawit_outb(0x64, 0x20u);       /* read config */
    guard = 100000u; while (guard-- && !(sawit_inb(0x64) & 1u)) { }
    cfg = sawit_inb(0x60);
    /* Snapshot diagnostik: pakai config byte yang sudah dibaca jalur init ini.
       Tidak ada pembacaan 0x60 tambahan, jadi tidak ada scancode yang tertelan. */
    sawit_kbd_cfg_snapshot = cfg;
    sawit_kbd_status_snapshot = sawit_inb(0x64);
    sawit_kbd_cfg_snapshot_ready = 1u;
    sawit_kbc_wait_clear(); sawit_outb(0x64, 0x60u);       /* write config */
    sawit_kbc_wait_clear(); sawit_outb(0x60, (uint8_t)(cfg | 2u));
    sawit_kbc_wait_clear(); sawit_outb(0x64, 0xD4u);       /* kirim ke mouse */
    sawit_kbc_wait_clear(); sawit_outb(0x60, 0xF4u);       /* enable reporting */
    guard = 100000u; while (guard-- && !sawit_kbc_mouse_pending()) { }
    ack = sawit_inb(0x60);
    /* Buang paket parsial/event lama ketika PS/2 diaktifkan ulang. */
    sawit_mouse_packet_index = 0u;
    sawit_input_head = sawit_input_tail = 0u;
    sawit_mouse_pending = 0;
    sawit_mouse_source = SAWIT_MOUSE_SOURCE_PS2;
    if (sawit_fb_ready) {
        sawit_mouse_x = (int)(sawit_fb_width / 2u);
        sawit_mouse_y = (int)(sawit_fb_height / 2u);
    } else {
        sawit_mouse_x = 320;  /* 80 kolom x 8 pixel */
        sawit_mouse_y = 200;  /* 25 baris x 16 pixel */
    }
    sawit_serial_write(ack == 0xFAu ? "[mouse] PS/2 aktif\n"
                                    : "[mouse] PS/2 ack tidak standar\n");
    sawit_mouse_ready = 1;
    return 0;
}
/* RHC 1.2a Stage A: read-only Get Device ID. Tidak ada perintah konfigurasi. */
static int sawit_mouse_id_probe(void) {
    unsigned int guard;
    unsigned char ack, id;
    ++sawit_mouse_id_probe_count;
    if (!sawit_mouse_ready) {
        sawit_mouse_id_status = 5u;
        return (int)sawit_mouse_id_status;
    }
    sawit_cli();
    guard = 100000u;
    while (guard-- && sawit_kbc_mouse_pending()) (void)sawit_inb(0x60);
    sawit_kbc_wait_clear(); sawit_outb(0x64, 0xD4u);
    sawit_kbc_wait_clear(); sawit_outb(0x60, 0xF2u);
    guard = 100000u;
    while (guard-- && !sawit_kbc_mouse_pending()) { }
    if (!sawit_kbc_mouse_pending()) {
        sawit_mouse_id_status = 2u; sawit_sti();
        return (int)sawit_mouse_id_status;
    }
    ack = sawit_inb(0x60);
    sawit_mouse_id_ack = ack;
    if (ack != 0xFAu) {
        sawit_mouse_id_status = 3u; sawit_sti();
        return (int)sawit_mouse_id_status;
    }
    guard = 100000u;
    while (guard-- && !sawit_kbc_mouse_pending()) { }
    if (!sawit_kbc_mouse_pending()) {
        sawit_mouse_id_status = 4u; sawit_sti();
        return (int)sawit_mouse_id_status;
    }
    id = sawit_inb(0x60);
    sawit_mouse_id_value = id;
    sawit_mouse_id_status = 1u;
    sawit_sti();
    return (int)sawit_mouse_id_status;
}
static inline void sawit_mouse_id_probe_screen(void) {
    (void)sawit_mouse_id_probe();
    sawit_buzzer("[mouseid] st=%u ack=%x id=%x probes=%u\n",
                 sawit_mouse_id_status, (unsigned int)sawit_mouse_id_ack,
                 (unsigned int)sawit_mouse_id_value,
                 sawit_mouse_id_probe_count);
}
static void sawit_mouse_set_sensitivity(const char *s) {
    unsigned int n = 0u, d = 0u;
    if (!s || !*s) {
        sawit_buzzer("[mouse] sens=%d/%d\n",
                     sawit_mouse_sensitivity_num,
                     sawit_mouse_sensitivity_den);
        return;
    }
    while (*s == ' ') ++s;
    while (*s >= '0' && *s <= '9') {
        n = n * 10u + (unsigned int)(*s - '0');
        if (n > 16u) break;
        ++s;
    }
    if (!n || *s != '/') goto invalid;
    ++s;
    while (*s >= '0' && *s <= '9') {
        d = d * 10u + (unsigned int)(*s - '0');
        if (d > 16u) break;
        ++s;
    }
    while (*s == ' ') ++s;
    if (!d || *s || n > 16u || d > 16u) goto invalid;
    sawit_mouse_sensitivity_num = (int)n;
    sawit_mouse_sensitivity_den = (int)d;
    sawit_mouse_frac_x = 0;
    sawit_mouse_frac_y = 0;
    sawit_mouse_last_sign_x = 0;
    sawit_mouse_last_sign_y = 0;
    sawit_buzzer("[mouse] sens=%d/%d\n", (int)n, (int)d);
    return;
invalid:
    sawit_buzzer("[mouse] pakai: mousesens <num>/<den>\n");
}
static inline void sawit_mouse_idle_mark_screen(void) {
    sawit_mouse_idle_start_tick = sawit_tick();
    sawit_mouse_idle_start_packets = sawit_mouse_packets;
    sawit_buzzer("[mouse] idle mark tick=%u pkts=%u\n",
                 sawit_mouse_idle_start_tick, sawit_mouse_idle_start_packets);
}
static void sawit_mouse_packet(unsigned char b) {
    /* ISR-safe: kumpulkan 3 byte, lalu masukkan event. Tidak ada akses
       framebuffer dan tidak ada interpretasi koordinat di sini. */
    if (sawit_mouse_packet_index == 0u && !(b & 0x08u)) {
        ++sawit_mouse_packet_start_invalid;
        return;
    }
    if (sawit_mouse_packet_index == 0u)
        sawit_mouse_irq_arrival_tick = sawit_tick();
    sawit_mouse_packet_bytes[sawit_mouse_packet_index++] = b;
    if (sawit_mouse_packet_index < 3u) return;
    sawit_mouse_packet_index = 0u;
    {
        uint32_t now = sawit_tick();
        if (sawit_mouse_last_packet_tick) {
            sawit_mouse_timing_add(now - sawit_mouse_last_packet_tick,
                &sawit_mouse_ipkt_min, &sawit_mouse_ipkt_max);
            if (now == sawit_mouse_last_packet_tick)
                ++sawit_mouse_same_tick_packets;
        }
        sawit_mouse_last_packet_tick = now;
        if (now != sawit_mouse_tick_bucket) {
            sawit_mouse_tick_bucket = now;
            sawit_mouse_packets_this_tick = 1u;
        } else {
            ++sawit_mouse_packets_this_tick;
        }
        if (sawit_mouse_packets_this_tick > sawit_mouse_packets_per_tick_max)
            sawit_mouse_packets_per_tick_max = sawit_mouse_packets_this_tick;
    }
    sawit_mouse_last_raw_packet[0] = sawit_mouse_packet_bytes[0];
    sawit_mouse_last_raw_packet[1] = sawit_mouse_packet_bytes[1];
    sawit_mouse_last_raw_packet[2] = sawit_mouse_packet_bytes[2];
    sawit_mouse_last_packet_seq = sawit_mouse_next_seq + 1u;
    ++sawit_mouse_packets;
    sawit_input_push(SAWIT_INPUT_MOUSE,
                     sawit_mouse_packet_bytes[0],
                     sawit_mouse_packet_bytes[1],
                     sawit_mouse_packet_bytes[2]);
}
static void sawit_mouse_track_range(int v, volatile int *lo, volatile int *hi) {
    if (v < *lo) *lo = v;
    if (v > *hi) *hi = v;
}
/* Signed truncation toward zero with the remainder carried to the next event.
   Symmetric for +/- deltas and lossless over a sequence; round-to-nearest per
   event would alternate +/-1 pixels at small ratios. */
static int sawit_mouse_scale_delta(int raw, int num, int den,
                                  volatile int *frac, volatile int *last_sign) {
    long long scaled, moved, remainder;
    int sign;
    if (!raw) return 0;
    if (den <= 0) return raw;
    sign = raw > 0 ? 1 : -1;
    if (*last_sign != 0 && sign != *last_sign) *frac = 0;
    *last_sign = sign;
    scaled = (long long)raw * (long long)num + (long long)*frac;
    moved = scaled / (long long)den;
    remainder = scaled - moved * (long long)den;
    *frac = (int)remainder;
    return (int)moved;
}
static void sawit_mouse_apply(unsigned char flags,
                              unsigned char dxb, unsigned char dyb) {
    int dx = (int)dxb - (int)(((unsigned int)flags << 4) & 0x100u);
    int dy = (int)dyb - (int)(((unsigned int)flags << 3) & 0x100u);
    int clamped_x = 0;
    int clamped_y = 0;
    int before_x = sawit_mouse_x;
    int before_y = sawit_mouse_y;
    uint32_t now = sawit_tick();
    uint32_t latency = 0u;
    ++sawit_mouse_apply_calls;
    ++sawit_mouse_applied_this_poll;
    sawit_mouse_last_apply_tick = now;
    if (sawit_mouse_current_dequeue_tick) {
        latency = now - sawit_mouse_current_dequeue_tick;
        sawit_mouse_last_latency = latency;
        sawit_mouse_timing_add(latency,
            &sawit_mouse_lat_min, &sawit_mouse_lat_max);
    }
    sawit_mouse_last_applied_seq = sawit_mouse_current_seq;
    sawit_mouse_last_x_overflow = (flags & 0x40u) ? 1u : 0u;
    sawit_mouse_last_y_overflow = (flags & 0x80u) ? 1u : 0u;
    if (sawit_mouse_last_x_overflow) ++sawit_mouse_x_overflow_count;
    if (sawit_mouse_last_y_overflow) ++sawit_mouse_y_overflow_count;
    if (dx > 16 || dx < -16 || dy > 16 || dy < -16)
        ++sawit_mouse_large_delta_count;
    sawit_mouse_last_raw_flags = flags;
    sawit_mouse_last_raw_x = dxb;
    sawit_mouse_last_raw_y = dyb;
    sawit_mouse_last_raw_dx = dx;
    sawit_mouse_last_raw_dy = dy;
    sawit_mouse_last_x_before = before_x;
    sawit_mouse_last_y_before = before_y;
    sawit_mouse_last_x_after = before_x;
    sawit_mouse_last_y_after = before_y;
    sawit_mouse_buttons = (unsigned char)(flags & 7u);
    /* Bit 6/7 menandakan overflow; jangan terapkan delta yang korup. */
    if (flags & 0xC0u) {
        ++sawit_mouse_overflow_packets;
        sawit_mouse_last_overflow_rejected = 1u;
        sawit_mouse_pending = 1;
        return;
    }
    sawit_mouse_last_overflow_rejected = 0u;
    if (!sawit_mouse_delta_samples) {
        sawit_mouse_dx_min = sawit_mouse_dx_max = dx;
        sawit_mouse_dy_min = sawit_mouse_dy_max = dy;
    } else {
        sawit_mouse_track_range(dx, &sawit_mouse_dx_min, &sawit_mouse_dx_max);
        sawit_mouse_track_range(dy, &sawit_mouse_dy_min, &sawit_mouse_dy_max);
    }
    ++sawit_mouse_delta_samples;
    sawit_mouse_dx_sum += dx;
    sawit_mouse_dy_sum += dy;
    sawit_mouse_source = SAWIT_MOUSE_SOURCE_PS2;
    sawit_mouse_last_source = SAWIT_MOUSE_SOURCE_PS2;
    sawit_mouse_last_move_dx = sawit_mouse_scale_delta(dx,
        sawit_mouse_sensitivity_num, sawit_mouse_sensitivity_den,
        &sawit_mouse_frac_x, &sawit_mouse_last_sign_x);
    sawit_mouse_last_move_dy = sawit_mouse_scale_delta(dy,
        sawit_mouse_sensitivity_num, sawit_mouse_sensitivity_den,
        &sawit_mouse_frac_y, &sawit_mouse_last_sign_y);
    sawit_mouse_x += sawit_mouse_last_move_dx;
    sawit_mouse_y -= sawit_mouse_last_move_dy;  /* PS/2 Y naik ke atas */
    if (sawit_mouse_x < 0) { sawit_mouse_x = 0; clamped_x = 1; }
    if (sawit_mouse_y < 0) { sawit_mouse_y = 0; clamped_y = 1; }
    if (sawit_fb_ready) {
        if ((unsigned int)sawit_mouse_x >= sawit_fb_width) {
            sawit_mouse_x = (int)sawit_fb_width - 1;
            clamped_x = 1;
        }
        if ((unsigned int)sawit_mouse_y >= sawit_fb_height) {
            sawit_mouse_y = (int)sawit_fb_height - 1;
            clamped_y = 1;
        }
    } else {
        if (sawit_mouse_x >= 639) { sawit_mouse_x = 639; clamped_x = 1; }
        if (sawit_mouse_y >= 399) { sawit_mouse_y = 399; clamped_y = 1; }
    }
    if (clamped_x) ++sawit_mouse_clamp_x_count;
    if (clamped_y) ++sawit_mouse_clamp_y_count;
    if (clamped_x || clamped_y) ++sawit_mouse_clamped_events;
    sawit_mouse_last_x_after = sawit_mouse_x;
    sawit_mouse_last_y_after = sawit_mouse_y;
    if (!sawit_mouse_pos_samples) {
        sawit_mouse_x_min = sawit_mouse_x_max = sawit_mouse_x;
        sawit_mouse_y_min = sawit_mouse_y_max = sawit_mouse_y;
    } else {
        sawit_mouse_track_range(sawit_mouse_x,
                                &sawit_mouse_x_min, &sawit_mouse_x_max);
        sawit_mouse_track_range(sawit_mouse_y,
                                &sawit_mouse_y_min, &sawit_mouse_y_max);
    }
    ++sawit_mouse_pos_samples;
    sawit_mouse_pending = 1;
}
static void sawit_mouse_apply_absolute(uint32_t nx, uint32_t ny,
                                       unsigned char buttons) {
    uint32_t max_x, max_y;
    uint32_t now = sawit_tick();
    uint32_t latency = 0u;
    sawit_mouse_last_apply_tick = now;
    if (sawit_mouse_current_dequeue_tick) {
        latency = now - sawit_mouse_current_dequeue_tick;
        sawit_mouse_last_latency = latency;
        sawit_mouse_timing_add(latency,
            &sawit_mouse_lat_min, &sawit_mouse_lat_max);
    }
    max_x = sawit_fb_ready && sawit_fb_width ? sawit_fb_width - 1u : 639u;
    max_y = sawit_fb_ready && sawit_fb_height ? sawit_fb_height - 1u : 399u;
    /* Normalisasi 0..32767 ke pixel aktif, tanpa memakai ukuran host/VM. */
    sawit_mouse_x = (int)((nx * max_x + 16383u) / 32767u);
    sawit_mouse_y = (int)((ny * max_y + 16383u) / 32767u);
    sawit_mouse_buttons = (unsigned char)(buttons & 7u);
    sawit_mouse_source = SAWIT_MOUSE_SOURCE_ABS;
    sawit_mouse_last_source = SAWIT_MOUSE_SOURCE_ABS;
    sawit_mouse_pending = 1;
}
static void sawit_input_poll(void) {
    struct sawit_input_event ev;
    unsigned int guard = SAWIT_INPUT_QUEUE;
    uint32_t batch = 0u;
    while (guard-- && sawit_input_tail != sawit_input_head) {
        ev = sawit_input_events[sawit_input_tail];
        ev.dequeue_tick = sawit_tick();
        ev.depth_dequeue = sawit_input_queue_used();
        sawit_input_tail = (sawit_input_tail + 1u) % SAWIT_INPUT_QUEUE;
        sawit_mouse_current_seq = ev.seq;
        ++batch;
        if (ev.type == SAWIT_INPUT_MOUSE || ev.type == SAWIT_INPUT_MOUSE_ABS) {
            sawit_mouse_current_dequeue_tick = ev.dequeue_tick;
            if (ev.enqueue_tick)
                sawit_mouse_timing_add(ev.dequeue_tick - ev.enqueue_tick,
                    &sawit_mouse_qwait_min, &sawit_mouse_qwait_max);
        }
        if (ev.type == SAWIT_INPUT_MOUSE)
            sawit_mouse_apply(ev.a, ev.b, ev.c);
        else if (ev.type == SAWIT_INPUT_MOUSE_ABS)
            sawit_mouse_apply_absolute(ev.x, ev.y, ev.a);
    }
    sawit_mouse_batch_last = batch;
    if (batch > sawit_mouse_batch_max)
        sawit_mouse_batch_max = batch;
}
/* ---------- D2.3.1: periodic keyboard diagnostic monitor ----------
   Overlay sementara selama ~10 detik setelah boot. Tidak membaca/menulis
   port 0x60/0x64, tidak memakai COM1, tidak menyentuh ring/counter, dan tidak
   menggambar saat desktop aktif. Hanya menulis satu baris kecil langsung ke
   backend; tidak ada full-screen redraw. */
#define SAWIT_KBD_MON_COLS 48u
#define SAWIT_KBD_MON_INTERVAL 200u   /* 100 Hz -> ~2 detik */
#define SAWIT_KBD_MON_DURATION 1000u  /* ~10 detik */
static int sawit_kbd_monitor_started = 0;
static unsigned int sawit_kbd_monitor_start = 0u;
static unsigned int sawit_kbd_monitor_next = 0u;
static int sawit_kbd_monitor_visible = 0;
static char sawit_kbd_monitor_text[SAWIT_KBD_MON_COLS + 1u];

static void sawit_kbd_monitor_paint(int clear) {
    unsigned int i;
    if (sawit_term_backend_vbe() && sawit_fb_ready) {
        unsigned int x = 4u;
        unsigned int y = sawit_fb_height > 20u ? sawit_fb_height - 20u : 4u;
        unsigned int w = SAWIT_KBD_MON_COLS * 6u * SAWIT_FB_TEXT_SCALE;
        unsigned int h = 8u * SAWIT_FB_TEXT_SCALE;
        sawit_fb_rect(x, y, w, h, 0x081018u);
        if (!clear) sawit_fb_text(x, y, sawit_kbd_monitor_text, 0xD8E4F0u);
        return;
    }
    for (i = 0u; i < SAWIT_KBD_MON_COLS; ++i) {
        unsigned short cell;
        if (clear) cell = (unsigned short)((0x07u << 8) | ' ');
        else {
            unsigned char ch = (unsigned char)sawit_kbd_monitor_text[i];
            cell = (unsigned short)((0x0Bu << 8) | (ch ? ch : ' '));
        }
        sawit_vga[24u * SAWIT_VGA_COLS + i] = cell;
    }
}

static void sawit_kbd_monitor_poll(void) {
    unsigned int now;
    int desktop_active = sawit_wm_ready || sawit_tdesktop_active();
    if (!sawit_kbd_monitor_started) {
        sawit_kbd_monitor_started = 1;
        sawit_kbd_monitor_start = sawit_tick();
        sawit_kbd_monitor_next = sawit_kbd_monitor_start;
    }
    now = sawit_tick();
    if (now < sawit_kbd_monitor_next) return;
    sawit_kbd_monitor_next = now + SAWIT_KBD_MON_INTERVAL;
    if (now >= sawit_kbd_monitor_start + SAWIT_KBD_MON_DURATION) {
        if (sawit_kbd_monitor_visible && !desktop_active)
            sawit_kbd_monitor_paint(1);
        sawit_kbd_monitor_visible = 0;
        return;
    }
    if (desktop_active) return;
    sawit_sedia_teks(sawit_kbd_monitor_text, sizeof(sawit_kbd_monitor_text),
        "[KBD] irq=%d by=%d sc=%d ch=%d cd=%d sd=%d",
        (int)sawit_kbd_irq_count, (int)sawit_kbd_byte_count,
        (int)sawit_kbd_scancode_count, (int)sawit_kbd_char_count,
        (int)sawit_kbd_char_drop_count, (int)sawit_kbd_scancode_drop_count);
    sawit_kbd_monitor_paint(0);
    sawit_kbd_monitor_visible = 1;
}

static void sawit_mouse_poll(void) {
    static unsigned char previous_buttons = 0u;
    sawit_kbd_monitor_poll();
    unsigned char current_buttons;
    sawit_mouse_applied_this_poll = 0u;
    sawit_input_poll();
    sawit_mouse_applied_last_poll = sawit_mouse_applied_this_poll;
    if (sawit_mouse_applied_last_poll > sawit_mouse_applied_max_poll)
        sawit_mouse_applied_max_poll = sawit_mouse_applied_last_poll;
    if (!sawit_mouse_pending) return;
    sawit_mouse_pending = 0;
    if (sawit_tdesktop_ready) return;
    current_buttons = sawit_mouse_buttons;
    if (sawit_wm_ready) {
        /* Proses press, hold, dan release; release wajib mengakhiri drag. */
        if ((previous_buttons & 1u) && !(current_buttons & 1u)) {
            sawit_wm_mouse_event();
            sawit_wm_drag = -1;
            sawit_wm_draw();
        } else if (current_buttons & 1u) {
            sawit_wm_mouse_event();
        } else {
            sawit_fb_cursor_move();
        }
    } else if (sawit_fb_ready && !sawit_fb_con_disabled) {
        sawit_fb_cursor_move();
    } else {
        sawit_fb_cursor_move();
    }
    previous_buttons = current_buttons;
}

/* ---------- Window manager minimal ---------- */
#define SAWIT_WM_MAX_WINDOWS 4u
struct sawit_wm_window {
    int x, y, w, h;
    unsigned int color;
    char title[16];
    int visible;
};
static struct sawit_wm_window sawit_wm_windows[SAWIT_WM_MAX_WINDOWS];
static int sawit_wm_last_x = 0;
static int sawit_wm_last_y = 0;

static int sawit_wm_add(const char *title, int x, int y,
                        int w, int h, unsigned int color) {
    unsigned int i;
    if (!sawit_fb_ready || !title) return -1;
    for (i = 0u; i < SAWIT_WM_MAX_WINDOWS; ++i) {
        if (sawit_wm_windows[i].visible) continue;
        sawit_wm_windows[i].x = x; sawit_wm_windows[i].y = y;
        sawit_wm_windows[i].w = w; sawit_wm_windows[i].h = h;
        sawit_wm_windows[i].color = color;
        sawit_fs_setname(sawit_wm_windows[i].title, title);
        sawit_wm_windows[i].visible = 1;
        return (int)i;
    }
    return -1;
}
static void sawit_wm_move(int index, int dx, int dy) {
    if (index < 0 || (unsigned int)index >= SAWIT_WM_MAX_WINDOWS) return;
    sawit_wm_windows[index].x += dx;
    sawit_wm_windows[index].y += dy;
    if (sawit_wm_windows[index].x < 0) sawit_wm_windows[index].x = 0;
    if (sawit_wm_windows[index].y < 0) sawit_wm_windows[index].y = 0;
    if (sawit_wm_windows[index].x + sawit_wm_windows[index].w >
        (int)sawit_fb_width)
        sawit_wm_windows[index].x = (int)sawit_fb_width - sawit_wm_windows[index].w;
    if (sawit_wm_windows[index].y + sawit_wm_windows[index].h >
        (int)(sawit_fb_height - 28u))
        sawit_wm_windows[index].y = (int)sawit_fb_height - 28 - sawit_wm_windows[index].h;
}
/* Koordinat konten relatif terhadap jendela; teks otomatis mengikuti window. */
static void sawit_wm_text(int window_id, int rx, int ry,
                          const char *text, unsigned int color) {
    struct sawit_wm_window *w;
    if (!sawit_wm_ready || !text || window_id < 0 ||
        (unsigned int)window_id >= SAWIT_WM_MAX_WINDOWS) return;
    w = &sawit_wm_windows[window_id];
    if (!w->visible) return;
    if (rx < 0 || ry < 20 || rx >= w->w || ry >= w->h) return;
    sawit_fb_text((unsigned int)(w->x + rx),
                  (unsigned int)(w->y + ry), text, color);
}
static void sawit_wm_draw(void) {
    unsigned int i;
    if (!sawit_fb_ready || !sawit_wm_ready) return;
    ++sawit_mouse_wm_redraws;
    sawit_wm_drawing = 1;
    sawit_fb_clear(0x101828u);
    sawit_fb_rect(0u, sawit_fb_height - 28u, sawit_fb_width, 28u, 0x202C40u);
    sawit_fb_text(8u, sawit_fb_height - 22u, "WOWOKOS DESKTOP", 0x00E0A0u);
    for (i = 0u; i < SAWIT_WM_MAX_WINDOWS; ++i) {
        struct sawit_wm_window *w = &sawit_wm_windows[i];
        if (!w->visible) continue;
        sawit_fb_rect((unsigned int)(w->x - 2), (unsigned int)(w->y - 2),
                      (unsigned int)(w->w + 4), (unsigned int)(w->h + 4),
                      0xC0C8D8u);
        sawit_fb_rect((unsigned int)w->x, (unsigned int)w->y,
                      (unsigned int)w->w, (unsigned int)w->h, w->color);
        sawit_fb_rect((unsigned int)w->x, (unsigned int)w->y,
                      (unsigned int)w->w, 20u, 0x304060u);
        sawit_fb_text((unsigned int)(w->x + 6), (unsigned int)(w->y + 4),
                      w->title, 0xFFFFFFu);
    }
    /* Kursor: panah sederhana + kotak. Backup dibangun ulang dari desktop
       yang baru digambar supaya hide() berikutnya tidak memulihkan piksel lama. */
    sawit_fb_cursor_rebase(sawit_mouse_x, sawit_mouse_y);
    sawit_mouse_cursor_draw_x = sawit_mouse_x;
    sawit_mouse_cursor_draw_y = sawit_mouse_y;
    sawit_fb_rect((unsigned int)sawit_mouse_x, (unsigned int)sawit_mouse_y,
                  2u, 12u, 0xFFFFFFu);
    sawit_fb_rect((unsigned int)sawit_mouse_x, (unsigned int)sawit_mouse_y,
                  9u, 2u, 0xFFFFFFu);
    sawit_fb_rect((unsigned int)(sawit_mouse_x + 2),
                  (unsigned int)(sawit_mouse_y + 2), 5u, 5u, 0x202020u);
    sawit_wm_drawing = 0;
}
static void sawit_wm_mouse_event(void) {
    unsigned int i;
    if (!sawit_wm_ready) return;
    if (sawit_mouse_buttons & 1u) {
        if (sawit_wm_drag < 0) {
            for (i = 0u; i < SAWIT_WM_MAX_WINDOWS; ++i) {
                struct sawit_wm_window *w = &sawit_wm_windows[i];
                if (!w->visible) continue;
                if (sawit_mouse_x >= w->x && sawit_mouse_x < w->x + w->w &&
                    sawit_mouse_y >= w->y && sawit_mouse_y < w->y + 20) {
                    sawit_wm_drag = (int)i;
                    sawit_wm_last_x = sawit_mouse_x;
                    sawit_wm_last_y = sawit_mouse_y;
                    break;
                }
            }
        } else {
            sawit_wm_move(sawit_wm_drag,
                          sawit_mouse_x - sawit_wm_last_x,
                          sawit_mouse_y - sawit_wm_last_y);
            sawit_wm_last_x = sawit_mouse_x;
            sawit_wm_last_y = sawit_mouse_y;
        }
    } else {
        sawit_wm_drag = -1;
    }
    sawit_wm_draw();
}
static int sawit_wm_start(void) {
    unsigned int i;
    if (!sawit_fb_ready || sawit_wm_ready) return -1;
    /* Setiap sesi desktop dimulai dari scene bersih; cegah duplikasi window. */
    for (i = 0u; i < SAWIT_WM_MAX_WINDOWS; ++i) {
        sawit_wm_windows[i].visible = 0;
        sawit_wm_windows[i].x = sawit_wm_windows[i].y = 0;
        sawit_wm_windows[i].w = sawit_wm_windows[i].h = 0;
        sawit_wm_windows[i].title[0] = '\0';
    }
    sawit_wm_drag = -1;
    sawit_fb_cursor_hide();
    sawit_fb_console_disable();
    sawit_wm_ready = 1;
    sawit_wm_add("WELCOME", 40, 40, 320, 180, 0x183A5Cu);
    sawit_wm_add("SYSTEM", 400, 80, 320, 180, 0x244024u);
    sawit_wm_draw();
    return 0;
}
static void sawit_wm_stop(void) {
    unsigned int i;
    if (!sawit_wm_ready) return;
    sawit_fb_cursor_hide();
    sawit_wm_ready = 0;
    sawit_wm_drag = -1;
    for (i = 0u; i < SAWIT_WM_MAX_WINDOWS; ++i)
        sawit_wm_windows[i].visible = 0;
}
/* ---------- Desktop teks (fallback bila GRUB hanya memberi EGA text) ----------
   Memakai VGA text buffer 80x25 yang sudah ada; bukan framebuffer, tapi
   memberi jendela, title bar, dan kursor tetikus yang bisa dipakai di VM
   tanpa VBE. */
#define SAWIT_TDESK_COLS 80u
#define SAWIT_TDESK_ROWS 25u
static void sawit_tdesk_cell(unsigned int x, unsigned int y,
                             char ch, unsigned char attr) {
    volatile unsigned char *p;
    unsigned int idx;
    if (x >= SAWIT_TDESK_COLS || y >= SAWIT_TDESK_ROWS) return;
    idx = (y * 80u + x) * 2u;
    if (sawit_tdesk_shadow_ready &&
        sawit_tdesk_shadow[idx] == (unsigned char)ch &&
        sawit_tdesk_shadow[idx + 1u] == attr)
        return;                       /* sel yang sama tidak perlu ditulis */
    sawit_tdesk_shadow[idx] = (unsigned char)ch;
    sawit_tdesk_shadow[idx + 1u] = attr;
    p = (volatile unsigned char *)(uintptr_t)(0xB8000u + idx);
    p[0] = (unsigned char)ch;
    p[1] = attr;
}
static void sawit_tdesk_text(unsigned int x, unsigned int y,
                             const char *s, unsigned char attr) {
    unsigned int i;
    if (!s) return;
    for (i = 0u; s[i] && x + i < SAWIT_TDESK_COLS; ++i)
        sawit_tdesk_cell(x + i, y, s[i], attr);
}
static void sawit_tdesk_box(unsigned int x, unsigned int y,
                            unsigned int w, unsigned int h,
                            const char *title, unsigned char attr) {
    unsigned int i;
    if (!w || !h) return;
    sawit_tdesk_cell(x, y, '+', attr);
    sawit_tdesk_cell(x + w - 1u, y, '+', attr);
    sawit_tdesk_cell(x, y + h - 1u, '+', attr);
    sawit_tdesk_cell(x + w - 1u, y + h - 1u, '+', attr);
    for (i = 1u; i + 1u < w; ++i) {
        sawit_tdesk_cell(x + i, y, '-', attr);
        sawit_tdesk_cell(x + i, y + h - 1u, '-', attr);
    }
    for (i = 1u; i + 1u < h; ++i) {
        sawit_tdesk_cell(x, y + i, '|', attr);
        sawit_tdesk_cell(x + w - 1u, y + i, '|', attr);
    }
    if (title) sawit_tdesk_text(x + 2u, y, title, attr);
}
static void sawit_tdesktop_draw(void) {
    unsigned int mx, my;
    if (!sawit_tdesktop_ready || sawit_fb_ready) return;
    if (!sawit_tdesk_shadow_ready) {
        for (mx = 0u; mx < sizeof(sawit_tdesk_shadow); ++mx)
            sawit_tdesk_shadow[mx] = 0xFFu;
        sawit_tdesk_shadow_ready = 1;
    }
    for (my = 0u; my < SAWIT_TDESK_ROWS; ++my)
        for (mx = 0u; mx < SAWIT_TDESK_COLS; ++mx)
            sawit_tdesk_cell(mx, my, ' ', 0x1Fu);
    sawit_tdesk_box(2u, 2u, 34u, 11u, " WELCOME ", 0x1Fu);
    sawit_tdesk_text(4u, 4u, "SELAMAT DATANG DI WOWOKOS", 0x0Eu);
    sawit_tdesk_text(4u, 6u, "MODE: VGA TEXT 80x25", 0x0Fu);
    sawit_tdesk_text(4u, 8u, "Enter: pilih menu   Q: keluar", 0x0Fu);
    sawit_tdesk_box(40u, 4u, 36u, 11u, " SYSTEM ", 0x1Fu);
    sawit_tdesk_text(42u, 6u, "WOWOKOS TEXT DESKTOP", 0x0Au);
    sawit_tdesk_text(42u, 8u, "Navigasi taskbar bawah", 0x0Au);
    sawit_tdesk_text(42u, 10u, "dengan tombol panah", 0x0Au);
    /* Taskbar bawah bergaya menu BIOS; item aktif dibalik warnanya. */
    for (mx = 0u; mx < SAWIT_TDESK_COLS; ++mx)
        sawit_tdesk_cell(mx, 23u, ' ', 0x70u);
    if (sawit_tdesk_sel == 0) {
        sawit_tdesk_text(2u, 23u, "[ WELCOME ]", 0x07u);
        sawit_tdesk_text(20u, 23u, "[ SYSTEM ]", 0x70u);
    } else {
        sawit_tdesk_text(2u, 23u, "[ WELCOME ]", 0x70u);
        sawit_tdesk_text(20u, 23u, "[ SYSTEM ]", 0x07u);
    }
    sawit_tdesk_text(2u, 24u,
        "PANAH: pindah menu    ENTER: aktifkan    Q: keluar", 0x70u);
    if ((unsigned int)sawit_tdesk_cx < SAWIT_TDESK_COLS &&
        (unsigned int)sawit_tdesk_cy < SAWIT_TDESK_ROWS)
        sawit_tdesk_cell((unsigned int)sawit_tdesk_cx,
                         (unsigned int)sawit_tdesk_cy, '>', 0x0Eu);
}
static void sawit_tdesktop_select(int dir) {
    sawit_tdesk_sel += dir;
    if (sawit_tdesk_sel < 0) sawit_tdesk_sel = 0;
    if (sawit_tdesk_sel > 1) sawit_tdesk_sel = 1;
    sawit_tdesktop_draw();
}
static void sawit_tdesktop_move(int dx, int dy) {
    sawit_tdesk_cx += dx;
    sawit_tdesk_cy += dy;
    if (sawit_tdesk_cx < 0) sawit_tdesk_cx = 0;
    if (sawit_tdesk_cy < 0) sawit_tdesk_cy = 0;
    if (sawit_tdesk_cx >= (int)SAWIT_TDESK_COLS)
        sawit_tdesk_cx = (int)SAWIT_TDESK_COLS - 1;
    if (sawit_tdesk_cy >= (int)SAWIT_TDESK_ROWS)
        sawit_tdesk_cy = (int)SAWIT_TDESK_ROWS - 1;
    sawit_tdesktop_draw();
}
static int sawit_tdesktop_start(void) {
    if (sawit_fb_ready || sawit_tdesktop_ready) return -1;
    if (sawit_mouse_init() != 0) return -1;  /* butuh IRQ12 untuk kursor */
    sawit_tdesk_shadow_ready = 0;
    sawit_tdesk_cx = 4;
    sawit_tdesk_cy = 12;
    sawit_tdesktop_ready = 1;
    sawit_tdesktop_draw();
    return 0;
}
static void sawit_tdesktop_stop(void) {
    if (!sawit_tdesktop_ready) return;
    sawit_tdesktop_ready = 0;
    sawit_tdesk_shadow_ready = 0;
    sawit_tdesk_cx = 4;
    sawit_tdesk_cy = 12;
    sawit_tdesk_sel = 0;
    /* Paksa console VGA menulis ulang seluruh layar saat shell mengambil alih. */
    sawit_bersihkan_layar();
}

static inline int sawit_mouse_x_get(void) { return sawit_mouse_x; }
static inline int sawit_mouse_y_get(void) { return sawit_mouse_y; }
static inline unsigned int sawit_mouse_buttons_get(void) {
    return (unsigned int)sawit_mouse_buttons;
}

/* Tandai satu halaman image kernel sebagai bisa diakses ring 3 (bit U/S).
   Payload user sengaja ditaruh di image kernel supaya tidak butuh linker
   script khusus; hanya halaman yang dipilih yang dibuka untuk user. */
static void sawit_page_allow_user(uint32_t addr) {
    unsigned int pti;
    if (!sawit_paging_ready || addr >= 0x400000u) return;
    pti = (unsigned int)((addr >> 12) & 0x3FFu);
    sawit_page_table_low[pti] |= 4u; /* U/S = 1 */
#if defined(__ELF__) && defined(__i386__)
    __asm__ volatile ("invlpg (%0)" : : "r"((void *)(uintptr_t)addr) : "memory");
#endif
}

/* Syscall menolak buffer yang tidak berada di halaman bertanda user. */
static int sawit_user_ptr_ok(uint32_t addr, uint32_t len) {
    uint32_t cur, end;
    if (!sawit_paging_ready || !addr || !len) return 0;
    end = addr + len - 1u;
    if (end < addr) return 0;
    /* Dua halaman proses ELF berada di atas 4 MB dengan PDE/PTE sendiri.
       CR3 yang bukan page directory kernel menandakan proses ELF aktif. */
    if (addr >= SAWIT_ELF_USER_BASE &&
        end < SAWIT_ELF_USER_BASE + 0x2000u) {
#if defined(__ELF__) && defined(__i386__)
        uint32_t cr3;
        __asm__ volatile ("mov %%cr3, %0" : "=r"(cr3));
        return cr3 != (uint32_t)(uintptr_t)&sawit_page_dir[0];
#else
        return 0;
#endif
    }
    if (end >= 0x400000u) return 0;
    cur = addr;
    for (;;) {
        unsigned int pti = (unsigned int)((cur >> 12) & 0x3FFu);
        uint32_t pte = sawit_page_table_low[pti];
        if (!(pte & 1u) || !(pte & 4u)) return 0;
        if (cur >= end) break;
        cur = (cur & ~0xFFFu) + 0x1000u;
    }
    return 1;
}

/* Nama berkas dari ring 3 harus berada di halaman user dan berhenti dengan NUL. */
static int sawit_user_cstr_ok(uint32_t addr, uint32_t max_len) {
    uint32_t i;
    if (!sawit_user_ptr_ok(addr, 1u)) return 0;
    for (i = 0u; i < max_len; ++i) {
        if (!sawit_user_ptr_ok(addr + i, 1u)) return 0;
        if (!*(const char *)(uintptr_t)(addr + i)) return 1;
    }
    return 0;
}

/* ---------- Kontrol mesin tambahan ---------- */
static inline void sawit_nyalakan_ulang(void) {
    sawit_cli();
    sawit_outb(0x64, 0xFE);
    for (;;) sawit_hlt();
}

/* ---------- Ledger & heap free-list mandiri ---------- */
#define sawit_pajak(value, percent) ((value) -= ((value) * (percent)) / 100)
static int sawit_anggaran = 0;
static inline int sawit_mbg(int amount) {
    if (amount > 0) sawit_anggaran += amount;
    return amount;
}
static inline int sawit_cair(int amount) {
    if (amount <= 0 || amount > sawit_anggaran) return 0;
    sawit_anggaran -= amount;
    return amount;
}

#define SAWIT_KERNEL_HEAP_SIZE 65536u
#define SAWIT_HEAP_MAGIC 0x5A17B10Cu

typedef struct sawit_block_header {
    unsigned int magic;
    unsigned int size;
    unsigned int is_free;
    struct sawit_block_header *next;
} sawit_block_header;

static unsigned char sawit_kernel_heap[SAWIT_KERNEL_HEAP_SIZE];
static sawit_block_header *sawit_heap_free = 0;
static int sawit_heap_ready = 0;

static inline unsigned int sawit_align8(unsigned int value) {
    return (value + 7u) & ~7u;
}

static void sawit_heap_init(void) {
    if (sawit_heap_ready) return;
    sawit_heap_free = (sawit_block_header *)(void *)sawit_kernel_heap;
    sawit_heap_free->magic = SAWIT_HEAP_MAGIC;
    sawit_heap_free->size = SAWIT_KERNEL_HEAP_SIZE - (unsigned int)sizeof(sawit_block_header);
    sawit_heap_free->is_free = 1u;
    sawit_heap_free->next = 0;
    sawit_heap_ready = 1;
}

static void *sawit_beli(unsigned long bytes) {
    unsigned int want;
    sawit_block_header **link;
    sawit_heap_init();
    want = sawit_align8(bytes ? (unsigned int)bytes : 1u);
    link = &sawit_heap_free;
    while (*link) {
        sawit_block_header *b = *link;
        unsigned char *raw;
        if (b->magic != SAWIT_HEAP_MAGIC) sawit_panic("heap corrupt");
        if (b->is_free && b->size >= want) {
            if (b->size >= want + (unsigned int)sizeof(sawit_block_header) + 8u) {
                sawit_block_header *rest = (sawit_block_header *)(void *)
                    ((unsigned char *)b + sizeof(sawit_block_header) + want);
                rest->magic = SAWIT_HEAP_MAGIC;
                rest->size = b->size - want - (unsigned int)sizeof(sawit_block_header);
                rest->is_free = 1u;
                rest->next = b->next;
                b->size = want;
                b->next = rest;
            }
            *link = b->next;
            b->is_free = 0u;
            b->next = 0;
            raw = (unsigned char *)b + sizeof(sawit_block_header);
            return (void *)raw;
        }
        link = &b->next;
    }
    return (void *)0;
}

static void sawit_jual(void *pointer) {
    unsigned char *raw;
    sawit_block_header *b;
    sawit_block_header *prev = 0;
    sawit_block_header **link;
    if (!pointer) return;
    sawit_heap_init();
    raw = (unsigned char *)pointer - sizeof(sawit_block_header);
    b = (sawit_block_header *)(void *)raw;
    if (b->magic != SAWIT_HEAP_MAGIC || b->is_free) return;
    b->is_free = 1u;
    link = &sawit_heap_free;
    while (*link && (unsigned char *)*link < raw) {
        prev = *link;
        link = &(*link)->next;
    }
    b->next = *link;
    *link = b;
    if (b->next &&
        (unsigned char *)b + sizeof(sawit_block_header) + b->size == (unsigned char *)b->next &&
        b->next->is_free) {
        sawit_block_header *next = b->next;
        b->size += (unsigned int)sizeof(sawit_block_header) + next->size;
        b->next = next->next;
    }
    if (prev && prev->is_free &&
        (unsigned char *)prev + sizeof(sawit_block_header) + prev->size == raw) {
        prev->size += (unsigned int)sizeof(sawit_block_header) + b->size;
        prev->next = b->next;
    }
}

static inline unsigned int sawit_blok_ukuran(void *pointer) {
    sawit_block_header *b;
    if (!pointer) return 0u;
    b = (sawit_block_header *)(void *)
        ((unsigned char *)pointer - sizeof(sawit_block_header));
    return (b->magic == SAWIT_HEAP_MAGIC && !b->is_free) ? b->size : 0u;
}

/* ---------- Proses ringan (kernel thread, cooperative) ---------- */
#define SAWIT_PROC_STACK    16384u
#define SAWIT_PROC_FREE     0u
#define SAWIT_PROC_READY    1u
#define SAWIT_PROC_RUNNING  2u
#define SAWIT_PROC_EXITED   3u

typedef void (*sawit_process_entry)(void *);

struct sawit_process {
    unsigned int id;
    unsigned int state;
    uint32_t esp;
    uint32_t stack_top;
    uint32_t user_stack;   /* ESP ring 3 (0 untuk task kernel) */
    uint32_t page_dir_phys;/* CR3 untuk proses ini */
    unsigned int ring;     /* 0 atau 3 */
    sawit_process_entry entry;
    void *arg;
    unsigned int ticks;
};

static struct sawit_process sawit_procs[SAWIT_MAX_PROCESSES];
static unsigned char sawit_proc_stacks[SAWIT_MAX_PROCESSES][SAWIT_PROC_STACK]
    __attribute__((aligned(16)));
static unsigned int sawit_proc_current = 0;
static int sawit_proc_ready = 0;

static void sawit_task_trampoline(void) {
    struct sawit_process *p = &sawit_procs[sawit_proc_current];
    if (p->entry) p->entry(p->arg);
    sawit_process_exit();
}

#if defined(__ELF__) && defined(__i386__)
/* Naked context switch: no compiler prologue/epilogue, so the fake frame
   layout is fully controlled by us. On entry the stack is [ret][old_esp][new_esp];
   after pusha (8 dwords) old_esp is at +36 and new_esp at +40. A task's saved
   esp points at the EDI slot, so `popa; ret` restores registers and jumps to
   sawit_task_trampoline (placed there by sawit_process_create). */
__attribute__((naked)) static void sawit_context_switch(uint32_t *old_esp, uint32_t new_esp, uint32_t new_pd) {
    (void)old_esp;
    (void)new_esp;
    (void)new_pd;
    __asm__ volatile (
        "pusha\n\t"
        "cli\n\t"
        "movl 36(%%esp), %%edx\n\t"
        "movl %%esp, (%%edx)\n\t"
        "movl 40(%%esp), %%edx\n\t"
        "movl 44(%%esp), %%ecx\n\t"
        "movl %%ecx, %%cr3\n\t"      /* ruang alamat proses berikutnya */
        "movl %%edx, %%esp\n\t"
        "movl $0x10, %%eax\n\t"      /* segmen data kernel untuk task ring 0 */
        "movl %%eax, %%ds\n\t"
        "movl %%eax, %%es\n\t"
        "movl %%eax, %%fs\n\t"
        "movl %%eax, %%gs\n\t"
        "popa\n\t"                   /* popa memulihkan EAX, aman dipakai di atas */
        "sti\n\t"
        "ret\n\t"
        : : : "memory");
}

/* Dipanggil dari timer ISR: sama seperti context switch biasa, tetapi tidak
   menyalakan IF sebelum `ret`. IF akan dipulihkan oleh `iret` ISR. */
__attribute__((naked)) static void sawit_context_switch_isr(uint32_t *old_esp, uint32_t new_esp, uint32_t new_pd) {
    (void)old_esp;
    (void)new_esp;
    (void)new_pd;
    __asm__ volatile (
        "pusha\n\t"
        "cli\n\t"
        "movl 36(%%esp), %%edx\n\t"
        "movl %%esp, (%%edx)\n\t"
        "movl 40(%%esp), %%edx\n\t"
        "movl 44(%%esp), %%ecx\n\t"
        "movl %%ecx, %%cr3\n\t"
        "movl %%edx, %%esp\n\t"
        "movl $0x10, %%eax\n\t"
        "movl %%eax, %%ds\n\t"
        "movl %%eax, %%es\n\t"
        "movl %%eax, %%fs\n\t"
        "movl %%eax, %%gs\n\t"
        "popa\n\t"
        "ret\n\t"
        : : : "memory");
}

/* Sama seperti di atas, tapi masuk ke ring 3 lewat iret. Frame di stack task:
   [eax ecx edx ebx dummy-esp ebp esi edi][eip cs eflags esp ss].
   popa memulihkan register, lalu iret mengambil CSPL baru dari frame. */
__attribute__((naked)) static void sawit_context_switch_user(uint32_t *old_esp, uint32_t new_esp, uint32_t new_pd) {
    (void)old_esp;
    (void)new_esp;
    (void)new_pd;
    __asm__ volatile (
        "pusha\n\t"
        "cli\n\t"
        "movl 36(%%esp), %%edx\n\t"
        "movl %%esp, (%%edx)\n\t"
        "movl 40(%%esp), %%edx\n\t"
        "movl 44(%%esp), %%ecx\n\t"
        "movl %%ecx, %%cr3\n\t"
        "movl %%edx, %%esp\n\t"
        "movl $0x23, %%eax\n\t"      /* segmen data user, RPL 3 */
        "movl %%eax, %%ds\n\t"
        "movl %%eax, %%es\n\t"
        "movl %%eax, %%fs\n\t"
        "movl %%eax, %%gs\n\t"
        "popa\n\t"
        "iret\n\t"
        : : : "memory");
}
#else
static void sawit_context_switch(uint32_t *old_esp, uint32_t new_esp, uint32_t new_pd) {
    (void)old_esp; (void)new_esp; (void)new_pd;
}
static void sawit_context_switch_isr(uint32_t *old_esp, uint32_t new_esp, uint32_t new_pd) {
    (void)old_esp; (void)new_esp; (void)new_pd;
}
static void sawit_context_switch_user(uint32_t *old_esp, uint32_t new_esp, uint32_t new_pd) {
    (void)old_esp; (void)new_esp; (void)new_pd;
}
#endif

static void sawit_process_init(void) {
    if (sawit_proc_ready) return;
    sawit_procs[0].id = 1;
    sawit_procs[0].state = SAWIT_PROC_RUNNING;
    sawit_procs[0].entry = 0;
    sawit_procs[0].arg = 0;
    sawit_procs[0].ticks = 0;
    sawit_procs[0].ring = 0u;
    sawit_procs[0].user_stack = 0u;
    sawit_procs[0].page_dir_phys = (uint32_t)(uintptr_t)&sawit_page_dir[0];
    sawit_proc_current = 0;
    sawit_proc_ready = 1;
    sawit_tss.esp0 = 0;
}

static int sawit_process_slot(void) {
    unsigned int i;
    sawit_process_init();
    for (i = 1; i < SAWIT_MAX_PROCESSES; ++i)
        if (sawit_procs[i].state == SAWIT_PROC_FREE ||
            sawit_procs[i].state == SAWIT_PROC_EXITED)
            return (int)i;
    return -1;
}

static int sawit_process_create(sawit_process_entry entry, void *arg) {
    int index;
    uint32_t top;
    uint32_t *sp;
    sawit_process_init();
    index = sawit_process_slot();
    if (index < 0) return -1;
    top = (uint32_t)(uintptr_t)
        (sawit_proc_stacks[index] + SAWIT_PROC_STACK);
    sp = (uint32_t *)(uintptr_t)top;
    sawit_procs[index].id = (unsigned int)index + 1u;
    sawit_procs[index].state = SAWIT_PROC_READY;
    sawit_procs[index].entry = entry;
    sawit_procs[index].arg = arg;
    sawit_procs[index].ticks = 0;
    sawit_procs[index].stack_top = top;
    sawit_procs[index].user_stack = 0u;
    sawit_procs[index].page_dir_phys = (uint32_t)(uintptr_t)&sawit_page_dir[0];
    sawit_procs[index].ring = 0u;
    *--sp = (uint32_t)(uintptr_t)&sawit_task_trampoline;
    *--sp = 0u; /* eax */
    *--sp = 0u; /* ecx */
    *--sp = 0u; /* edx */
    *--sp = 0u; /* ebx */
    *--sp = (uint32_t)(uintptr_t)sp; /* esp saat pusha */
    *--sp = 0u; /* ebp */
    *--sp = 0u; /* esi */
    *--sp = 0u; /* edi */
    sawit_procs[index].esp = (uint32_t)(uintptr_t)sp;
    return (int)sawit_procs[index].id;
}

/* ---------- Userland (ring 3) ----------
 * Payload, pesan, dan stack user sengaja ditempatkan di image kernel dan
 * halamannya dibuka lewat bit U/S. Hanya tiga halaman ini yang bisa diakses
 * ring 3; sisanya tetap supervisor. Payload warisan ini masih memakai page
 * directory kernel. Untuk isolasi per proses, pakai jalur ELF `sawit_exec()`
 * yang menyiapkan page directory sendiri. */

static char sawit_user_message[4096] __attribute__((aligned(4096))) =
    "Halo dari ring 3!\n";
static unsigned char sawit_user_stack[4096] __attribute__((aligned(4096)));

/* EAX = alamat buffer pesan. Tulis via syscall 2, lalu keluar via syscall 3. */
__attribute__((noinline, aligned(4096))) static void sawit_user_payload(void) {
#if defined(__ELF__) && defined(__i386__)
    __asm__ volatile (
        "movl %%eax, %%ecx\n\t"     /* ECX = buffer pesan */
        "movl $18, %%edx\n\t"       /* panjang "Halo dari ring 3!\n" */
        "movl $1, %%ebx\n\t"        /* fd 1 = layar */
        "movl $2, %%eax\n\t"        /* syscall write */
        "int $0x80\n\t"
        "movl $3, %%eax\n\t"        /* syscall exit */
        "int $0x80\n\t"
        "1: hlt\n\t"
        "jmp 1b\n\t"
        : : : "eax", "ebx", "ecx", "edx", "memory");
#endif
}

typedef void (*sawit_user_entry)(void);

static int sawit_user_create(sawit_user_entry entry, void *arg) {
    int index;
    uint32_t top, ustack;
    uint32_t *sp;
    sawit_process_init();
    index = sawit_process_slot();
    if (index < 0) return -1;
    top = (uint32_t)(uintptr_t)
        (sawit_proc_stacks[index] + SAWIT_PROC_STACK);
    sp = (uint32_t *)(uintptr_t)top;
    ustack = ((uint32_t)(uintptr_t)(sawit_user_stack +
              sizeof(sawit_user_stack) - 16u)) & ~0xFu;

    /* Frame iret: SS, ESP, EFLAGS, CS, EIP (didorong terbalik). */
    *--sp = 0x23u;                       /* SS = user data, RPL 3 */
    *--sp = ustack;                      /* ESP user */
    *--sp = 0x202u;                      /* EFLAGS: IF = 1 */
    *--sp = 0x1Bu;                       /* CS = user code, RPL 3 */
    *--sp = (uint32_t)(uintptr_t)entry;  /* EIP */

    /* Frame popa: eax ecx edx ebx (esp) ebp esi edi. */
    *--sp = 0u; /* edi */
    *--sp = 0u; /* esi */
    *--sp = 0u; /* ebp */
    *--sp = 0u; /* esp (diabaikan popa) */
    *--sp = 0u; /* ebx */
    *--sp = 0u; /* edx */
    *--sp = 0u; /* ecx */
    *--sp = (uint32_t)(uintptr_t)arg;    /* eax = arg */

    sawit_procs[index].id = (unsigned int)index + 1u;
    sawit_procs[index].state = SAWIT_PROC_READY;
    sawit_procs[index].entry = 0; /* user masuk lewat frame iret, bukan trampoline */
    sawit_procs[index].arg = arg;
    sawit_procs[index].ticks = 0;
    sawit_procs[index].stack_top = top;
    sawit_procs[index].user_stack = ustack;
    sawit_procs[index].page_dir_phys = (uint32_t)(uintptr_t)&sawit_page_dir[0];
    sawit_procs[index].ring = 3u;
    sawit_procs[index].esp = (uint32_t)(uintptr_t)sp;
    return (int)sawit_procs[index].id;
}

static int sawit_user_spawn(void) {
    uint32_t code = (uint32_t)(uintptr_t)&sawit_user_payload;
    uint32_t data = (uint32_t)(uintptr_t)&sawit_user_message[0];
    uint32_t stack = (uint32_t)(uintptr_t)&sawit_user_stack[0];
    sawit_paging_init();
    sawit_page_allow_user(code);
    sawit_page_allow_user(data);
    sawit_page_allow_user(stack);
    sawit_serial_write("[user] payload ring3 disiapkan\n");
    return sawit_user_create(sawit_user_payload, (void *)(uintptr_t)data);
}

static unsigned int sawit_user_count(void) {
    unsigned int i, n = 0;
    sawit_process_init();
    for (i = 0; i < SAWIT_MAX_PROCESSES; ++i)
        if ((sawit_procs[i].state == SAWIT_PROC_READY ||
             sawit_procs[i].state == SAWIT_PROC_RUNNING) &&
            sawit_procs[i].ring == 3u) ++n;
    return n;
}

static unsigned int sawit_current_ring(void) {
#if defined(__ELF__) && defined(__i386__)
    uint32_t cs;
    __asm__ volatile ("mov %%cs, %0" : "=r"(cs));
    return cs & 3u;
#else
    return 0u;
#endif
}

static void sawit_yield_internal(int from_isr) {
    unsigned int i, next;
    struct sawit_process *old;
    sawit_process_init();
    old = &sawit_procs[sawit_proc_current];
    if (old->state == SAWIT_PROC_RUNNING) old->state = SAWIT_PROC_READY;
    for (i = 1; i <= SAWIT_MAX_PROCESSES; ++i) {
        next = (sawit_proc_current + i) % SAWIT_MAX_PROCESSES;
        if (sawit_procs[next].state == SAWIT_PROC_READY) {
            ++sawit_procs[next].ticks;
            sawit_procs[next].state = SAWIT_PROC_RUNNING;
            sawit_proc_current = next;
            sawit_tss.esp0 = sawit_procs[next].stack_top;
            if (sawit_procs[next].ring == 3u)
                sawit_context_switch_user(&old->esp, sawit_procs[next].esp,
                                          sawit_procs[next].page_dir_phys);
            else if (from_isr)
                sawit_context_switch_isr(&old->esp, sawit_procs[next].esp,
                                         sawit_procs[next].page_dir_phys);
            else
                sawit_context_switch(&old->esp, sawit_procs[next].esp,
                                     sawit_procs[next].page_dir_phys);
            return;
        }
    }
    old->state = SAWIT_PROC_RUNNING;
}
static void sawit_yield(void) { sawit_yield_internal(0); }

static void sawit_process_exit(void) {
    sawit_procs[sawit_proc_current].state = SAWIT_PROC_EXITED;
    sawit_yield();
    for (;;) sawit_hlt();
}

static unsigned int sawit_process_current_id(void) {
    sawit_process_init();
    return sawit_procs[sawit_proc_current].id;
}

static unsigned int sawit_process_count(void) {
    unsigned int i, count = 0;
    sawit_process_init();
    for (i = 0; i < SAWIT_MAX_PROCESSES; ++i)
        if (sawit_procs[i].state == SAWIT_PROC_READY ||
            sawit_procs[i].state == SAWIT_PROC_RUNNING) ++count;
    return count;
}

static int sawit_syscall(unsigned int number, uint32_t a, uint32_t b, uint32_t c) {
    int result = -1;
#if defined(__ELF__) && defined(__i386__)
    __asm__ volatile ("int $0x80"
        : "=a"(result)
        : "a"(number), "b"(a), "c"(b), "d"(c)
        : "memory");
#else
    (void)number; (void)a; (void)b; (void)c;
#endif
    return result;
}

/* ---------- Penyimpanan: block device + filesystem sederhana ---------- */
#define SAWIT_SECTOR_SIZE        512u
#define SAWIT_RAMDISK_SECTORS    64u   /* 32 KB RAM disk */
#define SAWIT_DEV_RAM            0u
#define SAWIT_DEV_ATA            1u

static unsigned char sawit_ramdisk[SAWIT_RAMDISK_SECTORS * SAWIT_SECTOR_SIZE]
    __attribute__((aligned(512)));
static int sawit_ata_ready = 0;
static unsigned int sawit_ata_sectors = 0;

static inline void sawit_copy_bytes(unsigned char *dst, const unsigned char *src,
                                    unsigned int count) {
    while (count--) *dst++ = *src++;
}

/* ATA PIO: primary master, LBA28, polling. IRQ dimatikan (nIEN) supaya tidak
   memicu interupsi tak tertangani. */
static inline void sawit_ata_delay(void) {
    (void)sawit_inb(0x1F7); (void)sawit_inb(0x1F7);
    (void)sawit_inb(0x1F7); (void)sawit_inb(0x1F7);
}
static int sawit_ata_wait_bsy(unsigned int limit) {
    while (limit--) if (!(sawit_inb(0x1F7) & 0x80u)) return 0;
    return -1;
}
static int sawit_ata_wait_drq(unsigned int limit) {
    while (limit--) {
        unsigned char st = sawit_inb(0x1F7);
        if (st & 0x01u) return -1;                 /* ERR */
        if (st & 0x20u) return -1;                 /* DF  */
        if (st & 0x08u) return 0;                  /* DRQ */
        if (st & 0x80u) return -1;                 /* BSY */
    }
    return -1;
}
static int sawit_ata_init(void) {
    unsigned int i, lo = 0u, hi = 0u;
    if (sawit_ata_ready) return 0;
    sawit_outb(0x3F6, 0x02u);                      /* nIEN: matikan IRQ ATA */
    sawit_outb(0x1F6, 0xA0u);                      /* master, CHS mode */
    sawit_ata_delay();
    if (sawit_inb(0x1F7) == 0xFFu) return -1;      /* tidak ada drive */
    if (sawit_ata_wait_bsy(1000000u)) return -1;
    sawit_outb(0x1F7, 0xECu);                      /* IDENTIFY */
    if (sawit_ata_wait_drq(1000000u)) return -1;
    for (i = 0; i < 256u; ++i) {
        uint16_t w = sawit_inw(0x1F0);
        if (i == 60u) lo = w;
        else if (i == 61u) hi = w;
    }
    sawit_ata_sectors = lo | ((unsigned int)hi << 16);
    if (!sawit_ata_sectors) sawit_ata_sectors = 1u;
    sawit_ata_ready = 1;
    return 0;
}
static int sawit_ata_read(unsigned int lba, unsigned char *buf) {
    unsigned int i;
    uint16_t w;
    if (!sawit_ata_ready || !buf) return -1;
    if (sawit_ata_wait_bsy(1000000u)) return -1;
    sawit_outb(0x1F6, (uint8_t)(0xE0u | ((lba >> 24) & 0x0Fu)));
    sawit_outb(0x1F2, 0x01u);
    sawit_outb(0x1F3, (uint8_t)(lba & 0xFFu));
    sawit_outb(0x1F4, (uint8_t)((lba >> 8) & 0xFFu));
    sawit_outb(0x1F5, (uint8_t)((lba >> 16) & 0xFFu));
    sawit_outb(0x1F7, 0x20u);                      /* READ SECTORS */
    sawit_ata_delay();                             /* 400 ns setelah command register */
    if (sawit_ata_wait_drq(1000000u)) return -1;
    for (i = 0; i < SAWIT_SECTOR_SIZE / 2u; ++i) {
        w = sawit_inw(0x1F0);
        buf[i * 2u] = (unsigned char)(w & 0xFFu);
        buf[i * 2u + 1u] = (unsigned char)(w >> 8);
    }
    return 0;
}
static int sawit_ata_write(unsigned int lba, const unsigned char *buf) {
    unsigned int i;
    if (!sawit_ata_ready || !buf) return -1;
    if (sawit_ata_wait_bsy(1000000u)) return -1;
    sawit_outb(0x1F6, (uint8_t)(0xE0u | ((lba >> 24) & 0x0Fu)));
    sawit_outb(0x1F2, 0x01u);
    sawit_outb(0x1F3, (uint8_t)(lba & 0xFFu));
    sawit_outb(0x1F4, (uint8_t)((lba >> 8) & 0xFFu));
    sawit_outb(0x1F5, (uint8_t)((lba >> 16) & 0xFFu));
    sawit_outb(0x1F7, 0x30u);                      /* WRITE SECTORS */
    sawit_ata_delay();                             /* 400 ns setelah command register */
    if (sawit_ata_wait_drq(1000000u)) return -1;
    for (i = 0; i < SAWIT_SECTOR_SIZE / 2u; ++i) {
        uint16_t w = (uint16_t)buf[i * 2u] |
                     ((uint16_t)buf[i * 2u + 1u] << 8);
        sawit_outw(0x1F0, w);
    }
    if (sawit_ata_wait_bsy(1000000u)) return -1;
    return (sawit_inb(0x1F7) & 0x21u) ? -1 : 0;  /* ERR atau DF */
}

/* API block device: 0 = RAM disk, 1 = ATA primary master. */
static int sawit_blk_ok(unsigned int dev) {
    if (dev == SAWIT_DEV_RAM) return 1;
    if (dev == SAWIT_DEV_ATA) { sawit_ata_init(); return sawit_ata_ready; }
    return 0;
}
static unsigned int sawit_blk_sectors(unsigned int dev) {
    if (dev == SAWIT_DEV_RAM) return SAWIT_RAMDISK_SECTORS;
    if (dev == SAWIT_DEV_ATA) { sawit_ata_init(); return sawit_ata_sectors; }
    return 0u;
}
static int sawit_blk_read(unsigned int dev, unsigned int lba, unsigned char *buf) {
    unsigned int i;
    if (!buf) return -1;
    if (dev == SAWIT_DEV_RAM) {
        if (lba >= SAWIT_RAMDISK_SECTORS) return -1;
        sawit_copy_bytes(buf, sawit_ramdisk + lba * SAWIT_SECTOR_SIZE,
                         SAWIT_SECTOR_SIZE);
        return 0;
    }
    if (dev == SAWIT_DEV_ATA) return sawit_ata_read(lba, buf);
    return -1;
}
static int sawit_blk_write(unsigned int dev, unsigned int lba,
                           const unsigned char *buf) {
    unsigned int i;
    if (!buf) return -1;
    if (dev == SAWIT_DEV_RAM) {
        if (lba >= SAWIT_RAMDISK_SECTORS) return -1;
        sawit_copy_bytes(sawit_ramdisk + lba * SAWIT_SECTOR_SIZE, buf,
                         SAWIT_SECTOR_SIZE);
        return 0;
    }
    if (dev == SAWIT_DEV_ATA) return sawit_ata_write(lba, buf);
    return -1;
}

/* SawitFS: superblock sektor 0, bitmap sektor 1, inode sektor 2, data sektor 3+.
   Satu berkas = satu blok 512 byte (cukup untuk demo shell). */
#define SAWIT_FS_MAGIC        0x53465753u  /* "SWFS" */
#define SAWIT_FS_VERSION      1u
#define SAWIT_FS_MAX_FILES    16u
#define SAWIT_FS_NAME_LEN     12u
#define SAWIT_FS_SECTOR_SUPER 0u
#define SAWIT_FS_SECTOR_MAP   1u
#define SAWIT_FS_SECTOR_INODE 2u
#define SAWIT_FS_DATA_START   3u

struct sawit_fs_inode {
    char name[SAWIT_FS_NAME_LEN];
    uint32_t size;
    uint32_t block;
    uint32_t flags;                              /* 0 = kosong, 1 = terpakai */
} __attribute__((packed));

static unsigned char sawit_fs_scratch[SAWIT_SECTOR_SIZE]
    __attribute__((aligned(4)));
static unsigned int sawit_fs_dev = SAWIT_DEV_RAM;
static int sawit_fs_ready = 0;
static unsigned int sawit_fs_blocks = 0u;

/* SawitFS di ATA ditempatkan mulai LBA 2048 (1 MiB) supaya MBR dan track
   pertama tidak tertimpa. RAM disk tetap memakai LBA 0 seperti sebelumnya. */
#define SAWIT_ATA_FS_START 2048u

static unsigned int sawit_fs_lba(unsigned int dev, unsigned int lba) {
    return lba + (dev == SAWIT_DEV_ATA ? SAWIT_ATA_FS_START : 0u);
}
static int sawit_fs_io_read(unsigned int dev, unsigned int lba,
                            unsigned char *buf) {
    return sawit_blk_read(dev, sawit_fs_lba(dev, lba), buf);
}
static int sawit_fs_io_write(unsigned int dev, unsigned int lba,
                             const unsigned char *buf) {
    return sawit_blk_write(dev, sawit_fs_lba(dev, lba), buf);
}

static void sawit_fs_setname(char *dst, const char *src) {
    unsigned int i = 0u;
    if (!dst) return;
    if (!src) { dst[0] = '\0'; return; }
    while (i < SAWIT_FS_NAME_LEN - 1u && src[i]) { dst[i] = src[i]; ++i; }
    dst[i] = '\0';
}
static void sawit_fs_inode_load(unsigned int index, struct sawit_fs_inode *out) {
    unsigned char *raw;
    if (!out) return;
    out->name[0] = '\0'; out->size = 0u; out->block = 0u; out->flags = 0u;
    if (index >= SAWIT_FS_MAX_FILES) return;
    if (sawit_fs_io_read(sawit_fs_dev,SAWIT_FS_SECTOR_INODE, sawit_fs_scratch))
        return;
    raw = sawit_fs_scratch + index * sizeof(struct sawit_fs_inode);
    sawit_copy_bytes((unsigned char *)(void *)out, raw,
                     (unsigned int)sizeof(struct sawit_fs_inode));
}
static void sawit_fs_inode_store(unsigned int index,
                                 const struct sawit_fs_inode *in) {
    unsigned char *raw;
    if (!in || index >= SAWIT_FS_MAX_FILES) return;
    if (sawit_fs_io_read(sawit_fs_dev,SAWIT_FS_SECTOR_INODE, sawit_fs_scratch))
        return;
    raw = sawit_fs_scratch + index * sizeof(struct sawit_fs_inode);
    sawit_copy_bytes(raw, (const unsigned char *)(const void *)in,
                     (unsigned int)sizeof(struct sawit_fs_inode));
    (void)sawit_fs_io_write(sawit_fs_dev, SAWIT_FS_SECTOR_INODE, sawit_fs_scratch);
}
static int sawit_fs_find(const char *name, unsigned int *index,
                         struct sawit_fs_inode *out) {
    unsigned int i;
    struct sawit_fs_inode inode;
    if (!sawit_fs_ready || !name) return -1;
    for (i = 0; i < SAWIT_FS_MAX_FILES; ++i) {
        sawit_fs_inode_load(i, &inode);
        if (inode.flags && sawit_sama_kata(inode.name, name)) {
            if (index) *index = i;
            if (out) *out = inode;
            return (int)i;
        }
    }
    return -1;
}
static int sawit_fs_alloc_block(void) {
    unsigned int bit;
    if (!sawit_fs_ready) return -1;
    if (sawit_fs_io_read(sawit_fs_dev,SAWIT_FS_SECTOR_MAP, sawit_fs_scratch))
        return -1;
    for (bit = 0u; bit < sawit_fs_blocks; ++bit) {
        unsigned char mask = (unsigned char)(1u << (bit & 7u));
        if (!(sawit_fs_scratch[bit >> 3] & mask)) {
            sawit_fs_scratch[bit >> 3] |= mask;
            if (sawit_fs_io_write(sawit_fs_dev, SAWIT_FS_SECTOR_MAP,
                                sawit_fs_scratch))
                return -1;
            return SAWIT_FS_DATA_START + (int)bit;
        }
    }
    return -1;
}
static void sawit_fs_free_block(unsigned int block) {
    unsigned int bit;
    if (!sawit_fs_ready || block < SAWIT_FS_DATA_START) return;
    bit = block - SAWIT_FS_DATA_START;
    if (bit >= sawit_fs_blocks) return;
    if (sawit_fs_io_read(sawit_fs_dev,SAWIT_FS_SECTOR_MAP, sawit_fs_scratch))
        return;
    sawit_fs_scratch[bit >> 3] &= (unsigned char)~(1u << (bit & 7u));
    (void)sawit_fs_io_write(sawit_fs_dev, SAWIT_FS_SECTOR_MAP, sawit_fs_scratch);
}

static int sawit_fs_format(unsigned int dev) {
    unsigned int sectors, blocks, sector, byte;
    if (!sawit_blk_ok(dev)) return -1;
    sectors = sawit_blk_sectors(dev);
    if (dev == SAWIT_DEV_ATA) {
        if (sectors <= SAWIT_ATA_FS_START) return -1;
        sectors -= SAWIT_ATA_FS_START;
    }
    if (sectors <= SAWIT_FS_DATA_START) return -1;
    blocks = sectors - SAWIT_FS_DATA_START;
    if (blocks > (SAWIT_SECTOR_SIZE * 8u)) blocks = SAWIT_SECTOR_SIZE * 8u;
    for (sector = 0u; sector < 3u; ++sector) {
        for (byte = 0u; byte < SAWIT_SECTOR_SIZE; ++byte)
            sawit_fs_scratch[byte] = 0u;
        if (sawit_fs_io_write(dev, sector, sawit_fs_scratch)) return -1;
    }
    for (byte = 0u; byte < SAWIT_SECTOR_SIZE; ++byte) sawit_fs_scratch[byte] = 0u;
    *(uint32_t *)(void *)sawit_fs_scratch = SAWIT_FS_MAGIC;
    *(uint32_t *)(void *)(sawit_fs_scratch + 4) = SAWIT_FS_VERSION;
    *(uint32_t *)(void *)(sawit_fs_scratch + 8) = sectors;
    *(uint32_t *)(void *)(sawit_fs_scratch + 12) = blocks;
    if (sawit_fs_io_write(dev, SAWIT_FS_SECTOR_SUPER, sawit_fs_scratch)) return -1;
    sawit_fs_dev = dev;
    sawit_fs_blocks = blocks;
    sawit_fs_ready = 1;
    return 0;
}
static int sawit_fs_mount(unsigned int dev) {
    uint32_t magic, version, blocks;
    if (!sawit_blk_ok(dev)) return -1;
    if (sawit_fs_io_read(dev, SAWIT_FS_SECTOR_SUPER, sawit_fs_scratch)) return -1;
    magic = *(uint32_t *)(void *)sawit_fs_scratch;
    version = *(uint32_t *)(void *)(sawit_fs_scratch + 4);
    blocks = *(uint32_t *)(void *)(sawit_fs_scratch + 12);
    if (magic != SAWIT_FS_MAGIC || version != SAWIT_FS_VERSION || !blocks)
        return -1;
    sawit_fs_dev = dev;
    sawit_fs_blocks = blocks;
    sawit_fs_ready = 1;
    return 0;
}
static inline int sawit_fs_mounted(void) { return sawit_fs_ready; }
/* ATA dipanggil eksplisit dari shell, tidak pernah otomatis saat boot. */
static inline int sawit_fs_format_ata(void) { return sawit_fs_format(SAWIT_DEV_ATA); }
static inline int sawit_fs_mount_ata(void) { return sawit_fs_mount(SAWIT_DEV_ATA); }
static inline unsigned int sawit_fs_total_blocks(void) { return sawit_fs_blocks; }
static unsigned int sawit_fs_free_blocks(void) {
    unsigned int bit, free = 0u;
    if (!sawit_fs_ready) return 0u;
    if (sawit_fs_io_read(sawit_fs_dev,SAWIT_FS_SECTOR_MAP, sawit_fs_scratch))
        return 0u;
    for (bit = 0u; bit < sawit_fs_blocks; ++bit)
        if (!(sawit_fs_scratch[bit >> 3] & (1u << (bit & 7u)))) ++free;
    return free;
}
static int sawit_fs_create(const char *name) {
    struct sawit_fs_inode inode;
    unsigned int i, block;
    if (!sawit_fs_ready || !name || !name[0]) return -1;
    if (sawit_fs_find(name, 0, 0) >= 0) return -1;
    for (i = 0; i < SAWIT_FS_MAX_FILES; ++i) {
        sawit_fs_inode_load(i, &inode);
        if (!inode.flags) break;
    }
    if (i >= SAWIT_FS_MAX_FILES) return -1;
    block = (unsigned int)sawit_fs_alloc_block();
    if (block < SAWIT_FS_DATA_START) return -1;
    sawit_fs_setname(inode.name, name);
    inode.size = 0u;
    inode.block = block;
    inode.flags = 1u;
    sawit_fs_inode_store(i, &inode);
    for (block = 0u; block < SAWIT_SECTOR_SIZE; ++block)
        sawit_fs_scratch[block] = 0u;
    (void)sawit_fs_io_write(sawit_fs_dev, inode.block, sawit_fs_scratch);
    return (int)i;
}
static int sawit_fs_open(const char *name) { return sawit_fs_find(name, 0, 0); }
static int sawit_fs_read(int fd, unsigned char *buf, unsigned int len) {
    struct sawit_fs_inode inode;
    unsigned int count;
    if (fd < 0 || !buf || !sawit_fs_ready) return -1;
    sawit_fs_inode_load((unsigned int)fd, &inode);
    if (!inode.flags) return -1;
    count = len;
    if (count > inode.size) count = inode.size;
    if (count > SAWIT_SECTOR_SIZE) count = SAWIT_SECTOR_SIZE;
    if (sawit_fs_io_read(sawit_fs_dev,inode.block, sawit_fs_scratch)) return -1;
    sawit_copy_bytes(buf, sawit_fs_scratch, count);
    return (int)count;
}
static int sawit_fs_write(int fd, const unsigned char *buf, unsigned int len) {
    struct sawit_fs_inode inode;
    unsigned int i, count;
    if (fd < 0 || !buf || !sawit_fs_ready) return -1;
    sawit_fs_inode_load((unsigned int)fd, &inode);
    if (!inode.flags) return -1;
    count = len;
    if (count > SAWIT_SECTOR_SIZE) count = SAWIT_SECTOR_SIZE;
    for (i = 0; i < SAWIT_SECTOR_SIZE; ++i) sawit_fs_scratch[i] = 0u;
    sawit_copy_bytes(sawit_fs_scratch, buf, count);
    if (sawit_fs_io_write(sawit_fs_dev, inode.block, sawit_fs_scratch)) return -1;
    inode.size = count;
    sawit_fs_inode_store((unsigned int)fd, &inode);
    return (int)count;
}
static int sawit_fs_remove(const char *name) {
    struct sawit_fs_inode inode;
    unsigned int index;
    if (sawit_fs_find(name, &index, &inode) < 0) return -1;
    sawit_fs_free_block(inode.block);
    inode.name[0] = '\0'; inode.flags = 0u; inode.size = 0u; inode.block = 0u;
    sawit_fs_inode_store(index, &inode);
    return 0;
}
static int sawit_fs_size(const char *name) {
    struct sawit_fs_inode inode;
    if (sawit_fs_find(name, 0, &inode) < 0) return -1;
    return (int)inode.size;
}
static void sawit_fs_list(void) {
    struct sawit_fs_inode inode;
    unsigned int i;
    if (!sawit_fs_ready) return;
    for (i = 0; i < SAWIT_FS_MAX_FILES; ++i) {
        sawit_fs_inode_load(i, &inode);
        if (inode.flags)
            sawit_buzzer("%s  %d byte\n", inode.name, (int)inode.size);
    }
}

/* Layanan syscall filesystem: dipanggil lewat panggilSistem(). */
static inline int sawit_sys_read(int fd, unsigned char *buf, unsigned int len) {
    return (int)sawit_syscall(4u, (uint32_t)(uintptr_t)fd,
                              (uint32_t)(uintptr_t)buf, (uint32_t)(uintptr_t)len);
}
static inline int sawit_sys_write(int fd, const unsigned char *buf, unsigned int len) {
    return (int)sawit_syscall(5u, (uint32_t)(uintptr_t)fd,
                              (uint32_t)(uintptr_t)buf, (uint32_t)(uintptr_t)len);
}
static inline int sawit_sys_open(const char *name) {
    return (int)sawit_syscall(6u, (uint32_t)(uintptr_t)name, 0u, 0u);
}
static inline void sawit_sys_list(void) { (void)sawit_syscall(7u, 0u, 0u, 0u); }
static inline int sawit_sys_exec(const char *name) {
    return (int)sawit_syscall(8u, (uint32_t)(uintptr_t)name, 0u, 0u);
}

/* ---------- ELF32 loader (tahap 4a) ----------
   Program user dimuat pada 0x08048000 dengan page directory sendiri.
   Dua halaman disediakan: halaman 0 untuk ELF/kode, halaman 1 untuk stack. */
#define SAWIT_ELF_PDE       32u  /* 0x08048000 >> 22 */
#define SAWIT_ELF_PTE_CODE  72u  /* (0x08048000 >> 12) & 0x3FF */
#define SAWIT_ELF_PTE_STACK 73u

static uint32_t sawit_ld32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint16_t sawit_ld16(const unsigned char *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static void sawit_st32(unsigned char *p, uint32_t v) {
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}
static void sawit_st16(unsigned char *p, uint16_t v) {
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8);
}

/* ELF contoh: tulis "Halo dari ELF ring 3!" via syscall 2, lalu exit. */
static void sawit_elf_build_sample(unsigned char *b, unsigned int *size) {
    static const unsigned char code[] = {
        0xBB,0x01,0x00,0x00,0x00,             /* mov ebx, 1        */
        0xB9,0x80,0x80,0x04,0x08,             /* mov ecx, 0x08048080 */
        0xBA,0x16,0x00,0x00,0x00,             /* mov edx, 22       */
        0xB8,0x02,0x00,0x00,0x00,             /* mov eax, 2        */
        0xCD,0x80,                            /* int 0x80 write    */
        0xB8,0x03,0x00,0x00,0x00,             /* mov eax, 3        */
        0xCD,0x80,                            /* int 0x80 exit     */
        0xF4,0xEB,0xFD                        /* hlt; jmp          */
    };
    static const char message[] = "Halo dari ELF ring 3!\n";
    unsigned int i;
    for (i = 0u; i < SAWIT_SECTOR_SIZE; ++i) b[i] = 0u;
    b[0] = 0x7Fu; b[1] = 'E'; b[2] = 'L'; b[3] = 'F';
    b[4] = 1u; b[5] = 1u; b[6] = 1u;                 /* ELF32, LSB */
    sawit_st16(b + 16, 2u);                          /* ET_EXEC */
    sawit_st16(b + 18, 3u);                          /* EM_386 */
    sawit_st32(b + 20, 1u);
    sawit_st32(b + 24, SAWIT_ELF_USER_BASE + 84u);   /* e_entry */
    sawit_st32(b + 28, 52u);                         /* e_phoff */
    sawit_st16(b + 40, 52u);                         /* e_ehsize */
    sawit_st16(b + 42, 32u);                         /* e_phentsize */
    sawit_st16(b + 44, 1u);                          /* e_phnum */
    sawit_st32(b + 52, 1u);                          /* PT_LOAD */
    sawit_st32(b + 56, 0u);                          /* p_offset */
    sawit_st32(b + 60, SAWIT_ELF_USER_BASE);         /* p_vaddr */
    sawit_st32(b + 64, SAWIT_ELF_USER_BASE);         /* p_paddr */
    sawit_st32(b + 68, 150u);                        /* p_filesz */
    sawit_st32(b + 72, 0x2000u);                     /* p_memsz */
    sawit_st32(b + 76, 5u);                          /* PF_R | PF_X */
    sawit_st32(b + 80, 0x1000u);                     /* p_align */
    for (i = 0u; i < sizeof(code); ++i) b[84u + i] = code[i];
    for (i = 0u; message[i]; ++i) b[128u + i] = (unsigned char)message[i];
    *size = 128u + i;
}

static int sawit_fs_install_sample(void) {
    unsigned char buf[SAWIT_SECTOR_SIZE];
    unsigned int size;
    int fd, written;
    if (!sawit_fs_ready) {
        sawit_serial_write("[elf] SawitFS belum terpasang\n");
        return -1;
    }
    (void)sawit_fs_remove("HELLO");
    sawit_elf_build_sample(buf, &size);
    fd = sawit_fs_create("HELLO");
    if (fd < 0) {
        sawit_serial_write("[elf] gagal membuat inode HELLO\n");
        return -1;
    }
    written = sawit_fs_write(fd, buf, size);
    if (written != (int)size) {
        sawit_serial_write("[elf] gagal menulis HELLO\n");
        return -1;
    }
    sawit_serial_write("[elf] HELLO terpasang\n");
    return 0;
}

static int sawit_exec(const char *name) {
    unsigned char buf[SAWIT_SECTOR_SIZE];
    int fd, n, index, found = 0;
    uint32_t entry, phoff, filesz, vaddr, offset;
    uint16_t type, machine, phentsize, phnum;
    unsigned int i, j;
    uint32_t top, ustack;
    uint32_t *sp;

    if (!name || !sawit_fs_ready || !sawit_paging_ok()) return -1;
    fd = sawit_fs_open(name);
    if (fd < 0) return -1;
    n = sawit_fs_read(fd, buf, sizeof(buf));
    if (n < 84) return -1;
    if (buf[0] != 0x7Fu || buf[1] != 'E' || buf[2] != 'L' || buf[3] != 'F')
        return -1;
    if (buf[4] != 1u || buf[5] != 1u) return -1;      /* ELF32 LSB only */
    type = sawit_ld16(buf + 16);
    machine = sawit_ld16(buf + 18);
    if (type != 2u || machine != 3u) return -1;       /* ET_EXEC, i386 */
    entry = sawit_ld32(buf + 24);
    phoff = sawit_ld32(buf + 28);
    phentsize = sawit_ld16(buf + 42);
    phnum = sawit_ld16(buf + 44);
    if (!phnum || phentsize < 32u || phoff + phnum * phentsize > (uint32_t)n)
        return -1;
    index = sawit_process_slot();
    if (index < 0) return -1;

    for (i = 0u; i < 4096u; ++i) {
        sawit_proc_user_pages[index][0][i] = 0u;
        sawit_proc_user_pages[index][1][i] = 0u;
    }
    for (i = 0u; i < phnum; ++i) {
        const unsigned char *ph = buf + phoff + i * phentsize;
        if (sawit_ld32(ph) != 1u) continue;           /* PT_LOAD */
        offset = sawit_ld32(ph + 4);
        vaddr = sawit_ld32(ph + 8);
        filesz = sawit_ld32(ph + 16);
        if (vaddr != SAWIT_ELF_USER_BASE || filesz > 4096u ||
            offset + filesz > (uint32_t)n) continue;
        for (j = 0u; j < filesz; ++j)
            sawit_proc_user_pages[index][0][j] = buf[offset + j];
        found = 1;
        break;
    }
    if (!found) return -1;

    for (i = 0u; i < 1024u; ++i) sawit_proc_pt[index][i] = 0u;
    sawit_proc_pt[index][SAWIT_ELF_PTE_CODE] =
        (uint32_t)(uintptr_t)&sawit_proc_user_pages[index][0][0] | 7u;
    sawit_proc_pt[index][SAWIT_ELF_PTE_STACK] =
        (uint32_t)(uintptr_t)&sawit_proc_user_pages[index][1][0] | 7u;
    sawit_proc_pd[index][SAWIT_ELF_PDE] =
        (uint32_t)(uintptr_t)&sawit_proc_pt[index][0] | 7u;

    top = (uint32_t)(uintptr_t)
        (sawit_proc_stacks[index] + SAWIT_PROC_STACK);
    sp = (uint32_t *)(uintptr_t)top;
    ustack = SAWIT_ELF_USER_BASE + 0x2000u - 16u;
    *--sp = 0x23u;                       /* SS user RPL3 */
    *--sp = ustack;                      /* ESP user */
    *--sp = 0x202u;                      /* EFLAGS IF=1 */
    *--sp = 0x1Bu;                       /* CS user RPL3 */
    *--sp = entry;                       /* EIP dari ELF */
    *--sp = 0u; *--sp = 0u; *--sp = 0u;  /* edi esi ebp */
    *--sp = 0u;                          /* esp dummy */
    *--sp = 0u; *--sp = 0u; *--sp = 0u;  /* ebx edx ecx */
    *--sp = 0u;                          /* eax */

    sawit_procs[index].id = (unsigned int)index + 1u;
    sawit_procs[index].state = SAWIT_PROC_READY;
    sawit_procs[index].entry = 0;
    sawit_procs[index].arg = 0;
    sawit_procs[index].ticks = 0;
    sawit_procs[index].stack_top = top;
    sawit_procs[index].user_stack = ustack;
    sawit_procs[index].page_dir_phys =
        (uint32_t)(uintptr_t)&sawit_proc_pd[index][0];
    sawit_procs[index].ring = 3u;
    sawit_procs[index].esp = (uint32_t)(uintptr_t)sp;
    sawit_serial_write("[exec] ELF dimuat ke ruang alamat sendiri\n");
    return (int)sawit_procs[index].id;
}

/* rampas(): transfer pointer antar variabel, sumber dikosongkan. */
static inline void sawit_rampas(void **dst, void **src) {
    if (!dst || !src || dst == src) return;
    void *pointer = *src;
    *dst = pointer;
    *src = NULL;
}

#define sawit_nyawit(function) ((function)())

/* g++ menyisipkan panggilan __main() untuk constructor global. Tanpa CRT,
 * simbol itu harus disediakan sendiri supaya tautan -nostdlib berhasil. */
#if defined(__cplusplus)
extern "C" void __main(void) { }
#endif

#endif /* SAWIT_KERNEL_H */
