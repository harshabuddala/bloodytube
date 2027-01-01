#import <Cocoa/Cocoa.h>
#include <stdlib.h>
#include <string.h>

static BOOL bt_turkish(void) {
    static dispatch_once_t once;
    static BOOL turkish;
    dispatch_once(&once, ^{
        @autoreleasepool {
            const char *override = getenv("BLOODYTUBE_LANGUAGE");
            if (override && (!strcmp(override, "tr") || !strcmp(override, "en"))) {
                turkish = !strcmp(override, "tr");
            } else {
                NSBundle *bundle = NSBundle.mainBundle;
                turkish = [bundle.bundleIdentifier isEqualToString:@"local.bloodytube.app"] &&
                          [bundle.preferredLocalizations.firstObject isEqualToString:@"tr"];
            }
        }
    });
    return turkish;
}

static void bt_translate_menu(NSMenu *menu, NSDictionary<NSString *, NSString *> *labels) {
    NSString *title = labels[menu.title];
    if (title) menu.title = title;
    for (NSMenuItem *item in menu.itemArray) {
        NSString *label = labels[item.title];
        if (label) item.title = label;
        if (item.submenu) bt_translate_menu(item.submenu, labels);
    }
}

static inline void bt_localize_menu(NSMenu *menu) {
    bt_translate_menu(menu, @{
        @"Hide BloodyTube": @"BloodyTube’u Gizle", @"Hide Others": @"Diğerlerini Gizle",
        @"Show All": @"Tümünü Göster", @"Quit BloodyTube": @"BloodyTube’dan Çık",
        @"Edit": @"Düzen", @"Undo": @"Geri Al", @"Redo": @"Yinele",
        @"Cut": @"Kes", @"Copy": @"Kopyala", @"Paste": @"Yapıştır",
        @"Select All": @"Tümünü Seç", @"View": @"Görüntü",
        @"Enter Full Screen": @"Tam Ekrana Geç", @"Exit Full Screen": @"Tam Ekrandan Çık",
        @"Window": @"Pencere", @"Minimize": @"Simge Durumuna Küçült",
        @"Zoom": @"Büyüt", @"Close": @"Kapat",
        @"Cancel Sign In": @"Girişten Vazgeç"
    });
}

static inline void bt_watch_menu(void) {
    [NSNotificationCenter.defaultCenter addObserverForName:NSWindowDidBecomeMainNotification
                                                   object:nil queue:nil usingBlock:^(NSNotification *note) {
        (void)note;
        static dispatch_once_t once;
        if (!NSApp.mainMenu) return;
        dispatch_once(&once, ^{
            bt_localize_menu(NSApp.mainMenu);
        });
    }];
}
