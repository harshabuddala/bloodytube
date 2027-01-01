#import "language_macos.h"
#include <assert.h>

int main(int argc, const char **argv) {
    @autoreleasepool {
        assert(argc == 2);
        BOOL turkish = !strcmp(argv[1], "tr");
        assert(bt_turkish() == turkish);
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
        NSMenu *bar = [NSMenu new];
        NSMenuItem *edit = [bar addItemWithTitle:@"Edit" action:nil keyEquivalent:@""];
        edit.submenu = [[NSMenu alloc] initWithTitle:@"Edit"];
        NSMenuItem *copy = [edit.submenu addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
        NSMenuItem *other = [edit.submenu addItemWithTitle:@"Other" action:nil keyEquivalent:@""];
        if (bt_turkish()) bt_localize_menu(bar);
        assert([edit.title isEqualToString:(turkish ? @"Düzen" : @"Edit")]);
        assert([edit.submenu.title isEqualToString:edit.title]);
        assert([copy.title isEqualToString:(turkish ? @"Kopyala" : @"Copy")]);
        assert([copy.keyEquivalent isEqualToString:@"c"] && copy.action == @selector(copy:));
        assert([other.title isEqualToString:@"Other"]);
    }
    return 0;
}
