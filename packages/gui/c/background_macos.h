#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>

static BOOL bt_hidden_by_close;

int bym_glass_background(void) { return bt_hidden_by_close; }

@interface BTMainWindowDelegate : NSObject <NSWindowDelegate>
@property(nonatomic, weak) id<NSWindowDelegate> original;
@end

@implementation BTMainWindowDelegate
- (BOOL)respondsToSelector:(SEL)selector {
    return [super respondsToSelector:selector] || [self.original respondsToSelector:selector];
}
- (id)forwardingTargetForSelector:(SEL)selector {
    if ([self.original respondsToSelector:selector]) return self.original;
    return [super forwardingTargetForSelector:selector];
}
- (BOOL)windowShouldClose:(NSWindow *)window {
    if (!window.attachedSheet) {
        bt_hidden_by_close = YES;
        [NSApp hide:nil];
    }
    return NO;
}
@end

static void bt_main_window(NSWindow *window) {
    static char key;
    if (!(window.styleMask & NSWindowStyleMaskTitled) || [window isKindOfClass:NSPanel.class] ||
        ![window.title isEqualToString:@"BloodyTube"] || objc_getAssociatedObject(window, &key)) return;
    BTMainWindowDelegate *handler = [BTMainWindowDelegate new];
    handler.original = window.delegate;
    objc_setAssociatedObject(window, &key, handler, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    window.delegate = handler;
}

static void bt_prepare_window(void) {
    [NSNotificationCenter.defaultCenter addObserverForName:NSApplicationDidUnhideNotification
                                                   object:nil queue:nil usingBlock:^(NSNotification *note) {
        (void)note;
        bt_hidden_by_close = NO;
    }];
    [NSNotificationCenter.defaultCenter addObserverForName:NSWindowDidBecomeMainNotification
                                                   object:nil queue:nil usingBlock:^(NSNotification *note) {
        bt_main_window(note.object);
    }];
}
