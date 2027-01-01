#import <Cocoa/Cocoa.h>
#import "../packages/gui/c/language_macos.h"
#import <Security/Security.h>
#import <WebKit/WebKit.h>
#include <libproc.h>
#include <unistd.h>

static NSString *const kService = @"bloodytube";
static NSString *const kOldService = @"bloodym";
static NSString *const kAccount = @"youtube-music";
static NSString *const kStart = @"https://accounts.google.com/ServiceLogin?service=youtube&continue=https%3A%2F%2Fmusic.youtube.com%2F";

static NSDictionary *vault_key(NSString *service) {
    return @{
        (__bridge id)kSecClass: (__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrService: service,
        (__bridge id)kSecAttrAccount: kAccount,
    };
}

static BOOL vault_drop(NSString *service) {
    OSStatus rc = SecItemDelete((__bridge CFDictionaryRef)vault_key(service));
    return rc == errSecSuccess || rc == errSecItemNotFound;
}

static BOOL vault_clear(void) {
    BOOL old = vault_drop(kOldService);
    return vault_drop(kService) && old;
}

static BOOL vault_save(NSString *cookie) {
    if (!vault_drop(kService)) return NO;
    NSMutableDictionary *item = [vault_key(kService) mutableCopy];
    item[(__bridge id)kSecValueData] = [cookie dataUsingEncoding:NSUTF8StringEncoding];
    item[(__bridge id)kSecAttrLabel] = @"BloodyTube YouTube Music session";
    if (SecItemAdd((__bridge CFDictionaryRef)item, NULL) != errSecSuccess) return NO;
    vault_drop(kOldService);
    return YES;
}

static NSString *vault_read(NSString *service) {
    NSMutableDictionary *query = [vault_key(service) mutableCopy];
    query[(__bridge id)kSecReturnData] = @YES;
    CFTypeRef found = NULL;
    if (SecItemCopyMatching((__bridge CFDictionaryRef)query, &found) != errSecSuccess) return nil;
    return [[NSString alloc] initWithData:CFBridgingRelease(found) encoding:NSUTF8StringEncoding];
}

static BOOL vault_has(NSString *service) {
    return SecItemCopyMatching((__bridge CFDictionaryRef)vault_key(service), NULL) == errSecSuccess;
}

static NSString *vault_load(void) {
    if (vault_has(kService)) return vault_read(kService);
    NSString *cookie = vault_read(kOldService);
    if (cookie.length) vault_save(cookie);
    return cookie;
}

static NSString *path_of(pid_t pid) {
    char path[PROC_PIDPATHINFO_MAXSIZE] = {0};
    return proc_pidpath(pid, path, sizeof(path)) > 0 ? @(path) : @"";
}

static BOOL asked_by_bloodytube(void) {
    NSString *home = path_of(getpid()).stringByDeletingLastPathComponent;
    return [path_of(getppid()) isEqualToString:[home stringByAppendingPathComponent:@"bloodytube-gui"]];
}

static int hand_over(NSString *cookie) {
    if (!cookie.length) return 1;
    puts(cookie.UTF8String);
    return fflush(stdout) == 0 ? 0 : 1;
}

static BOOL is_youtube(NSString *domain) {
    return [domain isEqualToString:@"youtube.com"] || [domain hasSuffix:@".youtube.com"];
}

static NSString *session_from(NSArray<NSHTTPCookie *> *cookies) {
    NSMutableArray<NSString *> *pairs = [NSMutableArray array];
    BOOL signed_in = NO;
    for (NSHTTPCookie *c in cookies) {
        if (!is_youtube(c.domain)) continue;
        [pairs addObject:[NSString stringWithFormat:@"%@=%@", c.name, c.value]];
        if ([c.name isEqualToString:@"SAPISID"]) signed_in = YES;
    }
    return signed_in ? [pairs componentsJoinedByString:@"; "] : nil;
}

@interface SignIn : NSObject <NSApplicationDelegate, NSWindowDelegate, WKNavigationDelegate, WKUIDelegate>
@property(nonatomic) NSWindow *window;
@property(nonatomic) WKWebView *web;
@property(nonatomic) dispatch_source_t parent;
@end

@implementation SignIn

- (void)addMenu {
    NSMenu *bar = [NSMenu new];
    NSMenuItem *app = [bar addItemWithTitle:@"" action:nil keyEquivalent:@""];
    app.submenu = [NSMenu new];
    [app.submenu addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
    [app.submenu addItemWithTitle:@"Cancel Sign In" action:@selector(terminate:) keyEquivalent:@"q"];
    NSMenuItem *edit = [bar addItemWithTitle:@"" action:nil keyEquivalent:@""];
    edit.submenu = [[NSMenu alloc] initWithTitle:@"Edit"];
    [edit.submenu addItemWithTitle:@"Undo" action:@selector(undo:) keyEquivalent:@"z"];
    [edit.submenu addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
    [edit.submenu addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
    [edit.submenu addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
    [edit.submenu addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
    if (bt_turkish()) bt_localize_menu(bar);
    NSApp.mainMenu = bar;
}

- (void)leaveWithParent {
    self.parent = dispatch_source_create(DISPATCH_SOURCE_TYPE_PROC, (uintptr_t)getppid(), DISPATCH_PROC_EXIT, dispatch_get_main_queue());
    dispatch_source_set_event_handler(self.parent, ^{ exit(1); });
    dispatch_resume(self.parent);
}

- (void)stayWithParent {
    pid_t front = NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier;
    BOOL ours = front == getppid() || front == getpid();
    self.window.level = ours ? NSFloatingWindowLevel : NSNormalWindowLevel;
    if (!ours) return;
    [NSApp unhideWithoutActivation];
    [self.window orderFrontRegardless];
}

- (void)followParent {
    NSNotificationCenter *center = NSWorkspace.sharedWorkspace.notificationCenter;
    for (NSNotificationName name in @[NSWorkspaceDidActivateApplicationNotification, NSWorkspaceActiveSpaceDidChangeNotification])
        [center addObserver:self selector:@selector(stayWithParent) name:name object:nil];
}

- (void)applicationDidFinishLaunching:(NSNotification *)note {
    [self addMenu];
    [self leaveWithParent];
    [self followParent];
    WKWebViewConfiguration *config = [WKWebViewConfiguration new];
    config.websiteDataStore = [WKWebsiteDataStore nonPersistentDataStore];
    config.applicationNameForUserAgent = @"Version/26.0 Safari/605.1.15";
    NSRect frame = NSMakeRect(0, 0, 520, 720);
    self.web = [[WKWebView alloc] initWithFrame:frame configuration:config];
    self.web.navigationDelegate = self;
    self.web.UIDelegate = self;
    NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable;
    self.window = [[NSWindow alloc] initWithContentRect:frame styleMask:style backing:NSBackingStoreBuffered defer:NO];
    self.window.releasedWhenClosed = NO;
    self.window.title = (bt_turkish() ? @"YouTube Music’te oturum aç" : @"Sign in to YouTube Music");
    self.window.contentView = self.web;
    self.window.delegate = self;
    self.window.level = NSFloatingWindowLevel;
    self.window.collectionBehavior = NSWindowCollectionBehaviorMoveToActiveSpace | NSWindowCollectionBehaviorFullScreenAuxiliary;
    [self.window center];
    [self.window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
    [self.web loadRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:kStart]]];
}

- (void)windowWillClose:(NSNotification *)note { exit(1); }

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)app { exit(1); }

- (void)webView:(WKWebView *)web didCommitNavigation:(WKNavigation *)nav {
    self.window.subtitle = web.URL.host ?: @"";
}

- (void)webView:(WKWebView *)web didFinishNavigation:(WKNavigation *)nav {
    if (![web.URL.host isEqualToString:@"music.youtube.com"]) return;
    [web.configuration.websiteDataStore.httpCookieStore getAllCookies:^(NSArray<NSHTTPCookie *> *cookies) {
        NSString *session = session_from(cookies);
        if (!session) return;
        if (!vault_save(session)) fputs("the Keychain did not keep the session\n", stderr);
        exit(hand_over(session));
    }];
}

- (void)webView:(WKWebView *)web didFailProvisionalNavigation:(WKNavigation *)nav withError:(NSError *)error {
    if (error.code == NSURLErrorCancelled) return;
    self.window.subtitle = error.localizedDescription;
}

- (WKWebView *)webView:(WKWebView *)web createWebViewWithConfiguration:(WKWebViewConfiguration *)config forNavigationAction:(WKNavigationAction *)action windowFeatures:(WKWindowFeatures *)features {
    [web loadRequest:action.request];
    return nil;
}

@end

static int run_window(void) {
    NSApplication *app = NSApplication.sharedApplication;
    SignIn *delegate = [SignIn new];
    app.delegate = delegate;
    [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [app run];
    return 1;
}

int main(int argc, const char **argv) {
    @autoreleasepool {
        if (argc != 2 || !asked_by_bloodytube()) {
            fputs("bloodytube-signin is started by bloodytube\n", stderr);
            return 2;
        }
        NSString *verb = @(argv[1]);
        if ([verb isEqualToString:@"signin"]) return run_window();
        if ([verb isEqualToString:@"session"]) return hand_over(vault_load());
        if ([verb isEqualToString:@"signout"]) return vault_clear() ? 0 : 1;
        return 2;
    }
}
