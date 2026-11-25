package main

import (
	_ "embed"
	"errors"
	"fmt"
	"io"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
	"unicode"
)

//go:embed sawit_runtime.h
var runtimeHeader []byte

//go:embed sawit_kernel.h
var kernelHeader []byte

//go:embed boot/start.S
var bootStart []byte

//go:embed boot/linker.ld
var bootLinker []byte

var keywords = map[string]string{
	"tandan": "int", "pertalite": "float", "pertamax": "double", "buah": "char",
	"pelepah": "std::string", "panen": "bool", "rodok": "bool", "hutan": "void",
	// Tipe lebar tetap & qualifier (dipakai driver/MMIO).
	"keping8": "uint8_t", "keping16": "uint16_t", "keping32": "uint32_t", "keping64": "uint64_t",
	"alamat": "uintptr_t", "takTanda": "unsigned", "menguap": "volatile",
	"tetap": "const", "statis": "static", "luar": "extern", "segera": "inline",
	// Konstanta & operator tambahan.
	"kosong": "NULL", "seberapa": "sizeof", "rumpun": "enum", "serikat": "union", "sebutan": "typedef",
	"kalauPanen": "if", "kalauTidak": "else", "rapat": "switch", "kasus": "case",
	"muter": "for", "selama": "while", "pidato": "do", "janji": "while",
	"pulang": "break", "lanjutPidato": "continue", "lanjutOmonOmon": "continue",
	"setor": "return", "perkebunan": "class", "kopdes": "struct",
	"jalanProduksi": "public", "lahanPribadi": "private", "lahanPejabat": "protected",
	"wilayahKebun": "namespace", "imporBibit": "#include", "RUU": "#define",
	"PerPres": "#define", "bakarHutan": "new", "gusur": "delete",
	"sesuai": "true", "hoaks": "false",
	"relokasi": "goto", "panenUtama": "main",
	// Konstanta block device.
	"cakramRAM": "SAWIT_DEV_RAM", "cakramATA": "SAWIT_DEV_ATA",
}

var functions = map[string]string{
	"buzzer": "sawit_buzzer", "bungkam": "sawit_bungkam", "bukaSuara": "sawit_buka_suara",
	"demoMasyarakat": "sawit_demo_masyarakat", "pajak": "sawit_pajak", "MBG": "sawit_mbg",
	"nyawit": "sawit_nyawit", "cair": "sawit_cair", "beli": "sawit_beli", "jual": "sawit_jual",
	"rampas": "sawit_rampas", "sita": "sawit_rampas",
	"bersihkanLayar": "sawit_bersihkan_layar",
	// Input — "sadap" menyadap stdin / port keyboard.
	"sadap": "sawit_sadap", "sadapBaris": "sawit_sadap_baris",
	"sadapKarakter": "sawit_sadap_karakter", "sadapSisa": "sawit_sadap_sisa",
	"tutupTelinga": "sawit_tutup_telinga", "bukaTelinga": "sawit_buka_telinga",
	// String & konversi.
	"samaKata": "sawit_sama_kata", "panjangKata": "sawit_panjang_kata",
	"terjemahAngka": "sawit_terjemah_angka", "salinKata": "sawit_salin_kata",
	// Primitif kernel (x86, GCC/Clang).
	"semprot": "sawit_outb", "hisap": "sawit_inb",
	"kunciInterupsi": "sawit_cli", "bukaInterupsi": "sawit_sti",
	"hentiMesin": "sawit_hlt", "tulisLayar": "sawit_tulis_layar",
	"tulisWarna": "sawit_tulis_warna", "tulisSerial": "sawit_serial_write",
	"pasangMesin": "sawit_pasang_mesin", "tunda": "sawit_tunda",
	"bacaTick": "sawit_tick", "gentar": "sawit_panic",
	// USB UHCI Stage 7: explicit first-device descriptor smoke test.
	"ujiUSBUHCI":          "sawit_usb_uhci_stage7_test_first_device",
	"jumlahUSBUHCI":       "sawit_usb_uhci_count",
	"pindaiPCIUSB":        "sawit_usb_pci_scan",
	"jumlahPCIUSB":        "sawit_usb_pci_total",
	"jumlahKandidatUHCI":  "sawit_usb_pci_uhci_count",
	"cetakInventarisUSB":  "sawit_usb_pci_print_inventory",
	"inisialisasiUSBUHCI": "sawit_usb_uhci_initialize_manual",
	"infoMultiboot":       "sawit_mb_ok", "infoRAM": "sawit_mb_ram_kb",
	"infoPetaMemori":        "sawit_mb_largest_usable",
	"nyalakanUlang":         "sawit_nyalakan_ulang",
	"sadapScancode":         "sawit_sadap_scancode",
	"diagPapanKetik":        "sawit_keyboard_debug_dump_screen",
	"diagMouse":             "sawit_mouse_debug_dump_screen",
	"diagMouseId":           "sawit_mouse_id_probe_screen",
	"aturSensitivitasMouse": "sawit_mouse_set_sensitivity",
	"idleMouse":             "sawit_mouse_idle_mark_screen",
	"ukuranBlok":            "sawit_blok_ukuran",
	"pasangHalaman":         "sawit_paging_init", "halamanAktif": "sawit_paging_ok",
	"frameTotal": "sawit_pmm_total", "frameBebas": "sawit_pmm_free",
	"mintaFrame": "sawit_pmm_alloc_frame", "kembalikanFrame": "sawit_pmm_free_frame",
	"prosesBaru": "sawit_process_create", "prosesYield": "sawit_yield",
	"prosesKeluar": "sawit_process_exit", "prosesId": "sawit_process_current_id",
	"prosesJumlah": "sawit_process_count", "panggilSistem": "sawit_syscall",
	// Userland (ring 3).
	"prosesUserBaru": "sawit_user_spawn", "prosesUserJumlah": "sawit_user_count",
	"prosesRing": "sawit_current_ring",
	// Penyimpanan: block device + filesystem + layanan syscall.
	"pasangCakram": "sawit_ata_init", "adaCakram": "sawit_blk_ok",
	"sektorCakram": "sawit_blk_sectors", "bacaSektor": "sawit_blk_read",
	"tulisSektor":  "sawit_blk_write",
	"formatCakram": "sawit_fs_format", "pasangBerkas": "sawit_fs_mount",
	"formatCakramATA": "sawit_fs_format_ata", "pasangBerkasATA": "sawit_fs_mount_ata",
	"pasangContohELF": "sawit_fs_install_sample", "jalankanBerkas": "sawit_exec",
	"layananJalankan": "sawit_sys_exec",
	"terpasangBerkas": "sawit_fs_mounted", "blokTotal": "sawit_fs_total_blocks",
	"blokBebas": "sawit_fs_free_blocks", "buatBerkas": "sawit_fs_create",
	"bukaBerkas": "sawit_fs_open", "bacaBerkas": "sawit_fs_read",
	"tulisBerkas": "sawit_fs_write", "hapusBerkas": "sawit_fs_remove",
	"ukuranBerkas": "sawit_fs_size", "daftarBerkas": "sawit_fs_list",
	"layananBaca": "sawit_sys_read", "layananTulis": "sawit_sys_write",
	"layananBuka": "sawit_sys_open", "layananDaftar": "sawit_sys_list",
	// Desktop (tahap 4b): framebuffer, tetikus, scheduler, window manager.
	"grafisAktif": "sawit_fb_ok", "grafisInfo": "sawit_fb_status_get",
	"sumberFramebuffer": "sawit_fb_source_get", "cobaVbe": "sawit_vbe_start",
	"infoFramebuffer": "sawit_fb_dump",
	"lebarLayar":      "sawit_fb_get_width", "kedalamanLayar": "sawit_fb_get_bpp",
	"tinggiLayar": "sawit_fb_get_height", "warna": "sawit_rgb",
	"tapisLayar": "sawit_fb_clear", "lukisKotak": "sawit_fb_rect",
	"lukisTeks": "sawit_fb_text", "susunTeks": "sawit_sedia_teks",
	"pasangTetikus": "sawit_mouse_init", "tetikusX": "sawit_mouse_x_get",
	"tetikusY": "sawit_mouse_y_get", "tetikusTombol": "sawit_mouse_buttons_get",
	"aktifkanPreemptif": "sawit_preempt_start", "matikanPreemptif": "sawit_preempt_stop",
	"preemptifAktif": "sawit_preempt_active",
	"jendelaBaru":    "sawit_wm_add", "jendelaPindah": "sawit_wm_move",
	"jendelaLukis": "sawit_wm_draw", "mulaiDesktop": "sawit_wm_start",
	"mulaiDesktopTeks": "sawit_tdesktop_start", "lukisDesktopTeks": "sawit_tdesktop_draw",
	"pindahKursorTeks":          "sawit_tdesktop_move",
	"pindahMenuTeks":            "sawit_tdesktop_select",
	"hentikanDesktop":           "sawit_wm_stop",
	"hentikanDesktopTeks":       "sawit_tdesktop_stop",
	"aktifkanKonsolFramebuffer": "sawit_fb_console_enable",
	"saringTetikus":             "sawit_mouse_poll",
}

var buildAliases = map[string]string{
	"AMDAL.txt": "CMakeLists.txt", "SuratIzinTanam": "Makefile", "ProposalKebun": "meson.build",
	"ProyekStrategisNasional": "BUILD.bazel", "IzinTambang.txt": "conanfile.txt", "antekModal.json": "vcpkg.json",
}

func isIdentStart(r rune) bool { return r == '_' || unicode.IsLetter(r) }
func isIdentPart(r rune) bool  { return r == '_' || unicode.IsLetter(r) || unicode.IsDigit(r) }

func transpile(source string) string { return transpileMode(source, false) }

func transpileMode(source string, freestanding bool) string {
	var out strings.Builder
	if freestanding {
		out.WriteString("#define SAWIT_FREESTANDING\n")
	}
	out.WriteString("#include \"sawit_runtime.h\"\n\n")
	runes := []rune(source)
	for i := 0; i < len(runes); {
		if runes[i] == '/' && i+1 < len(runes) && runes[i+1] == '/' {
			start := i
			i += 2
			for i < len(runes) && runes[i] != '\n' {
				i++
			}
			out.WriteString(string(runes[start:i]))
			continue
		}
		if runes[i] == '/' && i+1 < len(runes) && runes[i+1] == '*' {
			start := i
			i += 2
			for i+1 < len(runes) && !(runes[i] == '*' && runes[i+1] == '/') {
				i++
			}
			if i+1 < len(runes) {
				i += 2
			} else {
				i = len(runes)
			}
			out.WriteString(string(runes[start:i]))
			continue
		}
		if runes[i] == '"' || runes[i] == '\'' {
			quote, start := runes[i], i
			i++
			for i < len(runes) {
				if runes[i] == '\\' {
					i += 2
					continue
				}
				i++
				if runes[i-1] == quote {
					break
				}
			}
			if i > len(runes) {
				i = len(runes)
			}
			out.WriteString(string(runes[start:i]))
			continue
		}
		if isIdentStart(runes[i]) {
			start := i
			i++
			for i < len(runes) && isIdentPart(runes[i]) {
				i++
			}
			word := string(runes[start:i])
			if replacement, ok := keywords[word]; ok {
				word = replacement
			} else if replacement, ok := functions[word]; ok {
				word = replacement
			}
			out.WriteString(word)
			continue
		}
		out.WriteRune(runes[i])
		i++
	}
	return out.String()
}

func compilerFor(source, requested string) (string, error) {
	if requested != "" {
		return requested, nil
	}
	candidates := []string{"gcc", "clang", "g++", "clang++"}
	if strings.HasSuffix(source, ".sawitpp") {
		candidates = []string{"g++", "clang++", "gcc", "clang"}
	}
	for _, candidate := range candidates {
		if path, err := exec.LookPath(candidate); err == nil {
			return path, nil
		}
	}
	return "", errors.New("compiler tidak ditemukan; pasang GCC/Clang/MSVC atau gunakan --compiler")
}

func compile(source, output, requested string, keep, freestanding, multiboot bool) error {
	if multiboot && runtime.GOOS == "windows" && requested == "" {
		return errors.New("mode --multiboot menghasilkan ELF32; gunakan WSL/Linux atau berikan --compiler cross-toolchain (contoh: i686-elf-gcc)")
	}
	compiler, err := compilerFor(source, requested)
	if err != nil {
		return err
	}
	data, err := os.ReadFile(source)
	if err != nil {
		return err
	}
	tmpDir, err := os.MkdirTemp(filepath.Dir(source), ".sawit-build-")
	if err != nil {
		return err
	}
	if !keep {
		defer os.RemoveAll(tmpDir)
	}
	ext := ".c"
	if strings.HasSuffix(source, ".sawitpp") {
		ext = ".cpp"
	}
	generated := filepath.Join(tmpDir, "program"+ext)
	if err := os.WriteFile(generated, []byte(transpileMode(string(data), freestanding)), 0644); err != nil {
		return err
	}
	if err := os.WriteFile(filepath.Join(tmpDir, "sawit_runtime.h"), runtimeHeader, 0644); err != nil {
		return err
	}
	if err := os.WriteFile(filepath.Join(tmpDir, "sawit_kernel.h"), kernelHeader, 0644); err != nil {
		return err
	}
	startPath := ""
	linkerPath := ""
	if multiboot {
		startPath = filepath.Join(tmpDir, "start.S")
		linkerPath = filepath.Join(tmpDir, "linker.ld")
		if err := os.WriteFile(startPath, bootStart, 0644); err != nil {
			return err
		}
		if err := os.WriteFile(linkerPath, bootLinker, 0644); err != nil {
			return err
		}
	}
	if output == "" {
		output = strings.TrimSuffix(source, filepath.Ext(source))
		if multiboot {
			output += ".elf"
		} else if runtime.GOOS == "windows" {
			output += ".exe"
		}
	}
	buildArgs := []string{}
	if multiboot {
		buildArgs = append(buildArgs, "-m32", "-ffreestanding", "-fno-builtin",
			"-fno-stack-protector", "-fno-pie", "-no-pie", "-fno-rtti",
			"-fno-exceptions", "-mno-sse", "-mno-mmx", "-mno-80387", "-msoft-float", "-nostdlib")
		buildArgs = append(buildArgs, "-I", tmpDir, "-T", linkerPath,
			startPath, generated, "-lgcc")
	} else {
		buildArgs = append(buildArgs, generated, "-I", tmpDir)
		if freestanding {
			buildArgs = append(buildArgs,
				"-ffreestanding", "-fno-builtin", "-fno-stack-protector",
				"-fno-pie", "-no-pie", "-mno-sse", "-mno-mmx", "-mno-80387", "-msoft-float", "-nostdlib", "-Wl,-e,main")
		}
	}
	buildArgs = append(buildArgs, "-o", output)
	cmd := exec.Command(compiler, buildArgs...)
	cmd.Stdout, cmd.Stderr = os.Stdout, os.Stderr
	return cmd.Run()
}

func runProgram(source, compiler string, args []string) error {
	suffix := ""
	if runtime.GOOS == "windows" {
		suffix = ".exe"
	}
	tmp, err := os.CreateTemp(filepath.Dir(source), ".sawit-run-*"+suffix)
	if err != nil {
		return err
	}
	output := tmp.Name()
	tmp.Close()
	os.Remove(output)
	defer os.Remove(output)
	if err := compile(source, output, compiler, false, false, false); err != nil {
		return err
	}
	cmd := exec.Command(output, args...)
	cmd.Stdout, cmd.Stderr, cmd.Stdin = os.Stdout, os.Stderr, os.Stdin
	return cmd.Run()
}

func canonicalAMDAL() string {
	binary := "sawit"
	if runtime.GOOS == "windows" {
		binary = "sawit.exe"
	}
	return `cmake_minimum_required(VERSION 3.20)
project(SawitProject C)

set(SAWIT_EXECUTABLE ${CMAKE_CURRENT_SOURCE_DIR}/` + binary + `)
set(SAWIT_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/src/main.sawit)
set(SAWIT_GENERATED ${CMAKE_CURRENT_BINARY_DIR}/main.c)

add_custom_command(
    OUTPUT ${SAWIT_GENERATED}
    COMMAND ${SAWIT_EXECUTABLE} transpile ${SAWIT_SOURCE} -o ${SAWIT_GENERATED}
    DEPENDS ${SAWIT_SOURCE} ${SAWIT_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/sawit_runtime.h
    VERBATIM
)
add_executable(panen ${SAWIT_GENERATED})
target_include_directories(panen PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
`
}

func initProject(dir string, force bool) error {
	if dir == "" {
		dir = "."
	}
	dir, _ = filepath.Abs(dir)
	marker := filepath.Join(dir, ".sawit-project")
	if _, err := os.Stat(marker); err == nil && !force {
		return errors.New("proyek Sawit sudah ada; gunakan --force")
	}
	for _, sub := range []string{"src", "build"} {
		if err := os.MkdirAll(filepath.Join(dir, sub), 0755); err != nil {
			return err
		}
	}
	mainSource := "imporBibit <stdio.h>\n\ntandan panenUtama() {\n    buzzer(\"Halo dari proyek Sawit!\\n\");\n    setor 0;\n}\n"
	if err := os.WriteFile(filepath.Join(dir, "src", "main.sawit"), []byte(mainSource), 0644); err != nil {
		return err
	}
	if err := os.WriteFile(filepath.Join(dir, "sawit_runtime.h"), runtimeHeader, 0644); err != nil {
		return err
	}
	if err := os.WriteFile(filepath.Join(dir, "sawit_kernel.h"), kernelHeader, 0644); err != nil {
		return err
	}
	if err := os.MkdirAll(filepath.Join(dir, "boot"), 0755); err != nil {
		return err
	}
	if err := os.WriteFile(filepath.Join(dir, "boot", "start.S"), bootStart, 0644); err != nil {
		return err
	}
	if err := os.WriteFile(filepath.Join(dir, "boot", "linker.ld"), bootLinker, 0644); err != nil {
		return err
	}
	self, err := os.Executable()
	if err == nil {
		binary := "sawit"
		if runtime.GOOS == "windows" {
			binary = "sawit.exe"
		}
		_ = copyFile(self, filepath.Join(dir, binary))
	}
	if err := os.WriteFile(filepath.Join(dir, "AMDAL.txt"), []byte(canonicalAMDAL()), 0644); err != nil {
		return err
	}
	shim := "cmake_minimum_required(VERSION 3.20)\nproject(SawitProject C)\ninclude(${CMAKE_CURRENT_LIST_DIR}/AMDAL.txt)\n"
	if err := os.WriteFile(filepath.Join(dir, "CMakeLists.txt"), []byte(shim), 0644); err != nil {
		return err
	}
	return os.WriteFile(marker, []byte("Sawit project v0.2\n"), 0644)
}

func copyFile(from, to string) error {
	in, err := os.Open(from)
	if err != nil {
		return err
	}
	defer in.Close()
	out, err := os.Create(to)
	if err != nil {
		return err
	}
	defer out.Close()
	_, err = io.Copy(out, in)
	return err
}

func audit(path string, fix bool) error {
	if path == "" {
		path = "AMDAL.txt"
	}
	data, err := os.ReadFile(path)
	if err != nil {
		return err
	}
	required := []string{"cmake_minimum_required", "project(", "add_custom_command", "add_executable", "target_include_directories"}
	missing := []string{}
	text := string(data)
	for _, item := range required {
		if !strings.Contains(text, item) {
			missing = append(missing, item)
		}
	}
	if len(missing) == 0 {
		fmt.Println("AMDAL.txt: struktur valid.")
	} else {
		fmt.Printf("AMDAL.txt: bagian kurang: %s\n", strings.Join(missing, ", "))
	}
	if fix {
		backup := path + ".bak"
		if err := os.WriteFile(backup, data, 0644); err != nil {
			return err
		}
		if err := os.WriteFile(path, []byte(canonicalAMDAL()), 0644); err != nil {
			return err
		}
		fmt.Printf("AMDAL.txt dirapikan; cadangan: %s\n", backup)
	}
	if len(missing) > 0 && !fix {
		return errors.New("audit menemukan struktur AMDAL yang belum lengkap")
	}
	return nil
}

func option(args []string, name string) string {
	for i := 0; i+1 < len(args); i++ {
		if args[i] == name {
			return args[i+1]
		}
	}
	return ""
}

func sourceArg(args []string) string {
	for i := 0; i < len(args); i++ {
		arg := args[i]
		if arg == "-o" || arg == "--compiler" {
			i++ // lewati nilai opsi
			continue
		}
		if arg == "--freestanding" || arg == "--multiboot" || arg == "--keep-generated" || arg == "--force" || arg == "--fix" {
			continue
		}
		if strings.HasPrefix(arg, "-") {
			continue
		}
		return arg
	}
	return ""
}

func main() {
	if len(os.Args) < 2 {
		fmt.Println("Usage: sawit <transpile|build|run|init|audit> ...")
		os.Exit(2)
	}
	command, args := os.Args[1], os.Args[2:]
	var err error
	switch command {
	case "transpile":
		source := sourceArg(args)
		if source == "" {
			err = errors.New("source .sawit wajib diisi")
		} else {
			data, e := os.ReadFile(source)
			err = e
			if err == nil {
				kernelMode := contains(args, "--freestanding") || contains(args, "--multiboot")
				result := transpileMode(string(data), kernelMode)
				if output := option(args, "-o"); output != "" {
					err = os.WriteFile(output, []byte(result), 0644)
				} else {
					fmt.Print(result)
				}
			}
		}
	case "build":
		source := sourceArg(args)
		if source == "" {
			err = errors.New("source .sawit wajib diisi")
		} else {
			freestanding := contains(args, "--freestanding") || contains(args, "--multiboot")
			err = compile(source, option(args, "-o"), option(args, "--compiler"),
				contains(args, "--keep-generated"), freestanding, contains(args, "--multiboot"))
		}
	case "run":
		if contains(args, "--freestanding") || contains(args, "--multiboot") {
			err = errors.New("mode --freestanding/--multiboot tidak bisa di-run; gunakan: sawit build")
			break
		}
		source := sourceArg(args)
		if source == "" {
			err = errors.New("source .sawit wajib diisi")
		} else {
			programArgs := []string{}
			for i, arg := range args {
				if arg == "--" {
					programArgs = args[i+1:]
					break
				}
			}
			err = runProgram(source, option(args, "--compiler"), programArgs)
		}
	case "init":
		dir := sourceArg(args)
		err = initProject(dir, contains(args, "--force"))
		if err == nil {
			fmt.Printf("Proyek Sawit dibuat di %s\n", dir)
		}
	case "audit":
		path := sourceArg(args)
		err = audit(path, contains(args, "--fix"))
	default:
		err = fmt.Errorf("perintah tidak dikenal: %s", command)
	}
	if err != nil {
		fmt.Fprintln(os.Stderr, "sawit:", err)
		os.Exit(1)
	}
}

func contains(args []string, wanted string) bool {
	for _, arg := range args {
		if arg == wanted {
			return true
		}
	}
	return false
}
