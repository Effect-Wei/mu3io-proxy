#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <windows.h>

#include "mu3io/config.h"
#include "mu3io/ledoutput.h"
#include "mu3io/mu3io.h"
#include "util/dprintf.h"
#include "util/env.h"

/* Provide a fallback for _countof when building with non-MSVC toolchains */
#ifndef _countof
#define _countof(x) (sizeof(x) / sizeof((x)[0]))
#endif

static HMODULE real_dll = NULL;
static bool real_tried = false;

static struct mu3_io_config proxy_cfg;

typedef uint16_t (*fn_get_api_version_t)(void);
typedef HRESULT (*fn_init_t)(void);
typedef HRESULT (*fn_poll_t)(void);
typedef void (*fn_get_opbtns_t)(uint8_t*);
typedef void (*fn_get_gamebtns_t)(uint8_t*, uint8_t*);
typedef void (*fn_get_lever_t)(int16_t*);
typedef HRESULT (*fn_led_init_t)(void);
typedef void (*fn_led_set_colors_t)(uint8_t, uint8_t*);
typedef void (*fn_set_led_t)(uint32_t);

static fn_get_api_version_t real_get_api_version;
static fn_init_t real_init;
static fn_poll_t real_poll;
static fn_get_opbtns_t real_get_opbtns;
static fn_get_gamebtns_t real_get_gamebtns;
static fn_get_lever_t real_get_lever;
static fn_led_init_t real_led_init;
static fn_led_set_colors_t real_led_set_colors;
static fn_set_led_t real_set_led;

static void load_real_dll_if_needed(void) {
    if (real_dll || real_tried) return;
    real_tried = true;

    wchar_t path[MAX_PATH];
    GetPrivateProfileStringW(L"mu3io", L"realPath", L"", path, _countof(path),
                             get_config_path());

    if (path[0] == L'\0') {
        dprintf("mu3io-proxy: no realPath set in [mu3io] of segatools.ini\n");
        return;
    }

    real_dll = LoadLibraryW(path);
    if (!real_dll) {
        dwprintf(L"mu3io-proxy: failed to load real DLL '%s' (err %u)\n", path,
                 GetLastError());
        return;
    }

    real_get_api_version = (fn_get_api_version_t)GetProcAddress(
        real_dll, "mu3_io_get_api_version");
    real_init = (fn_init_t)GetProcAddress(real_dll, "mu3_io_init");
    real_poll = (fn_poll_t)GetProcAddress(real_dll, "mu3_io_poll");
    real_get_opbtns =
        (fn_get_opbtns_t)GetProcAddress(real_dll, "mu3_io_get_opbtns");
    real_get_gamebtns =
        (fn_get_gamebtns_t)GetProcAddress(real_dll, "mu3_io_get_gamebtns");
    real_get_lever =
        (fn_get_lever_t)GetProcAddress(real_dll, "mu3_io_get_lever");
    real_led_init = (fn_led_init_t)GetProcAddress(real_dll, "mu3_io_led_init");
    real_led_set_colors =
        (fn_led_set_colors_t)GetProcAddress(real_dll, "mu3_io_led_set_colors");
    real_set_led = (fn_set_led_t)GetProcAddress(real_dll, "mu3_io_set_led");

    dprintf("mu3io-proxy: loaded real DLL %ls\n", path);
}
/* Convert an 18-byte RGB array (6 LEDs × 3 channels) back to the 32-bit
   led bitfield matching the C# mapping in the UI. The order of RGB bytes is
   _left[0], _left[1], _left[2], _right[0], _right[1], _right[2]. */
static uint32_t rgb_array_to_ledbits(const uint8_t rgb[18]) {
    const int bits[6][3] = {
        {23, 19, 22}, /* _left[0]  -> R, G, B */
        {20, 21, 18}, /* _left[1] */
        {17, 16, 15}, /* _left[2] */
        {14, 13, 12}, /* _right[0] */
        {11, 10, 9},  /* _right[1] */
        {8, 7, 6}     /* _right[2] */
    };

    uint32_t data = 0;
    for (int i = 0; i < 6; ++i) {
        for (int c = 0; c < 3; ++c) {
            if (rgb[i * 3 + c]) {
                data |= (1u << bits[i][c]);
            }
        }
    }
    return data;
}

static uint8_t* ledbits_to_rgb_array(uint32_t data) {
    const int bits[6][3] = {
        {23, 19, 22}, /* _left[0]  -> R, G, B */
        {20, 21, 18}, /* _left[1] */
        {17, 16, 15}, /* _left[2] */
        {14, 13, 12}, /* _right[0] */
        {11, 10, 9},  /* _right[1] */
        {8, 7, 6}     /* _right[2] */
    };

    static uint8_t rgb[18] = {0};
    for (size_t i = 0; i < 6; ++i) {
        for (size_t c = 0; c < 3; ++c) {
            rgb[i * 3 + c] = ((data >> bits[i][c]) & 1U) ? 255 : 0;
        }
    }

    return rgb;
}

MU3IO_API uint16_t mu3_io_get_api_version(void) {
    load_real_dll_if_needed();
    if (real_get_api_version) return real_get_api_version();
    return 0x0101;
}

MU3IO_API HRESULT mu3_io_init(void) {
    mu3_io_config_load(&proxy_cfg, get_config_path());

    mu3_led_init_mutex = CreateMutex(NULL, FALSE, NULL);
    if (mu3_led_init_mutex == NULL) return E_FAIL;

    // initialize our local LED output
    HRESULT hr = mu3_led_output_init(&proxy_cfg);

    load_real_dll_if_needed();
    if (real_init) {
        HRESULT r = real_init();
        if (FAILED(r)) return r;
    }

    return hr;
}

MU3IO_API HRESULT mu3_io_poll(void) {
    load_real_dll_if_needed();
    if (real_poll) return real_poll();
    return S_OK;
}

MU3IO_API void mu3_io_get_opbtns(uint8_t* opbtn) {
    load_real_dll_if_needed();
    if (real_get_opbtns) {
        real_get_opbtns(opbtn);
    }
}

MU3IO_API void mu3_io_get_gamebtns(uint8_t* left, uint8_t* right) {
    load_real_dll_if_needed();
    if (real_get_gamebtns) {
        real_get_gamebtns(left, right);
    }
}

MU3IO_API void mu3_io_get_lever(int16_t* pos) {
    load_real_dll_if_needed();
    if (real_get_lever) {
        real_get_lever(pos);
    }
}

MU3IO_API HRESULT mu3_io_led_init(void) {
    // initialize local LED output
    HRESULT hr = mu3_led_output_init(&proxy_cfg);

    load_real_dll_if_needed();
    if (real_led_init) {
        HRESULT r = real_led_init();
        if (FAILED(r)) return r;
    }

    return hr;
}

MU3IO_API void mu3_io_led_set_colors(uint8_t board, uint8_t* rgb) {
    // always emit local LED output
    mu3_led_output_update(board, rgb);

    load_real_dll_if_needed();
    if (board == 1) {
        uint32_t led = rgb_array_to_ledbits(rgb);

        if (real_set_led) {
            real_set_led(led);
        }
    }

    if (real_led_set_colors) {
        real_led_set_colors(board, rgb);
    }
}

MU3IO_API void mu3_io_set_led(uint32_t led) {
    // always emit local LED output
    mu3_led_output_update(1, (uint8_t*)&led);

    load_real_dll_if_needed();
    uint8_t* rgb = ledbits_to_rgb_array(led);

    if (real_led_set_colors) {
        real_led_set_colors(1, rgb);
    }

    if (real_set_led) {
        real_set_led(led);
    }
}
