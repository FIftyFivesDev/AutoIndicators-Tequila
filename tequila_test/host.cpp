// Loads an AutoIndicators.asi the way VISE does and drives a car along a route with one
// marked left turn. usage: host <asi> <native|late|nomgr|wrongbuild|unmap|notice|nosub> [decoy.dll]
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include "vise.h"
static std::string mode; static uint8_t *img, *mgr, *slots; static int polls = 0, onEvents = 0, imageCalls = 0;
static float cx = 0, cy = 0, fx = 0, fy = 1; static bool lit[2]; static float onAt = -1, offX = 1; static bool wrong = false; static std::string said, ini;
static vise_plugin_shutdown_fn shut; static vise_host_api_v1 H;
constexpr size_t STR = 0x2FB90;
static uint8_t* sd() { return slots + 0 * STR + 0x10; }
static void add(float x, float y, bool j) { int n = *(int*)sd(); float* p = (float*)(sd() + 0x90 + n * 16); p[0] = x; p[1] = y; p[3] = 4; sd()[0x172B4 + n] = j; *(int*)sd() = n + 1; }
static void VISE_CALL Log(void*, vise_log_level_t, vise_str_view_t m) { printf("  [%5.1fs] %.*s\n", polls * .2, (int)m.len, m.data); }
static vise_status_t VISE_CALL Img(void*, vise_target_image_info_v1* o) {
    imageCalls++; if (mode == "late" && polls < 25) return VISE_ERR_UNAVAILABLE;
    o->base_address = (uint64_t)img; o->image_size = 0xB073000; o->coff_timestamp = mode == "wrongbuild" ? 5 : 1794606036; const char* b = mode == "wrongbuild" ? "1.0.3.0" : "1.0.2.1"; o->build = {b, 7}; return VISE_OK; }
static vise_status_t VISE_CALL Name(void*, vise_str_view_t, uint64_t*) { return VISE_ERR_NOT_FOUND; }
static vise_script_fn script; static void *mainF, *scriptF;
static void CALLBACK Run(void*) { script(nullptr); SwitchToFiber(mainF); }
static vise_status_t VISE_CALL Reg(void*, vise_script_fn f, void*, vise_handle_t* h) { script = f; *h = {1, 1}; return VISE_OK; }
static vise_status_t VISE_CALL Unreg(void*, vise_handle_t) { return VISE_OK; }
static vise_status_t VISE_CALL Wait(void*, double) {
    polls++;
    if ((mode == "notice" || mode == "nosub") && (polls == 3 || polls == 18)) WritePrivateProfileStringA("AutoIndicators", "Enabled", polls == 3 ? "0" : "1", ini.c_str());
    if (mode == "nomgr" && polls == 15) *(uint64_t*)(img + 0x7BC7E88) = (uint64_t)mgr;
    if (mode == "unmap" && polls == 45) VirtualFree(slots, 0, MEM_DECOMMIT);
    if (polls > 30) { float d = 12 * .2f; if (cy < 100) { cy += d; } else { fx = -1; fy = 0; cx -= d; } }
    if (cx < -60) SwitchToFiber(mainF);   // like VISE: the fiber is dropped, it never comes back
    return VISE_OK; }
static vise_status_t VISE_CALL Call(void*, uint64_t h, vise_native_ctx_v1* c) {
    float* r = (float*)c->returns;
    switch (h) {
    case 0x6471F11FF69D8A77ull: c->returns[0] = 7; c->returns[1] = 7; break;
    case 0xE5D157829F6B52FEull: c->returns[0] = 9; c->returns[1] = 9; break;
    case 0x6C660BB25792A0F9ull: r[0] = cx; r[1] = cy; break;
    case 0xA44F6468DBED263Full: r[0] = fx; r[1] = fy; break;
    case 0x5ACC207E04945AEFull: r[0] = 12; break;
    case 0xA62271C0366ECBA9ull: c->returns[0] = c->args[0] == 0; break;
    case 0x5A9D873E78161EBAull: c->returns[0] = 37; break;
    case 0xD60E129B40A3CD50ull: { int i = *(int*)c->args[1]; float* o = (float*)c->args[2]; if (i <= 20) { o[0] = 0; o[1] = i * 5.f; } else { o[0] = -(i - 20) * 5.f; o[1] = 100; } c->returns[0] = i < 37; break; }
    case 0x1561A233A564614Aull: { bool on = c->args[3] & 1; int side = (int)c->args[2]; lit[side] = on; printf("  [%5.1fs] INDICATOR %s %s at (%.0f, %.0f)\n", polls * .2, side ? "left" : "right", on ? "ON" : "off", cx, cy);
        if (on) { onEvents++; if (side != 1) wrong = true; if (onAt < 0) onAt = cy; } else offX = cx; break; }
    case 0x5649534553554231ull: if (mode == "nosub") return VISE_ERR_NOT_FOUND;
        said += std::string((const char*)c->args[0]) + "|"; printf("  [%5.1fs] MESSAGE \"%s\" for %d ms\n", polls * .2, (const char*)c->args[0], (int)c->args[1]); c->returns[0] = 5; c->return_count = 1; break;
    case 0x5649534553554230ull: said += c->args[0] == 5 ? "clear|" : "WRONG CLEAR|"; c->returns[0] = 1; c->return_count = 1; break;
    default: return VISE_ERR_NOT_FOUND; }
    return VISE_OK; }
int main(int n, char** v) {
    setvbuf(stdout, nullptr, _IONBF, 0); if (n < 3) return 2;
    mode = v[2]; for (int i = 3; i < n; i++) if (!LoadLibraryA(v[i])) { printf("decoy missing\n"); return 2; }
    img = (uint8_t*)VirtualAlloc(nullptr, 0xB073000, MEM_RESERVE, PAGE_READWRITE); VirtualAlloc(img + 0x7BC7000, 0x2000, MEM_COMMIT, PAGE_READWRITE);
    mgr = (uint8_t*)VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); slots = (uint8_t*)VirtualAlloc(nullptr, STR * 8, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    mgr[0xC] = 1; *(uint64_t*)(mgr + 0x30) = (uint64_t)slots; if (mode != "nomgr") *(uint64_t*)(img + 0x7BC7E88) = (uint64_t)mgr;
    for (int y = 0; y <= 100; y += 5) add(0, (float)y, y == 100);
    for (int x = 5; x <= 80; x += 5) add(-(float)x, 100, false);
    char full[MAX_PATH]; GetFullPathNameA(v[1], MAX_PATH, full, nullptr); ini = full; ini = ini.substr(0, ini.rfind('\\')) + "\\AutoIndicators\\AutoIndicators.ini";
    HMODULE m = LoadLibraryA(v[1]); if (!m) { printf("load failed %lu\n", GetLastError()); return 2; }
    H.size = sizeof H; H.abi_major = VISE_ABI_MAJOR; H.abi_minor = VISE_ABI_MINOR; H.log = Log; H.target_image = Img; H.resolve_native_name = Name; H.register_script = Reg; H.unregister_script = Unreg; H.script_wait = Wait; H.invoke_native = Call;
    shut = (vise_plugin_shutdown_fn)(void*)GetProcAddress(m, "vise_plugin_shutdown"); auto init = (vise_plugin_entry_fn)(void*)GetProcAddress(m, "vise_plugin_init");
    vise_plugin_info_v1 info{}; vise_status_t st = init(&H, &info); if (st == VISE_OK) { mainF = ConvertThreadToFiber(nullptr); scriptF = CreateFiber(1 << 20, Run, nullptr); SwitchToFiber(scriptF); shut(&H); } else printf("  init: %s\n", vise_status_name(st));
    bool blinked = onEvents == 1 && !wrong && onAt > 40 && onAt < 95 && !lit[0] && !lit[1] && offX < 0;
    bool want = mode != "wrongbuild"; printf("%s %s: %s\n", blinked == want ? "PASS" : "FAIL", v[2], blinked ? "left came on before the turn and went off after it" : "never signalled correctly");
    const char* expect = mode == "notice" ? "Auto Indicators: OFF|clear|Auto Indicators: ON|" : "";
    if (said != expect) { printf("FAIL %s: messages were [%s]\n", v[2], said.c_str()); return 1; }
    return blinked != want; }
