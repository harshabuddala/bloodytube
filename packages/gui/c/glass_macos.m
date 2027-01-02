#import <Cocoa/Cocoa.h>
#import <QuartzCore/CAMetalLayer.h>
#import <objc/runtime.h>
#include <stdatomic.h>

static atomic_int glass_seen = 1;
static atomic_int main_seen = 1;

static void look_again(void) {
    int seen = 0, main = 0;
    for (NSWindow *w in NSApp.windows) {
        if (!(w.occlusionState & NSWindowOcclusionStateVisible)) continue;
        seen = 1;
        if (w.styleMask & NSWindowStyleMaskTitled) main = 1;
    }
    atomic_store(&glass_seen, seen);
    atomic_store(&main_seen, main);
}

typedef struct { float x, y, w, h; } Frame;
typedef struct { float px, py; uint32_t held; Frame frame, area; } FloatFacts;

static __weak NSWindow *pane;

static Frame frame_of(NSRect r) { return (Frame){ (float)r.origin.x, (float)r.origin.y, (float)r.size.width, (float)r.size.height }; }

static NSWindow *find_pane(void) {
    Class panel = NSClassFromString(@"UiPanel");
    for (NSWindow *w in NSApp.windows) {
        if (panel && [w isKindOfClass:panel] && w.level == NSFloatingWindowLevel) return w;
    }
    return nil;
}

void bym_glass_look_again(void) { @autoreleasepool { look_again(); } }

void bym_glass_float_dress(void) {
    @autoreleasepool {
        NSWindow *w = find_pane();
        pane = w;
        if (!w) return;
        w.canHide = NO;
        w.hasShadow = YES;
        CALayer *root = w.contentView.layer;
        root.cornerRadius = 12.0;
        root.cornerCurve = kCACornerCurveContinuous;
        root.masksToBounds = YES;
        [w invalidateShadow];
        look_again();
    }
}

int bym_glass_float_look(FloatFacts *out) {
    @autoreleasepool {
        NSWindow *w = pane;
        if (!w || !out) return 0;
        NSPoint at = NSEvent.mouseLocation;
        NSScreen *screen = w.screen ?: NSScreen.mainScreen;
        out->px = (float)at.x;
        out->py = (float)at.y;
        out->held = (uint32_t)(NSEvent.pressedMouseButtons & 1u);
        out->frame = frame_of(w.frame);
        out->area = frame_of(screen ? screen.visibleFrame : w.frame);
        return 1;
    }
}

void bym_glass_float_place(float x, float y, float wide, float high) {
    @autoreleasepool {
        NSWindow *w = pane;
        NSRect to = NSMakeRect(x, y, wide, high);
        if (!w || NSEqualRects(to, w.frame)) return;
        if (NSEqualSizes(to.size, w.frame.size)) { [w setFrameOrigin:to.origin]; return; }
        [w setFrame:to display:NO];
        [w invalidateShadow];
    }
}

void bym_glass_float_home(void) {
    @autoreleasepool {
        [NSApp unhide:nil];
        for (NSWindow *w in NSApp.windows) {
            if (!(w.styleMask & NSWindowStyleMaskTitled) || !(w.miniaturized || w.canBecomeMainWindow)) continue;
            if (w.miniaturized) [w deminiaturize:nil];
            [w makeKeyAndOrderFront:nil];
        }
        [NSApp activateIgnoringOtherApps:YES];
    }
}

static void (*set_count)(id, SEL, NSUInteger);

static void set_two(id layer, SEL name, NSUInteger count) { set_count(layer, name, MIN(count, 2)); }

static void spare_buffers(void) {
    Method m = class_getInstanceMethod(CAMetalLayer.class, @selector(setMaximumDrawableCount:));
    if (!m || set_count) return;
    set_count = (void (*)(id, SEL, NSUInteger))method_getImplementation(m);
    method_setImplementation(m, (IMP)set_two);
}

void bym_glass_settle(void) {
    @autoreleasepool {
        spare_buffers();
        [NSNotificationCenter.defaultCenter addObserverForName:NSWindowDidChangeOcclusionStateNotification
                                                       object:nil
                                                        queue:NSOperationQueue.mainQueue
                                                   usingBlock:^(NSNotification *note) {
                                                       (void)note;
                                                       look_again();
                                                   }];
    }
}

void bym_glass_keep_title_bar(void) {}

int bym_glass_seen(void) { return atomic_load(&glass_seen); }

int bym_glass_in_use(void) { return 1; }

int bym_glass_main_seen(void) { return atomic_load(&main_seen); }

int bym_glass_calm(void) {
    @autoreleasepool {
        return NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion ? 1 : 0;
    }
}

void bym_glass_title_patch(float x, float y, float w, float h) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
}

void bym_glass_title_bar(float deep) {
    (void)deep;
}

int bym_glass_take_turn(void) { return 0; }

void bym_glass_stay_lit(int on) { (void)on; }

int bym_glass_only_copy(void) { return 1; }

int bym_glass_place(void *out) {
    (void)out;
    return 0;
}

void bym_glass_open_at(const void *to) { (void)to; }
