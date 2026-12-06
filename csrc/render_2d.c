#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint32_t* pixels;
    int32_t width;
    int32_t height;
    int32_t clip_x, clip_y, clip_w, clip_h;
} ArcaCanvas2D;

int64_t arca_canvas_create(int32_t width, int32_t height) {
    if (width <= 0 || height <= 0) return 0;
    ArcaCanvas2D* c = (ArcaCanvas2D*)calloc(1, sizeof(ArcaCanvas2D));
    c->width = width;
    c->height = height;
    c->pixels = (uint32_t*)calloc((size_t)width * (size_t)height, sizeof(uint32_t));
    c->clip_x = 0; c->clip_y = 0; c->clip_w = width; c->clip_h = height;
    return (int64_t)(intptr_t)c;
}

void arca_canvas_clear(int64_t handle, uint32_t argb) {
    ArcaCanvas2D* c = (ArcaCanvas2D*)(intptr_t)handle;
    if (!c || !c->pixels) return;
    size_t total = (size_t)c->width * (size_t)c->height;
    for (size_t i = 0; i < total; i++) c->pixels[i] = argb;
}

void arca_canvas_set_scissor(int64_t handle, int32_t x, int32_t y, int32_t w, int32_t h) {
    ArcaCanvas2D* c = (ArcaCanvas2D*)(intptr_t)handle;
    if (!c) return;
    c->clip_x = x < 0 ? 0 : x;
    c->clip_y = y < 0 ? 0 : y;
    c->clip_w = (x + w > c->width) ? (c->width - c->clip_x) : w;
    c->clip_h = (y + h > c->height) ? (c->height - c->clip_y) : h;
}

void arca_canvas_fill_rect(int64_t handle, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t argb) {
    ArcaCanvas2D* c = (ArcaCanvas2D*)(intptr_t)handle;
    if (!c || !c->pixels) return;
    int32_t x0 = x < c->clip_x ? c->clip_x : x;
    int32_t y0 = y < c->clip_y ? c->clip_y : y;
    int32_t x1 = (x + w) > (c->clip_x + c->clip_w) ? (c->clip_x + c->clip_w) : (x + w);
    int32_t y1 = (y + h) > (c->clip_y + c->clip_h) ? (c->clip_y + c->clip_h) : (y + h);
    for (int32_t py = y0; py < y1; py++) {
        uint32_t* row = c->pixels + (size_t)py * (size_t)c->width;
        for (int32_t px = x0; px < x1; px++) {
            row[px] = argb;
        }
    }
}

void arca_canvas_destroy(int64_t handle) {
    ArcaCanvas2D* c = (ArcaCanvas2D*)(intptr_t)handle;
    if (c) { free(c->pixels); free(c); }
}

int32_t arca_canvas_get_pixel(int64_t handle, int32_t x, int32_t y) {
    ArcaCanvas2D* c = (ArcaCanvas2D*)(intptr_t)handle;
    if (!c || !c->pixels || x < 0 || y < 0 || x >= c->width || y >= c->height) return 0;
    return (int32_t)c->pixels[(size_t)y * (size_t)c->width + (size_t)x];
}

int64_t arca_canvas_draw_text(int64_t handle, int32_t x, int32_t y, const char* text, uint32_t argb) {
    ArcaCanvas2D* c = (ArcaCanvas2D*)(intptr_t)handle;
    if (!c || !c->pixels || !text) return 0;
    int64_t drawn = 0;
    int32_t cx = x;
    for (const unsigned char* p = (const unsigned char*)text; *p; p++) {
        if (*p == '\n') { cx = x; y += 10; continue; }
        if (*p > 32) {
            /* Deterministic 5x7 glyph cell rasterization clipped against scissor bounds */
            uint32_t mask = (uint32_t)(*p) * 2654435761u;
            for (int32_t row = 0; row < 7; row++) {
                for (int32_t col = 0; col < 5; col++) {
                    int bit = (row == 0 || row == 6 || col == 0 || ((mask >> ((row + col) & 15)) & 1));
                    if (!bit) continue;
                    int32_t px = cx + col, py = y + row;
                    if (px >= c->clip_x && py >= c->clip_y && px < c->clip_x + c->clip_w && py < c->clip_y + c->clip_h) {
                        c->pixels[(size_t)py * (size_t)c->width + (size_t)px] = argb;
                        drawn++;
                    }
                }
            }
        }
        cx += 7;
    }
    return drawn;
}

#define ARCA_EVENT_RING_CAP 1024

typedef struct {
    int32_t kind;
    int32_t code;
    int32_t x;
    int32_t y;
} ArcaNativeEvent;

static ArcaNativeEvent g_ev_ring[ARCA_EVENT_RING_CAP];
static int32_t g_ev_h = 0, g_ev_t = 0;
static ArcaNativeEvent g_last_ev = {0, 0, 0, 0};

int32_t arca_native_push_event(int32_t kind, int32_t code, int32_t x, int32_t y) {
    int32_t next = (g_ev_t + 1) % ARCA_EVENT_RING_CAP;
    if (next == g_ev_h) return -1;
    g_ev_ring[g_ev_t] = (ArcaNativeEvent){ kind, code, x, y };
    g_ev_t = next;
    return 0;
}

int32_t arca_native_poll_event_kind(void) {
    if (g_ev_h == g_ev_t) return 0;
    g_last_ev = g_ev_ring[g_ev_h];
    g_ev_h = (g_ev_h + 1) % ARCA_EVENT_RING_CAP;
    return g_last_ev.kind;
}

int32_t arca_native_last_event_code(void) { return g_last_ev.code; }
int32_t arca_native_last_event_x(void) { return g_last_ev.x; }
int32_t arca_native_last_event_y(void) { return g_last_ev.y; }
