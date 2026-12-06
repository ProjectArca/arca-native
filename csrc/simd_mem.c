#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#if defined(__ARM_NEON) || defined(__aarch64__)
#include <arm_neon.h>
#endif

#if defined(__APPLE__) || defined(__FreeBSD__)
#include <sys/event.h>
#include <fcntl.h>
#include <unistd.h>
#elif defined(__linux__)
#include <sys/inotify.h>
#include <unistd.h>
#endif

typedef struct {
    uint8_t* buf;
    size_t cap;
    size_t used;
    size_t peak;
} ArcaFrameArena;

int64_t arca_frame_arena_init(size_t bytes) {
    ArcaFrameArena* fa = (ArcaFrameArena*)calloc(1, sizeof(ArcaFrameArena));
    if (!fa) return 0;
    fa->cap = bytes > 0 ? bytes : (4 * 1024 * 1024);
    fa->buf = (uint8_t*)aligned_alloc(64, (fa->cap + 63) & ~(size_t)63);
    fa->used = 0;
    fa->peak = 0;
    return (int64_t)(intptr_t)fa;
}

int64_t arca_frame_arena_alloc(int64_t handle, size_t size) {
    ArcaFrameArena* fa = (ArcaFrameArena*)(intptr_t)handle;
    if (!fa || !fa->buf || size == 0) return 0;
    size_t aligned = (size + 15) & ~(size_t)15;
    if (fa->used + aligned > fa->cap) return 0;
    void* ptr = fa->buf + fa->used;
    fa->used += aligned;
    if (fa->used > fa->peak) fa->peak = fa->used;
    return (int64_t)(intptr_t)ptr;
}

int64_t arca_frame_arena_used(int64_t handle) {
    ArcaFrameArena* fa = (ArcaFrameArena*)(intptr_t)handle;
    return fa ? (int64_t)fa->used : 0;
}

int64_t arca_frame_arena_peak(int64_t handle) {
    ArcaFrameArena* fa = (ArcaFrameArena*)(intptr_t)handle;
    return fa ? (int64_t)fa->peak : 0;
}

void arca_frame_arena_reset(int64_t handle) {
    ArcaFrameArena* fa = (ArcaFrameArena*)(intptr_t)handle;
    if (fa) fa->used = 0;
}

void arca_frame_arena_free(int64_t handle) {
    ArcaFrameArena* fa = (ArcaFrameArena*)(intptr_t)handle;
    if (fa) { free(fa->buf); free(fa); }
}

double arca_simd_dot_f32(const float* a, const float* b, size_t len) {
    if (!a || !b || len == 0) return 0.0;
    size_t i = 0;
    double acc = 0.0;
#if defined(__ARM_NEON) || defined(__aarch64__)
    float32x4_t vsum = vdupq_n_f32(0.0f);
    for (; i + 4 <= len; i += 4) {
        vsum = vmlaq_f32(vsum, vld1q_f32(a + i), vld1q_f32(b + i));
    }
    acc = (double)vaddvq_f32(vsum);
#endif
    for (; i < len; i++) acc += (double)a[i] * (double)b[i];
    return acc;
}

double arca_simd_cosine_f32(const float* a, const float* b, size_t len) {
    double dot = arca_simd_dot_f32(a, b, len);
    double na = sqrt(arca_simd_dot_f32(a, a, len));
    double nb = sqrt(arca_simd_dot_f32(b, b, len));
    return (na == 0.0 || nb == 0.0) ? 0.0 : (dot / (na * nb));
}

int32_t arca_native_watch_path(const char* path) {
    if (!path) return -1;
#if defined(__APPLE__) || defined(__FreeBSD__)
    int kq = kqueue();
    if (kq < 0) return -1;
    int fd = open(path, O_EVTONLY);
    if (fd < 0) { close(kq); return -1; }
    struct kevent ev;
    EV_SET(&ev, fd, EVFILT_VNODE, EV_ADD | EV_CLEAR, NOTE_WRITE | NOTE_DELETE | NOTE_RENAME, 0, NULL);
    if (kevent(kq, &ev, 1, NULL, 0, NULL) < 0) { close(fd); close(kq); return -1; }
    return kq;
#elif defined(__linux__)
    int fd = inotify_init1(IN_NONBLOCK);
    if (fd < 0) return -1;
    if (inotify_add_watch(fd, path, IN_MODIFY | IN_CREATE | IN_DELETE) < 0) { close(fd); return -1; }
    return fd;
#else
    return -1;
#endif
}

int64_t arca_vec_f32_alloc(int32_t dims) {
    if (dims <= 0) return 0;
    size_t bytes = (size_t)dims * sizeof(float);
    size_t aligned = (bytes + 63) & ~(size_t)63;
    float* p = (float*)aligned_alloc(64, aligned);
    if (p) memset(p, 0, aligned);
    return (int64_t)(intptr_t)p;
}

void arca_vec_f32_set(int64_t ptr, int32_t idx, double val) {
    float* p = (float*)(intptr_t)ptr;
    if (p && idx >= 0) p[idx] = (float)val;
}

double arca_vec_f32_get(int64_t ptr, int32_t idx) {
    const float* p = (const float*)(intptr_t)ptr;
    return (p && idx >= 0) ? (double)p[idx] : 0.0;
}

void arca_vec_f32_free(int64_t ptr) {
    free((void*)(intptr_t)ptr);
}

int32_t arca_vec_f32_parse_csv(int64_t ptr, int32_t dims, const char* csv) {
    float* p = (float*)(intptr_t)ptr;
    if (!p || dims <= 0 || !csv) return 0;
    const char* cur = csv;
    int32_t count = 0;
    while (*cur && count < dims) {
        while (*cur == ' ' || *cur == '[' || *cur == ',') cur++;
        if (!*cur || *cur == ']') break;
        char* end = NULL;
        float v = strtof(cur, &end);
        if (end == cur) break;
        p[count++] = v;
        cur = end;
    }
    return count;
}

double arca_vec_dot(int64_t a, int64_t b, int32_t dims) {
    if (!a || !b || dims <= 0) return 0.0;
    return arca_simd_dot_f32((const float*)(intptr_t)a, (const float*)(intptr_t)b, (size_t)dims);
}

double arca_vec_cosine(int64_t a, int64_t b, int32_t dims) {
    if (!a || !b || dims <= 0) return 0.0;
    return arca_simd_cosine_f32((const float*)(intptr_t)a, (const float*)(intptr_t)b, (size_t)dims);
}
