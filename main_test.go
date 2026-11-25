package main

import (
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

func mustContain(t *testing.T, out string, wants ...string) {
	t.Helper()
	for _, want := range wants {
		if !strings.Contains(out, want) {
			t.Errorf("output missing %q\ngot:\n%s", want, out)
		}
	}
}

func mustNotContain(t *testing.T, out string, bads ...string) {
	t.Helper()
	for _, bad := range bads {
		if strings.Contains(out, bad) {
			t.Errorf("output should not contain %q\ngot:\n%s", bad, out)
		}
	}
}

func functionBody(src, signature string) string {
	start := strings.Index(src, signature)
	if start < 0 {
		return ""
	}
	brace := strings.Index(src[start:], "{")
	if brace < 0 {
		return ""
	}
	start += brace
	depth := 0
	for i := start; i < len(src); i++ {
		switch src[i] {
		case '{':
			depth++
		case '}':
			depth--
			if depth == 0 {
				return src[start : i+1]
			}
		}
	}
	return src[start:]
}

func cFunctionByPrefix(src, prefix string) string {
	start := strings.Index(src, prefix)
	if start < 0 {
		return ""
	}
	end := strings.Index(src[start:], "\n}")
	if end < 0 {
		return src[start:]
	}
	return src[start : start+end+2]
}

func sliceBetween(src, startMarker, endMarker string) string {
	start := strings.Index(src, startMarker)
	if start < 0 {
		return ""
	}
	start += len(startMarker)
	end := strings.Index(src[start:], endMarker)
	if end < 0 {
		return src[start:]
	}
	return src[start : start+end]
}

func TestKeywordAndFunctionMapping(t *testing.T) {
	out := transpile("tandan panenUtama() { hutan x; buzzer(\"hi\"); setor 0; }")
	mustContain(t, out, "int main()", "void x;", "sawit_buzzer(", "return 0;")
}

func TestDoWhileMapping(t *testing.T) {
	out := transpile("pidato { setor 0; } janji (sesuai);")
	mustContain(t, out, "do {", "} while (true);")
}

func TestCommentsAndStringsPreserved(t *testing.T) {
	src := "// tandan panenUtama buzzer\n" +
		"tandan panenUtama() {\n" +
		"    buzzer(\"tandan panenUtama buzzer\\n\");\n" +
		"    setor 0;\n}\n"
	out := transpile(src)
	mustContain(t, out,
		"// tandan panenUtama buzzer",
		"\"tandan panenUtama buzzer\\n\"",
		"int main()",
	)
}

func TestIdentifiersNotSplit(t *testing.T) {
	out := transpile("tandan tandananku = 1;")
	mustContain(t, out, "int tandananku")
}

func TestConstructorKeywordsRemoved(t *testing.T) {
	out := transpile("tanam() { tebang(); }")
	mustNotContain(t, out, "constructor", "destructor")
}

func TestAllocatorMappedToRuntime(t *testing.T) {
	out := transpile("hutan *p = beli(8); jual(p);")
	mustContain(t, out, "sawit_beli(8)", "sawit_jual(p)")
	mustNotContain(t, out, "malloc", "free(")
}

func TestUnterminatedStringDoesNotPanic(t *testing.T) {
	defer func() {
		if r := recover(); r != nil {
			t.Fatalf("transpile panicked on unterminated string: %v", r)
		}
	}()
	_ = transpile("buzzer(\"abc\\")
}

func TestUnterminatedCommentDoesNotPanic(t *testing.T) {
	defer func() {
		if r := recover(); r != nil {
			t.Fatalf("transpile panicked on unterminated comment: %v", r)
		}
	}()
	_ = transpile("/* unclosed")
}

func TestTranspileAlwaysIncludesRuntime(t *testing.T) {
	out := transpile("")
	mustContain(t, out, `#include "sawit_runtime.h"`)
}

func TestSystemVocabularyMapping(t *testing.T) {
	out := transpile(`
    keping8 a; keping16 b; keping32 c; keping64 d; alamat p;
    menguap keping16 *reg; tetap int k; statis int s; luar int e;
    segera int f(); takTanda n; kosong; seberapa(n); rumpun R { A };
    serikat U { int x; }; sebutan int Angka;
    sadap("%d", &n); sadapBaris(buf, 8); sadapKarakter(); sadapSisa();
    tutupTelinga(); bukaTelinga(); samaKata(a, b); panjangKata(a);
    terjemahAngka(a); salinKata(a, b);
    semprot(p, 1); hisap(p); kunciInterupsi(); bukaInterupsi();
    hentiMesin(); tulisLayar(a);
    pasangMesin(100); tulisSerial(a); tunda(1); bacaTick(); gentar(a);
    infoMultiboot(); infoRAM(); infoPetaMemori(&p, &n);
    nyalakanUlang(); sadapScancode(); ukuranBlok(p); tulisWarna(7, a);
    pasangHalaman(); halamanAktif(); frameTotal(); frameBebas();
    mintaFrame(); kembalikanFrame(p); prosesBaru(f, p); prosesYield();
    prosesKeluar(); prosesId(); prosesJumlah(); panggilSistem(0, 1, 2, 3);
    pasangCakram(); adaCakram(cakramRAM); sektorCakram(cakramRAM);
    bacaSektor(cakramRAM, 0, p); tulisSektor(cakramRAM, 0, p);
    formatCakram(cakramRAM); pasangBerkas(cakramRAM); terpasangBerkas();
    blokTotal(); blokBebas(); buatBerkas(a); bukaBerkas(a);
    bacaBerkas(0, p, 16); tulisBerkas(0, p, 16); hapusBerkas(a);
    ukuranBerkas(a); daftarBerkas();     layananBaca(0, p, 8);
    layananTulis(0, p, 8); layananBuka(a); layananDaftar();
    formatCakramATA(); pasangBerkasATA(); pasangContohELF();
    jalankanBerkas(a); layananJalankan(a);
    prosesUserBaru(); prosesUserJumlah(); prosesRing();
    grafisAktif(); grafisInfo(); sumberFramebuffer(); cobaVbe();
    infoFramebuffer(a, 8);
    lebarLayar(); tinggiLayar();
    kedalamanLayar(); warna(1, 2, 3);
    tapisLayar(0); lukisKotak(0, 0, 1, 1, 0); lukisTeks(0, 0, a, 0);
    susunTeks(a, 8, a); pasangTetikus(); tetikusX(); tetikusY();
    diagPapanKetik(); diagMouse(); diagMouseId();
    aturSensitivitasMouse("1/2"); idleMouse();
    tetikusTombol(); aktifkanPreemptif(); matikanPreemptif(); preemptifAktif();
    jendelaBaru(a, 0, 0, 1, 1, 0); jendelaPindah(0, 1, 1);
    jendelaLukis(); mulaiDesktop(); mulaiDesktopTeks(); lukisDesktopTeks();
    pindahKursorTeks(1, -1); pindahMenuTeks(-1);
    hentikanDesktop(); aktifkanKonsolFramebuffer(); saringTetikus();
`)
	mustContain(t, out,
		"uint8_t a;", "uint16_t b;", "uint32_t c;", "uint64_t d;",
		"uintptr_t p;", "volatile uint16_t *reg;", "const int k;",
		"static int s;", "extern int e;", "inline int f();",
		"unsigned n;", "NULL;", "sizeof(n);", "enum R { A };",
		"union U { int x; };", "typedef int Angka;",
		"sawit_sadap(", "sawit_sadap_baris(", "sawit_sadap_karakter()",
		"sawit_sadap_sisa()", "sawit_tutup_telinga()", "sawit_buka_telinga()",
		"sawit_keyboard_debug_dump_screen()", "sawit_mouse_debug_dump_screen()",
		"sawit_mouse_id_probe_screen()",
		`sawit_mouse_set_sensitivity("1/2")`, "sawit_mouse_idle_mark_screen()",
		"sawit_sama_kata(", "sawit_panjang_kata(", "sawit_terjemah_angka(",
		"sawit_salin_kata(", "sawit_outb(p, 1)", "sawit_inb(p)",
		"sawit_cli()", "sawit_sti()", "sawit_hlt()", "sawit_tulis_layar(a)",
		"sawit_pasang_mesin(100)", "sawit_serial_write(a)", "sawit_tunda(1)",
		"sawit_tick()", "sawit_panic(a)", "sawit_mb_ok()", "sawit_mb_ram_kb()",
		"sawit_mb_largest_usable(&p, &n)", "sawit_nyalakan_ulang()",
		"sawit_sadap_scancode()", "sawit_blok_ukuran(p)", "sawit_tulis_warna(7, a)",
		"sawit_paging_init()", "sawit_paging_ok()", "sawit_pmm_total()",
		"sawit_pmm_free()", "sawit_pmm_alloc_frame()", "sawit_pmm_free_frame(p)",
		"sawit_process_create(f, p)", "sawit_yield()", "sawit_process_exit()",
		"sawit_process_current_id()", "sawit_process_count()", "sawit_syscall(0, 1, 2, 3)",
		"sawit_ata_init()", "sawit_blk_ok(SAWIT_DEV_RAM)",
		"sawit_blk_sectors(SAWIT_DEV_RAM)",
		"sawit_blk_read(SAWIT_DEV_RAM, 0, p)", "sawit_blk_write(SAWIT_DEV_RAM, 0, p)",
		"sawit_fs_format(SAWIT_DEV_RAM)", "sawit_fs_mount(SAWIT_DEV_RAM)",
		"sawit_fs_mounted()", "sawit_fs_total_blocks()", "sawit_fs_free_blocks()",
		"sawit_fs_create(a)", "sawit_fs_open(a)", "sawit_fs_read(0, p, 16)",
		"sawit_fs_write(0, p, 16)", "sawit_fs_remove(a)", "sawit_fs_size(a)",
		"sawit_fs_list()", "sawit_sys_read(0, p, 8)", "sawit_sys_write(0, p, 8)",
		"sawit_sys_open(a)", "sawit_sys_list()",
		"sawit_fs_format_ata()", "sawit_fs_mount_ata()",
		"sawit_fs_install_sample()", "sawit_exec(a)", "sawit_sys_exec(a)",
		"sawit_user_spawn()", "sawit_user_count()", "sawit_current_ring()",
		"sawit_fb_ok()", "sawit_fb_status_get()", "sawit_fb_source_get()", "sawit_vbe_start()",
		"sawit_fb_get_width()", "sawit_fb_get_height()",
		"sawit_fb_get_bpp()", "sawit_fb_dump(a, 8)",
		"sawit_rgb(1, 2, 3)", "sawit_fb_clear(0)",
		"sawit_fb_rect(0, 0, 1, 1, 0)", "sawit_fb_text(0, 0, a, 0)",
		"sawit_sedia_teks(a, 8, a)", "sawit_mouse_init()",
		"sawit_mouse_x_get()", "sawit_mouse_y_get()", "sawit_mouse_buttons_get()",
		"sawit_preempt_start()", "sawit_preempt_stop()", "sawit_preempt_active()",
		"sawit_wm_add(a, 0, 0, 1, 1, 0)", "sawit_wm_move(0, 1, 1)",
		"sawit_wm_draw()", "sawit_wm_start()",
		"sawit_tdesktop_start()", "sawit_tdesktop_draw()",
		"sawit_tdesktop_move(1, -1)", "sawit_tdesktop_select(-1)",
		"sawit_wm_stop()", "sawit_fb_console_enable()", "sawit_mouse_poll()",
	)
}

func TestRampasMappingAndAlias(t *testing.T) {
	out := transpile("rampas(&q, &p); sita(&q, &p);")
	mustContain(t, out, "sawit_rampas(&q, &p);", "sawit_rampas(&q, &p);")
	if strings.Count(out, "sawit_rampas(") != 2 {
		t.Errorf("rampas dan sita harus sama-sama masuk sawit_rampas, got:\n%s", out)
	}
}

func TestBootAssetsEmbedded(t *testing.T) {
	if !strings.Contains(string(bootStart), "0xE85250D6") || !strings.Contains(string(bootStart), "_start:") {
		t.Errorf("boot/start.S tidak ter-embed dengan benar")
	}
	if !strings.Contains(string(bootLinker), "ENTRY(_start)") || !strings.Contains(string(bootLinker), "1M") {
		t.Errorf("boot/linker.ld tidak ter-embed dengan benar")
	}
	if !strings.Contains(string(bootStart), "sawit_mb_magic") || !strings.Contains(string(bootStart), "sawit_mb_info") {
		t.Errorf("start.S belum menyimpan informasi Multiboot")
	}
	for _, symbol := range []string{"sawit_pasang_mesin", "sawit_mb_largest_usable", "sawit_sadap_baris", "sawit_blok_ukuran", "sawit_paging_init", "sawit_process_create", "sawit_context_switch", "sawit_syscall", "sawit_ata_init", "sawit_fs_format", "sawit_fs_mount", "sawit_fs_format_ata", "sawit_fs_mount_ata", "sawit_fs_read", "sawit_fs_write", "sawit_fs_install_sample", "sawit_exec", "sawit_elf_build_sample", "sawit_proc_pd", "sawit_ramdisk", "sawit_fb_init", "sawit_fb_pt", "sawit_mouse_init", "sawit_wm_start", "sawit_context_switch_isr"} {
		if !strings.Contains(string(kernelHeader), symbol) {
			t.Errorf("runtime kernel kehilangan %s", symbol)
		}
	}
}

func TestSyscallStubFrame(t *testing.T) {
	h := string(kernelHeader)
	for _, pattern := range []string{
		"sawit_syscall_dispatch",
		"__attribute__((naked)) static void sawit_isr_syscall(void)",
		"pushl $128",
		"pusha",
		"call sawit_syscall_dispatch",
		"iret",
	} {
		if !strings.Contains(h, pattern) {
			t.Errorf("stub syscall kehilangan %q", pattern)
		}
	}
	// Regresi: atribut interrupt GCC hanya menaruh EIP, bukan frame lengkap.
	// Fallback COFF (compile-check Windows) boleh memakainya, tapi hanya jika
	// berada di balik penanda #else yang jelas.
	buggy := "__attribute__((interrupt)) sawit_isr_syscall(void *raw)"
	if idx := strings.Index(h, buggy); idx >= 0 && !strings.Contains(h[:idx], "Compile-check Windows (COFF)") {
		t.Errorf("handler syscall interrupt tidak berada di fallback COFF")
	}
}

func TestUserlandPrimitives(t *testing.T) {
	h := string(kernelHeader)
	for _, pattern := range []string{
		"sawit_idt_set_user", "0xEE",
		"__attribute__((naked)) static void sawit_context_switch_user",
		"0x23u", "0x1Bu", "0x202u",
		"sawit_page_allow_user", "|= 4u", "invlpg",
		"sawit_page_dir[0] = (uint32_t)(uintptr_t)&sawit_page_table_low | 7u",
		"movl $0x23, %%eax", "movl $0x10, %%eax",
		"sawit_user_ptr_ok", "sawit_user_spawn",
		"sawit_user_payload", "int $0x80",
		"sawit_user_count", "sawit_current_ring",
	} {
		if !strings.Contains(h, pattern) {
			t.Errorf("runtime userland kehilangan %q", pattern)
		}
	}
}

func TestPhase4aPrimitives(t *testing.T) {
	h := string(kernelHeader)
	for _, pattern := range []string{
		"#define SAWIT_ATA_FS_START 2048u",
		"static inline int sawit_fs_format_ata(void)",
		"static inline int sawit_fs_mount_ata(void)",
		"static int sawit_fs_install_sample(void)",
		"static uint32_t sawit_proc_pd[SAWIT_MAX_PROCESSES][1024]",
		"static unsigned char sawit_proc_user_pages[SAWIT_MAX_PROCESSES][2][4096]",
		"movl %%ecx, %%cr3",
		"case 8: /* exec(name) */",
		"static inline int sawit_sys_exec(const char *name)",
		"static int sawit_exec(const char *name)",
		"static void sawit_elf_build_sample(unsigned char *b, unsigned int *size)",
		"sawit_st32(b + 24, SAWIT_ELF_USER_BASE + 84u)",
		"sawit_st32(b + 28, 52u)",
		"sawit_st16(b + 42, 32u)",
		"sawit_st16(b + 44, 1u)",
		"#define SAWIT_ELF_USER_BASE 0x08048000u",
		"written != (int)size",
		"400 ns setelah command register",
		"sawit_sys_from_user",
		"sawit_user_cstr_ok",
	} {
		if !strings.Contains(h, pattern) {
			t.Errorf("runtime 4a kehilangan %q", pattern)
		}
	}
}

func TestDesktopPrimitives(t *testing.T) {
	h := string(kernelHeader)
	for _, pattern := range []string{
		"#define SAWIT_MB2_MAGIC     0x36D76289u",
		"#define SAWIT_MB2_TAG_FRAMEBUF  8u",
		"static uint32_t sawit_fb_pt[2][1024]",
		"static void sawit_fb_init(void)",
		"static inline int sawit_fb_ok(void)",
		"static inline int sawit_fb_status_get(void)",
		"static inline unsigned int sawit_fb_get_bpp(void)",
		"static void sawit_fb_dump(char *dst, unsigned int size)",
		"a=%x.%x",
		"static void sawit_vbe_init(void)",
		"static int sawit_vbe_start(void)",
		"static int sawit_vbe_try(uint16_t mode)",
		"sawit_low32(0x6018u", "sawit_vbe_call();",
		"static struct sawit_gdt_entry sawit_gdt[9]",
		"if (sawit_mb_ok()) total += sawit_mb_ram_kb() / 4u",
		"tag framebuffer tidak ada; cek menu GRUB Desktop",
		"static inline unsigned int sawit_rgb(",
		"static void sawit_fb_rect(",
		"static void sawit_fb_text(",
		"static const char *const sawit_font_glyphs[]",
		"static int sawit_fb_console_putc(unsigned char c)",
		"static void sawit_fb_cursor_show(void)",
		"static void sawit_fb_cursor_move(void)",
		"static void sawit_fb_console_enable(void)",
		"static void sawit_wm_stop(void)",
		"static void sawit_mouse_poll(void)",
		"sawit_mouse_pending", "sawit_mouse_ready",
		"SAWIT_INPUT_QUEUE", "struct sawit_input_event",
		"sawit_keyboard_push(sawit_inb(0x60))",
		"sawit_input_push(SAWIT_INPUT_MOUSE",
		"static void sawit_input_poll(void)",
		"static void sawit_mouse_apply(",
		"/* space: tidak ada piksel yang digambar */",
		"sawit_fb_con_buf", "sawit_fb_console_disable();",
		"sawit_term_putc(c);",
		"sawit_term_putc_attr(attr, (unsigned char)*text++)",
		"sawit_term_clear();",
		"static int sawit_term_backend_vbe(void)",
		"#define SAWIT_TERM_BACKEND_EGA 0",
		"static int sawit_mouse_init(void)",
		"sawit_isr_mouse(void *frame)",
		"sawit_idt_set(44",
		"sawit_outb(0xA1, 0xEF)",
		"static volatile int sawit_preempt_enabled",
		"#define SAWIT_PREEMPT_INTERVAL 5u",
		"sawit_yield_internal(1)",
		"__attribute__((naked)) static void sawit_context_switch_isr",
		"static int sawit_wm_start(void)",
		"static void sawit_wm_draw(void)",
		"static inline int sawit_kbc_key_pending(void)",
		"static inline int sawit_kbc_mouse_pending(void)",
		"return -1;  /* jangan pernah membaca 0x60 langsung dari sini */",
		"static int sawit_tdesktop_start(void)",
		"static void sawit_tdesktop_draw(void)",
		"static void sawit_tdesktop_move(int dx, int dy)",
		"static void sawit_tdesktop_select(int dir)",
		"sawit_tdesk_shadow", "sawit_tdesk_sel",
		"#if defined(SAWIT_ENABLE_VBE)",
		"sawit_wm_mouse_event",
	} {
		if !strings.Contains(h, pattern) {
			t.Errorf("runtime 4b kehilangan %q", pattern)
		}
	}
	asm := string(bootStart)
	for _, pattern := range []string{
		"sawit_vbe_call:", "sawit_vbe_rm_entry:", "sawit_vbe_resume:",
		"sawit_vbe_blob_start:", ".global sawit_vbe_rm_entry",
		".global sawit_vbe_blob_end", "ljmpl *0x6018",
		"andl $0x7FFFFFFF, %eax",
		"0x4F01", "0x4F02", "$0x4000",
	} {
		if !strings.Contains(asm, pattern) {
			t.Errorf("start.S 4c kehilangan %q", pattern)
		}
	}
}

func TestFreestandingPreamble(t *testing.T) {
	if got := transpileMode("", true); !strings.HasPrefix(got, "#define SAWIT_FREESTANDING\n") {
		t.Errorf("freestanding output harus diawali define, got:\n%s", got)
	}
	if got := transpile(""); strings.Contains(got, "SAWIT_FREESTANDING") {
		t.Errorf("mode hosted tidak boleh menyisipkan define freestanding:\n%s", got)
	}
}

func TestTerminalBackendD1Guards(t *testing.T) {
	h := string(kernelHeader)
	mustContain(t, h,
		"if (sawit_term_backend_vbe() && sawit_fb_console_putc(c)) {",
		"sawit_vga_putc_attr(attr, c);",
	)

	attrBody := functionBody(h, "static void sawit_term_putc_attr(unsigned char attr, unsigned char c) {")
	mustContain(t, attrBody, "sawit_fb_console_putc(c)", "sawit_vga_putc_attr(attr, c)")
	mustNotContain(t, attrBody, "sawit_kernel_putc(", "sawit_term_putc(")

	fbBody := functionBody(h, "static int sawit_fb_console_putc(unsigned char c) {")
	mustNotContain(t, fbBody, "sawit_kernel_putc(", "sawit_term_putc(",
		"sawit_tulis_layar(", "sawit_tulis_warna(")

	clearBody := functionBody(h, "static void sawit_term_clear(void) {")
	mustContain(t, clearBody, "sawit_vga_cursor_update();")
	mustNotContain(t, clearBody, "sawit_fb_con_disabled =", "sawit_fb_ready =")

	selectorBody := functionBody(h, "static int sawit_term_backend_vbe(void) {")
	mustNotContain(t, selectorBody, "sawit_fb_con_ready")
}

func TestInputLifecycleD2Guards(t *testing.T) {
	h := string(kernelHeader)
	mustContain(t, h,
		"static inline void sawit_keyboard_debug_dump_screen(void) {",
		"sawit_kbd_irq_count", "sawit_kbd_trace",
		"sawit_kbd_char_drop_count", "sawit_kbd_scancode_consume_count",
		"chardrop=%u", "scdone=%u",
		"cfg=%x", "kben=%u", "auxen=%u", "snap=%u",
		"sawit_kbd_cfg_snapshot = cfg;",
		"sawit_kbd_cfg_snapshot_ready = 1u;",
	)
	scBody := functionBody(h, "static inline int sawit_sadap_scancode(void) {")
	kbBody := functionBody(h, "static inline int sawit_sadap_karakter(void) {")
	mustNotContain(t, scBody, "sawit_keyboard_debug_flush()")
	mustNotContain(t, kbBody, "sawit_keyboard_debug_flush()")
	mustNotContain(t, h, "sawit_kbc_read_config")
	mustNotContain(t, h, "sawit_outb(0x60, (uint8_t)(cfg | 3u))")
	dumpBody := functionBody(h, "static inline void sawit_keyboard_debug_dump_screen(void) {")
	mustNotContain(t, dumpBody, "sawit_inb(", "sawit_outb(")
}

func TestPeriodicKeyboardMonitorD231(t *testing.T) {
	h := string(kernelHeader)
	mustContain(t, h,
		"static void sawit_kbd_monitor_poll(void) {",
		"#define SAWIT_KBD_MON_INTERVAL 200u",
		"#define SAWIT_KBD_MON_DURATION 1000u",
	)
	mouseBody := functionBody(h, "static void sawit_mouse_poll(void) {")
	mustContain(t, mouseBody, "sawit_kbd_monitor_poll();")
	pollBody := functionBody(h, "static void sawit_kbd_monitor_poll(void) {")
	mustContain(t, pollBody,
		"[KBD] irq=%d by=%d sc=%d ch=%d cd=%d sd=%d")
	mustNotContain(t, pollBody, "%u")
	mustNotContain(t, pollBody, "sawit_inb(", "sawit_outb(",
		"sawit_serial_", "sawit_fb_clear", "sawit_sadap_")
	paintBody := functionBody(h, "static void sawit_kbd_monitor_paint(int clear) {")
	mustNotContain(t, paintBody, "sawit_inb(", "sawit_outb(",
		"sawit_serial_", "sawit_fb_clear")
}

func TestCommandCoreCharacterizationD30(t *testing.T) {
	raw, err := os.ReadFile("examples/wowokos-kernel/src/main.sawitpp")
	if err != nil {
		t.Fatalf("baca demo source: %v", err)
	}
	src := string(raw)

	commands := []string{
		"help", "ver", "uptime", "mem", "clear", "delay", "sc", "mouseinfo", "mouseid",
		"mousesens", "mouseidle",
		"ps", "spawn", "user", "yield", "sys", "reboot", "halt",
		"disk", "sysread", "ataformat", "atamount", "fbinfo", "desktop",
		"cusb", "ls", "df", "cat", "touch", "write", "rm", "fssys",
		"elfinstall", "exec",
	}
	for _, name := range commands {
		mustContain(t, src, `samaKata(kata, "`+name+`")`)
	}

	helpBody := sliceBetween(src,
		`kalauPanen (samaKata(kata, "help")) {`, `setor 1;`)
	mustContain(t, helpBody,
		`"help  ver  uptime  mem  clear  delay  sc\n"`,
		`"ps  spawn  user  yield  sys  reboot  halt\n"`,
		`"disk  df  ls  cat  touch  write  rm  fssys\n"`,
		`"sysread  ataformat  atamount  elfinstall  exec\n"`,
		`"ataformat - format SawitFS di ATA (butuh YA)\n"`,
		`"exec <nama> - jalankan ELF32 dari SawitFS\n"`,
		`"desktop  fbinfo - mode framebuffer & diagnosa\n"`,
		`"cusb pci - inventaris controller USB PCI\n"`,
		`"cusb list - daftar controller USB / UHCI\n"`,
		`"cusb <nomor> - inisialisasi & uji UHCI\n"`,
		`"sc - diagnostik keyboard tanpa COM1\n"`,
		`"mouseinfo - diagnostik input mouse\n"`,
		`"mouseid - identitas PS/2 mouse (0xF2)\n"`,
		`"mousesens <num>/<den> - sensitivitas mouse\n"`,
		`"mouseidle - tandai awal periode idle mouse\n"`,
	)

	cmdBody := functionBody(src, "tandan jalankanPerintah(char *baris) {")
	fileBody := functionBody(src, "tandan perintahBerkas(char *kata, char *baris) {")
	mustContain(t, cmdBody, "kalauPanen (perintahBerkas(kata, baris)) {", "setor 0;")
	mustContain(t, fileBody, "setor 0;")
	mustContain(t, src,
		`kalauPanen (!jalankanPerintah(baris)) {`,
		`"Perintah tidak dikenal: %s\n"`)
	if strings.Count(src, "setor 1;") < 20 {
		t.Errorf("jumlah setor 1; hanya %d, diharapkan >= 20",
			strings.Count(src, "setor 1;"))
	}
	dispatchPos := strings.Index(cmdBody, "perintahBerkas(kata, baris)")
	helpPos := strings.Index(cmdBody, `samaKata(kata, "help")`)
	if dispatchPos < 0 || helpPos < 0 || dispatchPos > helpPos {
		t.Errorf("perintahBerkas harus didispatch sebelum help: dispatch=%d help=%d",
			dispatchPos, helpPos)
	}

	ataBody := sliceBetween(src,
		`kalauPanen (samaKata(kata, "ataformat")) {`,
		`kalauPanen (samaKata(kata, "atamount"))`)
	mustContain(t, ataBody,
		`"Ketik YA untuk melanjutkan: "`,
		`sadapBaris(konfirmasi, 8);`,
		`samaKata(konfirmasi, "YA")`,
		"formatCakramATA()")

	desktopBody := sliceBetween(src,
		`kalauPanen (samaKata(kata, "desktop")) {`, `setor 1;`)
	mustContain(t, desktopBody,
		"grafisAktif()",
		"jalankanDesktop();",
		`"Framebuffer tidak ada. Memakai desktop teks 80x25.\n"`,
		"jalankanDesktopTeks();",
		"bersihkanLayar();")

	mustContain(t, src,
		"sadapScancode()", "diagPapanKetik()",
		"pindaiPCIUSB()", "cetakInventarisUSB()",
		"jumlahKandidatUHCI()", "inisialisasiUSBUHCI()",
		"ujiUSBUHCI(", "grafisInfo()",
		"infoFramebuffer(info, 160)", "lebarLayar()",
		"tinggiLayar()", "kedalamanLayar()")

	mustContain(t, src,
		`samaKata(kata, "reboot")`, "nyalakanUlang();",
		`samaKata(kata, "halt")`, "kunciInterupsi();", "hentiMesin();")

	mustContain(t, string(kernelHeader),
		"sawit_kbd_irq_count", "sawit_kbd_char_drop_count",
		"sawit_kbd_scancode_drop_count", "sawit_kbd_cfg_snapshot",
		"sawit_kbd_monitor_poll")
}

func TestCursorBackupRebaseRHC12A(t *testing.T) {
	h := string(kernelHeader)
	rebaseBody := functionBody(h, "static void sawit_fb_cursor_rebase(int x, int y) {")
	mustContain(t, rebaseBody,
		"sawit_fb_cursor_ready = 0;",
		"sawit_fb_cursor_copy(1);",
		"sawit_fb_cursor_ready = 1;")
	wmBody := functionBody(h, "static void sawit_wm_draw(void) {")
	mustContain(t, wmBody,
		"sawit_fb_cursor_rebase(sawit_mouse_x, sawit_mouse_y);")
	rebase := strings.Index(wmBody, "sawit_fb_cursor_rebase(")
	cursorRect := strings.Index(wmBody,
		"sawit_fb_rect((unsigned int)sawit_mouse_x")
	if rebase < 0 || cursorRect < 0 || rebase > cursorRect {
		t.Errorf("rebase harus sebelum cursor rect: rebase=%d rect=%d",
			rebase, cursorRect)
	}
}

func TestMouseDeltaDiagnosticsRHC12A(t *testing.T) {
	h := string(kernelHeader)
	packetBody := functionBody(h, "static void sawit_mouse_packet(unsigned char b) {")
	mustContain(t, packetBody,
		"++sawit_mouse_packet_start_invalid;",
		"sawit_mouse_last_raw_packet[0]",
		"sawit_mouse_last_raw_packet[2]")
	applyBody := functionBody(h, "static void sawit_mouse_apply(unsigned char flags,")
	mustContain(t, applyBody,
		"sawit_mouse_last_raw_flags = flags",
		"sawit_mouse_last_raw_dx = dx",
		"sawit_mouse_last_x_before = before_x",
		"sawit_mouse_last_x_after = sawit_mouse_x",
		"sawit_mouse_last_overflow_rejected",
		"++sawit_mouse_clamp_x_count",
		"++sawit_mouse_clamp_y_count",
		"sawit_mouse_x_min", "sawit_mouse_y_max",
		"sawit_mouse_dx_sum")
	pollBody := functionBody(h, "static void sawit_mouse_poll(void) {")
	mustContain(t, pollBody,
		"sawit_mouse_applied_this_poll = 0u;",
		"sawit_mouse_applied_last_poll",
		"sawit_mouse_applied_max_poll")
	dumpBody := functionBody(h, "static inline void sawit_mouse_debug_dump_screen(void) {")
	mustContain(t, dumpBody,
		"cx=%u cy=%u", "raw=%x.%x.%x", "sdx=%d sdy=%d",
		"pre=%d,%d post=%d,%d", "poll=%u/%u/%u", "draw=%d,%d")
}

func TestMouseOverflowSequenceAuditRHC12A(t *testing.T) {
	h := string(kernelHeader)
	mustContain(t, h,
		"uint32_t seq;",
		"sawit_mouse_next_seq",
		"sawit_mouse_last_packet_seq",
		"sawit_mouse_last_applied_seq",
		"sawit_mouse_current_seq",
		"sawit_mouse_x_overflow_count",
		"sawit_mouse_y_overflow_count",
		"sawit_mouse_last_x_overflow",
		"sawit_mouse_last_y_overflow",
		"sawit_mouse_large_delta_count",
	)
	packetBody := functionBody(h, "static void sawit_mouse_packet(unsigned char b) {")
	mustContain(t, packetBody, "sawit_mouse_last_packet_seq = sawit_mouse_next_seq + 1u;")
	applyBody := functionBody(h, "static void sawit_mouse_apply(unsigned char flags,")
	mustContain(t, applyBody,
		"sawit_mouse_last_applied_seq = sawit_mouse_current_seq",
		"flags & 0x40u", "flags & 0x80u",
		"if (flags & 0xC0u)",
		"dx > 16 || dx < -16 || dy > 16 || dy < -16")
	dumpBody := functionBody(h, "static inline void sawit_mouse_debug_dump_screen(void) {")
	mustContain(t, dumpBody,
		"seq=%u/%u", "xovf=%u yovf=%u", "ovf_rej=%u large=%u")
}

func TestMultiboot2ConsoleFlagsTag(t *testing.T) {
	hdr := sliceBetween(string(bootStart),
		"multiboot_header_start:", "multiboot_header_end:")
	mustContain(t, hdr,
		".long 0xE85250D6",
		".long multiboot_header_end - multiboot_header_start",
		".long -(0xE85250D6 + (multiboot_header_end - multiboot_header_start))",
		".short 4", ".long 12", ".long 2",
		".short 5", ".long 20")
	flags := strings.Index(hdr, ".short 4")
	framebuffer := strings.Index(hdr, ".short 5")
	if flags < 0 || framebuffer < 0 || flags > framebuffer {
		t.Errorf("flags tag harus sebelum framebuffer tag: flags=%d fb=%d",
			flags, framebuffer)
	}
}

func TestFramebufferCompatibilityRHC11C(t *testing.T) {
	h := string(kernelHeader)
	mustContain(t, h,
		"sawit_fb_masks_valid", "sawit_fb_red_shift", "sawit_fb_red_mask",
		"sawit_fb_green_shift", "sawit_fb_green_mask",
		"sawit_fb_blue_shift", "sawit_fb_blue_mask",
		"static unsigned int sawit_fb_mask_bits",
		"static int sawit_fb_range_overlap",
		"7=mask RGB tidak valid",
		"8=pitch lebih kecil dari width*bpp",
		"9=pitch*height overflow",
		"10=area tidak bisa dipetakan",
	)
	initBody := functionBody(h, "static void sawit_fb_init(void) {")
	mustContain(t, initBody,
		"tag + 32u", "color[0]", "color[5]",
		"sawit_fb_range_overlap", "0xFFFFFFFFu / bpp_bytes",
		"0xFFFFFFFFu / sawit_fb_height", "pde >= 1024u",
		"sawit_fb_clear_masks()",
	)
	reject := strings.Index(initBody, "if (sawit_fb_reason) {")
	commit := strings.Index(initBody, "sawit_fb_commit(")
	if reject < 0 || commit < 0 || reject > commit {
		t.Errorf("commit harus setelah reject: reject=%d commit=%d",
			reject, commit)
	}
	pixelBody := functionBody(h, "static inline void sawit_fb_pixel(")
	mustContain(t, pixelBody, "if (sawit_fb_masks_valid)")
	tryBody := functionBody(h, "static int sawit_vbe_try(uint16_t mode) {")
	mustContain(t, tryBody, "sawit_fb_clear_masks()")
}

func fbGoMask(size uint) uint32 {
	if size == 0 || size > 32 {
		return 0
	}
	if size == 32 {
		return 0xFFFFFFFF
	}
	return (uint32(1) << size) - 1
}

func fbGoScale(value, size uint) uint32 {
	max := uint64(fbGoMask(size))
	if max == 0 {
		return 0
	}
	if value > 255 {
		value = 255
	}
	return uint32((uint64(value)*max + 127) / 255)
}

func fbGoPack(rgb uint32, rs, rsz, gs, gsz, bs, bsz uint) uint32 {
	r := uint((rgb >> 16) & 0xFF)
	g := uint((rgb >> 8) & 0xFF)
	b := uint(rgb & 0xFF)
	return (fbGoScale(r, rsz) << rs) |
		(fbGoScale(g, gsz) << gs) |
		(fbGoScale(b, bsz) << bs)
}

func fbGoLegacyPack(rgb uint32, bpp uint) []byte {
	r := uint((rgb >> 16) & 0xFF)
	g := uint((rgb >> 8) & 0xFF)
	b := uint(rgb & 0xFF)
	if bpp == 15 || bpp == 16 {
		var v uint32
		if bpp == 15 {
			v = uint32((r&0x1F)<<10 | (g&0x1F)<<5 | (b & 0x1F))
		} else {
			v = uint32((r&0x1F)<<11 | (g&0x3F)<<5 | (b & 0x1F))
		}
		return []byte{byte(v), byte(v >> 8)}
	}
	if bpp == 24 {
		return []byte{byte(r), byte(g), byte(b)}
	}
	return []byte{byte(r), byte(g), byte(b), 0}
}

func fbGoMockRow(width, height, pitch, bpp uint, masksValid bool,
	rs, rsz, gs, gsz, bs, bsz, x, y uint, rgb uint32) string {
	_ = height
	row := make([]byte, pitch)
	for i := range row {
		row[i] = 0xCC
	}
	var packed []byte
	if masksValid {
		v := fbGoPack(rgb, rs, rsz, gs, gsz, bs, bsz)
		bytes := (bpp + 7) >> 3
		for i := uint(0); i < bytes; i++ {
			packed = append(packed, byte(v>>(8*i)))
		}
	} else {
		packed = fbGoLegacyPack(rgb, bpp)
	}
	off := x * ((bpp + 7) >> 3)
	copy(row[off:off+uint(len(packed))], packed)
	parts := make([]string, len(row))
	for i, v := range row {
		parts[i] = fmt.Sprintf("%02X", v)
	}
	return strings.Join(parts, " ")
}

func TestFramebufferPixelPackingNumerics(t *testing.T) {
	// g++ is an optional documented dependency: this test extracts the real
	// C helpers from sawit_kernel.h, compiles a native harness, and compares
	// numeric output. If g++ is absent the test skips instead of failing.
	if _, err := exec.LookPath("g++"); err != nil {
		t.Skipf("pixel harness requires g++ (see build/rhc11c-revision-report.md): %v", err)
	}
	h := string(kernelHeader)
	prefixes := []string{
		"static unsigned int sawit_fb_mask_bits(",
		"static unsigned int sawit_fb_scale_channel(",
		"static unsigned int sawit_fb_pack_rgb(",
		"static unsigned int sawit_fb_pixel_offset(",
	}
	var cfuncs strings.Builder
	for _, prefix := range prefixes {
		body := cFunctionByPrefix(h, prefix)
		if body == "" {
			t.Fatalf("helper tidak ditemukan: %s", prefix)
		}
		cfuncs.WriteString(body)
		cfuncs.WriteString("\n")
	}
	pixelFunc := cFunctionByPrefix(h, "static inline void sawit_fb_pixel(")
	if pixelFunc == "" {
		t.Fatal("sawit_fb_pixel tidak ditemukan")
	}
	program := "#include <cstdio>\n#include <cstdint>\n#include <cstring>\n" + cfuncs.String() + `
struct FbAddr { unsigned char *base; };
static inline uintptr_t operator+(const FbAddr &a, unsigned int off) {
    return (uintptr_t)(a.base + off);
}
static unsigned char fbmem[8192];
static int sawit_fb_ready = 1;
static unsigned int sawit_fb_width = 0;
static unsigned int sawit_fb_height = 0;
static unsigned int sawit_fb_pitch = 0;
static unsigned char sawit_fb_bpp = 0;
static int sawit_fb_masks_valid = 0;
static unsigned int sawit_fb_red_shift = 0;
static unsigned int sawit_fb_red_mask = 0;
static unsigned int sawit_fb_red_size = 0;
static unsigned int sawit_fb_green_shift = 0;
static unsigned int sawit_fb_green_mask = 0;
static unsigned int sawit_fb_green_size = 0;
static unsigned int sawit_fb_blue_shift = 0;
static unsigned int sawit_fb_blue_mask = 0;
static unsigned int sawit_fb_blue_size = 0;
static FbAddr sawit_fb_addr;
` + pixelFunc + `
int main() {
    int mode;
    while (scanf("%d", &mode) == 1) {
    if (mode == 0) {
        unsigned int rgb, rs, rsz, gs, gsz, bs, bsz;
        if (scanf("%u %u %u %u %u %u %u", &rgb, &rs, &rsz, &gs, &gsz, &bs, &bsz) != 7) return 3;
        printf("%u\n", sawit_fb_pack_rgb(rgb, rs, rsz, gs, gsz, bs, bsz));
    } else if (mode == 1) {
        unsigned int x, y, pitch, bpp;
        if (scanf("%u %u %u %u", &x, &y, &pitch, &bpp) != 4) return 4;
        printf("%u\n", sawit_fb_pixel_offset(x, y, pitch, bpp));
    } else if (mode == 2) {
        unsigned int size;
        if (scanf("%u", &size) != 1) return 5;
        printf("%u\n", sawit_fb_mask_bits(size));
    } else if (mode == 3) {
        unsigned int w, h, pitch, bpp, mv, rs, rsz, gs, gsz, bs, bsz, x, y, rgb, i, row;
        if (scanf("%u %u %u %u %u %u %u %u %u %u %u %u %u %u",
                  &w, &h, &pitch, &bpp, &mv, &rs, &rsz, &gs, &gsz, &bs, &bsz,
                  &x, &y, &rgb) != 14) return 7;
        sawit_fb_width = w; sawit_fb_height = h; sawit_fb_pitch = pitch;
        sawit_fb_bpp = (unsigned char)bpp; sawit_fb_masks_valid = (int)mv;
        sawit_fb_red_shift = rs; sawit_fb_red_size = rsz;
        sawit_fb_red_mask = sawit_fb_mask_bits(rsz) << rs;
        sawit_fb_green_shift = gs; sawit_fb_green_size = gsz;
        sawit_fb_green_mask = sawit_fb_mask_bits(gsz) << gs;
        sawit_fb_blue_shift = bs; sawit_fb_blue_size = bsz;
        sawit_fb_blue_mask = sawit_fb_mask_bits(bsz) << bs;
        memset(fbmem, 0xCC, sizeof(fbmem));
        sawit_fb_addr.base = fbmem;
        sawit_fb_pixel(x, y, rgb);
        row = y * pitch;
        for (i = 0; i < pitch; ++i) {
            printf("%02X", fbmem[row + i]);
            if (i + 1 < pitch) putchar(' ');
        }
        putchar('\n');
    } else {
        return 6;
    }
    }
    return 0;
}
`
	dir := t.TempDir()
	srcPath := filepath.Join(dir, "pack.cpp")
	exePath := filepath.Join(dir, "pack.exe")
	if err := os.WriteFile(srcPath, []byte(program), 0o644); err != nil {
		t.Fatalf("tulis harness: %v", err)
	}
	out, err := exec.Command("g++", "-O0", "-std=c++11", srcPath, "-o", exePath).CombinedOutput()
	if err != nil {
		t.Fatalf("kompilasi harness: %v\n%s", err, out)
	}

	type fbCase struct {
		label    string
		input    string
		wantUint uint32
		wantRow  string
		isRow    bool
	}
	var cases []fbCase
	formats := []struct {
		name             string
		rs, rsz, gs, gsz uint
		bs, bsz          uint
	}{
		{"rgb565", 11, 5, 5, 6, 0, 5},
		{"rgb555", 10, 5, 5, 5, 0, 5},
		{"rgb888", 16, 8, 8, 8, 0, 8},
		{"rgb8888", 16, 8, 8, 8, 0, 8},
		{"rgb101010", 20, 10, 10, 10, 0, 10},
		{"bgr888", 0, 8, 8, 8, 16, 8},
		{"bgr565", 0, 5, 5, 6, 11, 5},
	}
	colors := []struct {
		name string
		rgb  uint32
	}{
		{"red", 0xFF0000}, {"green", 0x00FF00}, {"blue", 0x0000FF},
		{"white", 0xFFFFFF}, {"black", 0x000000}, {"gray", 0x808080},
	}
	for _, f := range formats {
		for _, c := range colors {
			want := fbGoPack(c.rgb, f.rs, f.rsz, f.gs, f.gsz, f.bs, f.bsz)
			cases = append(cases, fbCase{
				label:    f.name + "/" + c.name,
				input:    fmt.Sprintf("0 %d %d %d %d %d %d %d", c.rgb, f.rs, f.rsz, f.gs, f.gsz, f.bs, f.bsz),
				wantUint: want,
			})
		}
	}
	known := map[string]uint32{
		"rgb565/red": 0xF800, "rgb565/green": 0x07E0, "rgb565/blue": 0x001F,
		"rgb565/white": 0xFFFF, "rgb565/black": 0x0, "rgb565/gray": 0x8410,
		"rgb555/red": 0x7C00, "rgb555/white": 0x7FFF, "rgb555/gray": 0x4210,
		"rgb888/red": 0xFF0000, "rgb888/gray": 0x808080,
		"rgb8888/white": 0xFFFFFF,
		"bgr888/red":    0x0000FF, "bgr888/blue": 0xFF0000,
		"bgr565/red": 0x001F, "bgr565/blue": 0xF800,
	}
	for _, c := range cases {
		if want, ok := known[c.label]; ok && c.wantUint != want {
			t.Errorf("known value %s: model=0x%X want=0x%X", c.label, c.wantUint, want)
		}
	}
	for _, bpp := range []uint{15, 16, 24, 32} {
		for _, xy := range [][2]uint{{1, 0}, {3, 2}, {0, 5}} {
			x, y := xy[0], xy[1]
			pitch := uint(1600)
			cases = append(cases, fbCase{
				label:    fmt.Sprintf("offset/bpp%d/x%d/y%d", bpp, x, y),
				input:    fmt.Sprintf("1 %d %d %d %d", x, y, pitch, bpp),
				wantUint: uint32(y*pitch + x*((bpp+7)>>3)),
			})
		}
	}
	for _, size := range []uint{0, 5, 8, 10, 31, 32, 33} {
		cases = append(cases, fbCase{
			label:    fmt.Sprintf("mask/size%d", size),
			input:    fmt.Sprintf("2 %d", size),
			wantUint: fbGoMask(size),
		})
	}
	mocks := []struct {
		name             string
		w, h, pitch, bpp uint
		mv               bool
		rs, rsz, gs, gsz uint
		bs, bsz, x, y    uint
		rgb              uint32
	}{
		{"mock/rgb565/pad4", 4, 2, 12, 15, true, 11, 5, 5, 6, 0, 5, 3, 1, 0x808080},
		{"mock/rgb565/legacy", 4, 2, 10, 15, false, 0, 0, 0, 0, 0, 0, 2, 1, 0xFF8000},
		{"mock/rgb16/pad2", 4, 3, 10, 16, true, 11, 5, 5, 6, 0, 5, 2, 2, 0x102030},
		{"mock/rgb888/pad7", 3, 2, 16, 24, true, 16, 8, 8, 8, 0, 8, 1, 0, 0x112233},
		{"mock/rgb8888/pad8", 3, 3, 20, 32, true, 16, 8, 8, 8, 0, 8, 2, 1, 0xAABBCC},
		{"mock/bgr888/pad6", 4, 2, 18, 24, true, 0, 8, 8, 8, 16, 8, 3, 1, 0x112233},
		{"mock/bgr565/pad4", 4, 2, 12, 15, true, 0, 5, 5, 6, 11, 5, 1, 1, 0xF80000},
	}
	for _, m := range mocks {
		mv := 0
		if m.mv {
			mv = 1
		}
		cases = append(cases, fbCase{
			label: m.name,
			input: fmt.Sprintf("3 %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
				m.w, m.h, m.pitch, m.bpp, mv, m.rs, m.rsz, m.gs, m.gsz,
				m.bs, m.bsz, m.x, m.y, m.rgb),
			wantRow: fbGoMockRow(m.w, m.h, m.pitch, m.bpp, m.mv,
				m.rs, m.rsz, m.gs, m.gsz, m.bs, m.bsz, m.x, m.y, m.rgb),
			isRow: true,
		})
	}

	var input strings.Builder
	for _, c := range cases {
		input.WriteString(c.input)
		input.WriteString("\n")
	}
	cmd := exec.Command(exePath)
	cmd.Stdin = strings.NewReader(input.String())
	result, err := cmd.Output()
	if err != nil {
		t.Fatalf("jalankan harness: %v", err)
	}
	lines := strings.Split(strings.ReplaceAll(string(result), "\r\n", "\n"), "\n")
	if len(lines) > 0 && strings.TrimSpace(lines[len(lines)-1]) == "" {
		lines = lines[:len(lines)-1]
	}
	if len(lines) != len(cases) {
		t.Fatalf("harness menghasilkan %d baris, diharapkan %d", len(lines), len(cases))
	}
	for i, c := range cases {
		got := strings.TrimSpace(lines[i])
		if c.isRow {
			t.Logf("%s input=%s got=%s want=%s", c.label, c.input, got, c.wantRow)
			if got != c.wantRow {
				t.Errorf("%s: got=%s want=%s", c.label, got, c.wantRow)
			}
			continue
		}
		got64, err := strconv.ParseUint(got, 10, 32)
		if err != nil {
			t.Fatalf("parse hasil %s: %v", c.label, err)
		}
		gotUint := uint32(got64)
		t.Logf("%s input=%s got=0x%X want=0x%X", c.label, c.input, gotUint, c.wantUint)
		if gotUint != c.wantUint {
			t.Errorf("%s: got=0x%X want=0x%X", c.label, gotUint, c.wantUint)
		}
	}
}

func TestPS2DeltaConversionReference(t *testing.T) {
	// Reference from the standard 3-byte PS/2 mouse packet: byte 0 carries
	// 9-bit sign in bit 4 (X) and bit 5 (Y); data bytes are magnitudes.
	reference := func(flags, data byte, xaxis bool) int {
		bit := uint(0)
		if xaxis {
			bit = (uint(flags) >> 4) & 1
		} else {
			bit = (uint(flags) >> 5) & 1
		}
		v := int(data)
		if bit != 0 {
			return v - 0x100
		}
		return v
	}
	currentSignedChar := func(data byte) int { return int(int8(data)) }
	values := []byte{0x00, 0x7F, 0x80, 0x8E, 0xDF, 0xFF}
	flagSets := []byte{0x08, 0x18, 0x28, 0x38}
	for _, flags := range flagSets {
		for _, data := range values {
			rx := reference(flags, data, true)
			ry := reference(flags, data, false)
			cx := currentSignedChar(data)
			cy := currentSignedChar(data)
			t.Logf("flags=%02X data=%02X X ref=%d current=%d match=%t | Y ref=%d current=%d match=%t",
				flags, data, rx, cx, rx == cx, ry, cy, ry == cy)
		}
	}
	known := map[string]int{
		"28/8E/x": 142,
		"28/DF/y": -33,
		"08/80/x": 128,
		"18/00/x": -256,
		"28/00/y": -256,
		"08/FF/x": 255,
		"38/FF/x": -1,
	}
	for key, want := range known {
		parts := strings.Split(key, "/")
		flags64, err := strconv.ParseUint(parts[0], 16, 8)
		if err != nil {
			t.Fatalf("parse flags %s: %v", key, err)
		}
		data64, err := strconv.ParseUint(parts[1], 16, 8)
		if err != nil {
			t.Fatalf("parse data %s: %v", key, err)
		}
		flags := byte(flags64)
		data := byte(data64)
		got := reference(flags, data, parts[2] == "x")
		t.Logf("known %s reference=%d current=%d", key, got, currentSignedChar(data))
		if got != want {
			t.Errorf("known %s: got=%d want=%d", key, got, want)
		}
	}
}

func TestPS2SequenceUniquenessAudit(t *testing.T) {
	h := string(kernelHeader)
	pushBody := functionBody(h, "static inline void sawit_input_push(")
	mustContain(t, pushBody, "++sawit_mouse_next_seq", ".seq =")
	pollBody := functionBody(h, "static void sawit_input_poll(void) {")
	mustContain(t, pollBody, "sawit_mouse_current_seq = ev.seq")
	applyBody := functionBody(h, "static void sawit_mouse_apply(unsigned char flags,")
	mustContain(t, applyBody,
		"sawit_mouse_last_applied_seq = sawit_mouse_current_seq")
	packetBody := functionBody(h, "static void sawit_mouse_packet(unsigned char b) {")
	mustContain(t, packetBody,
		"sawit_mouse_last_packet_seq = sawit_mouse_next_seq + 1u")
}

func TestPS2DeltaImplementationNumerics(t *testing.T) {
	// This test extracts the actual conversion statements from
	// sawit_mouse_apply(), compiles them into a native harness, and checks the
	// numbers. g++ is an explicit documented dependency of this harness.
	if _, err := exec.LookPath("g++"); err != nil {
		t.Skipf("PS/2 delta harness requires g++: %v", err)
	}
	h := string(kernelHeader)
	applyBody := functionBody(h, "static void sawit_mouse_apply(unsigned char flags,")
	dxLine, dyLine := "", ""
	for _, raw := range strings.Split(applyBody, "\n") {
		line := strings.TrimSpace(raw)
		if strings.HasPrefix(line, "int dx =") {
			dxLine = line
		}
		if strings.HasPrefix(line, "int dy =") {
			dyLine = line
		}
	}
	if dxLine == "" || dyLine == "" {
		t.Fatalf("konversi dx/dy tidak ditemukan: dx=%q dy=%q", dxLine, dyLine)
	}
	if !strings.Contains(dxLine, "((unsigned int)flags << 4) & 0x100u") ||
		!strings.Contains(dyLine, "((unsigned int)flags << 3) & 0x100u") {
		t.Fatalf("konversi bukan 9-bit reference: dx=%q dy=%q", dxLine, dyLine)
	}
	overflow := strings.Index(applyBody, "if (flags & 0xC0u)")
	applyX := strings.Index(applyBody,
		"sawit_mouse_x += sawit_mouse_last_move_dx")
	applyY := strings.Index(applyBody,
		"sawit_mouse_y -= sawit_mouse_last_move_dy")
	overflowCounter := strings.Index(applyBody, "++sawit_mouse_overflow_packets;")
	if overflow < 0 || applyX < 0 || applyY < 0 || overflowCounter < 0 {
		t.Fatalf("urutan overflow/apply tidak lengkap: ovf=%d cnt=%d x=%d y=%d",
			overflow, overflowCounter, applyX, applyY)
	}
	overflowReturn := strings.Index(applyBody[overflow:], "return;")
	if overflowCounter > applyX || overflow > applyX || overflow > applyY ||
		overflowReturn < 0 || overflow+overflowReturn > applyX {
		t.Fatalf("overflow tidak ditolak sebelum delta diterapkan")
	}

	program := "#include <cstdio>\nint main() {\n" +
		"    unsigned int flags, dxb, dyb;\n" +
		"    while (scanf(\"%u %u %u\", &flags, &dxb, &dyb) == 3) {\n" +
		"        " + dxLine + "\n" +
		"        " + dyLine + "\n" +
		"        printf(\"%d %d\\n\", dx, dy);\n" +
		"    }\n" +
		"    return 0;\n" +
		"}\n"
	dir := t.TempDir()
	srcPath := filepath.Join(dir, "delta.cpp")
	exePath := filepath.Join(dir, "delta.exe")
	if err := os.WriteFile(srcPath, []byte(program), 0o644); err != nil {
		t.Fatalf("tulis harness: %v", err)
	}
	out, err := exec.Command("g++", "-O0", "-std=c++11", srcPath, "-o", exePath).CombinedOutput()
	if err != nil {
		t.Fatalf("kompilasi harness: %v\n%s", err, out)
	}

	reference := func(flags, data int, xaxis bool) int {
		bit := 0
		if xaxis {
			bit = (flags >> 4) & 1
		} else {
			bit = (flags >> 5) & 1
		}
		if bit != 0 {
			return data - 0x100
		}
		return data
	}
	type deltaCase struct {
		flags, data, wantX, wantY int
	}
	var cases []deltaCase
	for _, flags := range []int{0x08, 0x18, 0x28, 0x38} {
		for _, data := range []int{0x00, 0x7F, 0x80, 0x8E, 0xDF, 0xFF} {
			cases = append(cases, deltaCase{
				flags: flags, data: data,
				wantX: reference(flags, data, true),
				wantY: reference(flags, data, false),
			})
		}
	}
	var input strings.Builder
	for _, c := range cases {
		input.WriteString(fmt.Sprintf("%d %d %d\n", c.flags, c.data, c.data))
	}
	cmd := exec.Command(exePath)
	cmd.Stdin = strings.NewReader(input.String())
	result, err := cmd.Output()
	if err != nil {
		t.Fatalf("jalankan harness: %v", err)
	}
	lines := strings.Split(strings.ReplaceAll(string(result), "\r\n", "\n"), "\n")
	if len(lines) > 0 && strings.TrimSpace(lines[len(lines)-1]) == "" {
		lines = lines[:len(lines)-1]
	}
	if len(lines) != len(cases) {
		t.Fatalf("harness menghasilkan %d baris, diharapkan %d", len(lines), len(cases))
	}
	for i, c := range cases {
		var gotX, gotY int
		if _, err := fmt.Sscanf(lines[i], "%d %d", &gotX, &gotY); err != nil {
			t.Fatalf("parse baris %d: %v", i, err)
		}
		t.Logf("flags=%02X data=%02X impl=(%d,%d) ref=(%d,%d)",
			c.flags, c.data, gotX, gotY, c.wantX, c.wantY)
		if gotX != c.wantX || gotY != c.wantY {
			t.Errorf("flags=%02X data=%02X: got=(%d,%d) want=(%d,%d)",
				c.flags, c.data, gotX, gotY, c.wantX, c.wantY)
		}
	}
}

func TestMouseIdProbeSafetyRHC12A(t *testing.T) {
	h := string(kernelHeader)
	body := functionBody(h, "static int sawit_mouse_id_probe(void) {")
	mustContain(t, body,
		"++sawit_mouse_id_probe_count",
		"sawit_cli();", "sawit_sti();",
		"sawit_outb(0x64, 0xD4u)", "sawit_outb(0x60, 0xF2u)",
		"sawit_kbc_mouse_pending()", "guard = 100000u",
		"ack != 0xFAu", "sawit_mouse_id_status = 1u")
	mustNotContain(t, body,
		"0xF6u", "0xE6u", "0xE7u", "0xE8u", "0xF3u", "0xEAu")
	screen := functionBody(h, "static inline void sawit_mouse_id_probe_screen(void) {")
	mustContain(t, screen, "sawit_mouse_id_probe()", "[mouseid]")
}

func TestMouseSensitivityImplementationNumerics(t *testing.T) {
	if _, err := exec.LookPath("g++"); err != nil {
		t.Skipf("sensitivity harness requires g++: %v", err)
	}
	h := string(kernelHeader)
	helper := cFunctionByPrefix(h, "static int sawit_mouse_scale_delta(")
	if helper == "" {
		t.Fatal("sawit_mouse_scale_delta tidak ditemukan")
	}
	applyBody := functionBody(h, "static void sawit_mouse_apply(unsigned char flags,")
	mustContain(t, applyBody,
		"sawit_mouse_scale_delta(dx", "sawit_mouse_scale_delta(dy",
		"sawit_mouse_last_move_dx", "sawit_mouse_last_move_dy",
		"sawit_mouse_x += sawit_mouse_last_move_dx",
		"sawit_mouse_y -= sawit_mouse_last_move_dy")
	program := "#include <cstdio>\n" + helper + `
int main() {
    int raw, num, den, reset;
    int frac = 0, sign = 0;
    while (scanf("%d %d %d %d", &raw, &num, &den, &reset) == 4) {
        if (reset) { frac = 0; sign = 0; }
        int move = sawit_mouse_scale_delta(raw, num, den, &frac, &sign);
        printf("%d %d\n", move, frac);
    }
    return 0;
}
`
	dir := t.TempDir()
	srcPath := filepath.Join(dir, "sens.cpp")
	exePath := filepath.Join(dir, "sens.exe")
	if err := os.WriteFile(srcPath, []byte(program), 0o644); err != nil {
		t.Fatalf("tulis harness: %v", err)
	}
	out, err := exec.Command("g++", "-O0", "-std=c++11", srcPath, "-o", exePath).CombinedOutput()
	if err != nil {
		t.Fatalf("kompilasi harness: %v\n%s", err, out)
	}
	type sensCase struct {
		label       string
		raws        []int
		num, den    int
		wantMoves   []int
		wantFinalFr int
	}
	cases := []sensCase{
		{"1/1", []int{0, 1, -3, 256, -256}, 1, 1, []int{0, 1, -3, 256, -256}, 0},
		{"1/2 plus", []int{1, 1, 1, 1}, 1, 2, []int{0, 1, 0, 1}, 0},
		{"1/2 minus", []int{-1, -1, -1, -1}, 1, 2, []int{0, -1, 0, -1}, 0},
		{"1/4 plus", []int{1, 1, 1, 1}, 1, 4, []int{0, 0, 0, 1}, 0},
		{"1/4 minus", []int{-1, -1, -1, -1}, 1, 4, []int{0, 0, 0, -1}, 0},
		{"1/8 plus", []int{1, 1, 1, 1, 1, 1, 1, 1}, 1, 8,
			[]int{0, 0, 0, 0, 0, 0, 0, 1}, 0},
		{"1/8 minus", []int{-1, -1, -1, -1, -1, -1, -1, -1}, 1, 8,
			[]int{0, 0, 0, 0, 0, 0, 0, -1}, 0},
		{"zero keeps zero", []int{1, 0, 1, 1, 1}, 1, 4,
			[]int{0, 0, 0, 0, 1}, 0},
	}
	var input strings.Builder
	total := 0
	for _, c := range cases {
		for i, raw := range c.raws {
			reset := 0
			if i == 0 {
				reset = 1
			}
			input.WriteString(fmt.Sprintf("%d %d %d %d\n",
				raw, c.num, c.den, reset))
			total++
		}
	}
	cmd := exec.Command(exePath)
	cmd.Stdin = strings.NewReader(input.String())
	result, err := cmd.Output()
	if err != nil {
		t.Fatalf("jalankan harness: %v", err)
	}
	lines := strings.Split(strings.ReplaceAll(string(result), "\r\n", "\n"), "\n")
	if len(lines) > 0 && strings.TrimSpace(lines[len(lines)-1]) == "" {
		lines = lines[:len(lines)-1]
	}
	if len(lines) != total {
		t.Fatalf("harness menghasilkan %d baris, diharapkan %d", len(lines), total)
	}
	idx := 0
	for _, c := range cases {
		finalFrac := 0
		for i, raw := range c.raws {
			var gotMove, gotFrac int
			if _, err := fmt.Sscanf(lines[idx], "%d %d", &gotMove, &gotFrac); err != nil {
				t.Fatalf("parse %s[%d]: %v", c.label, i, err)
			}
			t.Logf("%s raw=%d got=(%d,frac=%d) want_move=%d",
				c.label, raw, gotMove, gotFrac, c.wantMoves[i])
			if gotMove != c.wantMoves[i] {
				t.Errorf("%s raw=%d: got_move=%d want=%d",
					c.label, raw, gotMove, c.wantMoves[i])
			}
			finalFrac = gotFrac
			idx++
		}
		if finalFrac != c.wantFinalFr {
			t.Errorf("%s final frac=%d want=%d", c.label, finalFrac, c.wantFinalFr)
		}
	}
}

func TestMouseDirectionReversalAuditRHC12A(t *testing.T) {
	if _, err := exec.LookPath("g++"); err != nil {
		t.Skipf("direction reversal harness requires g++: %v", err)
	}
	h := string(kernelHeader)
	helper := cFunctionByPrefix(h, "static int sawit_mouse_scale_delta(")
	if helper == "" {
		t.Fatal("sawit_mouse_scale_delta tidak ditemukan")
	}
	applyBody := functionBody(h, "static void sawit_mouse_apply(unsigned char flags,")
	mustContain(t, applyBody,
		"sawit_mouse_scale_delta(dx", "&sawit_mouse_frac_x",
		"sawit_mouse_scale_delta(dy", "&sawit_mouse_frac_y")
	program := "#include <cstdio>\n" + helper + `
int main() {
    int axis, raw, den, reset, move;
    int fx = 0, fy = 0, sx = 0, sy = 0;
    while (scanf("%d %d %d %d", &axis, &raw, &den, &reset) == 4) {
        if (reset) {
            fx = 0; sx = 0; fy = 0; sy = 0;
        }
        if (axis == 0)
            move = sawit_mouse_scale_delta(raw, 1, den, &fx, &sx);
        else
            move = sawit_mouse_scale_delta(raw, 1, den, &fy, &sy);
        printf("%d\n", move);
    }
    return 0;
}
`
	dir := t.TempDir()
	srcPath := filepath.Join(dir, "reverse.cpp")
	exePath := filepath.Join(dir, "reverse.exe")
	if err := os.WriteFile(srcPath, []byte(program), 0o644); err != nil {
		t.Fatalf("tulis harness: %v", err)
	}
	out, err := exec.Command("g++", "-O0", "-std=c++11", srcPath, "-o", exePath).CombinedOutput()
	if err != nil {
		t.Fatalf("kompilasi harness: %v\n%s", err, out)
	}
	type event struct{ axis, raw int }
	type revCase struct {
		label    string
		den      int
		events   []event
		wantMove []int
	}
	var cases []revCase
	for _, den := range []int{4, 8, 16} {
		pos, neg := []event{}, []event{}
		for i := 0; i < den-1; i++ {
			pos = append(pos, event{0, 1})
			neg = append(neg, event{0, -1})
		}
		for i := 0; i < den; i++ {
			pos = append(pos, event{0, -1})
			neg = append(neg, event{0, 1})
		}
		posWant := make([]int, len(pos))
		posWant[len(posWant)-1] = -1
		negWant := make([]int, len(neg))
		negWant[len(negWant)-1] = 1
		cases = append(cases,
			revCase{label: fmt.Sprintf("pos-to-neg/1-%d", den), den: den,
				events: pos, wantMove: posWant},
			revCase{label: fmt.Sprintf("neg-to-pos/1-%d", den), den: den,
				events: neg, wantMove: negWant})
		alt, altWant := []event{}, []int{}
		for i := 0; i < 4*den; i++ {
			axis := i % 2
			raw := 1
			if i%4 >= 2 {
				raw = -1
			}
			alt = append(alt, event{axis, raw})
			altWant = append(altWant, 0)
		}
		cases = append(cases, revCase{
			label: fmt.Sprintf("alternating-axes/1-%d", den),
			den:   den, events: alt, wantMove: altWant})
		nearPos := []event{}
		for i := 0; i < den-1; i++ {
			nearPos = append(nearPos, event{1, 1})
		}
		for i := 0; i < den; i++ {
			nearPos = append(nearPos, event{1, -1})
		}
		nearWant := make([]int, len(nearPos))
		nearWant[len(nearWant)-1] = -1
		cases = append(cases, revCase{
			label: fmt.Sprintf("near-plus-den/Y/1-%d", den),
			den:   den, events: nearPos, wantMove: nearWant})
		nearNeg := []event{}
		for i := 0; i < den-1; i++ {
			nearNeg = append(nearNeg, event{1, -1})
		}
		for i := 0; i < den; i++ {
			nearNeg = append(nearNeg, event{1, 1})
		}
		nearNegWant := make([]int, len(nearNeg))
		nearNegWant[len(nearNegWant)-1] = 1
		cases = append(cases, revCase{
			label: fmt.Sprintf("near-minus-den/Y/1-%d", den),
			den:   den, events: nearNeg, wantMove: nearNegWant})
	}
	var input strings.Builder
	total := 0
	for _, c := range cases {
		for i, ev := range c.events {
			reset := 0
			if i == 0 {
				reset = 1
			}
			input.WriteString(fmt.Sprintf("%d %d %d %d\n",
				ev.axis, ev.raw, c.den, reset))
			total++
		}
	}
	cmd := exec.Command(exePath)
	cmd.Stdin = strings.NewReader(input.String())
	result, err := cmd.Output()
	if err != nil {
		t.Fatalf("jalankan harness: %v", err)
	}
	lines := strings.Split(strings.ReplaceAll(string(result), "\r\n", "\n"), "\n")
	if len(lines) > 0 && strings.TrimSpace(lines[len(lines)-1]) == "" {
		lines = lines[:len(lines)-1]
	}
	if len(lines) != total {
		t.Fatalf("harness menghasilkan %d baris, diharapkan %d", len(lines), total)
	}
	idx := 0
	for _, c := range cases {
		firstWrongDirection := -1
		for i, ev := range c.events {
			got, err := strconv.Atoi(strings.TrimSpace(lines[idx]))
			if err != nil {
				t.Fatalf("parse %s[%d]: %v", c.label, i, err)
			}
			if i > 0 && ev.raw != c.events[i-1].raw && got*ev.raw < 0 &&
				firstWrongDirection < 0 {
				firstWrongDirection = i
			}
			t.Logf("%s i=%d axis=%d raw=%d move=%d", c.label, i, ev.axis, ev.raw, got)
			if got != c.wantMove[i] {
				t.Errorf("%s[%d]: got=%d want=%d", c.label, i, got, c.wantMove[i])
			}
			idx++
		}
		if firstWrongDirection >= 0 {
			t.Errorf("%s: movement arah salah pada i=%d", c.label, firstWrongDirection)
		}
	}
}

func TestMouseReversalFixRHC12A(t *testing.T) {
	if _, err := exec.LookPath("g++"); err != nil {
		t.Skipf("reversal fix harness requires g++: %v", err)
	}
	h := string(kernelHeader)
	helper := cFunctionByPrefix(h, "static int sawit_mouse_scale_delta(")
	if helper == "" {
		t.Fatal("sawit_mouse_scale_delta tidak ditemukan")
	}
	mustContain(t, helper,
		"long long scaled",
		"*last_sign",
		"sign != *last_sign")
	applyBody := functionBody(h, "static void sawit_mouse_apply(unsigned char flags,")
	mustContain(t, applyBody,
		"sawit_mouse_last_sign_x", "&sawit_mouse_frac_x",
		"sawit_mouse_last_sign_y", "&sawit_mouse_frac_y")
	setter := functionBody(h, "static void sawit_mouse_set_sensitivity(const char *s) {")
	mustContain(t, setter,
		"sawit_mouse_frac_x = 0", "sawit_mouse_frac_y = 0",
		"sawit_mouse_last_sign_x = 0", "sawit_mouse_last_sign_y = 0")
	program := "#include <cstdio>\n" + helper + `
int main() {
    int axis, raw, num, den, reset, move;
    int fx = 0, fy = 0, sx = 0, sy = 0;
    while (scanf("%d %d %d %d %d", &axis, &raw, &num, &den, &reset) == 5) {
        if (reset) {
            fx = 0; sx = 0; fy = 0; sy = 0;
        }
        if (axis == 0)
            move = sawit_mouse_scale_delta(raw, num, den, &fx, &sx);
        else
            move = sawit_mouse_scale_delta(raw, num, den, &fy, &sy);
        printf("%d\n", move);
    }
    return 0;
}
`
	dir := t.TempDir()
	srcPath := filepath.Join(dir, "revfix.cpp")
	exePath := filepath.Join(dir, "revfix.exe")
	if err := os.WriteFile(srcPath, []byte(program), 0o644); err != nil {
		t.Fatalf("tulis harness: %v", err)
	}
	out, err := exec.Command("g++", "-O0", "-std=c++11", srcPath, "-o", exePath).CombinedOutput()
	if err != nil {
		t.Fatalf("kompilasi harness: %v\n%s", err, out)
	}
	type ev struct{ axis, raw, num, den int }
	type revFixCase struct {
		label  string
		events []ev
		want   []int
	}
	var cases []revFixCase
	posNeg := func(den int) ([]ev, []int) {
		events, want := []ev{}, []int{}
		for i := 0; i < den-1; i++ {
			events = append(events, ev{0, 1, 1, den})
			want = append(want, 0)
		}
		for i := 0; i < den; i++ {
			events = append(events, ev{0, -1, 1, den})
			want = append(want, 0)
		}
		want[len(want)-1] = -1
		return events, want
	}
	negPos := func(den int) ([]ev, []int) {
		events, want := []ev{}, []int{}
		for i := 0; i < den-1; i++ {
			events = append(events, ev{0, -1, 1, den})
			want = append(want, 0)
		}
		for i := 0; i < den; i++ {
			events = append(events, ev{0, 1, 1, den})
			want = append(want, 0)
		}
		want[len(want)-1] = 1
		return events, want
	}
	for _, den := range []int{4, 8, 16} {
		e, w := posNeg(den)
		cases = append(cases, revFixCase{
			label: fmt.Sprintf("pos-to-neg/1-%d", den), events: e, want: w})
		e, w = negPos(den)
		cases = append(cases, revFixCase{
			label: fmt.Sprintf("neg-to-pos/1-%d", den), events: e, want: w})
	}
	contPos, contPosWant := []ev{}, []int{}
	for i := 0; i < 8; i++ {
		contPos = append(contPos, ev{0, 1, 1, 4})
		contPosWant = append(contPosWant, []int{0, 0, 0, 1, 0, 0, 0, 1}[i])
	}
	cases = append(cases, revFixCase{"continuous-positive", contPos, contPosWant})
	contNeg, contNegWant := []ev{}, []int{}
	for i := 0; i < 8; i++ {
		contNeg = append(contNeg, ev{0, -1, 1, 4})
		contNegWant = append(contNegWant, []int{0, 0, 0, -1, 0, 0, 0, -1}[i])
	}
	cases = append(cases, revFixCase{"continuous-negative", contNeg, contNegWant})
	zeroBetween := []ev{
		{0, 1, 1, 4}, {0, 1, 1, 4}, {0, 1, 1, 4}, {0, 0, 1, 4},
		{0, -1, 1, 4}, {0, -1, 1, 4}, {0, -1, 1, 4}, {0, -1, 1, 4},
	}
	cases = append(cases, revFixCase{"zero-between-directions", zeroBetween,
		[]int{0, 0, 0, 0, 0, 0, 0, -1}})
	xOnly, xOnlyWant := []ev{}, []int{}
	for i := 0; i < 3; i++ {
		xOnly = append(xOnly, ev{0, 1, 1, 4})
		xOnlyWant = append(xOnlyWant, 0)
	}
	for i := 0; i < 4; i++ {
		xOnly = append(xOnly, ev{1, 1, 1, 4})
		xOnlyWant = append(xOnlyWant, []int{0, 0, 0, 1}[i])
	}
	for i := 0; i < 4; i++ {
		xOnly = append(xOnly, ev{0, -1, 1, 4})
		xOnlyWant = append(xOnlyWant, []int{0, 0, 0, -1}[i])
	}
	for i := 0; i < 4; i++ {
		xOnly = append(xOnly, ev{1, 1, 1, 4})
		xOnlyWant = append(xOnlyWant, []int{0, 0, 0, 1}[i])
	}
	cases = append(cases, revFixCase{"x-reversal-y-continuous", xOnly, xOnlyWant})
	yOnly, yOnlyWant := []ev{}, []int{}
	for i := 0; i < 3; i++ {
		yOnly = append(yOnly, ev{1, -1, 1, 4})
		yOnlyWant = append(yOnlyWant, 0)
	}
	for i := 0; i < 4; i++ {
		yOnly = append(yOnly, ev{0, -1, 1, 4})
		yOnlyWant = append(yOnlyWant, []int{0, 0, 0, -1}[i])
	}
	for i := 0; i < 4; i++ {
		yOnly = append(yOnly, ev{1, 1, 1, 4})
		yOnlyWant = append(yOnlyWant, []int{0, 0, 0, 1}[i])
	}
	for i := 0; i < 4; i++ {
		yOnly = append(yOnly, ev{0, -1, 1, 4})
		yOnlyWant = append(yOnlyWant, []int{0, 0, 0, -1}[i])
	}
	cases = append(cases, revFixCase{"y-reversal-x-continuous", yOnly, yOnlyWant})
	micro, microWant := []ev{}, []int{}
	for i := 0; i < 8; i++ {
		axis := i % 2
		raw := 1
		if (i/2)%2 == 1 {
			raw = -1
		}
		micro = append(micro, ev{axis, raw, 1, 4})
		microWant = append(microWant, 0)
	}
	cases = append(cases, revFixCase{"micro-alternating-both-axes", micro, microWant})
	limit, limitWant := []ev{}, []int{}
	limit = append(limit, ev{0, 2147483647, 1, 16},
		ev{0, -2147483648, 1, 16})
	limitWant = append(limitWant, 134217727, -134217728)
	cases = append(cases, revFixCase{"signed-32bit-limits-64bit-mid", limit, limitWant})

	var input strings.Builder
	total := 0
	for _, c := range cases {
		for i, e := range c.events {
			reset := 0
			if i == 0 {
				reset = 1
			}
			input.WriteString(fmt.Sprintf("%d %d %d %d %d\n",
				e.axis, e.raw, e.num, e.den, reset))
			total++
		}
	}
	cmd := exec.Command(exePath)
	cmd.Stdin = strings.NewReader(input.String())
	result, err := cmd.Output()
	if err != nil {
		t.Fatalf("jalankan harness: %v", err)
	}
	lines := strings.Split(strings.ReplaceAll(string(result), "\r\n", "\n"), "\n")
	if len(lines) > 0 && strings.TrimSpace(lines[len(lines)-1]) == "" {
		lines = lines[:len(lines)-1]
	}
	if len(lines) != total {
		t.Fatalf("harness menghasilkan %d baris, diharapkan %d", len(lines), total)
	}
	idx := 0
	for _, c := range cases {
		for i, want := range c.want {
			got, err := strconv.Atoi(strings.TrimSpace(lines[idx]))
			if err != nil {
				t.Fatalf("parse %s[%d]: %v", c.label, i, err)
			}
			t.Logf("%s i=%d got=%d want=%d", c.label, i, got, want)
			if got != want {
				t.Errorf("%s[%d]: got=%d want=%d", c.label, i, got, want)
			}
			idx++
		}
	}
}

func TestMouseTimingAuditRHC12A(t *testing.T) {
	h := string(kernelHeader)
	mustContain(t, h,
		"uint32_t irq_tick;", "uint32_t packet_tick;",
		"uint32_t enqueue_tick;", "uint32_t dequeue_tick;",
		"uint32_t depth_enqueue;", "uint32_t depth_dequeue;",
		"sawit_mouse_irq_arrival_tick",
		"sawit_mouse_ipkt_min", "sawit_mouse_ipkt_max",
		"sawit_mouse_qwait_min", "sawit_mouse_qwait_max",
		"sawit_mouse_lat_min", "sawit_mouse_lat_max",
		"sawit_mouse_batch_last", "sawit_mouse_batch_max",
		"sawit_mouse_packets_per_tick_max",
		"sawit_mouse_same_tick_packets",
		"sawit_mouse_idle_start_tick")
	if strings.Contains(strings.ToLower(h), "rdtsc") {
		t.Fatal("timing audit harus memakai sawit_tick(), bukan RDTSC")
	}
	packetBody := functionBody(h, "static void sawit_mouse_packet(unsigned char b) {")
	mustContain(t, packetBody,
		"sawit_mouse_irq_arrival_tick = sawit_tick()",
		"sawit_mouse_last_packet_tick",
		"sawit_mouse_timing_add",
		"sawit_mouse_packets_this_tick")
	mustNotContain(t, packetBody, "sawit_buzzer", "sawit_serial_write")
	pushBody := functionBody(h, "static inline void sawit_input_push(")
	mustContain(t, pushBody, "enqueue_tick = sawit_tick()", "depth_enqueue")
	pollBody := functionBody(h, "static void sawit_input_poll(void) {")
	mustContain(t, pollBody,
		"dequeue_tick = sawit_tick()", "depth_dequeue",
		"sawit_mouse_batch_last", "sawit_mouse_batch_max")
	applyBody := functionBody(h, "static void sawit_mouse_apply(unsigned char flags,")
	mustContain(t, applyBody,
		"sawit_mouse_last_apply_tick = now",
		"sawit_mouse_last_latency", "sawit_mouse_lat_min")
	dumpBody := functionBody(h, "static inline void sawit_mouse_debug_dump_screen(void) {")
	mustContain(t, dumpBody,
		"[time] SEQ=", "QWAIT=", "IPKT=", "BATCH=",
		"QDEPTH=", "PTICK=", "LAT=", "SAME=", "IDLE=")
}
