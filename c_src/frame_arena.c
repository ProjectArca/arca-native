#include <stdint.h>
#include <stdlib.h>

typedef struct {
    uint8_t* buf;
    size_t cap;
    size_t used;
} ArcaFrameArena;

int64_t arca_frame_arena_init(size_t bytes) {
    ArcaFrameArena* fa = (ArcaFrameArena*)malloc(sizeof(ArcaFrameArena));
    if (!fa) return 0;
    fa->cap = bytes > 0 ? bytes : (4 * 1024 * 1024);
    fa->buf = (uint8_t*)malloc(fa->cap);
    fa->used = 0;
    return (int64_t)(intptr_t)fa;
}

int64_t arca_frame_arena_alloc(int64_t handle, size_t size) {
    ArcaFrameArena* fa = (ArcaFrameArena*)(intptr_t)handle;
    if (!fa || !fa->buf) return 0;
    size_t aligned = (size + 15) & ~(size_t)15; // 16-byte SIMD alignment
    if (fa->used + aligned > fa->cap) return 0;
    void* ptr = fa->buf + fa->used;
    fa->used += aligned;
    return (int64_t)(intptr_t)ptr;
}

void arca_frame_arena_reset(int64_t handle) {
    ArcaFrameArena* fa = (ArcaFrameArena*)(intptr_t)handle;
    if (fa) fa->used = 0;
}

void arca_frame_arena_free(int64_t handle) {
    ArcaFrameArena* fa = (ArcaFrameArena*)(intptr_t)handle;
    if (fa) {
        free(fa->buf);
        free(fa);
    }
}
