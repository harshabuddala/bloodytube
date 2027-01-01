#import <Cocoa/Cocoa.h>
#include <assert.h>
#import "background_macos.h"

@interface TestApp : NSApplication
@property NSUInteger hides;
@end
@implementation TestApp
- (void)hide:(id)sender { (void)sender; self.hides++; }
@end

@interface TestDelegate : NSObject <NSWindowDelegate>
@property NSUInteger closes, resizes;
@end
@implementation TestDelegate
- (BOOL)windowShouldClose:(NSWindow *)window { (void)window; self.closes++; return YES; }
- (void)windowDidResize:(NSNotification *)note { (void)note; self.resizes++; }
@end

int main(void) {
    @autoreleasepool {
        TestApp *app = (TestApp *)[TestApp sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyProhibited];
        bt_prepare_window();
        TestDelegate *original = [TestDelegate new];
        NSWindow *main = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 640, 540)
                                                   styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                     backing:NSBackingStoreBuffered defer:YES];
        main.title = @"BloodyTube";
        main.delegate = original;
        main.releasedWhenClosed = NO;
        NSNotificationCenter *nc = NSNotificationCenter.defaultCenter;
        [nc postNotificationName:NSWindowDidBecomeMainNotification object:main];
        id<NSWindowDelegate> handler = main.delegate;
        assert(handler != original);
        [nc postNotificationName:NSWindowDidBecomeMainNotification object:main];
        assert(handler == main.delegate);
        [main performClose:nil];
        [main performClose:nil];
        assert(app.hides == 2 && original.closes == 0);
        assert(bym_glass_background());
        [nc postNotificationName:NSApplicationDidUnhideNotification object:app];
        assert(!bym_glass_background());
        NSUInteger before = original.resizes;
        [nc postNotificationName:NSWindowDidResizeNotification object:main];
        assert(original.resizes == before + 1);
        NSPanel *panel = [[NSPanel alloc] initWithContentRect:NSMakeRect(0, 0, 240, 135)
                                                   styleMask:NSWindowStyleMaskBorderless
                                                     backing:NSBackingStoreBuffered defer:YES];
        panel.delegate = original;
        [nc postNotificationName:NSWindowDidBecomeMainNotification object:panel];
        assert(panel.delegate == original);
        main.delegate = nil;
        [main close];
    }
    return 0;
}
