#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>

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
    if (!window.attachedSheet) [NSApp hide:nil];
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
    [NSNotificationCenter.defaultCenter addObserverForName:NSWindowDidBecomeMainNotification
                                                   object:nil queue:nil usingBlock:^(NSNotification *note) {
        bt_main_window(note.object);
    }];
}
