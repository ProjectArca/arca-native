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
