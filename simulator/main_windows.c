#include <stdio.h>
#include <io.h>
#include <wchar.h>
#include <windows.h>
#include "lvgl.h"
#include "clock_ui.h"
#include "clock_platform.h"
#include "chime.h"

int simulator_ui_smoke_test(lv_obj_t *screen);

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR arguments, int show)
{
    (void)instance;
    (void)previous;
    (void)show;
    int smoke_test = wcsstr(arguments, L"--smoke-test") != NULL;
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(NULL, path, MAX_PATH);
    FILE *log = NULL;
    if (length && length < MAX_PATH - 32) {
        wchar_t *name = wcsrchr(path, L'\\');
        if (name) {
            wcscpy(name + 1, smoke_test ? L"simulator-smoke.log" : L"simulator.log");
            log = _wfreopen(path, L"w", stdout);
        }
    }
    if (!log) {
        log = freopen("NUL", "w", stdout);
    }
    if (log) {
        setvbuf(stdout, NULL, _IOLBF, 0);
        _dup2(_fileno(stdout), _fileno(stderr));
    }
    lv_init();
    lv_display_t *display = lv_windows_create_display(
        L"Eowyn Clock Simulator", 1024, 600, 100, false, true);
    if (!display) {
        MessageBoxW(NULL, L"Could not create the LVGL display.", L"Clock simulator", MB_ICONERROR);
        return 1;
    }
    HWND window = lv_windows_get_display_window_handle(display);
    chime_init();
    lv_lock();
    if (!lv_windows_acquire_pointer_indev(display)) {
        lv_unlock();
        return 1;
    }
    clock_ui_create();
    lv_unlock();
    Sleep(50);
    lv_timer_handler();
    lv_lock();
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(display);
    int result = smoke_test ? simulator_ui_smoke_test(lv_screen_active()) : 0;
    lv_unlock();
    if (smoke_test) {
        printf("Simulator UI smoke test: %s (%d)\n", result ? "FAIL" : "PASS", result);
        return result;
    }
    while (IsWindow(window)) {
        lv_timer_handler();
        int quarter = chime_poll(clock_platform_now_us());
        if (quarter >= 0) clock_ui_chime(quarter);
        Sleep(10);
    }
    return 0;
}
