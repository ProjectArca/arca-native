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

// ===== Per-Frame Arena (60-120 FPS Zero-Stutter) =====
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
    fa->buf = (uint8_t*)malloc(fa->cap);
    fa->used = 0;
    fa->peak = 0;
    return (int64_t)(intptr_t)fa;
}

int64_t arca_frame_arena_alloc(int64_t handle, size_t size) {
    ArcaFrameArena* fa = (ArcaFrameArena*)(intptr_t)handle;
    if (!fa || !fa->buf || size == 0) return 0;
    size_t aligned = (size + 15) & ~(size_t)15; // 16-byte SIMD alignment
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
    if (fa) {
        free(fa->buf);
        free(fa);
    }
}

// ===== SIMD Vector Math (oris-vector-db / CortexIndex) =====
double arca_simd_dot_f32(const float* a, const float* b, size_t len) {
    if (!a || !b || len == 0) return 0.0;
    size_t i = 0;
    double acc = 0.0;
#if defined(__ARM_NEON) || defined(__aarch64__)
    float32x4_t vsum = vdupq_n_f32(0.0f);
    for (; i + 4 <= len; i += 4) {
        float32x4_t va = vld1q_f32(a + i);
        float32x4_t vb = vld1q_f32(b + i);
        vsum = vmlaq_f32(vsum, va, vb);
    }
    acc = (double)vaddvq_f32(vsum);
#endif
    for (; i < len; i++) {
        acc += (double)a[i] * (double)b[i];
    }
    return acc;
}

double arca_simd_l2_sq_f32(const float* a, const float* b, size_t len) {
    if (!a || !b || len == 0) return 0.0;
    size_t i = 0;
    double acc = 0.0;
#if defined(__ARM_NEON) || defined(__aarch64__)
    float32x4_t vsum = vdupq_n_f32(0.0f);
    for (; i + 4 <= len; i += 4) {
        float32x4_t va = vld1q_f32(a + i);
        float32x4_t vb = vld1q_f32(b + i);
        float32x4_t diff = vsubq_f32(va, vb);
        vsum = vmlaq_f32(vsum, diff, diff);
    }
    acc = (double)vaddvq_f32(vsum);
#endif
    for (; i < len; i++) {
        double d = (double)a[i] - (double)b[i];
        acc += d * d;
    }
    return acc;
}

double arca_simd_cosine_f32(const float* a, const float* b, size_t len) {
    double dot = arca_simd_dot_f32(a, b, len);
    double na = sqrt(arca_simd_dot_f32(a, a, len));
    double nb = sqrt(arca_simd_dot_f32(b, b, len));
    if (na == 0.0 || nb == 0.0) return 0.0;
    return dot / (na * nb);
}

// ===== Input Event Ring Buffer =====
#define ARCA_EVENT_RING_CAP 1024

typedef struct {
    int32_t kind;   // 1=KeyDown, 2=KeyUp, 3=MouseMove, 4=MouseClick, 5=Resize
    int32_t code;
    int32_t x;
    int32_t y;
} ArcaInputEvent;

static ArcaInputEvent g_event_ring[ARCA_EVENT_RING_CAP];
static int32_t g_ev_head = 0;
static int32_t g_ev_tail = 0;

int32_t arca_native_push_event(int32_t kind, int32_t code, int32_t x, int32_t y) {
    int32_t next = (g_ev_tail + 1) % ARCA_EVENT_RING_CAP;
    if (next == g_ev_head) return -1; // full
    g_event_ring[g_ev_tail] = (ArcaInputEvent){ kind, code, x, y };
    g_ev_tail = next;
    return 0;
}

int32_t arca_native_poll_event_kind(void) {
    if (g_ev_head == g_ev_tail) return 0;
    int32_t k = g_event_ring[g_ev_head].kind;
    g_ev_head = (g_ev_head + 1) % ARCA_EVENT_RING_CAP;
    return k;
}

// ===== OS File Watcher (kqueue on macOS / inotify on Linux) =====
int32_t arca_native_watch_path(const char* path) {
    if (!path) return -1;
#if defined(__APPLE__) || defined(__FreeBSD__)
    int kq = kqueue();
    if (kq < 0) return -1;
    int fd = open(path, O_EVTONLY);
    if (fd < 0) { close(kq); return -1; }
    struct kevent ev;
    EV_SET(&ev, fd, EVFILT_VNODE, EV_ADD | EV_CLEAR, NOTE_WRITE | NOTE_DELETE | NOTE_RENAME, 0, NULL);
    if (kevent(kq, &ev, 1, NULL, 0, NULL) < 0) {
        close(fd);
        close(kq);
        return -1;
    }
    return kq;
#elif defined(__linux__)
    int fd = inotify_init1(IN_NONBLOCK);
    if (fd < 0) return -1;
    if (inotify_add_watch(fd, path, IN_MODIFY | IN_CREATE | IN_DELETE) < 0) {
        close(fd);
        return -1;
    }
    return fd;
#else
    (void)path;
    return -1;
#endif
}
