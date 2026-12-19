#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace prototype_research {
namespace exe_startup {

// --- Evidence / scope -------------------------------------------------------
// Observed (Ghidra decompile + REA inventory, prototypef.exe x86 PE image base
// 0x00400000, SHA-256 6d5b92b9...d548, 159 procedures):
//   entry 0x004025B7 -> ___security_init_cookie(); ___tmainCRTStartup();
//   CRT 0x004022F6 (__tmainCRTStartup) initializes runtime, parses command line
//   and show-window, then calls FUN_004012D0(0x400000, 0, cmdLine, showWindow)
//   and exits with its result (observed call at 0x00402431).
//   FUN_004012D0 (0x004012D0, body 0x004012D0..0x00401C71) is the WinMain-like
//   startup modeled below. Source-path strings in the binary name
//   "..\\..\\..\\code\\main\\mainwin32.cpp" (string evidence, not a build proof).
//
// Proven by raw instructions (independent check, prototypef.exe D331):
//   * The EXE expects caller-cleanup/cdecl at its indirect call sites: 0x4019F2
//     `add esp,8` cleans the extra SystemParametersInfo dword plus the
//     EngineInitialize argument; Keyboard uses add esp,0x14, Mouse add esp,0xC,
//     Service+Focus share one add esp,0xC. DLL-side compliance is NOT proven.
//   * The 3-DWORD context is contiguous at base+0x6C/+0x70/+0x74 and the call
//     passes &field[0]. Field +0x00 comes from the fourth CRT argument
//     (wShowWindow / nCmdShow), +0x04 and +0x08 are the CreateWindowExA HWND.
//   * EngineTerminate is resolved and null-tested but never called in this path.
//   * DAT_00403230 = "f.dll", DAT_00403240 = "Tool" (raw data).
//
// NOT proven / hypothesis:
//   * Exact C signatures of the six engine exports; the typedefs below mirror
//     observed argument counts and EXE-side cleanup only.
//   * How the DLL interprets the context fields or whether it honours cdecl.
//   * CRT details (security cookie, initterm, SEH, _acmdln parsing) are
//     summarized, not line-modeled.
//
// Last proven boundary for indirect calls (this model):
//   - GetProcAddress returns a non-null address for each of the 6 named exports.
//   - The code then calls EngineInitialize(&payload) once, and inside the loop
//     calls EngineKeyboardService / EngineMouseService / EngineService /
//     EngineWindowFocus with arguments visible at the EXE call sites.
//   Anything beyond those call sites (inside the DLL) is outside this evidence.

struct EngineInitPayload {
    // Observed contiguous layout at base+0x6C/+0x70/+0x74; the pointer passed
    // to EngineInitialize is &show_window (0x4019DD lea edx,[esp+0x70]).
    int show_window = 0;                // fourth CRT arg, EAX at 0x402428
    void* window_handle = nullptr;      // CreateWindowExA result, EBP at 0x40198B
    void* window_handle_2 = nullptr;    // same HWND stored twice
};

struct WindowClassInfo {
    unsigned int style = 0;
    void* instance = nullptr;
    const char* class_name = nullptr;
};

struct WindowCreateInfo {
    const char* class_name = nullptr;
    const char* title = nullptr;
    unsigned int style = 0;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    void* instance = nullptr;
};

struct Msg {
    unsigned int message = 0;
    unsigned int wParam = 0;
    unsigned int lParam = 0;
};

enum class StartupResult : int {
    Ok = 0,
    Error = -1,
    Exited = 1, // model-only: represents _exit(0) at end of message loop
};

// Typedefs mirror the argument counts and the EXE-side caller cleanup proven
// by raw instructions. DLL-side ABI compliance remains unproven.
using EngineInitializeFn = int (*)(EngineInitPayload* payload);
using EngineTerminateFn = int (*)();
using EngineServiceFn = int (*)(unsigned int quit_flag, unsigned int inactive);
using EngineKeyboardServiceFn = int (*)(unsigned int msg, unsigned int wParam,
                                        unsigned int lParam, unsigned int caps,
                                        unsigned int num);
using EngineMouseServiceFn = int (*)(unsigned int msg, unsigned int wParam,
                                     unsigned int lParam);
using EngineWindowFocusFn = int (*)(unsigned int has_focus);

struct StartupServices {
    virtual ~StartupServices() = default;

    // --- CRT/entry boundary (modeled) ---
    virtual void security_init_cookie() = 0;
    // Returns command line / show-window as observed inputs to FUN_004012D0.
    virtual const char* command_line() = 0;
    virtual int show_window_cmd() = 0;
    virtual void* exe_module() = 0; // HMODULE param_1, observed as 0x400000 from CRT

    // --- Win32 / runtime primitives used by FUN_004012D0 ---
    virtual void get_module_file_name(void* module, char* out, unsigned int size) = 0;
    virtual void get_full_path_name(const char* file, char* out, unsigned int size) = 0;
    virtual void* find_existing_window(const char* class_name, const char* title) = 0;
    virtual void show_window(void* hwnd, int cmd) = 0;
    virtual void set_foreground_window(void* hwnd) = 0;
    virtual void set_current_directory(const char* path) = 0;

    virtual void* load_library(const char* name) = 0;
    virtual unsigned int get_last_error() = 0;
    virtual void* get_proc_address(void* module, const char* name) = 0;
    virtual void free_library(void* module) = 0;

    virtual void register_class(const WindowClassInfo& info) = 0;
    virtual int get_system_metrics(int index) = 0;
    virtual void adjust_window_rect(int& width, int& height, unsigned int style) = 0;
    virtual void* create_window(const WindowCreateInfo& info) = 0;
    virtual void system_parameters_info_store() = 0; // 3x SystemParametersInfoA observed
    virtual void apply_system_parameters_filter(int enable) = 0; // FUN_004010d0
    virtual void destroy_window(void* hwnd) = 0;
    virtual void unregister_class(const char* class_name, void* instance) = 0;

    virtual short get_key_state(int vk) = 0; // 0x14 caps, 0x90 num
    virtual bool peek_message(Msg& out) = 0;  // PeekMessageA(..., PM_REMOVE)
    virtual void translate_and_dispatch(const Msg& msg) = 0;
    virtual bool screen_to_client(void* hwnd, unsigned int& lparam_xy) = 0;

    virtual void report_error(const char* context, const char* dll_name,
                              const char* detail, unsigned int code,
                              bool batch_mode) = 0;
    virtual void debug_string(const char* text) = 0;
    virtual void engine_exit(int code) = 0; // models _exit(0)
};

struct StartupState {
    StartupResult result = StartupResult::Error;
    void* engine_module = nullptr;
    void* window = nullptr;
    bool batch_mode = false;
    bool initialize_called = false;
    bool window_focus_called = false;
    int last_service_result = 0;
};

static const char* kRequiredExports[6] = {
    "EngineInitialize",
    "EngineTerminate",
    "EngineService",
    "EngineKeyboardService",
    "EngineMouseService",
    "EngineWindowFocus",
};

// --- Small string helpers (modeled after observed EXE behavior) --------------
// Observed: copies path, strips extension by backing up over "f.dll" pattern,
// then appends "engine", optional tool suffix, then ".dll" suffix.
// The real code uses CRT/string routines; this is a readable model of the
// observed effect, not a byte-exact reimplementation.
inline void build_engine_dll_name(const char* exe_full_path_no_ext,
                                  const char* command_line,
                                  char* out, std::size_t out_size) {
    // exe_full_path_no_ext is local_1000[-1] = '\0' then copied base path.
    std::snprintf(out, out_size, "%s", exe_full_path_no_ext);
    // Observed: locate '.' from end and back up while matching "f.dll" tail,
    // then write "engine" at that position.
    char* dot = std::strrchr(out, '.');
    if (dot) *dot = '\0';
    std::strncat(out, "engine", out_size - std::strlen(out) - 1);
    if (command_line && std::strstr(command_line, "tool") != nullptr) {
        // Observed: appends DAT_00403240 (tool suffix) when "tool" in cmdline.
        std::strncat(out, "tool", out_size - std::strlen(out) - 1);
    }
    // Observed: appends DAT_00403230 (".dll" suffix in effect).
    std::strncat(out, ".dll", out_size - std::strlen(out) - 1);
}

inline void derive_window_names(const char* exe_dir_path,
                                char* class_name, std::size_t class_size,
                                char* title, std::size_t title_size) {
    std::snprintf(class_name, class_size, "%s", exe_dir_path);
    char* dot = std::strrchr(class_name, '.');
    if (dot) {
        // Observed: strchr(...,'.'); copy "WindowClass" to (dot-1) position.
        std::snprintf(dot - 1, class_size - static_cast<std::size_t>(dot - 1 - class_name),
                      "%s", "WindowClass");
    } else {
        std::strncat(class_name, "WindowClass", class_size - std::strlen(class_name) - 1);
    }
    std::snprintf(title, title_size, "%s", exe_dir_path);
    char* tdot = std::strrchr(title, '.');
    if (tdot && tdot != title) tdot[-1] = '\0';
}

// Observed helper FUN_00401240: returns 1 for fullscreen-ish mode? Used to pick
// metrics/size. We keep it injectable through a service seam in tests by passing
// a value in through StartupServices::get_system_metrics usage; here we model the
// observed control flow: mode 1 => screen metrics, else 800x450.
inline void compute_window_size(StartupServices& svc, int mode,
                                int& width, int& height) {
    if (mode == 1) {
        width = svc.get_system_metrics(0);  // SM_CXSCREEN observed
        height = svc.get_system_metrics(1); // SM_CYSCREEN observed
    } else {
        width = 800;
        height = 0x1c2; // 450 observed
    }
}

inline unsigned int window_style_for_mode(int mode) {
    // Observed: mode==0 -> 0x81080008, mode==1 -> 0x80000000, mode==2 -> 0x80008
    if (mode == 0) return 0x81080008u;
    if (mode == 1) return 0x80000000u;
    if (mode == 2) return 0x00080008u;
    return 0;
}

// Modeled FUN_004012D0 (0x004012D0). Returns StartupResult; Error maps to the
// observed -1 returns, Ok maps to the observed 0 return on early init failure
// cleanup path, Exited maps to the observed _exit(0) after loop.
inline StartupResult run_exe_startup(StartupServices& svc, StartupState& out) {
    out = StartupState{};

    // --- early network probe (observed) ---
    // Ghidra shows: WSAStartup(2), socket/connect to 127.0.0.1:0x6987, recv 0x80
    // bytes, closesocket. Errors from this probe are not observed to abort startup
    // in decompile (socket error -> WSACleanup only). We keep this as an explicit
    // seam only if needed; the injectable surface below models the decisions that
    // affect control flow. (Hypothesis: probe is best-effort.)
    // Not calling a network seam here keeps the model focused on the requested
    // startup/loading/window/loop path.

    const char* cmdline = svc.command_line();
    void* module = svc.exe_module();
    int show_cmd = svc.show_window_cmd();

    char module_name[260] = {};
    char full_path[260] = {};
    svc.get_module_file_name(module, module_name, sizeof(module_name));
    svc.get_full_path_name(module_name, full_path, sizeof(full_path));

    // Observed: local_1000[-1] = '\0'; then derive dll/class/title names.
    // We model path handling with explicit helpers.
    // Observed: local_1000[-1] = '\0' splits directory from filename; dll name
    // is built from filename by backing up over "f.dll" tail and appending
    // "engine" + optional "tool" + ".dll" (see exe-startup.txt 0x0040164e..0x004016d8).
    // This is a readable model of that effect (not byte-exact string surgery).
    char dll_name[260] = {};
    {
        const char* last_sep = std::strrchr(full_path, '\\');
        const char* last_sep_fwd = std::strrchr(full_path, '/');
        if (last_sep_fwd && (!last_sep || last_sep_fwd > last_sep)) last_sep = last_sep_fwd;
        const char* dir_end = last_sep ? (last_sep + 1) : full_path;
        std::snprintf(dll_name, sizeof(dll_name), "%.*sengine%s.dll",
                      static_cast<int>(dir_end - full_path), full_path,
                      (cmdline && std::strstr(cmdline, "tool")) ? "tool" : "");
    }

    char class_name[260] = {};
    char title[260] = {};
    derive_window_names(full_path, class_name, sizeof(class_name), title, sizeof(title));

    // Observed: single-instance check by FindWindowExA(class,title).
    void* existing = svc.find_existing_window(class_name, title);
    if (existing) {
        svc.show_window(existing, 5); // SW_SHOW observed
        svc.set_foreground_window(existing);
        out.result = StartupResult::Ok;
        return out.result;
    }

    svc.set_current_directory(full_path); // observed: SetCurrentDirectoryA(local_980)

    const bool batch_mode = (cmdline && std::strstr(cmdline, "batchmode") != nullptr);
    out.batch_mode = batch_mode;
    // Observed: exporthelpfile/exportschema without batchmode forces batch_mode and warns.

    void* engine = svc.load_library(dll_name);
    out.engine_module = engine;
    if (!engine) {
        unsigned int err = svc.get_last_error();
        svc.report_error("load_library", dll_name, cmdline, err, batch_mode);
        out.result = StartupResult::Error;
        return out.result;
    }

    // Observed order: EngineInitialize, EngineTerminate, EngineService,
    // EngineKeyboardService, EngineMouseService, EngineWindowFocus.
    void* procs[6] = {};
    for (int i = 0; i < 6; ++i) {
        procs[i] = svc.get_proc_address(engine, kRequiredExports[i]);
    }
    for (int i = 0; i < 6; ++i) {
        if (!procs[i]) {
            svc.report_error("missing_export", dll_name, kRequiredExports[i], 0, batch_mode);
            svc.free_library(engine);
            out.engine_module = nullptr;
            out.result = StartupResult::Error;
            return out.result;
        }
    }

    auto engine_initialize = reinterpret_cast<EngineInitializeFn>(procs[0]);
    // EngineTerminate (procs[1]) is fetched but not observed called in this path.
    auto engine_service = reinterpret_cast<EngineServiceFn>(procs[2]);
    auto engine_keyboard = reinterpret_cast<EngineKeyboardServiceFn>(procs[3]);
    auto engine_mouse = reinterpret_cast<EngineMouseServiceFn>(procs[4]);
    auto engine_window_focus = reinterpret_cast<EngineWindowFocusFn>(procs[5]);

    // Observed: RegisterClassA, compute mode/size/style, AdjustWindowRect,
    // CreateWindowExA, ShowWindow when not batchmode.
    svc.register_class(WindowClassInfo{0x23u, module, class_name});
    const int mode = 0; // FUN_00401240() observed; mode selection not modeled here.
    int w = 0, h = 0;
    compute_window_size(svc, mode, w, h);
    unsigned int style = window_style_for_mode(mode);
    svc.adjust_window_rect(w, h, style);
    WindowCreateInfo wci{class_name, "Prototype", style, static_cast<int>(0x80000000u),
                         static_cast<int>(0x80000000u), w, h, module};
    void* hwnd = svc.create_window(wci);
    out.window = hwnd;
    if (!batch_mode) {
        svc.show_window(hwnd, show_cmd);
    }

    // Observed: 3x SystemParametersInfoA store, FUN_004010d0(0) (disable/filter).
    svc.system_parameters_info_store();
    svc.apply_system_parameters_filter(0);

    EngineInitPayload payload{show_cmd, hwnd, hwnd};
    // --- LAST PROVEN BOUNDARY (indirect call): EngineInitialize(&payload) ---
    int init_rc = engine_initialize(&payload);
    out.initialize_called = true;

    // Observed: success/failure decided by low byte == 0.
    if (static_cast<char>(init_rc) == '\0') {
        if (!batch_mode) {
            svc.debug_string("Early exit while running the game, errors have probably happened.\n");
        }
        svc.apply_system_parameters_filter(1); // FUN_004010d0(1) restore
        svc.destroy_window(hwnd);
        svc.unregister_class(class_name, module);
        svc.debug_string("Game has successfully terminated. All is well.\n");
        svc.free_library(engine);
        out.engine_module = nullptr;
        out.result = StartupResult::Ok; // observed: returns 0
        return out.result;
    }

    // Observed loop state: quit flag starts false (Ghidra shows local_100c derived
    // from pointer high bytes - oddity; logical effect is "not quitting").
    bool quit = false;
    for (;;) {
        if (quit) break; // observed top-of-loop check
        const unsigned int caps = (svc.get_key_state(0x14) != 0) ? 1u : 0u; // VK_CAPITAL
        const unsigned int num = (svc.get_key_state(0x90) != 0) ? 1u : 0u;  // VK_NUMLOCK
        Msg msg{};
        while (svc.peek_message(msg)) {
            if (msg.message == 0x0012) { // WM_QUIT
                quit = true;
                break;
            }
            if (msg.message == 0x0101 || msg.message == 0x0100) { // WM_KEYUP/WM_KEYDOWN
                engine_keyboard(msg.message, msg.wParam, msg.lParam, caps, num);
            } else if (msg.message == 0x0200 || msg.message == 0x0201 || msg.message == 0x0202 ||
                       msg.message == 0x0204 || msg.message == 0x0205 ||
                       msg.message == 0x0207 || msg.message == 0x0208) {
                engine_mouse(msg.message, msg.wParam, msg.lParam);
            } else if (msg.message == 0x020A) { // WM_MOUSEWHEEL
                unsigned int xy = msg.lParam;
                if (svc.screen_to_client(hwnd, xy)) {
                    // service updates xy in-place (observed ScreenToClient adjusts point)
                }
                engine_mouse(msg.message, msg.wParam, xy);
            }
            svc.translate_and_dispatch(msg);
        }
        // Observed: service/focus are called after message pump even when WM_QUIT was seen;
        // loop then checks quit at top on next iteration.
        int service_rc = engine_service(quit ? 1u : 0u, 1u /*inactive hypothesis*/);
        out.last_service_result = service_rc;
        engine_window_focus(1u /*has_focus hypothesis*/);
        out.window_focus_called = true;
        if (static_cast<char>(service_rc) == '\0') break;
    }

    // Observed: _exit(0)
    svc.engine_exit(0);
    out.result = StartupResult::Exited;
    return out.result;
}

// --- Entry / CRT thin model -------------------------------------------------
// Observed: entry (0x004025B7) calls ___security_init_cookie() then performs
// a tail jump (E9) to ___tmainCRTStartup (0x004022F6), not call+return as the
// decompiler suggests. CRT calls FUN_004012D0 with four dwords pushed at
// 0x402428..0x40242C: 0x400000, 0, cmdline-tail, wShowWindow; it stores EAX at
// 0x4050B8 and exits. Internals of CRT are not reproduced.
// We model only that control transfer; CRT internals are not reproduced.
inline StartupResult crt_startup_and_run(StartupServices& svc, StartupState& out) {
    // CRT would do initterm/SEH/cmdline parsing here (observed in 0x4022F6).
    return run_exe_startup(svc, out);
}

inline StartupResult exe_entry(StartupServices& svc, StartupState& out) {
    svc.security_init_cookie();
    return crt_startup_and_run(svc, out);
}

} // namespace exe_startup
} // namespace prototype_research




