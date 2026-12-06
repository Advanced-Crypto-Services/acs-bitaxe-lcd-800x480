// LVGL display for the simulator: a full 800x480 RGB565 frame buffer in
// direct mode, shown in an SDL window or kept in memory for headless runs.
#include "sim_display.h"
#include <lvgl.h>
#include <zlib.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include "esp_log.h"  // sim_log_verbose
#ifdef SIM_HAVE_SDL
#include <SDL.h>
#endif

static const int W = 800;
static const int H = 480;
static lv_color_t g_fb[W * H];
static lv_disp_draw_buf_t g_drawBuf;
static lv_disp_drv_t g_dispDrv;
static bool g_headless = true;
static bool g_screenshotRequested = false;

#ifdef SIM_HAVE_SDL
static SDL_Window* g_window = nullptr;
static SDL_Renderer* g_renderer = nullptr;
static SDL_Texture* g_texture = nullptr;
static lv_indev_drv_t g_indevDrv;
// Mouse position in LCD pixels. SDL converts event coordinates to the
// renderer's logical size (800x480), whatever the window or Retina scale.
static int g_mouseX = 0, g_mouseY = 0;
static bool g_mouseDown = false;

static void present() {
    SDL_UpdateTexture(g_texture, nullptr, g_fb, W * (int)sizeof(lv_color_t));
    SDL_RenderClear(g_renderer);
    SDL_RenderCopy(g_renderer, g_texture, nullptr, nullptr);
    SDL_RenderPresent(g_renderer);
}

static void mouse_read(lv_indev_drv_t*, lv_indev_data_t* data) {
    data->point.x = (lv_coord_t)LV_CLAMP(0, g_mouseX, W - 1);
    data->point.y = (lv_coord_t)LV_CLAMP(0, g_mouseY, H - 1);
    data->state = g_mouseDown ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}
#endif

static void flush_cb(lv_disp_drv_t* drv, const lv_area_t*, lv_color_t*) {
    // Direct mode: LVGL already drew into g_fb. Show it once per frame.
#ifdef SIM_HAVE_SDL
    if (!g_headless && lv_disp_flush_is_last(drv)) present();
#endif
    lv_disp_flush_ready(drv);
}

bool sim_display_init(bool headless, int zoom) {
    g_headless = headless;
#ifndef SIM_HAVE_SDL
    if (!headless) {
        fprintf(stderr, "[sim] built without SDL2; use --headless or install SDL2 and rebuild\n");
        return false;
    }
#else
    if (!headless) {
        if (zoom < 1) zoom = 1;
        // Scale with nearest-neighbour so each LCD pixel becomes a sharp
        // block. The default (linear) filter blurs the 2x Retina upscale.
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
        if (SDL_Init(SDL_INIT_VIDEO) != 0) {
            fprintf(stderr, "[sim] SDL_Init failed: %s\n", SDL_GetError());
            return false;
        }
        g_window = SDL_CreateWindow("ACS LCD Simulator (800x480)  [S] screenshot  [Q] quit",
                                    SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                    W * zoom, H * zoom,
                                    SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_RESIZABLE);
        g_renderer = SDL_CreateRenderer(g_window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!g_renderer) g_renderer = SDL_CreateRenderer(g_window, -1, SDL_RENDERER_SOFTWARE);
        g_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_RGB565,
                                      SDL_TEXTUREACCESS_STREAMING, W, H);
        if (!g_window || !g_renderer || !g_texture) {
            fprintf(stderr, "[sim] SDL window setup failed: %s\n", SDL_GetError());
            return false;
        }
        // Draw at the panel's 800x480 and scale by whole numbers only
        // (letterboxing when the window is resized), so pixels stay square.
        SDL_RenderSetLogicalSize(g_renderer, W, H);
        SDL_RenderSetIntegerScale(g_renderer, SDL_TRUE);
        SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
        int dw = 0, dh = 0;
        SDL_GetRendererOutputSize(g_renderer, &dw, &dh);
        if (sim_log_verbose) fprintf(stderr, "[sim] window %dx%d pt, drawable %dx%d px\n", W * zoom, H * zoom, dw, dh);
    }
#endif
    (void)zoom;
    memset(g_fb, 0, sizeof g_fb);
    lv_disp_draw_buf_init(&g_drawBuf, g_fb, nullptr, W * H);
    lv_disp_drv_init(&g_dispDrv);
    g_dispDrv.hor_res = W;
    g_dispDrv.ver_res = H;
    g_dispDrv.draw_buf = &g_drawBuf;
    g_dispDrv.flush_cb = flush_cb;
    g_dispDrv.direct_mode = 1;
    lv_disp_drv_register(&g_dispDrv);

#ifdef SIM_HAVE_SDL
    if (!headless) {
        lv_indev_drv_init(&g_indevDrv);
        g_indevDrv.type = LV_INDEV_TYPE_POINTER;
        g_indevDrv.read_cb = mouse_read;
        lv_indev_drv_register(&g_indevDrv);
    }
#endif
    return true;
}

bool sim_display_poll(void) {
#ifdef SIM_HAVE_SDL
    if (g_headless) return true;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
            case SDL_QUIT: return false;
            case SDL_MOUSEMOTION: g_mouseX = e.motion.x; g_mouseY = e.motion.y; break;
            case SDL_MOUSEBUTTONDOWN: if (e.button.button == SDL_BUTTON_LEFT) g_mouseDown = true; break;
            case SDL_MOUSEBUTTONUP: if (e.button.button == SDL_BUTTON_LEFT) g_mouseDown = false; break;
            case SDL_KEYDOWN:
                if (e.key.keysym.sym == SDLK_q || e.key.keysym.sym == SDLK_ESCAPE) return false;
                if (e.key.keysym.sym == SDLK_s) g_screenshotRequested = true;
                break;
        }
    }
#endif
    return true;
}

bool sim_display_take_screenshot_request(void) {
    bool r = g_screenshotRequested;
    g_screenshotRequested = false;
    return r;
}

// Minimal PNG writer (8-bit RGB) using zlib for compression.
static void put_u32(std::vector<uint8_t>& v, uint32_t x) {
    v.push_back((uint8_t)(x >> 24)); v.push_back((uint8_t)(x >> 16));
    v.push_back((uint8_t)(x >> 8)); v.push_back((uint8_t)x);
}
static void put_chunk(FILE* f, const char* type, const std::vector<uint8_t>& data) {
    std::vector<uint8_t> buf;
    put_u32(buf, (uint32_t)data.size());
    buf.insert(buf.end(), type, type + 4);
    buf.insert(buf.end(), data.begin(), data.end());
    uLong crc = crc32(0L, buf.data() + 4, (uInt)(buf.size() - 4));
    put_u32(buf, (uint32_t)crc);
    fwrite(buf.data(), 1, buf.size(), f);
}

bool sim_display_save_png(const char* path) {
    std::vector<uint8_t> raw;
    raw.reserve((size_t)H * (W * 3 + 1));
    for (int y = 0; y < H; ++y) {
        raw.push_back(0);  // filter: none
        for (int x = 0; x < W; ++x) {
            lv_color32_t c;
            c.full = lv_color_to32(g_fb[y * W + x]);
            raw.push_back(c.ch.red); raw.push_back(c.ch.green); raw.push_back(c.ch.blue);
        }
    }
    uLongf zlen = compressBound((uLong)raw.size());
    std::vector<uint8_t> z(zlen);
    if (compress2(z.data(), &zlen, raw.data(), (uLong)raw.size(), 6) != Z_OK) return false;
    z.resize(zlen);

    FILE* f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "[sim] cannot write %s\n", path); return false; }
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    fwrite(sig, 1, 8, f);
    std::vector<uint8_t> ihdr;
    put_u32(ihdr, W); put_u32(ihdr, H);
    ihdr.push_back(8); ihdr.push_back(2); ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);
    put_chunk(f, "IHDR", ihdr);
    put_chunk(f, "IDAT", z);
    put_chunk(f, "IEND", {});
    fclose(f);
    return true;
}

void sim_display_shutdown(void) {
#ifdef SIM_HAVE_SDL
    if (g_texture) SDL_DestroyTexture(g_texture);
    if (g_renderer) SDL_DestroyRenderer(g_renderer);
    if (g_window) SDL_DestroyWindow(g_window);
    if (!g_headless) SDL_Quit();
#endif
}
