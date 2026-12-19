#include "../startup.cpp"

#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

using namespace prototype_research::exe_startup;

namespace {

struct CallLog {
    std::vector<std::string> calls;
    void add(const std::string& s) { calls.push_back(s); }
};

static CallLog* g_log = nullptr;
static int g_init_rc = 1;
static int g_service_rc = 0; // 0 => stop after first service call (char==0)
static unsigned int g_last_keyboard_caps = 0;
static unsigned int g_last_keyboard_num = 0;
static unsigned int g_last_window_focus = 0;
static EngineInitPayload g_last_payload{};

int fake_engine_initialize(EngineInitPayload* payload) {
    if (g_log) g_log->add("EngineInitialize");
    if (payload) g_last_payload = *payload;
    return g_init_rc;
}
int fake_engine_terminate() { if (g_log) g_log->add("EngineTerminate"); return 0; }
int fake_engine_service(unsigned int quit_flag, unsigned int inactive) {
    if (g_log) g_log->add(std::string("EngineService quit=") + std::to_string(quit_flag) +
                          " inactive=" + std::to_string(inactive));
    return g_service_rc;
}
int fake_engine_keyboard(unsigned int msg, unsigned int wParam, unsigned int lParam,
                         unsigned int caps, unsigned int num) {
    if (g_log) g_log->add(std::string("EngineKeyboardService msg=") + std::to_string(msg) +
                          " wParam=" + std::to_string(wParam));
    g_last_keyboard_caps = caps;
    g_last_keyboard_num = num;
    (void)lParam;
    return 0;
}
int fake_engine_mouse(unsigned int msg, unsigned int wParam, unsigned int lParam) {
    if (g_log) g_log->add(std::string("EngineMouseService msg=") + std::to_string(msg) +
                          " wParam=" + std::to_string(wParam) +
                          " lParam=" + std::to_string(lParam));
    return 0;
}
int fake_engine_window_focus(unsigned int has_focus) {
    if (g_log) g_log->add(std::string("EngineWindowFocus has_focus=") + std::to_string(has_focus));
    g_last_window_focus = has_focus;
    return 0;
}

struct FakeServices : StartupServices {
    CallLog log;
    std::vector<Msg> messages;
    std::size_t msg_index = 0;
    bool load_ok = true;
    bool missing_export = false;
    bool existing_window = false;
    const char* missing_export_name = "EngineService";
    void* fake_module = reinterpret_cast<void*>(0x1111);
    void* fake_hwnd = reinterpret_cast<void*>(0x2222);
    std::string module_name = "C:\\Prototype\\prototypef.exe";
    std::string full_path = "C:\\Prototype\\prototypef.exe";
    std::string cmd = "";
    int show_cmd = 10;
    unsigned int last_error = 126;
    int key_caps = 1; // nonzero
    int key_num = 0;
    bool screen_to_client_result = true;
    unsigned int screen_to_client_xy = 0x00100020;

    FakeServices() { g_log = &log; }

    void security_init_cookie() override { log.add("security_init_cookie"); }
    const char* command_line() override { return cmd.c_str(); }
    int show_window_cmd() override { return show_cmd; }
    void* exe_module() override { return reinterpret_cast<void*>(0x400000); }

    void get_module_file_name(void*, char* out, unsigned int size) override {
        log.add("GetModuleFileNameA");
        std::snprintf(out, size, "%s", module_name.c_str());
    }
    void get_full_path_name(const char*, char* out, unsigned int size) override {
        log.add("GetFullPathNameA");
        std::snprintf(out, size, "%s", full_path.c_str());
    }
    void* find_existing_window(const char* class_name, const char* title) override {
        log.add(std::string("FindWindowExA class=") + class_name + " title=" + title);
        return existing_window ? fake_hwnd : nullptr;
    }
    void show_window(void* hwnd, int cmd) override {
        log.add(std::string("ShowWindow cmd=") + std::to_string(cmd));
        (void)hwnd;
    }
    void set_foreground_window(void*) override { log.add("SetForegroundWindow"); }
    void set_current_directory(const char* path) override {
        log.add(std::string("SetCurrentDirectoryA path=") + path);
    }
    void* load_library(const char* name) override {
        log.add(std::string("LoadLibraryA name=") + name);
        return load_ok ? fake_module : nullptr;
    }
    unsigned int get_last_error() override { log.add("GetLastError"); return last_error; }
    void* get_proc_address(void*, const char* name) override {
        log.add(std::string("GetProcAddress name=") + name);
        if (missing_export && std::string(name) == missing_export_name) return nullptr;
        if (std::string(name) == "EngineInitialize") return reinterpret_cast<void*>(&fake_engine_initialize);
        if (std::string(name) == "EngineTerminate") return reinterpret_cast<void*>(&fake_engine_terminate);
        if (std::string(name) == "EngineService") return reinterpret_cast<void*>(&fake_engine_service);
        if (std::string(name) == "EngineKeyboardService") return reinterpret_cast<void*>(&fake_engine_keyboard);
        if (std::string(name) == "EngineMouseService") return reinterpret_cast<void*>(&fake_engine_mouse);
        if (std::string(name) == "EngineWindowFocus") return reinterpret_cast<void*>(&fake_engine_window_focus);
        return nullptr;
    }
    void free_library(void* module) override {
        log.add("FreeLibrary");
        assert(module == fake_module);
    }
    void register_class(const WindowClassInfo& info) override {
        log.add(std::string("RegisterClassA class=") + info.class_name);
    }
    int get_system_metrics(int index) override {
        log.add(std::string("GetSystemMetrics index=") + std::to_string(index));
        return index == 0 ? 1920 : 1080;
    }
    void adjust_window_rect(int& width, int& height, unsigned int style) override {
        log.add(std::string("AdjustWindowRect style=") + std::to_string(style));
        width += 16; height += 39; // deterministic marker
    }
    void* create_window(const WindowCreateInfo& info) override {
        log.add(std::string("CreateWindowExA class=") + info.class_name + " title=" + info.title);
        return fake_hwnd;
    }
    void system_parameters_info_store() override { log.add("SystemParametersInfoA.store"); }
    void apply_system_parameters_filter(int enable) override {
        log.add(std::string("SystemParametersFilter enable=") + std::to_string(enable));
    }
    void destroy_window(void*) override { log.add("DestroyWindow"); }
    void unregister_class(const char* class_name, void*) override {
        log.add(std::string("UnregisterClassA class=") + class_name);
    }
    short get_key_state(int vk) override {
        log.add(std::string("GetKeyState vk=") + std::to_string(vk));
        if (vk == 0x14) return static_cast<short>(key_caps ? 1 : 0);
        if (vk == 0x90) return static_cast<short>(key_num ? 1 : 0);
        return 0;
    }
    bool peek_message(Msg& out) override {
        log.add("PeekMessageA");
        if (msg_index < messages.size()) { out = messages[msg_index++]; return true; }
        return false;
    }
    void translate_and_dispatch(const Msg& msg) override {
        log.add(std::string("TranslateDispatch msg=") + std::to_string(msg.message));
    }
    bool screen_to_client(void*, unsigned int& lparam_xy) override {
        log.add("ScreenToClient");
        if (screen_to_client_result) lparam_xy = screen_to_client_xy;
        return screen_to_client_result;
    }
    void report_error(const char* context, const char* dll_name, const char* detail,
                      unsigned int code, bool batch_mode) override {
        log.add(std::string("ReportError context=") + context + " dll=" + dll_name +
                " detail=" + detail + " code=" + std::to_string(code) +
                " batch=" + (batch_mode ? "1" : "0"));
    }
    void debug_string(const char* text) override { log.add(std::string("OutputDebugStringA:") + text); }
    void engine_exit(int code) override { log.add(std::string("_exit code=") + std::to_string(code)); }
};

bool contains_in_order(const std::vector<std::string>& calls, const std::vector<std::string>& needles) {
    std::size_t j = 0;
    for (std::size_t i = 0; i < calls.size() && j < needles.size(); ++i) {
        if (calls[i] == needles[j]) ++j;
    }
    return j == needles.size();
}

void test_success_path_and_loop_iteration() {
    FakeServices svc;
    StartupState state;
    g_init_rc = 1;
    g_service_rc = 0; // stop after one loop iteration
    g_last_keyboard_caps = 99;
    g_last_keyboard_num = 99;
    g_last_window_focus = 99;
    g_last_payload = {};

    // One keydown then no more messages in same pump; outer loop will service once and exit.
    svc.messages.push_back(Msg{0x0100, 0x41, 0x001E0001}); // WM_KEYDOWN 'A'

    StartupResult r = exe_entry(svc, state);

    assert(r == StartupResult::Exited);
    assert(state.result == StartupResult::Exited);
    assert(state.initialize_called);
    assert(state.window_focus_called);
    assert(state.last_service_result == 0);
    assert(state.engine_module != nullptr); // engine_exit called before cleanup in observed path

    // Entry/CRT boundary
    assert(!svc.log.calls.empty());
    assert(svc.log.calls[0] == "security_init_cookie");

    // Key order observations.
    const std::vector<std::string> expected_order = {
        "security_init_cookie",
        "GetModuleFileNameA",
        "GetFullPathNameA",
        "FindWindowExA class=C:\\Prototype\\prototypeWindowClass title=C:\\Prototype\\prototype",
        "SetCurrentDirectoryA path=C:\\Prototype\\prototypef.exe",
        "LoadLibraryA name=C:\\Prototype\\engine.dll",
        "GetProcAddress name=EngineInitialize",
        "GetProcAddress name=EngineTerminate",
        "GetProcAddress name=EngineService",
        "GetProcAddress name=EngineKeyboardService",
        "GetProcAddress name=EngineMouseService",
        "GetProcAddress name=EngineWindowFocus",
        "RegisterClassA class=C:\\Prototype\\prototypeWindowClass",
        "CreateWindowExA class=C:\\Prototype\\prototypeWindowClass title=Prototype",
        "ShowWindow cmd=10",
        "SystemParametersInfoA.store",
        "SystemParametersFilter enable=0",
        "EngineInitialize",
        "GetKeyState vk=20",
        "GetKeyState vk=144",
        "PeekMessageA",
        "EngineKeyboardService msg=256 wParam=65",
        "TranslateDispatch msg=256",
        "PeekMessageA",
        "EngineService quit=0 inactive=1",
        "EngineWindowFocus has_focus=1",
        "_exit code=0",
    };
    assert(contains_in_order(svc.log.calls, expected_order));

    // Payload boundary proven by raw bytes: wShowWindow, hwnd, hwnd.
    assert(g_last_payload.show_window == svc.show_cmd);
    assert(g_last_payload.window_handle == svc.fake_hwnd);
    assert(g_last_payload.window_handle_2 == svc.fake_hwnd);
    assert(g_last_keyboard_caps == 1);
    assert(g_last_keyboard_num == 0);
    assert(g_last_window_focus == 1);
}

void test_missing_export() {
    FakeServices svc;
    StartupState state;
    svc.missing_export = true;
    svc.missing_export_name = "EngineMouseService";
    g_init_rc = 1;
    g_service_rc = 0;

    StartupResult r = exe_entry(svc, state);
    assert(r == StartupResult::Error);
    assert(state.result == StartupResult::Error);
    assert(!state.initialize_called);

    assert(contains_in_order(svc.log.calls, {
        "LoadLibraryA name=C:\\Prototype\\engine.dll",
        "GetProcAddress name=EngineInitialize",
        "GetProcAddress name=EngineTerminate",
        "GetProcAddress name=EngineService",
        "GetProcAddress name=EngineKeyboardService",
        "GetProcAddress name=EngineMouseService",
        "GetProcAddress name=EngineWindowFocus",
        "ReportError context=missing_export dll=C:\\Prototype\\engine.dll detail=EngineMouseService code=0 batch=0",
        "FreeLibrary",
    }));
    // Must not proceed to window creation / init.
    bool saw_create = false;
    bool saw_init = false;
    for (const auto& c : svc.log.calls) {
        saw_create = saw_create || c.rfind("CreateWindowExA", 0) == 0;
        saw_init = saw_init || c == "EngineInitialize";
    }
    assert(!saw_create);
    assert(!saw_init);
}

void test_existing_window_reuse() {
    FakeServices svc;
    StartupState state;
    svc.existing_window = true;
    const StartupResult r = exe_entry(svc, state);
    assert(r == StartupResult::Ok);
    assert(state.result == StartupResult::Ok);
    assert(contains_in_order(svc.log.calls, {
        "FindWindowExA class=C:\\Prototype\\prototypeWindowClass title=C:\\Prototype\\prototype",
        "ShowWindow cmd=5",
        "SetForegroundWindow",
    }));
    for (const auto& c : svc.log.calls) {
        assert(c.rfind("SetCurrentDirectoryA", 0) != 0);
        assert(c.rfind("LoadLibraryA", 0) != 0);
        assert(c.rfind("RegisterClassA", 0) != 0);
        assert(c.rfind("CreateWindowExA", 0) != 0);
        assert(c != "EngineInitialize");
    }
}

void test_load_library_failure() {
    FakeServices svc;
    StartupState state;
    svc.load_ok = false;
    svc.last_error = 126;

    StartupResult r = exe_entry(svc, state);
    assert(r == StartupResult::Error);
    assert(state.result == StartupResult::Error);
    assert(state.engine_module == nullptr);
    assert(!state.initialize_called);

    assert(contains_in_order(svc.log.calls, {
        "LoadLibraryA name=C:\\Prototype\\engine.dll",
        "GetLastError",
        "ReportError context=load_library dll=C:\\Prototype\\engine.dll detail= code=126 batch=0",
    }));
    bool saw_getproc = false;
    for (const auto& c : svc.log.calls) saw_getproc = saw_getproc || c.rfind("GetProcAddress", 0) == 0;
    assert(!saw_getproc);
}

void test_loop_iteration_mouse_and_quit() {
    // Loop-focused test: WM_MOUSEWHEEL goes through ScreenToClient path, then WM_QUIT
    // sets quit flag. Observed behavior: the pump breaks on WM_QUIT, but the same
    // iteration still calls EngineService(quit=1, inactive) and EngineWindowFocus,
    // then the next iteration sees quit at top and exits via _exit(0).
    FakeServices svc;
    StartupState state;
    g_init_rc = 1;
    g_service_rc = 1; // would continue if quit weren't set at top of next iteration
    svc.messages.push_back(Msg{0x020A, 0x00780000, 0x00400030}); // WM_MOUSEWHEEL
    svc.messages.push_back(Msg{0x0012, 0, 0}); // WM_QUIT

    StartupResult r = exe_entry(svc, state);
    assert(r == StartupResult::Exited);
    assert(contains_in_order(svc.log.calls, {
        "EngineInitialize",
        "PeekMessageA",
        "ScreenToClient",
        "EngineMouseService msg=522 wParam=7864320 lParam=1048608",
        "TranslateDispatch msg=522",
        "PeekMessageA",
        "EngineService quit=1 inactive=1",
        "EngineWindowFocus has_focus=1",
        "_exit code=0",
    }));
    // One service/focus call happened for the WM_QUIT iteration; no second iteration.
    int service_count = 0;
    for (const auto& c : svc.log.calls) if (c.rfind("EngineService", 0) == 0) ++service_count;
    assert(service_count == 1);
}

} // namespace

int main() {
    test_success_path_and_loop_iteration();
    test_existing_window_reuse();
    test_missing_export();
    test_load_library_failure();
    test_loop_iteration_mouse_and_quit();
    return 0;
}


