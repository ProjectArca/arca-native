#import <Cocoa/Cocoa.h>
#import <CoreGraphics/CoreGraphics.h>
#include <stdint.h>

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
