#import <Cocoa/Cocoa.h>
#import <CoreGraphics/CoreGraphics.h>
#include <stdint.h>

#define ARCA_EVENT_RING_CAP 1024

typedef struct {
    int32_t kind;
    int32_t code;
    int32_t x;
    int32_t y;
} ArcaNativeEvent;

static ArcaNativeEvent g_ev_ring[ARCA_EVENT_RING_CAP];
static int32_t g_ev_h = 0, g_ev_t = 0;

int32_t arca_native_push_event(int32_t kind, int32_t code, int32_t x, int32_t y) {
    int32_t next = (g_ev_t + 1) % ARCA_EVENT_RING_CAP;
    if (next == g_ev_h) return -1;
    g_ev_ring[g_ev_t] = (ArcaNativeEvent){ kind, code, x, y };
    g_ev_t = next;
    return 0;
}

int32_t arca_native_poll_event_kind(void) {
    if (g_ev_h == g_ev_t) return 0;
    int32_t k = g_ev_ring[g_ev_h].kind;
    g_ev_h = (g_ev_h + 1) % ARCA_EVENT_RING_CAP;
    return k;
}

int64_t arca_native_window_open(const char* title, int32_t width, int32_t height) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        NSRect rect = NSMakeRect(0, 0, width > 0 ? width : 960, height > 0 ? height : 640);
        NSWindow* win = [[NSWindow alloc]
            initWithContentRect:rect
                      styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable)
                        backing:NSBackingStoreBuffered
                          defer:NO];
        [win setTitle:[NSString stringWithUTF8String:(title ? title : "Arca Native")]];
        [win center];
        [win makeKeyAndOrderFront:nil];
        return (int64_t)(__bridge_retained void*)win;
    }
}
