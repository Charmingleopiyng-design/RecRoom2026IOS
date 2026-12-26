// RecRoomRedirect.c — iOS runtime redirect for Rec Room 2026.02.05.01 (2026020501).
//
// Loaded as an injected dylib. Does not modify IL2CPP metadata, Unity assets or
// any game method on disk. At runtime it:
//   1. resolves BestHTTP.HTTPManager.SendRequest(HTTPRequest) through the exported
//      IL2CPP API and inline-hooks it with Dobby;
//   2. rewrites ns.rec.net (and *.ns.rec.net) URLs to ns.recroom.net before the
//      request leaves, keeping the original scheme/path/query;
//   3. hooks LegacyTlsAuthentication.NotifyServerCertificate and skips certificate
//      verification for recroom hosts;
//   4. installs OS-level fallbacks: NSURL/NSMutableURLRequest/NSURLComponents
//      swizzles, getaddrinfo/gethostbyname redirection and SecTrust bypass for
//      UnityFramework's imports;
//   5. shows a small UIKit console in the top-right corner for 10 seconds.
//
// Built freestanding (no Apple SDK headers) with clang -target arm64-apple-ios14.0.

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdarg.h>

// ---------------------------------------------------------------------------
// Minimal libc / runtime declarations (no SDK headers needed)
// ---------------------------------------------------------------------------
typedef void FILE;

extern unsigned long strlen(const char *);
extern int strcmp(const char *, const char *);
extern int strncmp(const char *, const char *, unsigned long);
extern int memcmp(const void *, const void *, unsigned long);
extern void *memcpy(void *, const void *, unsigned long);
extern void *memset(void *, int, unsigned long);
extern int snprintf(char *, unsigned long, const char *, ...);
extern int vsnprintf(char *, unsigned long, const char *, va_list);
extern int fprintf(FILE *, const char *, ...);
extern FILE *fopen(const char *, const char *);
extern int fclose(FILE *);
extern int fflush(FILE *);
extern char *getenv(const char *);
extern int usleep(unsigned int);
extern int mprotect(void *, unsigned long, int);
extern void *mmap(void *, unsigned long, int, int, int, long long);
extern int vm_protect(int, uint64_t, uint64_t, int, int);
extern int mach_vm_allocate(int, uint64_t *, uint64_t, int);
extern int mach_vm_deallocate(int, uint64_t, uint64_t);
extern int mach_vm_remap(int, uint64_t *, uint64_t, uint64_t, int, int, uint64_t, int, int *, int *, int);
extern int mach_task_self_;
extern void sys_icache_invalidate(void *, unsigned long);

typedef void *pthread_t;
extern int pthread_create(pthread_t *, const void *, void *(*)(void *), void *);

extern void *dlopen(const char *, int);
extern void *dlsym(void *, const char *);
typedef struct {
    const char *dli_fname;
    void *dli_fbase;
    const char *dli_sname;
    void *dli_saddr;
} Dl_info;
extern int dladdr(const void *, Dl_info *);
#define RTLD_DEFAULT ((void *)-2)

// Mach / mmap constants for the minimal ARM64 inline hook.
#define RF_PROT_READ 1
#define RF_PROT_WRITE 2
#define RF_PROT_EXEC 4
#define RF_MAP_PRIVATE 0x0002
#define RF_MAP_FIXED 0x0010
#define RF_MAP_ANON 0x1000
#define RF_MAP_FAILED ((void *)-1)
extern int *__error(void);
#define RF_VM_PROT_READ 1
#define RF_VM_PROT_WRITE 2
#define RF_VM_PROT_EXECUTE 4
#define RF_VM_PROT_COPY 0x10
#define RF_VM_FLAGS_OVERWRITE 0x4000
#define RF_VM_INHERIT_COPY 1
#define RF_PAGE_SIZE 0x4000ul

// UnityFramework (build 2026020501) addresses used by the offline entry patch.
// The two entry points are pre-patched in the IPA to jump through 8-byte slots
// placed in the zero-filled __DATA padding at 0x17fb3000; this dylib fills the
// slots at startup. No runtime modification of game text pages is performed.
#if defined(RR_BUILD_20250718)
// Rec Room Beta iOS 2025071801 (Unity 2021.3.41f1, IL2CPP metadata 31.0)
#define UF_SEND_VMADDR 0xc1df870ul
#define UF_TLS_VMADDR 0xc1d57e0ul
#define UF_SLOT_SEND_VMADDR 0x13de3e00ul
#define UF_SLOT_TLS_VMADDR 0x13de3e08ul
#define UF_TM_SEND_VMADDR 0x12045000ul
#define UF_TM_TLS_VMADDR 0x12045020ul
#define UF_LITERAL_SLOT_VMADDR 0x134fc8f0ul
#define UF_VERSION_SLOT_VMADDR 0x13482260ul
#define RR_OLD_VERSION "20250718.01"
#elif defined(RR_BUILD_20260323)
// Rec Room Beta iOS 2026032301 (Unity 6000.0.27f1)
#define UF_SEND_VMADDR 0x1071ff10ul
#define UF_TLS_VMADDR 0x10713c70ul
#define UF_SLOT_SEND_VMADDR 0x18053c00ul
#define UF_SLOT_TLS_VMADDR 0x18053c08ul
#define UF_TM_SEND_VMADDR 0x15fa5000ul
#define UF_TM_TLS_VMADDR 0x15fa5020ul
#define UF_LITERAL_SLOT_VMADDR 0x176fe7f8ul
#define UF_VERSION_SLOT_VMADDR 0x1767d968ul
#define RR_OLD_VERSION "20260323.01"
// Tachyon voice RSA public key literal "MXXWBCGZKCT.PMHQDGYZZXO" (build 2026032301)
#define UF_TACHYON_KEY_SLOT_VMADDR 0x176870c8ul
#define RR_TACHYON_CLASS_NS "RecRoom.RoomLoading.PhotonClients"
#define RR_TACHYON_CLASS_NAME "MXXWBCGZKCT"
#define RR_TACHYON_KEY_FIELD "PMHQDGYZZXO"
#define UF_SLOT_TACHYON_ENDPOINT_VMADDR 0x18053c10ul
#define UF_SLOT_TACHYON_FAILURE_VMADDR 0x18053c18ul
#define UF_SLOT_TACHYON_CONNECTED_VMADDR 0x18053c20ul
#define UF_SLOT_TACHYON_DISCONNECTED_VMADDR 0x18053c28ul
#define UF_TM_TACHYON_ENDPOINT_VMADDR 0x15fa5040ul
#define UF_TM_TACHYON_FAILURE_VMADDR 0x15fa5060ul
#define UF_TM_TACHYON_CONNECTED_VMADDR 0x15fa5080ul
#define UF_TM_TACHYON_DISCONNECTED_VMADDR 0x15fa50a0ul
#define UF_SLOT_TACHYON_CTOR_VMADDR 0x18053c30ul
#define UF_SLOT_TACHYON_SETUP_VMADDR 0x18053c40ul
#define UF_SLOT_TACHYON_STOPPED_VMADDR 0x18053c48ul
#define UF_SLOT_TACHYON_FAIL_VMADDR 0x18053c50ul
#define UF_TM_TACHYON_CTOR_VMADDR 0x15fa50c0ul
#define UF_TM_TACHYON_SETUP_VMADDR 0x15fa5100ul
#define UF_TM_TACHYON_STOPPED_VMADDR 0x15fa5120ul
#define UF_TM_TACHYON_FAIL_VMADDR 0x15fa5140ul
#elif defined(RR_BUILD_20260305)
// Rec Room Beta iOS 2026030501 (Unity 6000.0.27f1)
#define UF_SEND_VMADDR 0x10719d5cul
#define UF_TLS_VMADDR 0x1070f0a4ul
#define UF_SLOT_SEND_VMADDR 0x18047c00ul
#define UF_SLOT_TLS_VMADDR 0x18047c08ul
#define UF_TM_SEND_VMADDR 0x15f9d000ul
#define UF_TM_TLS_VMADDR 0x15f9d020ul
#define UF_LITERAL_SLOT_VMADDR 0x176f65b0ul
#define UF_VERSION_SLOT_VMADDR 0x17675780ul
#define RR_OLD_VERSION "20260305.01"
#else
// Rec Room Beta iOS 2026020501 (Unity 6000.0.27f1)
#define UF_SEND_VMADDR 0x106e6928ul
#define UF_TLS_VMADDR 0x106dbb74ul
#define UF_SLOT_SEND_VMADDR 0x17fb3000ul
#define UF_SLOT_TLS_VMADDR 0x17fb3008ul
#define UF_TM_SEND_VMADDR 0x15f2d000ul
#define UF_TM_TLS_VMADDR 0x15f2d020ul
#define UF_LITERAL_SLOT_VMADDR 0x1767b610ul
#define UF_VERSION_SLOT_VMADDR 0x175faac8ul
#define RR_OLD_VERSION "20260205.01"
#endif
#if defined(UF_TACHYON_KEY_SLOT_VMADDR) && defined(RR_TACHYON_PUBLIC_KEY_XML)
#define RR_TACHYON_OVERRIDE 1
#endif
static int g_static_hooks_armed = 0;
static volatile int g_hook_ready = 0;

// Dispatch / blocks
typedef void (^dispatch_block_t)(void);
typedef uint64_t dispatch_time_t;
typedef void *dispatch_queue_t;
// On iOS, dispatch_get_main_queue() is a macro/inline expanding to &_dispatch_main_q.
// There is no exported function named dispatch_get_main_queue; importing one makes
// dyld abort before any constructor runs. UnityFramework itself imports __dispatch_main_q.
extern char _dispatch_main_q;
static inline dispatch_queue_t main_queue(void) {
    return (dispatch_queue_t)&_dispatch_main_q;
}
extern dispatch_time_t dispatch_time(dispatch_time_t when, int64_t delta);
extern void dispatch_async(dispatch_queue_t queue, dispatch_block_t block);
extern void dispatch_after(dispatch_time_t when, dispatch_queue_t queue, dispatch_block_t block);
#define DISPATCH_TIME_NOW 0ull
#define NSEC_PER_SEC 1000000000ull

// ---------------------------------------------------------------------------
// Tiny atomic spinlock + logging (file + overlay snapshot)
// ---------------------------------------------------------------------------
static volatile int g_log_lock = 0;

static void lock_log(void) {
    while (__atomic_exchange_n(&g_log_lock, 1, __ATOMIC_ACQUIRE)) {
    }
}
static void unlock_log(void) {
    __atomic_store_n(&g_log_lock, 0, __ATOMIC_RELEASE);
}

#define MAX_LOG_LINES 9
#define LOG_LINE_LEN 96

typedef struct {
    char text[MAX_LOG_LINES * LOG_LINE_LEN + 16];
    int lines;
} LogSnapshot;

static char g_log_lines[MAX_LOG_LINES][LOG_LINE_LEN];
static int g_log_count = 0;
static int g_log_total = 0;
static volatile int g_redirect_count = 0;
static volatile int g_dns_redirect_count = 0;
static volatile int g_url_redirect_count = 0;
static volatile int g_tls_bypass_count = 0;
static volatile int g_sec_bypass_count = 0;
static volatile int g_sec_note_count = 0;

static int g_overlay_ready = 0;
static char g_status_text[32] = "LOADING";
static void overlay_apply_snapshot(LogSnapshot snap);

static void build_snapshot_locked(LogSnapshot *snap) {
    int start = g_log_count > MAX_LOG_LINES ? g_log_count - MAX_LOG_LINES : 0;
    int out = 0;
    snap->text[0] = '\0';
    for (int i = start; i < g_log_count; i++) {
        int n = (int)strlen(g_log_lines[i]);
        if (out + n + 2 >= (int)sizeof(snap->text)) {
            break;
        }
        memcpy(snap->text + out, g_log_lines[i], (unsigned long)n);
        out += n;
        if (i + 1 < g_log_count) {
            snap->text[out++] = '\n';
        }
    }
    snap->text[out] = '\0';
    snap->lines = g_log_count - start;
    if (snap->lines > MAX_LOG_LINES) {
        snap->lines = MAX_LOG_LINES;
    }
}

static void write_log_file(const char *line) {
    // Prefer the app's Documents folder: Info.plist has UIFileSharingEnabled=true,
    // so RecRoomRedirect.log is visible in Files > On My iPhone > Rec Room even
    // if the app exits before the overlay appears. Fall back to tmp.
    FILE *f = NULL;
    const char *home = getenv("HOME");
    char path[512];
    if (home && home[0]) {
        snprintf(path, sizeof(path), "%s/Documents/RecRoomRedirect.log", home);
        f = fopen(path, "a");
    }
    if (!f) {
        const char *tmp = getenv("TMPDIR");
        if (!tmp || !tmp[0]) {
            tmp = "/tmp";
        }
        snprintf(path, sizeof(path), "%s/RecRoomRedirect.log", tmp);
        f = fopen(path, "a");
    }
    if (!f) {
        return;
    }
    fprintf(f, "%s\n", line);
    fflush(f);
    fclose(f);
}

static void Log(const char *fmt, ...) {
    char msg[LOG_LINE_LEN * 2];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    msg[sizeof(msg) - 1] = '\0';

    LogSnapshot snap;
    lock_log();
    write_log_file(msg);
    if (g_log_total >= MAX_LOG_LINES) {
        for (int i = 1; i < MAX_LOG_LINES; i++) {
            memcpy(g_log_lines[i - 1], g_log_lines[i], LOG_LINE_LEN);
        }
        g_log_count = MAX_LOG_LINES - 1;
    }
    if (g_log_count < MAX_LOG_LINES) {
        snprintf(g_log_lines[g_log_count], LOG_LINE_LEN, "%s", msg);
        g_log_count++;
    }
    g_log_total++;
    build_snapshot_locked(&snap);
    unlock_log();

    if (g_overlay_ready) {
        dispatch_async(main_queue(), ^{
          overlay_apply_snapshot(snap);
        });
    }
}

// Log first few redirects so the 10-second console shows activity without
// turning into a request log. Paths/queries are never logged.
static void note_redirect(const char *via) {
    int n = __atomic_add_fetch(&g_redirect_count, 1, __ATOMIC_RELAXED);
    if (n <= 4) {
        Log("Redirect[%s] ns.rec.net -> %s", via, RR_TARGET_HOST);
    }
}

// ---------------------------------------------------------------------------
// URL helpers
// ---------------------------------------------------------------------------
#include "url_rewrite.h"


// ---------------------------------------------------------------------------
// Objective-C runtime / UIKit helpers (no SDK headers)
// ---------------------------------------------------------------------------
typedef void *id;
typedef void *SEL;
typedef void *Class;

extern id objc_msgSend(id self, SEL op, ...);
extern SEL sel_registerName(const char *name);
extern Class objc_getClass(const char *name);
extern void *class_getClassMethod(Class cls, SEL name);
extern void *class_getInstanceMethod(Class cls, SEL name);
extern void *method_getImplementation(void *method);
extern void *method_setImplementation(void *method, void *imp);

static inline SEL S(const char *name) {
    return sel_registerName(name);
}
static inline id send0(id o, const char *sel) {
    return ((id(*)(id, SEL))objc_msgSend)(o, S(sel));
}
static inline id send1(id o, const char *sel, id a) {
    return ((id(*)(id, SEL, id))objc_msgSend)(o, S(sel), a);
}
static inline void send_set_id(id o, const char *sel, id a) {
    ((void (*)(id, SEL, id))objc_msgSend)(o, S(sel), a);
}
static inline void send_set_long(id o, const char *sel, long a) {
    ((void (*)(id, SEL, long))objc_msgSend)(o, S(sel), a);
}
static inline void send_set_bool(id o, const char *sel, bool a) {
    ((void (*)(id, SEL, bool))objc_msgSend)(o, S(sel), (bool)a);
}
static inline void send_set_double(id o, const char *sel, double a) {
    ((void (*)(id, SEL, double))objc_msgSend)(o, S(sel), a);
}

typedef struct {
    double x, y;
} CGPoint;
typedef struct {
    double width, height;
} CGSize;
typedef struct {
    CGPoint origin;
    CGSize size;
} CGRect;
typedef struct {
    double top, left, bottom, right;
} UIEdgeInsets;

static CGRect make_rect(double x, double y, double w, double h) {
    CGRect r;
    r.origin.x = x;
    r.origin.y = y;
    r.size.width = w;
    r.size.height = h;
    return r;
}
static inline id send_init_rect(id o, const char *sel, CGRect r) {
    return ((id(*)(id, SEL, CGRect))objc_msgSend)(o, S(sel), r);
}
static inline void send_set_rect(id o, const char *sel, CGRect r) {
    ((void (*)(id, SEL, CGRect))objc_msgSend)(o, S(sel), r);
}
static inline CGRect send_rect(id o, const char *sel) {
    return ((CGRect(*)(id, SEL))objc_msgSend)(o, S(sel));
}
static inline UIEdgeInsets send_insets(id o, const char *sel) {
    return ((UIEdgeInsets(*)(id, SEL))objc_msgSend)(o, S(sel));
}
static inline id send_color(double r, double g, double b, double a) {
    return ((id(*)(id, SEL, double, double, double, double))objc_msgSend)(
        objc_getClass("UIColor"), S("colorWithRed:green:blue:alpha:"), r, g, b, a);
}
static inline id send_double_arg(id o, const char *sel, double v) {
    return ((id(*)(id, SEL, double))objc_msgSend)(o, S(sel), v);
}

static id nsstr(const char *s) {
    if (!s) {
        s = "";
    }
    return ((id(*)(id, SEL, const char *))objc_msgSend)(
        objc_getClass("NSString"), S("stringWithUTF8String:"), s);
}
static const char *cstr(id ns) {
    if (!ns) {
        return NULL;
    }
    return ((const char *(*)(id, SEL))objc_msgSend)(ns, S("UTF8String"));
}
static int has_selector(id o, const char *sel) {
    if (!o) {
        return 0;
    }
    return ((bool (*)(id, SEL, SEL))objc_msgSend)(o, S("respondsToSelector:"), S(sel)) ? 1 : 0;
}

// ---------------------------------------------------------------------------
// UIKit overlay: a compact console at the top-right for 10 seconds
// ---------------------------------------------------------------------------
static id g_window = NULL;
static id g_root_view = NULL;
static id g_panel = NULL;
static id g_title = NULL;
static id g_status = NULL;
static id g_subtitle = NULL;
static id g_sep = NULL;
static id g_body = NULL;
static int g_overlay_attempts = 0;

#define PANEL_WIDTH 380.0
#define OVERLAY_SECONDS 10

static void overlay_layout(void) {
    if (!g_overlay_ready || !g_window || !g_panel || !g_root_view) {
        return;
    }
    CGRect wb = send_rect(g_window, "bounds");
    UIEdgeInsets ins = send_insets(g_root_view, "safeAreaInsets");
    int lines = g_log_total > MAX_LOG_LINES ? MAX_LOG_LINES : g_log_total;
    double body_h = lines * 13.5 + 4.0;
    if (body_h < 42.0) {
        body_h = 42.0;
    }
    double panel_h = 55.0 + body_h + 10.0;
    double max_h = wb.size.height - 24.0 - ins.top;
    if (panel_h > max_h) {
        panel_h = max_h;
        body_h = panel_h - 65.0;
    }
    double x = wb.size.width - PANEL_WIDTH - 14.0 - ins.right;
    double y = 14.0 + ins.top;
    if (x < 8.0) {
        x = 8.0;
    }
    send_set_rect(g_panel, "setFrame:", make_rect(x, y, PANEL_WIDTH, panel_h));
    send_set_rect(g_title, "setFrame:", make_rect(16.0, 9.0, 220.0, 19.0));
    send_set_rect(g_status, "setFrame:", make_rect(PANEL_WIDTH - 122.0, 9.0, 106.0, 19.0));
    send_set_rect(g_subtitle, "setFrame:", make_rect(16.0, 29.0, PANEL_WIDTH - 32.0, 14.0));
    send_set_rect(g_sep, "setFrame:", make_rect(16.0, 46.0, PANEL_WIDTH - 32.0, 1.0));
    send_set_rect(g_body, "setFrame:", make_rect(16.0, 54.0, PANEL_WIDTH - 32.0, body_h));
}

static void overlay_apply_snapshot(LogSnapshot snap) {
    if (!g_overlay_ready || !g_body) {
        return;
    }
    send_set_id(g_body, "setText:", nsstr(snap.text));
    overlay_layout();
}

static id make_label(id font, id color, const char *text) {
    id cls = objc_getClass("UILabel");
    id label = send0(cls, "alloc");
    label = send_init_rect(label, "initWithFrame:", make_rect(0, 0, 10, 10));
    send_set_id(label, "setFont:", font);
    send_set_id(label, "setTextColor:", color);
    send_set_id(label, "setText:", nsstr(text));
    send_set_id(label, "setBackgroundColor:", send0(objc_getClass("UIColor"), "clearColor"));
    send_set_long(label, "setNumberOfLines:", 0);
    send_set_bool(label, "setOpaque:", false);
    return label;
}

static void overlay_hide(void) {
    if (g_window) {
        send_set_bool(g_window, "setHidden:", true);
    }
}

typedef struct {
    char text[32];
} StatusSnapshot;

static void overlay_apply_status(StatusSnapshot snap) {
    if (g_status && snap.text[0]) {
        send_set_id(g_status, "setText:", nsstr(snap.text));
        send_set_id(g_status, "setTextColor:",
                    strcmp(snap.text, "PATCH ACTIVE") == 0
                        ? send_color(0.34, 0.95, 0.62, 1.0)
                        : send_color(1.0, 0.76, 0.32, 1.0));
    }
}

static void set_status(const char *text) {
    if (!text) {
        text = "";
    }
    StatusSnapshot snap;
    snprintf(snap.text, sizeof(snap.text), "%s", text);
    lock_log();
    snprintf(g_status_text, sizeof(g_status_text), "%s", snap.text);
    unlock_log();
    if (g_overlay_ready) {
        dispatch_async(main_queue(), ^{
          overlay_apply_status(snap);
        });
    }
}

static void overlay_setup(id key_window) {
    Log("Overlay: creating window");
    id window_cls = objc_getClass("UIWindow");
    if (!window_cls || !key_window) {
        return;
    }
    id scene = send0(key_window, "windowScene");
    id win = send0(window_cls, "alloc");
    if (scene) {
        win = send1(win, "initWithWindowScene:", scene);
    } else {
        id screen = send0(objc_getClass("UIScreen"), "mainScreen");
        CGRect sb = send_rect(screen, "bounds");
        win = send_init_rect(win, "initWithFrame:", sb);
    }
    if (!win) {
        return;
    }
    send_set_double(win, "setWindowLevel:", 2001.0); // above alerts, never key
    send_set_bool(win, "setOpaque:", false);
    send_set_id(win, "setBackgroundColor:", send0(objc_getClass("UIColor"), "clearColor"));
    send_set_bool(win, "setUserInteractionEnabled:", false); // touches pass to the game window
    send_set_long(win, "setHidden:", 0);

    id vc = send0(send0(objc_getClass("UIViewController"), "alloc"), "init");
    if (!vc) {
        return;
    }
    id view = send0(vc, "view");
    send_set_id(view, "setBackgroundColor:", send0(objc_getClass("UIColor"), "clearColor"));
    send_set_bool(view, "setUserInteractionEnabled:", false);
    send_set_id(win, "setRootViewController:", vc);
    Log("Overlay: window ready");

    // Fonts: Menlo when present, system fonts otherwise.
    id title_font = send_double_arg(objc_getClass("UIFont"), "boldSystemFontOfSize:", 13.5);
    id f = ((id(*)(id, SEL, id, double))objc_msgSend)(
        objc_getClass("UIFont"), S("fontWithName:size:"), nsstr("Menlo-Bold"), 13.0);
    if (f) {
        title_font = f;
    }
    id body_font = ((id(*)(id, SEL, double, double))objc_msgSend)(
        objc_getClass("UIFont"), S("monospacedSystemFontOfSize:weight:"), 10.5, 0.0);
    if (!body_font) {
        f = ((id(*)(id, SEL, id, double))objc_msgSend)(
            objc_getClass("UIFont"), S("fontWithName:size:"), nsstr("Menlo"), 10.5);
        body_font = f ? f : send_double_arg(objc_getClass("UIFont"), "systemFontOfSize:", 10.5);
    }
    id small_font = send_double_arg(objc_getClass("UIFont"), "systemFontOfSize:", 10.0);

    id panel = send0(objc_getClass("UIView"), "alloc");
    panel = send_init_rect(panel, "initWithFrame:", make_rect(0, 0, PANEL_WIDTH, 190));
    id panel_bg = send_color(0.035, 0.055, 0.095, 0.90);
    send_set_id(panel, "setBackgroundColor:", panel_bg);
    send_set_bool(panel, "setOpaque:", false);
    send_set_bool(panel, "setUserInteractionEnabled:", false);
    send_set_long(panel, "setAutoresizingMask:", (1ul << 0) | (1ul << 5)); // left + bottom margins flexible
    id layer = send0(panel, "layer");
    send_set_double(layer, "setCornerRadius:", 12.0);
    send_set_double(layer, "setBorderWidth:", 0.8);
    id border = send_color(0.25, 0.78, 1.0, 0.42);
    send_set_id(layer, "setBorderColor:", send0(border, "CGColor"));
    send_set_bool(layer, "setMasksToBounds:", true);

    id title = make_label(title_font, send_color(0.94, 0.97, 1.0, 1.0), "RecRoom Redirect");
    id status = make_label(body_font,
                           strcmp(g_status_text, "PATCH ACTIVE") == 0
                               ? send_color(0.34, 0.95, 0.62, 1.0)
                               : send_color(1.0, 0.76, 0.32, 1.0),
                           g_status_text);
    send_set_long(status, "setTextAlignment:", 2); // UITextAlignmentRight
    id subtitle = make_label(
        small_font, send_color(0.58, 0.84, 1.0, 0.95),
        "ns.rec.net -> " RR_TARGET_HOST "  |  TLS checks off");
    id sep = send0(objc_getClass("UIView"), "alloc");
    sep = send_init_rect(sep, "initWithFrame:", make_rect(0, 0, 10, 1));
    send_set_id(sep, "setBackgroundColor:", send_color(0.55, 0.72, 0.95, 0.18));
    send_set_bool(sep, "setUserInteractionEnabled:", false);
    id body = make_label(body_font, send_color(0.82, 0.88, 0.97, 1.0), "");
    send_set_bool(body, "setOpaque:", false);

    Log("Overlay: adding panel");
    send_set_id(panel, "addSubview:", title);
    send_set_id(panel, "addSubview:", status);
    send_set_id(panel, "addSubview:", subtitle);
    send_set_id(panel, "addSubview:", sep);
    send_set_id(panel, "addSubview:", body);
    send_set_id(view, "addSubview:", panel);
    send_set_long(panel, "setHidden:", 0);

    g_window = win;
    g_root_view = view;
    g_panel = panel;
    g_title = title;
    g_status = status;
    g_subtitle = subtitle;
    g_sep = sep;
    g_body = body;
    g_overlay_ready = 1;

    LogSnapshot snap;
    lock_log();
    build_snapshot_locked(&snap);
    unlock_log();
    overlay_apply_snapshot(snap);
    Log("Overlay: visible for %d seconds", OVERLAY_SECONDS);

    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)OVERLAY_SECONDS * NSEC_PER_SEC),
                   main_queue(), ^{
                     overlay_hide();
                   });
}

static void overlay_bootstrap(void) {
    if (g_overlay_ready) {
        return;
    }
    if (g_overlay_attempts == 0) {
        Log("Overlay: waiting for app window");
    }
    id app = send0(objc_getClass("UIApplication"), "sharedApplication");
    id key = NULL;
    if (app) {
        key = send0(app, "keyWindow");
        if (!key) {
            id windows = send0(app, "windows");
            if (windows) {
                unsigned long n =
                    ((unsigned long (*)(id, SEL))objc_msgSend)(windows, S("count"));
                if (n > 0) {
                    key = ((id(*)(id, SEL, unsigned long))objc_msgSend)(
                        windows, S("objectAtIndex:"), 0ul);
                }
            }
        }
    }
    if (!key) {
        g_overlay_attempts++;
        if (g_overlay_attempts <= 200) { // retry for ~30s while Unity boots
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 150ull * 1000000ull),
                           main_queue(), ^{
                             overlay_bootstrap();
                           });
        }
        return;
    }
    overlay_setup(key);
}

// ---------------------------------------------------------------------------
// NSURL / NSMutableURLRequest / NSURLComponents swizzles (NSURLSession path)
// ---------------------------------------------------------------------------
static void *(*orig_URLWithString)(id, SEL, id) = NULL;
static void *(*orig_URLWithString_relative)(id, SEL, id, id) = NULL;
static void *(*orig_URLWithString_encoding)(id, SEL, id, bool) = NULL;
static void *(*orig_URL_initWithString)(id, SEL, id) = NULL;
static void *(*orig_URL_initWithString_relative)(id, SEL, id, id) = NULL;
static void *(*orig_componentsWithString)(id, SEL, id) = NULL;
static void *(*orig_componentsInitWithString)(id, SEL, id) = NULL;
static void (*orig_setURL)(id, SEL, id) = NULL;
static void (*orig_setHost)(id, SEL, id) = NULL;

static void note_url_redirect(const char *via) {
    int n = __atomic_add_fetch(&g_url_redirect_count, 1, __ATOMIC_RELAXED);
    if (n <= 3) {
        Log("URL[%s] ns.rec.net -> %s", via, RR_TARGET_HOST);
    }
}

static id repl_URLWithString(id self, SEL cmd, id str) {
    if (orig_URLWithString && str && has_selector(str, "UTF8String")) {
        const char *s = cstr(str);
        char out[2048];
        if (s && rewrite_url(s, out, (int)sizeof(out))) {
            id ns = nsstr(out);
            if (ns) {
                note_url_redirect("NSURL");
                return orig_URLWithString(self, cmd, ns);
            }
        }
    }
    return orig_URLWithString ? orig_URLWithString(self, cmd, str) : NULL;
}

static id repl_URLWithString_relative(id self, SEL cmd, id str, id base) {
    if (orig_URLWithString_relative && str && has_selector(str, "UTF8String")) {
        const char *s = cstr(str);
        char out[2048];
        if (s && rewrite_url(s, out, (int)sizeof(out))) {
            id ns = nsstr(out);
            if (ns) {
                note_url_redirect("NSURL");
                return orig_URLWithString_relative(self, cmd, ns, base);
            }
        }
    }
    return orig_URLWithString_relative ? orig_URLWithString_relative(self, cmd, str, base) : NULL;
}

static void *repl_URLWithString_encoding(id self, SEL cmd, id str, bool invalidChars) {
    if (orig_URLWithString_encoding && str && has_selector(str, "UTF8String")) {
        const char *s = cstr(str);
        char out[2048];
        if (s && rewrite_url(s, out, (int)sizeof(out))) {
            id ns = nsstr(out);
            if (ns) {
                note_url_redirect("NSURL");
                return orig_URLWithString_encoding(self, cmd, ns, invalidChars);
            }
        }
    }
    return orig_URLWithString_encoding ? orig_URLWithString_encoding(self, cmd, str, invalidChars) : NULL;
}

static void *repl_URL_initWithString(id self, SEL cmd, id str) {
    if (orig_URL_initWithString && str && has_selector(str, "UTF8String")) {
        const char *s = cstr(str);
        char out[2048];
        if (s && rewrite_url(s, out, (int)sizeof(out))) {
            id ns = nsstr(out);
            if (ns) {
                note_url_redirect("NSURL.init");
                return orig_URL_initWithString(self, cmd, ns);
            }
        }
    }
    return orig_URL_initWithString ? orig_URL_initWithString(self, cmd, str) : NULL;
}

static void *repl_URL_initWithString_relative(id self, SEL cmd, id str, id base) {
    if (orig_URL_initWithString_relative && str && has_selector(str, "UTF8String")) {
        const char *s = cstr(str);
        char out[2048];
        if (s && rewrite_url(s, out, (int)sizeof(out))) {
            id ns = nsstr(out);
            if (ns) {
                note_url_redirect("NSURL.init");
                return orig_URL_initWithString_relative(self, cmd, ns, base);
            }
        }
    }
    return orig_URL_initWithString_relative ? orig_URL_initWithString_relative(self, cmd, str, base) : NULL;
}

static void *repl_componentsWithString(id self, SEL cmd, id str) {
    if (orig_componentsWithString && str && has_selector(str, "UTF8String")) {
        const char *s = cstr(str);
        char out[2048];
        if (s && rewrite_url(s, out, (int)sizeof(out))) {
            id ns = nsstr(out);
            if (ns) {
                note_url_redirect("Components.init");
                return orig_componentsWithString(self, cmd, ns);
            }
        }
    }
    return orig_componentsWithString ? orig_componentsWithString(self, cmd, str) : NULL;
}

static void *repl_componentsInitWithString(id self, SEL cmd, id str) {
    if (orig_componentsInitWithString && str && has_selector(str, "UTF8String")) {
        const char *s = cstr(str);
        char out[2048];
        if (s && rewrite_url(s, out, (int)sizeof(out))) {
            id ns = nsstr(out);
            if (ns) {
                note_url_redirect("Components.init");
                return orig_componentsInitWithString(self, cmd, ns);
            }
        }
    }
    return orig_componentsInitWithString ? orig_componentsInitWithString(self, cmd, str) : NULL;
}

// Catch-all for NSURLSession/UnityWebRequest: rewrite the URL on the request
// right before a task is created, regardless of how the NSURL was built.
static id rr_rewrite_url_obj(id url) {
    if (!url || !has_selector(url, "absoluteString") || !orig_URLWithString) {
        return url;
    }
    const char *s = cstr(send0(url, "absoluteString"));
    char out[2048];
    if (s && rewrite_url(s, out, (int)sizeof(out))) {
        id ns = nsstr(out);
        id new_url = ns ? orig_URLWithString(objc_getClass("NSURL"), S("URLWithString:"), ns) : NULL;
        if (new_url) {
            note_url_redirect("Session");
            return new_url;
        }
    }
    return url;
}

static id rr_rewrite_request(id req) {
    if (!req || !has_selector(req, "URL") || !has_selector(req, "mutableCopy")) {
        return req;
    }
    id url = send0(req, "URL");
    id new_url = rr_rewrite_url_obj(url);
    if (!new_url || new_url == url) {
        return req;
    }
    id mutable = send0(req, "mutableCopy");
    if (!mutable || !has_selector(mutable, "setURL:")) {
        return req;
    }
    send_set_id(mutable, "setURL:", new_url);
    return mutable;
}

static void *(*orig_requestWithURL)(id, SEL, id) = NULL;
static void *(*orig_dataTaskRequestHandler)(id, SEL, id, id) = NULL;
static void *(*orig_dataTaskRequest)(id, SEL, id) = NULL;
static void *(*orig_dataTaskUrlHandler)(id, SEL, id, id) = NULL;
static void *(*orig_dataTaskUrl)(id, SEL, id) = NULL;

static void *repl_requestWithURL(id self, SEL cmd, id url) {
    return orig_requestWithURL ? orig_requestWithURL(self, cmd, rr_rewrite_url_obj(url)) : NULL;
}
static void *repl_dataTaskRequestHandler(id self, SEL cmd, id req, id handler) {
    return orig_dataTaskRequestHandler ? orig_dataTaskRequestHandler(self, cmd, rr_rewrite_request(req), handler) : NULL;
}
static void *repl_dataTaskRequest(id self, SEL cmd, id req) {
    return orig_dataTaskRequest ? orig_dataTaskRequest(self, cmd, rr_rewrite_request(req)) : NULL;
}
static void *repl_dataTaskUrlHandler(id self, SEL cmd, id url, id handler) {
    return orig_dataTaskUrlHandler ? orig_dataTaskUrlHandler(self, cmd, rr_rewrite_url_obj(url), handler) : NULL;
}
static void *repl_dataTaskUrl(id self, SEL cmd, id url) {
    return orig_dataTaskUrl ? orig_dataTaskUrl(self, cmd, rr_rewrite_url_obj(url)) : NULL;
}

static void repl_setURL(id self, SEL cmd, id url) {
    if (orig_setURL && url && has_selector(url, "absoluteString")) {
        const char *s = cstr(send0(url, "absoluteString"));
        char out[2048];
        if (s && rewrite_url(s, out, (int)sizeof(out))) {
            id ns = nsstr(out);
            id new_url = ns ? orig_URLWithString(objc_getClass("NSURL"), S("URLWithString:"), ns) : NULL;
            if (new_url) {
                note_url_redirect("Request");
                orig_setURL(self, cmd, new_url);
                return;
            }
        }
    }
    if (orig_setURL) {
        orig_setURL(self, cmd, url);
    }
}

static void repl_setHost(id self, SEL cmd, id host) {
    if (orig_setHost && host && has_selector(host, "UTF8String")) {
        const char *s = cstr(host);
        char out[256];
        int len = s ? (int)strlen(s) : 0;
        if (s && rewrite_host(s, len, out, (int)sizeof(out))) {
            id ns = nsstr(out);
            if (ns) {
                note_url_redirect("Components");
                orig_setHost(self, cmd, ns);
                return;
            }
        }
    }
    if (orig_setHost) {
        orig_setHost(self, cmd, host);
    }
}

static void swizzle_class(const char *cls_name, const char *sel_name, void *repl, void **orig) {
    Class cls = objc_getClass(cls_name);
    if (!cls) {
        return;
    }
    void *m = class_getClassMethod(cls, S(sel_name));
    if (!m) {
        return;
    }
    *orig = method_setImplementation(m, repl);
}

static void swizzle_instance(const char *cls_name, const char *sel_name, void *repl, void **orig) {
    Class cls = objc_getClass(cls_name);
    if (!cls) {
        return;
    }
    void *m = class_getInstanceMethod(cls, S(sel_name));
    if (!m) {
        return;
    }
    *orig = method_setImplementation(m, repl);
}

static void install_url_swizzles(void) {
    swizzle_class("NSURL", "URLWithString:", (void *)repl_URLWithString, (void **)&orig_URLWithString);
    swizzle_class("NSURL", "URLWithString:relativeToURL:", (void *)repl_URLWithString_relative,
                  (void **)&orig_URLWithString_relative);
    swizzle_instance("NSMutableURLRequest", "setURL:", (void *)repl_setURL, (void **)&orig_setURL);
    swizzle_instance("NSURLComponents", "setHost:", (void *)repl_setHost, (void **)&orig_setHost);
    Log("URL hooks: NSURL/Request/Components ready");
}

// ---------------------------------------------------------------------------
// Mach-O import rebinding for UnityFramework's non-lazy __got entries
// (DNS mapping + SecTrust bypass fallback). No fishhook dependency.
// ---------------------------------------------------------------------------
#define LC_SEGMENT_64 0x19u
#define LC_SYMTAB 0x02u
#define LC_DYSYMTAB 0x0bu
#define S_NON_LAZY_SYMBOL_POINTERS 0x06u

typedef struct {
    uint32_t magic;
    int32_t cputype;
    int32_t cpusubtype;
    uint32_t filetype;
    uint32_t ncmds;
    uint32_t sizeofcmds;
    uint32_t flags;
    uint32_t reserved;
} mach_header_64_t;

typedef struct {
    uint32_t cmd;
    uint32_t cmdsize;
} load_command_t;

typedef struct {
    uint32_t cmd;
    uint32_t cmdsize;
    char segname[16];
    uint64_t vmaddr;
    uint64_t vmsize;
    uint64_t fileoff;
    uint64_t filesize;
    uint32_t maxprot;
    uint32_t initprot;
    uint32_t nsects;
    uint32_t flags;
} segment_command_64_t;

typedef struct {
    char sectname[16];
    char segname[16];
    uint64_t addr;
    uint64_t size;
    uint32_t offset;
    uint32_t align;
    uint32_t reloff;
    uint32_t nreloc;
    uint32_t flags;
    uint32_t reserved1;
    uint32_t reserved2;
} section_64_t;

typedef struct {
    uint32_t cmd;
    uint32_t cmdsize;
    uint32_t symoff;
    uint32_t nsyms;
    uint32_t stroff;
    uint32_t strsize;
} symtab_command_t;

typedef struct {
    uint32_t cmd;
    uint32_t cmdsize;
    uint32_t ilocalsym;
    uint32_t nlocalsym;
    uint32_t iextdefsym;
    uint32_t nextdefsym;
    uint32_t iundefsym;
    uint32_t nundefsym;
    uint32_t tocoff;
    uint32_t ntoc;
    uint32_t modtaboff;
    uint32_t nmodtab;
    uint32_t extrefsymoff;
    uint32_t nextrefsyms;
    uint32_t indirectsymoff;
    uint32_t nindirectsyms;
    uint32_t extreloff;
    uint32_t nextrel;
    uint32_t locreloff;
    uint32_t nlocrel;
} dysymtab_command_t;

typedef struct {
    uint32_t n_strx;
    uint8_t n_type;
    uint8_t n_sect;
    uint16_t n_desc;
    uint64_t n_value;
} nlist_64_t;

extern uint32_t _dyld_image_count(void);
extern const mach_header_64_t *_dyld_get_image_header(uint32_t index);
extern const char *_dyld_get_image_name(uint32_t index);

static int ends_with(const char *s, const char *suffix) {
    if (!s || !suffix) {
        return 0;
    }
    unsigned long a = strlen(s), b = strlen(suffix);
    return a >= b && strcmp(s + a - b, suffix) == 0;
}

static uintptr_t fileoff_to_runtime(const mach_header_64_t *hdr, uint64_t fileoff, int *ok) {
    const uint8_t *p = (const uint8_t *)hdr + sizeof(mach_header_64_t);
    for (uint32_t i = 0; i < hdr->ncmds; i++) {
        const load_command_t *lc = (const load_command_t *)p;
        if (lc->cmdsize < 8) {
            break;
        }
        if (lc->cmd == LC_SEGMENT_64) {
            const segment_command_64_t *seg = (const segment_command_64_t *)lc;
            if (fileoff >= seg->fileoff && fileoff < seg->fileoff + seg->filesize) {
                *ok = 1;
                return (uintptr_t)hdr + (uintptr_t)seg->vmaddr + (uintptr_t)(fileoff - seg->fileoff);
            }
        }
        p += lc->cmdsize;
    }
    *ok = 0;
    return 0;
}

static int (*orig_getaddrinfo)(const char *, const char *, const void *, void **) = NULL;
static void *(*orig_gethostbyname)(const char *) = NULL;

// Returns 1 for the RecNet name-server redirect, 2 for the Photon DNS redirect.
static int map_dns_host(const char *node, char *mapped, int mapsz) {
    if (!node) {
        return 0;
    }
    int len = (int)strlen(node);
    if (len <= 0 || len >= 200) {
        return 0;
    }
    if (rewrite_host(node, len, mapped, mapsz)) {
        return 1;
    }
    if (rewrite_photon_host(node, len, mapped, mapsz)) {
        return 2;
    }
    return 0;
}

static void log_dns_redirect(const char *fn, const char *node, const char *mapped, int kind) {
    int n = __atomic_add_fetch(&g_dns_redirect_count, 1, __ATOMIC_RELAXED);
    if (n <= 4) {
        if (kind == 1) {
            Log("DNS[%s] ns.rec.net -> %s", fn, RR_TARGET_HOST);
        } else {
            Log("DNS[%s] %s -> %s", fn, node, mapped);
        }
    }
}

static int getaddrinfo_repl(const char *node, const char *service, const void *hints, void **res) {
    char mapped[256];
    const char *use = node;
    int kind = map_dns_host(node, mapped, (int)sizeof(mapped));
    if (kind) {
        log_dns_redirect("getaddrinfo", node, mapped, kind);
        use = mapped;
    }
    if (orig_getaddrinfo) {
        return orig_getaddrinfo(use, service, hints, res);
    }
    return -1;
}

static void *gethostbyname_repl(const char *name) {
    char mapped[256];
    const char *use = name;
    int kind = map_dns_host(name, mapped, (int)sizeof(mapped));
    if (kind) {
        log_dns_redirect("gethostbyname", name, mapped, kind);
        use = mapped;
    }
    return orig_gethostbyname ? orig_gethostbyname(use) : NULL;
}

static bool sec_trust_evaluate_with_error_repl(void *trust, void **error) {
    (void)trust;
    if (error) {
        *error = NULL;
    }
    int n = __atomic_add_fetch(&g_sec_bypass_count, 1, __ATOMIC_RELAXED);
    if (n <= 2) {
        Log("TLS[x] SecTrustEvaluateWithError bypassed");
    }
    return true;
}

static int sec_trust_evaluate_repl(void *trust, int *result) {
    (void)trust;
    if (result) {
        *result = 1; // kSecTrustResultProceed
    }
    int n = __atomic_add_fetch(&g_sec_bypass_count, 1, __ATOMIC_RELAXED);
    if (n <= 2) {
        Log("TLS[x] SecTrustEvaluate bypassed");
    }
    return 0; // errSecSuccess
}

static int sec_trust_get_result_repl(void *trust, int *result) {
    (void)trust;
    if (result) {
        *result = 1;
    }
    int n = __atomic_add_fetch(&g_sec_note_count, 1, __ATOMIC_RELAXED);
    if (n <= 2) {
        Log("TLS[x] SecTrustGetTrustResult bypassed");
    }
    return 0;
}

static void *find_slot_for_symbol(const mach_header_64_t *hdr, const char *sym_name) {
    const segment_command_64_t *segs[128];
    int nsegs = 0;
    const symtab_command_t *symtab = NULL;
    const dysymtab_command_t *dysymtab = NULL;
    const uint8_t *p = (const uint8_t *)hdr + sizeof(mach_header_64_t);
    for (uint32_t i = 0; i < hdr->ncmds; i++) {
        const load_command_t *lc = (const load_command_t *)p;
        if (lc->cmdsize < 8) {
            break;
        }
        if (lc->cmd == LC_SEGMENT_64 && nsegs < 128) {
            segs[nsegs++] = (const segment_command_64_t *)lc;
        } else if (lc->cmd == LC_SYMTAB) {
            symtab = (const symtab_command_t *)lc;
        } else if (lc->cmd == LC_DYSYMTAB) {
            dysymtab = (const dysymtab_command_t *)lc;
        }
        p += lc->cmdsize;
    }
    if (!symtab || !dysymtab) {
        return NULL;
    }
    int ok = 0;
    const nlist_64_t *syms = (const nlist_64_t *)fileoff_to_runtime(hdr, symtab->symoff, &ok);
    if (!ok) {
        return NULL;
    }
    const char *strs = (const char *)fileoff_to_runtime(hdr, symtab->stroff, &ok);
    if (!ok) {
        return NULL;
    }
    const uint32_t *indirect = (const uint32_t *)fileoff_to_runtime(hdr, dysymtab->indirectsymoff, &ok);
    if (!ok) {
        return NULL;
    }
    for (int s = 0; s < nsegs; s++) {
        const segment_command_64_t *seg = segs[s];
        const section_64_t *sec = (const section_64_t *)((const uint8_t *)seg + sizeof(segment_command_64_t));
        for (uint32_t j = 0; j < seg->nsects; j++, sec++) {
            if ((sec->flags & 0xffu) != S_NON_LAZY_SYMBOL_POINTERS) {
                continue;
            }
            uint64_t count = sec->size / 8;
            if (sec->reserved1 + count > dysymtab->nindirectsyms) {
                continue;
            }
            for (uint64_t k = 0; k < count; k++) {
                uint32_t symidx = indirect[sec->reserved1 + k];
                if ((symidx & 0xc0000000u) || symidx >= symtab->nsyms) {
                    continue;
                }
                const char *name = strs + syms[symidx].n_strx;
                if (strcmp(name, sym_name) == 0) {
                    return (void *)((uintptr_t)hdr + (uintptr_t)sec->addr + (uintptr_t)(k * 8));
                }
            }
        }
    }
    return NULL;
}

static int patch_got_symbol(const mach_header_64_t *hdr, const char *name, void *repl, void **orig) {
    void *slot = find_slot_for_symbol(hdr, name);
    if (!slot) {
        return 0;
    }
    uintptr_t page = ((uintptr_t)slot) & ~(uintptr_t)0x3fff;
    if (mprotect((void *)page, 0x4000, 1 | 2) != 0) { // PROT_READ|PROT_WRITE
        return -1;
    }
    if (orig) {
        *orig = *(void **)slot;
    }
    __atomic_store_n((void **)slot, repl, __ATOMIC_RELEASE);
    // No icache flush needed here: this is a data GOT slot, not executable code.
    // (__builtin___clear_cache would import ___clear_cache, which iOS libSystem
    // does not export, causing dyld to abort before constructors run.)
    mprotect((void *)page, 0x4000, 1); // restore PROT_READ
    return 1;
}

static void install_got_hooks(void) {
    const mach_header_64_t *uf = NULL;
    uint32_t count = _dyld_image_count();
    for (uint32_t i = 0; i < count; i++) {
        const char *name = _dyld_get_image_name(i);
        if (ends_with(name, "/UnityFramework")) {
            uf = _dyld_get_image_header(i);
            break;
        }
    }
    if (!uf) {
        Log("Fallback: UnityFramework image not found");
        return;
    }
    Log("GOT fallback hooks: start");
    int ok = 0, fail = 0;
    int r;
    r = patch_got_symbol(uf, "_getaddrinfo", (void *)getaddrinfo_repl, (void **)&orig_getaddrinfo);
    if (r == 1) ok++; else if (r < 0) fail++;
    r = patch_got_symbol(uf, "_gethostbyname", (void *)gethostbyname_repl, (void **)&orig_gethostbyname);
    if (r == 1) ok++; else if (r < 0) fail++;
    r = patch_got_symbol(uf, "_SecTrustEvaluateWithError", (void *)sec_trust_evaluate_with_error_repl, NULL);
    if (r == 1) ok++; else if (r < 0) fail++;
    r = patch_got_symbol(uf, "_SecTrustEvaluate", (void *)sec_trust_evaluate_repl, NULL);
    if (r == 1) ok++; else if (r < 0) fail++;
    r = patch_got_symbol(uf, "_SecTrustGetTrustResult", (void *)sec_trust_get_result_repl, NULL);
    if (r == 1) ok++; else if (r < 0) fail++;
    Log("Fallback OS hooks: %d ok, %d failed", ok, fail);
}

// ---------------------------------------------------------------------------
// IL2CPP API + BestHTTP inline hooks
// ---------------------------------------------------------------------------
typedef void Il2CppDomain;
typedef void Il2CppAssembly;
typedef void Il2CppImage;
typedef void Il2CppClass;
typedef void MethodInfo;
typedef void FieldInfo;

static void *(*api_domain_get)(void) = NULL;
static void *(*api_domain_assembly_open)(void *, const char *) = NULL;
static void *(*api_domain_get_assemblies)(void *, size_t *) = NULL;
static void *(*api_assembly_get_image)(void *) = NULL;
static const char *(*api_image_get_name)(void *) = NULL;
static size_t (*api_image_get_class_count)(void *) = NULL;
static void *(*api_image_get_class)(void *, size_t) = NULL;
static void *(*api_class_from_name)(void *, const char *, const char *) = NULL;
static const char *(*api_class_get_name)(void *) = NULL;
static const char *(*api_class_get_namespace)(void *) = NULL;
static void *(*api_class_get_method_from_name)(void *, const char *, int) = NULL;
static void *(*api_class_get_methods)(void *, void **) = NULL;
static const char *(*api_method_get_name)(void *) = NULL;
static int (*api_method_get_param_count)(void *) = NULL;
static void *(*api_class_get_field_from_name)(void *, const char *) = NULL;
static size_t (*api_field_get_offset)(void *) = NULL;
static void *(*api_class_get_static_field_data)(void *) = NULL;
static void (*api_field_set_value)(void *, void *, void *) = NULL;
static void *(*api_object_new)(void *) = NULL;
static void *(*api_string_new)(const char *) = NULL;
static void *(*api_runtime_invoke)(void *, void *, void **, void **) = NULL;
static void *(*api_thread_attach)(void *) = NULL;

static void *g_images[1024];
static const char *g_image_names[1024];
static int g_image_count = 0;

static void *resolve_export(const char *name) {
    return dlsym(RTLD_DEFAULT, name);
}

static int g_api_ready = 0;

static int resolve_il2cpp_api(void) {
    if (g_api_ready) {
        return 1;
    }
    api_domain_get = resolve_export("il2cpp_domain_get");
    api_domain_assembly_open = resolve_export("il2cpp_domain_assembly_open");
    api_domain_get_assemblies = resolve_export("il2cpp_domain_get_assemblies");
    api_assembly_get_image = resolve_export("il2cpp_assembly_get_image");
    api_image_get_name = resolve_export("il2cpp_image_get_name");
    api_image_get_class_count = resolve_export("il2cpp_image_get_class_count");
    api_image_get_class = resolve_export("il2cpp_image_get_class");
    api_class_from_name = resolve_export("il2cpp_class_from_name");
    api_class_get_name = resolve_export("il2cpp_class_get_name");
    api_class_get_namespace = resolve_export("il2cpp_class_get_namespace");
    api_class_get_method_from_name = resolve_export("il2cpp_class_get_method_from_name");
    api_class_get_methods = resolve_export("il2cpp_class_get_methods");
    api_method_get_name = resolve_export("il2cpp_method_get_name");
    api_method_get_param_count = resolve_export("il2cpp_method_get_param_count");
    api_class_get_field_from_name = resolve_export("il2cpp_class_get_field_from_name");
    api_field_get_offset = resolve_export("il2cpp_field_get_offset");
    api_class_get_static_field_data = resolve_export("il2cpp_class_get_static_field_data");
    api_field_set_value = resolve_export("il2cpp_field_set_value");
    api_object_new = resolve_export("il2cpp_object_new");
    api_string_new = resolve_export("il2cpp_string_new");
    api_runtime_invoke = resolve_export("il2cpp_runtime_invoke");
    api_thread_attach = resolve_export("il2cpp_thread_attach");
    g_api_ready = api_domain_get && api_domain_assembly_open && api_domain_get_assemblies &&
                  api_assembly_get_image && api_image_get_name && api_class_from_name &&
                  api_class_get_method_from_name && api_class_get_field_from_name &&
                  api_field_get_offset && api_field_set_value && api_object_new &&
                  api_string_new && api_runtime_invoke;
    return g_api_ready;
}

static void load_il2cpp_images(void) {
    g_image_count = 0;
    if (!api_domain_get_assemblies) {
        return;
    }
    Il2CppDomain *domain = (Il2CppDomain *)api_domain_get();
    if (!domain) {
        return;
    }
    size_t count = 0;
    void **assemblies = (void **)api_domain_get_assemblies(domain, &count);
    if (assemblies) {
        if (count > 1024) {
            count = 1024;
        }
        for (size_t i = 0; i < count; i++) {
            void *image = api_assembly_get_image(assemblies[i]);
            if (image) {
                g_images[g_image_count] = image;
                g_image_names[g_image_count] = api_image_get_name ? api_image_get_name(image) : "";
                g_image_count++;
            }
        }
    }
    // Make sure core images are present even if the enumeration failed early.
    const char *extra[] = {"Assembly-CSharp.dll", "mscorlib.dll", "System.dll"};
    for (int i = 0; i < 3; i++) {
        void *asm_ = api_domain_assembly_open(domain, extra[i]);
        if (!asm_) {
            continue;
        }
        void *image = api_assembly_get_image(asm_);
        if (!image) {
            continue;
        }
        int found = 0;
        for (int j = 0; j < g_image_count; j++) {
            if (g_images[j] == image) {
                found = 1;
                break;
            }
        }
        if (!found && g_image_count < 1024) {
            g_images[g_image_count] = image;
            g_image_names[g_image_count] = api_image_get_name ? api_image_get_name(image) : "";
            g_image_count++;
        }
    }
}

static void *find_class_in_image(void *image, const char *ns, const char *name) {
    if (!image || !api_class_from_name) {
        return NULL;
    }
    void *klass = api_class_from_name(image, ns, name);
    if (klass) {
        return klass;
    }
    if (!api_image_get_class_count || !api_image_get_class || !api_class_get_name ||
        !api_class_get_namespace) {
        return NULL;
    }
    size_t n = api_image_get_class_count(image);
    for (size_t i = 0; i < n; i++) {
        void *c = api_image_get_class(image, i);
        if (!c) {
            continue;
        }
        const char *cn = api_class_get_name(c);
        if (!cn || strcmp(cn, name) != 0) {
            continue;
        }
        const char *cns = api_class_get_namespace(c);
        if ((!cns || !cns[0]) && (!ns || !ns[0])) {
            return c;
        }
        if (cns && ns && strcmp(cns, ns) == 0) {
            return c;
        }
    }
    return NULL;
}

static void *find_class_any(const char *ns, const char *name) {
    for (int i = 0; i < g_image_count; i++) {
        void *c = find_class_in_image(g_images[i], ns, name);
        if (c) {
            return c;
        }
    }
    return NULL;
}

static void *find_class_any_ns2(const char *ns1, const char *ns2, const char *name) {
    void *c = find_class_any(ns1, name);
    if (!c && ns2) {
        c = find_class_any(ns2, name);
    }
    return c;
}

static void *resolve_method(void *klass, const char *name, int argc) {
    if (!klass) {
        return NULL;
    }
    void *m = NULL;
    if (api_class_get_method_from_name) {
        m = api_class_get_method_from_name(klass, name, argc);
    }
    if (m) {
        return m;
    }
    if (!api_class_get_methods || !api_method_get_name || !api_method_get_param_count) {
        return NULL;
    }
    void *iter = NULL;
    while ((m = api_class_get_methods(klass, &iter)) != NULL) {
        const char *mn = api_method_get_name(m);
        if (mn && strcmp(mn, name) == 0 && api_method_get_param_count(m) == argc) {
            return m;
        }
    }
    return NULL;
}

// Data-only fallback: the IL2CPP string literal "https://ns.rec.net" is stored
// in the build-specific metadata-usage slot UF_LITERAL_SLOT_VMADDR. At load the
// slot may hold an encoded usage (odd value); after IL2CPP resolves it, it holds
// a managed String pointer. Writing a managed String pointer there before first
// use makes every load of that literal return our new URL, with no code patching
// at all.
static const mach_header_64_t *rf_find_unityframework(void) {
    uint32_t count = _dyld_image_count();
    for (uint32_t i = 0; i < count; i++) {
        const char *name = _dyld_get_image_name(i);
        if (ends_with(name, "/UnityFramework")) {
            return _dyld_get_image_header(i);
        }
    }
    return NULL;
}

static int rf_redirect_literal_slot(void) {
    const mach_header_64_t *uf = rf_find_unityframework();
    if (!uf) {
        Log("Literal: UnityFramework not found");
        return 0;
    }
    uint64_t *slot = (uint64_t *)((uint8_t *)uf + UF_LITERAL_SLOT_VMADDR);
    uint64_t before = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    int encoded = (before & 1ull) != 0;
    int resolved = ((before & 1ull) == 0 && before > 0x100000000ull && before < 0x800000000000ull);
    if (!encoded && !resolved) {
        Log("Literal: unexpected slot value %llx", (unsigned long long)before);
        return 0;
    }
    if (!api_string_new) {
        return 0;
    }
    void *new_str = api_string_new(RR_TARGET_URL);
    if (!new_str) {
        Log("Literal: string_new failed");
        return 0;
    }
    uintptr_t page = ((uintptr_t)slot) & ~(uintptr_t)(RF_PAGE_SIZE - 1);
    mprotect((void *)page, RF_PAGE_SIZE, RF_PROT_READ | RF_PROT_WRITE);
    __atomic_store_n(slot, (uint64_t)new_str, __ATOMIC_RELEASE);
    Log("Literal: slot %s -> %s", encoded ? "encoded" : "resolved", RR_TARGET_HOST);
    return 1;
}

#ifdef RR_TACHYON_OVERRIDE
// Replacement for the Tachyon voice server RSA public key compiled into the
// client. The PC patch sets VoiceKeyXml in 2026patch.ini; on iOS the same .NET
// <RSAKeyValue> XML is installed over the managed string-literal usage slot
// used by the crypto static initializer. The matching private key stays on the
// Tachyon server; the room endpoint still comes from matchmaking.
static int rf_override_tachyon_key_literal(void) {
    const mach_header_64_t *uf = rf_find_unityframework();
    if (!uf) {
        Log("Tachyon key: UnityFramework not found");
        return 0;
    }
    if (!api_string_new) {
        return 0;
    }
    uint64_t *slot = (uint64_t *)((uint8_t *)uf + UF_TACHYON_KEY_SLOT_VMADDR);
    uint64_t before = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    int encoded = (before & 1ull) != 0;
    int resolved = ((before & 1ull) == 0 && before > 0x100000000ull && before < 0x800000000000ull);
    if (!encoded && !resolved) {
        Log("Tachyon key: unexpected slot value %llx", (unsigned long long)before);
        return 0;
    }
    void *new_str = api_string_new(RR_TACHYON_PUBLIC_KEY_XML);
    if (!new_str) {
        Log("Tachyon key: string_new failed");
        return 0;
    }
    uintptr_t page = ((uintptr_t)slot) & ~(uintptr_t)(RF_PAGE_SIZE - 1);
    mprotect((void *)page, RF_PAGE_SIZE, RF_PROT_READ | RF_PROT_WRITE);
    __atomic_store_n(slot, (uint64_t)new_str, __ATOMIC_RELEASE);
    Log("Tachyon key: RSA public key overridden (%s)", encoded ? "encoded" : "resolved");
    return 1;
}

// Fallback for the case where the crypto class was already initialized before
// the literal-slot override ran: update its cached public-key field directly.
static void *g_tachyon_key_class = NULL;
static void *g_tachyon_key_field = NULL;
static void *g_tachyon_key_str = NULL;
static void rf_override_tachyon_key_field(void) {
    if (!g_tachyon_key_class) {
        g_tachyon_key_class = find_class_any(RR_TACHYON_CLASS_NS, RR_TACHYON_CLASS_NAME);
    }
    if (!g_tachyon_key_class || !api_class_get_field_from_name || !api_field_get_offset ||
        !api_class_get_static_field_data || !api_string_new) {
        return;
    }
    if (!g_tachyon_key_field) {
        g_tachyon_key_field = api_class_get_field_from_name(g_tachyon_key_class, RR_TACHYON_KEY_FIELD);
    }
    if (!g_tachyon_key_field) {
        return;
    }
    void *data = api_class_get_static_field_data(g_tachyon_key_class);
    if (!data) {
        return; // not initialized yet; the cctor will read the overridden literal
    }
    size_t off = api_field_get_offset(g_tachyon_key_field);
    if (off > 0x1000) {
        return;
    }
    if (!g_tachyon_key_str) {
        g_tachyon_key_str = api_string_new(RR_TACHYON_PUBLIC_KEY_XML);
        if (!g_tachyon_key_str) {
            return;
        }
    }
    void **slot = (void **)((uint8_t *)data + off);
    if (*slot != g_tachyon_key_str) {
        *slot = g_tachyon_key_str;
        Log("Tachyon key: static field updated (+0x%zx)", off);
    }
}

// Keep checking for a few minutes. The Tachyon class is normally initialized
// only when a room is joined, which can happen long after startup; this also
// re-applies the key if an earlier initialization overwrote it.
static void *rf_tachyon_key_watch(void *arg) {
    void *domain = arg;
    if (api_thread_attach && domain) {
        api_thread_attach(domain);
    }
    for (int i = 0; i < 12000; i++) { // up to 10 minutes at 50ms
        rf_override_tachyon_key_field();
        usleep(50000);
    }
    return NULL;
}
#endif

#if RR_VERSION_SPOOF
// Runtime version spoof without touching global-metadata.dat: overwrite the
// IL2CPP metadata-usage slot for the managed version literal with a managed
// string "20260323.14".
static int rf_redirect_version_literal(void) {
    const mach_header_64_t *uf = rf_find_unityframework();
    if (!uf || !api_string_new) {
        return 0;
    }
    uint64_t *slot = (uint64_t *)((uint8_t *)uf + UF_VERSION_SLOT_VMADDR);
    uint64_t before = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    int encoded = (before & 1ull) != 0;
    int resolved = ((before & 1ull) == 0 && before > 0x100000000ull && before < 0x800000000000ull);
    if (!encoded && !resolved) {
        Log("Version slot: unexpected value %llx", (unsigned long long)before);
        return 0;
    }
    void *new_str = api_string_new("20260323.14");
    if (!new_str) {
        Log("Version slot: string_new failed");
        return 0;
    }
    __atomic_store_n(slot, (uint64_t)new_str, __ATOMIC_RELEASE);
    Log("Version literal: %s -> 20260323.14 (%s)", RR_OLD_VERSION, encoded ? "encoded" : "resolved");
    return 1;
}
#endif // RR_VERSION_SPOOF

static void *method_body_matching(MethodInfo *m, const uint8_t *prologue, int n) {
    if (!m) {
        return NULL;
    }
    // Unity 6 2026 build stores the native body at MethodInfo + 0x58 (measured on
    // the PC build of the same runtime/metadata version). Fall back to +0x0 for
    // the standard IL2CPP MethodInfo layout; only accept an exact prologue match.
    const int offsets[2] = {0x58, 0x0};
    for (int i = 0; i < 2; i++) {
        uint8_t *base = (uint8_t *)m + offsets[i];
        void *p = *(void **)base;
        if (!p) {
            continue;
        }
        Dl_info info;
        if (dladdr(p, &info) && ends_with(info.dli_fname, "UnityFramework")) {
            if (memcmp(p, prologue, (unsigned long)n) == 0) {
                return p;
            }
        }
    }
    return NULL;
}

static int managed_string_to_ascii(void *str_obj, char *out, int outsz) {
    if (!str_obj) {
        return 0;
    }
    int len = *(int *)((uint8_t *)str_obj + 0x10);
    if (len < 0 || len >= outsz - 4) {
        return 0;
    }
    const uint16_t *chars = (const uint16_t *)((uint8_t *)str_obj + 0x14);
    for (int i = 0; i < len; i++) {
        uint16_t c = chars[i];
        if (c < 0x20 || c > 0x7e) {
            return 0;
        }
        out[i] = (char)c;
    }
    out[len] = '\0';
    return 1;
}

static void *g_uri_class = NULL;
static void *g_uri_tostring = NULL;
static void *g_uri_ctor = NULL;
static FieldInfo *g_uri_field = NULL;
static int g_uri_offset = 0x10;
#if RR_VERSION_SPOOF
static FieldInfo *g_rawdata_field = NULL;
static int g_rawdata_offset = 0x20;
#endif
static FieldInfo *g_target_uri_field = NULL;
static int g_target_uri_offset = 0x20;

static int managed_uri_to_ascii(void *uri, char *out, int outsz) {
    if (!uri || !g_uri_tostring || !api_runtime_invoke) {
        return 0;
    }
    void *exc = NULL;
    void *str_obj = api_runtime_invoke(g_uri_tostring, uri, NULL, &exc);
    if (exc || !str_obj) {
        return 0;
    }
    return managed_string_to_ascii(str_obj, out, outsz);
}

static int replace_http_request_uri(void *request, const char *new_url) {
    if (!request || !g_uri_class || !g_uri_ctor || !api_string_new || !api_object_new) {
        return 0;
    }
    void *new_str = api_string_new(new_url);
    if (!new_str) {
        return 0;
    }
    void *new_uri = api_object_new(g_uri_class);
    if (!new_uri) {
        return 0;
    }
    void *args[1] = {new_str};
    void *exc = NULL;
    api_runtime_invoke(g_uri_ctor, new_uri, args, &exc);
    if (exc) {
        return 0;
    }
    if (g_uri_field && api_field_set_value) {
        api_field_set_value(request, g_uri_field, new_uri);
        return 1;
    }
    if (g_uri_offset > 0 && g_uri_offset < 0x400) {
        *(void **)((uint8_t *)request + g_uri_offset) = new_uri;
        return 1;
    }
    return 0;
}

#if RR_VERSION_SPOOF
// Replace same-length dotted version strings inside HTTPRequest.RawData byte[].
// Auth requests post application/x-www-form-urlencoded bodies containing
// "ver=20260323.01" / "ver=20260305.01" / "ver=20260205.01"; old and target
// strings are all 11 bytes.
static int rewrite_body_version(void *request) {
    if (!request || g_rawdata_offset <= 0 || g_rawdata_offset >= 0x400) {
        return 0;
    }
    void *arr = *(void **)((uint8_t *)request + g_rawdata_offset);
    if (!arr) {
        return 0;
    }
    size_t len = *(size_t *)((uint8_t *)arr + 0x18);
    uint8_t *data = (uint8_t *)arr + 0x20;
    if (len == 0 || len > 4u * 1024u * 1024u) {
        return 0;
    }
    static const char *const pats[3] = {"20260323.01", "20260305.01", "20260205.01"};
    const char *rep = "20260323.14";
    int changed = 0;
    for (size_t i = 0; i + 11 <= len; i++) {
        for (int p = 0; p < 3; p++) {
            if (memcmp(data + i, pats[p], 11) == 0) {
                memcpy(data + i, rep, 11);
                i += 10;
                changed++;
                break;
            }
        }
    }
    if (changed) {
        Log("Version[Body]: -> 20260323.14 (%d)", changed);
    }
    return changed;
}
#endif // RR_VERSION_SPOOF

static void *(*orig_SendRequest)(void *, void *) = NULL;
static void (*orig_NotifyServerCertificate)(void *, void *, void *) = NULL;

static volatile int g_sr_calls = 0;
static volatile int g_tls_calls = 0;

static void *hook_SendRequest(void *request, void *method) {
    int call_no = __atomic_add_fetch(&g_sr_calls, 1, __ATOMIC_RELAXED);
    int waited = 0;
    // If the first request races our field resolution, wait briefly for the
    // worker to finish (it runs independently and sets g_hook_ready), so the
    // very first discovery request is still rewritten.
    if (!g_hook_ready && g_static_hooks_armed) {
        waited = 1;
        for (int i = 0; i < 2000 && !g_hook_ready; i++) {
            usleep(1000);
        }
    }
    if (call_no <= 30) {
        Log("Hook SR#%d: ready=%d waited=%d req=%d", call_no, g_hook_ready, waited, request != NULL);
    }
    if (g_hook_ready && request) {
        int off = g_uri_offset;
        if (off > 0 && off < 0x400) {
            void *uri = *(void **)((uint8_t *)request + off);
            char url[2048];
            if (uri && managed_uri_to_ascii(uri, url, (int)sizeof(url))) {
                char host[160];
                int have_host = extract_host_lower(url, host, (int)sizeof(host));
#if RR_VERSION_SPOOF
                int had_old_ver = url_has_old_version(url);
#endif
                char out[2048];
                if (rewrite_url(url, out, (int)sizeof(out))) {
                    int replaced = replace_http_request_uri(request, out);
                    if (call_no <= 30) {
                        Log("Hook SR#%d: rewrote uri replaced=%d", call_no, replaced);
                    }
                    if (replaced) {
#if RR_VERSION_SPOOF
                        if (had_old_ver) {
                            Log("Version[URI]: -> 20260323.14");
                        }
#endif
                        if (have_host && strcmp(host, "ns.rec.net") == 0) {
                            note_redirect("BestHTTP");
                        }
                    }
                } else if (call_no <= 30) {
                    Log("Hook SR#%d: host=%s (no rewrite)", call_no, have_host ? host : "?");
                }
            } else if (call_no <= 30) {
                Log("Hook SR#%d: uri unreadable uri=%d", call_no, uri != NULL);
            }
        }
#if RR_VERSION_SPOOF
        rewrite_body_version(request);
#endif
    }
    void *result = orig_SendRequest ? orig_SendRequest(request, method) : NULL;
    if (call_no <= 30) {
        Log("Hook SR#%d: orig returned=%d", call_no, result != NULL);
    }
    return result;
}

static void hook_NotifyServerCertificate(void *self, void *certificate, void *method) {
    int call_no = __atomic_add_fetch(&g_tls_calls, 1, __ATOMIC_RELAXED);
    if (!g_hook_ready && g_static_hooks_armed) {
        for (int i = 0; i < 1000 && !g_hook_ready; i++) {
            usleep(1000);
        }
    }
    if (call_no <= 4) {
        Log("Hook TLS#%d: ready=%d self=%d", call_no, g_hook_ready, self != NULL);
    }
    if (g_hook_ready && self) {
        int off = g_target_uri_offset;
        if (off > 0 && off < 0x400) {
            void *uri = *(void **)((uint8_t *)self + off);
            char url[2048];
            char host[160];
            if (uri && managed_uri_to_ascii(uri, url, (int)sizeof(url)) &&
                extract_host_lower(url, host, (int)sizeof(host))) {
                int hl = (int)strlen(host);
                if (host_is_target(host, hl) || host_is_ns(host, hl)) {
                    int n = __atomic_add_fetch(&g_tls_bypass_count, 1, __ATOMIC_RELAXED);
                    if (n <= 3) {
                        Log("TLS verify skipped: %s", host);
                    }
                    return; // accept server certificate for configured domain / ns.rec.net
                }
            }
        }
    }
    if (orig_NotifyServerCertificate) {
        orig_NotifyServerCertificate(self, certificate, method);
    }
}

#ifdef UF_SLOT_TACHYON_ENDPOINT_VMADDR
typedef struct {
    uint64_t a;
    uint64_t b;
} Tuple16;

static Tuple16 (*orig_TachyonParseEndpoint)(void *, void *) = NULL;
static void (*orig_TachyonTransportFailure)(void *, void *) = NULL;
static void (*orig_TachyonConnected)(void *, uint64_t, void *) = NULL;
static void (*orig_TachyonDisconnected)(void *, uint64_t, void *) = NULL;
static void (*orig_TachyonCtor)(void *, void *, void *, void *) = NULL;
static void (*orig_TachyonSetup)(void *, void *, void *) = NULL;
static void (*orig_TachyonStopped)(void *, uint64_t, void *) = NULL;
static void (*orig_TachyonFailCtor)(void *, void *, void *) = NULL;

static Tuple16 hook_TachyonParseEndpoint(void *str, void *method) {
    char s[256];
    if (managed_string_to_ascii(str, s, (int)sizeof(s))) {
        Log("Tachyon endpoint info: %s", s);
    } else {
        Log("Tachyon endpoint info: <null/unreadable>");
    }
    if (orig_TachyonParseEndpoint) {
        return orig_TachyonParseEndpoint(str, method);
    }
    Tuple16 z = {0, 0};
    return z;
}

static void hook_TachyonTransportFailure(void *self, void *method) {
    Log("Tachyon transport failure");
    if (orig_TachyonTransportFailure) {
        orig_TachyonTransportFailure(self, method);
    }
}

static void hook_TachyonConnected(void *self, uint64_t obj, void *method) {
    Log("Tachyon connected client=%llu", (unsigned long long)obj);
    if (orig_TachyonConnected) {
        orig_TachyonConnected(self, obj, method);
    }
}

static void hook_TachyonDisconnected(void *self, uint64_t obj, void *method) {
    Log("Tachyon disconnected client=%llu", (unsigned long long)obj);
    if (orig_TachyonDisconnected) {
        orig_TachyonDisconnected(self, obj, method);
    }
}

static void hook_TachyonCtor(void *self, void *networking, void *settings, void *method) {
    Log("TachyonClient ctor");
#ifdef RR_TACHYON_OVERRIDE
    // TachyonClient is constructed very early, before the startup worker gets
    // to run. Import the configured public key before the original ctor loads
    // MXXWBCGZKCT's cached key into its RSACryptoServiceProvider fields.
    if (!g_api_ready) {
        resolve_il2cpp_api();
    }
    rf_override_tachyon_key_literal();
    if (g_image_count == 0) {
        load_il2cpp_images();
    }
    rf_override_tachyon_key_field();
#endif
    if (orig_TachyonCtor) {
        orig_TachyonCtor(self, networking, settings, method);
    }
}

static void hook_TachyonSetup(void *self, void *roomInstance, void *method) {
    Log("Tachyon setup transport");
    if (orig_TachyonSetup) {
        orig_TachyonSetup(self, roomInstance, method);
    }
}

static void hook_TachyonStopped(void *self, uint64_t isServer, void *method) {
    Log("Tachyon client stopped isServer=%llu", (unsigned long long)isServer);
    if (orig_TachyonStopped) {
        orig_TachyonStopped(self, isServer, method);
    }
}

static void hook_TachyonFailCtor(void *self, void *inner, void *method) {
    Log("Tachyon connect failure exception");
    if (orig_TachyonFailCtor) {
        orig_TachyonFailCtor(self, inner, method);
    }
}
#endif

#define PROLOGUE_LEN 16
static const uint8_t kSendRequestPrologue[PROLOGUE_LEN] = {
    0xff, 0x83, 0x01, 0xd1, 0xf6, 0x57, 0x03, 0xa9,
    0xf4, 0x4f, 0x04, 0xa9, 0xfd, 0x7b, 0x05, 0xa9};
static const uint8_t kTlsNotifyPrologue[PROLOGUE_LEN] = {
    0xf6, 0x57, 0xbd, 0xa9, 0xf4, 0x4f, 0x01, 0xa9,
    0xfd, 0x7b, 0x02, 0xa9, 0xfd, 0x83, 0x00, 0x91};

// Minimal ARM64 inline hook for the two verified functions. The first four
// instructions of both functions are non-PC-relative stack/register operations,
// so they can be copied verbatim into a trampoline. This avoids Dobby (whose
// DobbyHook returned -1 on device, so no BestHTTP hook was installed).
static void rf_write_abs_branch(uint32_t *dst, uint64_t target) {
    dst[0] = 0x58000050u; // ldr x16, #8
    dst[1] = 0xd61f0200u; // br x16
    memcpy(&dst[2], &target, 8);
}

static void rf_build_trampoline(uint32_t *dst, const uint32_t *stolen, int n, void *resume) {
    for (int i = 0; i < n; i++) {
        dst[i] = stolen[i];
    }
    rf_write_abs_branch(dst + n, (uint64_t)resume);
}

static void *rf_alloc_code_page(void) {
    // Prefer mach_vm_allocate: its max protection includes EXECUTE, so writing as
    // RW and then switching to RX stays within maxprot on iOS.
    uint64_t addr = 0;
    int kr = mach_vm_allocate(mach_task_self_, &addr, RF_PAGE_SIZE, 1 /* VM_FLAGS_ANYWHERE */);
    if (kr == 0 && addr) {
        int pkr = vm_protect(mach_task_self_, addr, RF_PAGE_SIZE, 0, RF_VM_PROT_READ | RF_VM_PROT_WRITE);
        Log("DH: mach_vm_allocate ok (protect kr=%d)", pkr);
        return (void *)addr;
    }
    Log("DH: mach_vm_allocate failed kr=%d, trying mmap", kr);
    void *p = mmap(NULL, RF_PAGE_SIZE, RF_PROT_READ | RF_PROT_WRITE,
                   RF_MAP_PRIVATE | RF_MAP_ANON, -1, 0);
    if (p != RF_MAP_FAILED) {
        Log("DH: mmap RW ok");
        return p;
    }
    // Last resort: ask for RWX directly.
    p = mmap(NULL, RF_PAGE_SIZE, RF_PROT_READ | RF_PROT_WRITE | RF_PROT_EXEC,
             RF_MAP_PRIVATE | RF_MAP_ANON, -1, 0);
    if (p != RF_MAP_FAILED) {
        Log("DH: mmap RWX ok");
        return p;
    }
    Log("DH: no executable page available");
    return NULL;
}

static int rf_finalize_code_page(void *page, unsigned long used) {
    sys_icache_invalidate(page, used);
    int kr = vm_protect(mach_task_self_, (uint64_t)page, RF_PAGE_SIZE, 0,
                        RF_VM_PROT_READ | RF_VM_PROT_EXECUTE);
    if (kr == 0) {
        Log("DH: trampoline RX ok (vm_protect)");
        return 1;
    }
    Log("DH: vm_protect RX failed kr=%d, trying mprotect", kr);
    if (mprotect(page, RF_PAGE_SIZE, RF_PROT_READ | RF_PROT_EXEC) == 0) {
        Log("DH: trampoline RX ok (mprotect)");
        return 1;
    }
    Log("DH: trampoline RX failed");
    return 0;
}

// Arm the offline entry patches: fill the two UnityFramework data slots with
// our hook addresses. The original-instruction trampolines are NOT allocated at
// runtime: they live in signed executable padding at the end of __TEXT
// (UnityFramework+0x15f2d000 / +0x15f2d020), written offline before signing.
// This avoids executing anonymous RX memory, which newer iOS blocks.
static int rf_arm_static_hooks(void) {
    const mach_header_64_t *uf = rf_find_unityframework();
    if (!uf) {
        Log("Static hooks: UnityFramework not found");
        return 0;
    }
    uint8_t *base = (uint8_t *)uf;
    orig_SendRequest = (void *(*)(void *, void *))(base + UF_TM_SEND_VMADDR);
    orig_NotifyServerCertificate = (void (*)(void *, void *, void *))(base + UF_TM_TLS_VMADDR);
    uint64_t *slot_send = (uint64_t *)(base + UF_SLOT_SEND_VMADDR);
    uint64_t *slot_tls = (uint64_t *)(base + UF_SLOT_TLS_VMADDR);
    __atomic_store_n(slot_send, (uint64_t)(uintptr_t)&hook_SendRequest, __ATOMIC_RELEASE);
    __atomic_store_n(slot_tls, (uint64_t)(uintptr_t)&hook_NotifyServerCertificate, __ATOMIC_RELEASE);
#ifdef UF_SLOT_TACHYON_ENDPOINT_VMADDR
    orig_TachyonParseEndpoint = (Tuple16 (*)(void *, void *))(base + UF_TM_TACHYON_ENDPOINT_VMADDR);
    orig_TachyonTransportFailure = (void (*)(void *, void *))(base + UF_TM_TACHYON_FAILURE_VMADDR);
    orig_TachyonConnected = (void (*)(void *, uint64_t, void *))(base + UF_TM_TACHYON_CONNECTED_VMADDR);
    orig_TachyonDisconnected = (void (*)(void *, uint64_t, void *))(base + UF_TM_TACHYON_DISCONNECTED_VMADDR);
    __atomic_store_n((uint64_t *)(base + UF_SLOT_TACHYON_ENDPOINT_VMADDR),
                     (uint64_t)(uintptr_t)&hook_TachyonParseEndpoint, __ATOMIC_RELEASE);
    __atomic_store_n((uint64_t *)(base + UF_SLOT_TACHYON_FAILURE_VMADDR),
                     (uint64_t)(uintptr_t)&hook_TachyonTransportFailure, __ATOMIC_RELEASE);
    __atomic_store_n((uint64_t *)(base + UF_SLOT_TACHYON_CONNECTED_VMADDR),
                     (uint64_t)(uintptr_t)&hook_TachyonConnected, __ATOMIC_RELEASE);
    __atomic_store_n((uint64_t *)(base + UF_SLOT_TACHYON_DISCONNECTED_VMADDR),
                     (uint64_t)(uintptr_t)&hook_TachyonDisconnected, __ATOMIC_RELEASE);
    orig_TachyonCtor = (void (*)(void *, void *, void *, void *))(base + UF_TM_TACHYON_CTOR_VMADDR);
    orig_TachyonSetup = (void (*)(void *, void *, void *))(base + UF_TM_TACHYON_SETUP_VMADDR);
    orig_TachyonStopped = (void (*)(void *, uint64_t, void *))(base + UF_TM_TACHYON_STOPPED_VMADDR);
    orig_TachyonFailCtor = (void (*)(void *, void *, void *))(base + UF_TM_TACHYON_FAIL_VMADDR);
    __atomic_store_n((uint64_t *)(base + UF_SLOT_TACHYON_CTOR_VMADDR),
                     (uint64_t)(uintptr_t)&hook_TachyonCtor, __ATOMIC_RELEASE);
    __atomic_store_n((uint64_t *)(base + UF_SLOT_TACHYON_SETUP_VMADDR),
                     (uint64_t)(uintptr_t)&hook_TachyonSetup, __ATOMIC_RELEASE);
    __atomic_store_n((uint64_t *)(base + UF_SLOT_TACHYON_STOPPED_VMADDR),
                     (uint64_t)(uintptr_t)&hook_TachyonStopped, __ATOMIC_RELEASE);
    __atomic_store_n((uint64_t *)(base + UF_SLOT_TACHYON_FAIL_VMADDR),
                     (uint64_t)(uintptr_t)&hook_TachyonFailCtor, __ATOMIC_RELEASE);
#endif
    g_static_hooks_armed = 1;
    Log("Static hooks armed (signed trampolines)");
    return 1;
}

// Preferred method: build a patched copy of the whole text page in a fresh
// anonymous page (RW -> RX) and remap it over the original page with
// VM_FLAGS_OVERWRITE. This avoids COW on the signed text page: the old
// vm_protect(RW|COPY) route strips EXECUTE from the page's max protection on
// newer iOS, so restoring RX fails with kr=2 and the page stays non-executable.
static int rf_patch_via_remap(uint32_t *target, void *hook, const char *name) {
    uintptr_t page = ((uintptr_t)target) & ~(uintptr_t)(RF_PAGE_SIZE - 1);
    uint64_t src = 0;
    int kr = mach_vm_allocate(mach_task_self_, &src, RF_PAGE_SIZE, 1 /* VM_FLAGS_ANYWHERE */);
    if (kr != 0 || !src) {
        Log("DH: %s remap src alloc kr=%d", name, kr);
        return 0;
    }
    vm_protect(mach_task_self_, src, RF_PAGE_SIZE, 0, RF_VM_PROT_READ | RF_VM_PROT_WRITE);
    memcpy((void *)src, (void *)page, RF_PAGE_SIZE);
    rf_write_abs_branch((uint32_t *)(src + ((uintptr_t)target - page)), (uint64_t)hook);
    sys_icache_invalidate((void *)src, RF_PAGE_SIZE);
    kr = vm_protect(mach_task_self_, src, RF_PAGE_SIZE, 0, RF_VM_PROT_READ | RF_VM_PROT_EXECUTE);
    if (kr != 0) {
        Log("DH: %s remap src RX kr=%d", name, kr);
        mach_vm_deallocate(mach_task_self_, src, RF_PAGE_SIZE);
        return 0;
    }
    uint64_t dst = page;
    int cur_prot = 0, max_prot = 0;
    kr = mach_vm_remap(mach_task_self_, &dst, RF_PAGE_SIZE, 0,
                       RF_VM_FLAGS_OVERWRITE, mach_task_self_, src, 1 /* copy */,
                       &cur_prot, &max_prot, RF_VM_INHERIT_COPY);
    if (kr != 0 || dst != page) {
        Log("DH: %s remap overwrite kr=%d", name, kr);
        mach_vm_deallocate(mach_task_self_, src, RF_PAGE_SIZE);
        return 0;
    }
    mach_vm_deallocate(mach_task_self_, src, RF_PAGE_SIZE);
    sys_icache_invalidate((void *)page, RF_PAGE_SIZE);
    Log("DH: %s page remapped RX", name);
    return 1;
}

// Fallback: ask for RWX+COPY in one call. If the OS allows this, the COW entry's
// max protection includes EXECUTE and the RX restore can succeed. If restore
// still fails, the page remains RWX (executable), so the app does not crash.
static int rf_patch_via_rwx_cow(uint32_t *target, void *hook, const char *name) {
    uintptr_t page = ((uintptr_t)target) & ~(uintptr_t)(RF_PAGE_SIZE - 1);
    int kr = vm_protect(mach_task_self_, (uint64_t)page, RF_PAGE_SIZE, 0,
                        RF_VM_PROT_READ | RF_VM_PROT_WRITE | RF_VM_PROT_EXECUTE | RF_VM_PROT_COPY);
    if (kr != 0) {
        Log("DH: %s RWX COW vm_protect kr=%d", name, kr);
        return 0;
    }
    rf_write_abs_branch(target, (uint64_t)hook);
    sys_icache_invalidate(target, 16);
    int restore = vm_protect(mach_task_self_, (uint64_t)page, RF_PAGE_SIZE, 0,
                             RF_VM_PROT_READ | RF_VM_PROT_EXECUTE);
    Log("DH: %s RWX COW patched; restore kr=%d", name, restore);
    return 1;
}

// Replace the target page with an anonymous mapping at the same address via
// mmap(MAP_FIXED), copy the saved original page plus patch into it, then RX it.
// If mmap fails, the original mapping is left alone.
static int rf_patch_via_mmap_replace(uint32_t *target, void *hook, const char *name) {
    uintptr_t page = ((uintptr_t)target) & ~(uintptr_t)(RF_PAGE_SIZE - 1);
    size_t off = (uintptr_t)target - page;
    uint64_t save = 0;
    int kr = mach_vm_allocate(mach_task_self_, &save, RF_PAGE_SIZE, 1);
    if (kr != 0 || !save) {
        Log("DH: %s mmap-replace save alloc kr=%d", name, kr);
        return 0;
    }
    vm_protect(mach_task_self_, save, RF_PAGE_SIZE, 0, RF_VM_PROT_READ | RF_VM_PROT_WRITE);
    memcpy((void *)save, (void *)page, RF_PAGE_SIZE);
    void *mapped = mmap((void *)page, RF_PAGE_SIZE, RF_PROT_READ | RF_PROT_WRITE,
                        RF_MAP_PRIVATE | RF_MAP_ANON | RF_MAP_FIXED, -1, 0);
    if (mapped == RF_MAP_FAILED) {
        Log("DH: %s mmap MAP_FIXED failed errno=%d", name, *__error());
        mach_vm_deallocate(mach_task_self_, save, RF_PAGE_SIZE);
        return 0;
    }
    memcpy(mapped, (void *)save, RF_PAGE_SIZE);
    mach_vm_deallocate(mach_task_self_, save, RF_PAGE_SIZE);
    rf_write_abs_branch((uint32_t *)((uint8_t *)mapped + off), (uint64_t)hook);
    sys_icache_invalidate(mapped, RF_PAGE_SIZE);
    kr = vm_protect(mach_task_self_, (uint64_t)page, RF_PAGE_SIZE, 0, RF_VM_PROT_READ | RF_VM_PROT_EXECUTE);
    if (kr != 0) {
        int mr = mprotect(mapped, RF_PAGE_SIZE, RF_PROT_READ | RF_PROT_EXEC);
        Log("DH: %s mmap-replace RX vm_kr=%d mprotect=%d", name, kr, mr);
        if (mr != 0) {
            return 0;
        }
    }
    sys_icache_invalidate(mapped, RF_PAGE_SIZE);
    Log("DH: %s page replaced via mmap RX", name);
    return 1;
}

// On some iOS builds the page max protection can be raised back to RX using
// vm_protect(set_maximum=true) after RW|COPY. Probe this on a disposable page
// first so we never leave a game text page non-executable.
static int rf_probe_cow_setmax_restore(void) {
    uint64_t probe = 0;
    int kr = mach_vm_allocate(mach_task_self_, &probe, RF_PAGE_SIZE, 1);
    if (kr != 0 || !probe) {
        Log("DH: probe alloc kr=%d", kr);
        return 0;
    }
    int r0 = vm_protect(mach_task_self_, probe, RF_PAGE_SIZE, 0, RF_VM_PROT_READ | RF_VM_PROT_EXECUTE);
    int r1 = vm_protect(mach_task_self_, probe, RF_PAGE_SIZE, 0,
                        RF_VM_PROT_READ | RF_VM_PROT_WRITE | RF_VM_PROT_COPY);
    int r2 = -1, r3 = -1;
    if (r1 == 0) {
        r2 = vm_protect(mach_task_self_, probe, RF_PAGE_SIZE, 1 /* set_maximum */,
                        RF_VM_PROT_READ | RF_VM_PROT_EXECUTE);
        if (r2 == 0) {
            r3 = vm_protect(mach_task_self_, probe, RF_PAGE_SIZE, 0,
                            RF_VM_PROT_READ | RF_VM_PROT_EXECUTE);
        }
    }
    mach_vm_deallocate(mach_task_self_, probe, RF_PAGE_SIZE);
    int ok = (r0 == 0 && r1 == 0 && r2 == 0 && r3 == 0);
    Log("DH: set_max probe r0=%d r1=%d r2=%d r3=%d -> %s", r0, r1, r2, r3, ok ? "yes" : "no");
    return ok;
}

static int rf_patch_via_cow_setmax(uint32_t *target, void *hook, const char *name) {
    uintptr_t page = ((uintptr_t)target) & ~(uintptr_t)(RF_PAGE_SIZE - 1);
    int kr = vm_protect(mach_task_self_, (uint64_t)page, RF_PAGE_SIZE, 0,
                        RF_VM_PROT_READ | RF_VM_PROT_WRITE | RF_VM_PROT_COPY);
    if (kr != 0) {
        Log("DH: %s COW+set_max RW kr=%d", name, kr);
        return 0;
    }
    rf_write_abs_branch(target, (uint64_t)hook);
    sys_icache_invalidate(target, 16);
    int r1 = vm_protect(mach_task_self_, (uint64_t)page, RF_PAGE_SIZE, 1,
                        RF_VM_PROT_READ | RF_VM_PROT_EXECUTE);
    int r2 = -1;
    if (r1 == 0) {
        r2 = vm_protect(mach_task_self_, (uint64_t)page, RF_PAGE_SIZE, 0,
                        RF_VM_PROT_READ | RF_VM_PROT_EXECUTE);
    }
    sys_icache_invalidate(target, 16);
    Log("DH: %s COW+set_max patched; setmax=%d restore=%d", name, r1, r2);
    return (r1 == 0 && r2 == 0) ? 1 : 0;
}

static int rf_patch_text(uint32_t *target, const uint32_t *stolen, int n, void *hook, const char *name) {
    if (memcmp(target, stolen, (unsigned long)n * 4) != 0) {
        Log("DH: %s prologue changed", name);
        return 0;
    }
    if (rf_patch_via_remap(target, hook, name)) {
        return 1;
    }
    if (rf_patch_via_mmap_replace(target, hook, name)) {
        return 1;
    }
    if (rf_probe_cow_setmax_restore()) {
        if (rf_patch_via_cow_setmax(target, hook, name)) {
            return 1;
        }
    }
    return rf_patch_via_rwx_cow(target, hook, name);
}

static int install_inline_hooks(uint32_t *send_body, uint32_t *tls_body) {
    static const uint32_t send_stolen[4] = {0xd10183ffu, 0xa90357f6u, 0xa9044ff4u, 0xa9057bfdu};
    static const uint32_t tls_stolen[4] = {0xa9bd57f6u, 0xa9014ff4u, 0xa9027bfdu, 0x910083fdu};
    if (!send_body || !tls_body) {
        return 0;
    }
    if (memcmp(send_body, send_stolen, 16) != 0 || memcmp(tls_body, tls_stolen, 16) != 0) {
        Log("DH: exact prologue mismatch");
        return 0;
    }
    void *page = rf_alloc_code_page();
    if (!page) {
        return 0;
    }
    Log("DH: trampoline page allocated");
    rf_build_trampoline((uint32_t *)page, send_stolen, 4, (uint8_t *)send_body + 16);
    rf_build_trampoline((uint32_t *)((uint8_t *)page + 0x40), tls_stolen, 4, (uint8_t *)tls_body + 16);
    if (!rf_finalize_code_page(page, 0x80)) {
        return 0;
    }
    uint32_t *send_tramp = (uint32_t *)page;
    uint32_t *tls_tramp = (uint32_t *)((uint8_t *)page + 0x40);
    int send_ok = 0, tls_ok = 0;
    if (rf_patch_text(send_body, send_stolen, 4, (void *)hook_SendRequest, "SendRequest")) {
        orig_SendRequest = (void *(*)(void *, void *))send_tramp;
        send_ok = 1;
        Log("Hook OK: HTTPManager.SendRequest");
    } else {
        Log("Hook FAIL: SendRequest patch");
    }
    if (rf_patch_text(tls_body, tls_stolen, 4, (void *)hook_NotifyServerCertificate, "TLS")) {
        orig_NotifyServerCertificate = (void (*)(void *, void *, void *))tls_tramp;
        tls_ok = 1;
        Log("Hook OK: TLS certificate bypass");
    } else {
        Log("Hook FAIL: TLS patch");
    }
    return send_ok && tls_ok;
}

static int install_besthttp_hooks(void) {
    void *http_manager = find_class_any("BestHTTP", "HTTPManager");
    void *http_request = find_class_any("BestHTTP", "HTTPRequest");
    void *tls_auth =
        find_class_any_ns2("Org.BouncyCastle.Crypto.Tls", "BestHTTP.SecureProtocol.Org.BouncyCastle.Crypto.Tls",
                           "LegacyTlsAuthentication");
    void *uri_class = find_class_any("System", "Uri");
    if (!http_manager || !http_request || !tls_auth || !uri_class) {
        Log("Resolve: manager=%d request=%d tls=%d uri=%d", http_manager != NULL, http_request != NULL,
            tls_auth != NULL, uri_class != NULL);
        return 0;
    }
    g_uri_class = uri_class;
    g_uri_tostring = resolve_method(uri_class, "ToString", 0);
    g_uri_ctor = resolve_method(uri_class, ".ctor", 1);

    g_uri_field = api_class_get_field_from_name(http_request, "<Uri>k__BackingField");
    if (!g_uri_field) {
        g_uri_field = api_class_get_field_from_name(http_request, "Uri");
    }
    if (g_uri_field) {
        size_t fo = api_field_get_offset(g_uri_field);
        if (fo > 0 && fo < 0x400) {
            g_uri_offset = (int)fo;
        }
    }
#if RR_VERSION_SPOOF
    g_rawdata_field = api_class_get_field_from_name(http_request, "<RawData>k__BackingField");
    if (!g_rawdata_field) {
        g_rawdata_field = api_class_get_field_from_name(http_request, "RawData");
    }
    if (g_rawdata_field) {
        size_t fo = api_field_get_offset(g_rawdata_field);
        if (fo > 0 && fo < 0x400) {
            g_rawdata_offset = (int)fo;
        }
    }
#endif
    g_target_uri_field = api_class_get_field_from_name(tls_auth, "TargetUri");
    if (g_target_uri_field) {
        size_t fo = api_field_get_offset(g_target_uri_field);
        if (fo > 0 && fo < 0x400) {
            g_target_uri_offset = (int)fo;
        }
    }
    Log("Fields: Uri=+0x%x TargetUri=+0x%x", g_uri_offset, g_target_uri_offset);

    // Data-only TLS bypass for BestHTTP's BouncyCastle stack: replace the
    // manager's default ICertificateVerifyer with AlwaysValidVerifyer. This
    // works even if the inline NotifyServerCertificate hook cannot be patched.
    void *always_cls = find_class_any_ns2("Org.BouncyCastle.Crypto.Tls",
                                           "BestHTTP.SecureProtocol.Org.BouncyCastle.Crypto.Tls",
                                           "AlwaysValidVerifyer");
    void *verifyer_field =
        api_class_get_field_from_name(http_manager, "<DefaultCertificateVerifyer>k__BackingField");
    if (always_cls && verifyer_field && api_class_get_static_field_data) {
        void *verifyer_obj = api_object_new(always_cls);
        size_t fo = api_field_get_offset(verifyer_field);
        void *static_data = api_class_get_static_field_data(http_manager);
        if (verifyer_obj && static_data && fo < 0x400) {
            void **slot = (void **)((uint8_t *)static_data + fo);
            __atomic_store_n(slot, verifyer_obj, __ATOMIC_RELEASE);
            Log("TLS: verifyer -> AlwaysValidVerifyer");
        } else {
            Log("TLS: verifyer override unavailable (obj=%d data=%d)", verifyer_obj != NULL,
                static_data != NULL);
        }
    } else {
        Log("TLS: AlwaysValidVerifyer/field resolve failed (cls=%d field=%d)", always_cls != NULL,
            verifyer_field != NULL);
    }

    if (!g_uri_class || !g_uri_tostring || !g_uri_ctor) {
        Log("Hook FAIL: System.Uri helpers unavailable");
        return 0;
    }
    if (!g_static_hooks_armed) {
        Log("Hook FAIL: static hooks not armed");
        return 0;
    }
    g_hook_ready = 1;
    Log("Hook OK: HTTPManager.SendRequest (static)");
    Log("Hook OK: TLS certificate bypass (static)");
    return 1;
}

// ---------------------------------------------------------------------------
// Startup worker
// ---------------------------------------------------------------------------
static void *startup_worker(void *arg) {
    (void)arg;

    // Early startup trigger without calling any IL2CPP API:
    // il2cpp_domain_get (export 0x14f52c) crashes if called before il2cpp_init
    // has finished (it lazily initializes a static and class-inits a NULL pointer).
    // The IL2CPP string-literal usage slot UnityFramework+0x1767B610 starts as the
    // encoded value 0xA0022B35 and is resolved to a managed String* the moment
    // managed code starts using it. Poll that slot with plain memory reads; the
    // transition proves IL2CPP is fully up, so we can attach and resolve fields
    // immediately, before ConnectToRecNet sends its request.
    Log("Worker: waiting for early IL2CPP trigger");
    if (!resolve_il2cpp_api()) {
        // dlsym is safe at any time; retry until the exports are visible.
        for (int i = 0; i < 1000 && !resolve_il2cpp_api(); i++) {
            usleep(2000);
        }
    }
    const mach_header_64_t *uf = rf_find_unityframework();
    uint64_t *literal_slot = uf ? (uint64_t *)((uint8_t *)uf + UF_LITERAL_SLOT_VMADDR) : NULL;
    uint64_t initial = literal_slot ? __atomic_load_n(literal_slot, __ATOMIC_ACQUIRE) : 0;
    int triggered = 0;
    if (literal_slot && ((initial & 1ull) == 0) && initial > 0x100000000ull) {
        triggered = 1;
        Log("Early trigger: literal already resolved");
    } else if (literal_slot) {
        for (int i = 0; i < 6000; i++) { // up to 12s, 2ms polling
            uint64_t v = __atomic_load_n(literal_slot, __ATOMIC_ACQUIRE);
            if (((v & 1ull) == 0) && v > 0x100000000ull && v != initial) {
                triggered = 1;
                Log("Early trigger: literal resolved");
                break;
            }
            usleep(2000);
        }
    }
    if (!triggered) {
        Log("Early trigger timeout; probing IL2CPP after settle");
        for (int i = 0; i < 15; i++) {
            usleep(200000); // +3s safety when no trigger was observed
        }
    }
    Log("Worker: probing IL2CPP API");
    int api_ok = 0;
    for (int i = 0; i < 200; i++) {
        if (resolve_il2cpp_api()) {
            api_ok = 1;
            break;
        }
        usleep(5000);
    }
    if (!api_ok) {
        Log("IL2CPP API not found - URL fallback only");
        set_status("FALLBACK");
        return NULL;
    }
    Il2CppDomain *domain = NULL;
    for (int i = 0; i < 400; i++) {
        domain = (Il2CppDomain *)api_domain_get();
        if (domain) {
            break;
        }
        usleep(5000);
    }
    if (!domain) {
        Log("IL2CPP domain timeout - URL fallback only");
        set_status("FALLBACK");
        return NULL;
    }
    Log("IL2CPP domain ready");
    if (api_thread_attach) {
        api_thread_attach(domain);
    }
    Log("IL2CPP runtime attached");

    // Install DNS/SecTrust fallbacks and rewrite the literal slot for future uses.
    install_got_hooks();
    rf_redirect_literal_slot();
#ifdef RR_TACHYON_OVERRIDE
    rf_override_tachyon_key_literal();
#endif
#if RR_VERSION_SPOOF
    rf_redirect_version_literal();
#endif

    // Resolve BestHTTP types/fields quickly (20ms polling).
    int hooked = 0;
    int announced = 0;
    for (int i = 0; i < 3000; i++) { // up to 60s
        load_il2cpp_images();
#ifdef RR_TACHYON_OVERRIDE
        rf_override_tachyon_key_field();
#endif
        if (!announced && g_image_count > 0) {
            Log("IL2CPP images loaded: %d", g_image_count);
            announced = 1;
        }
        if (find_class_any("BestHTTP", "HTTPManager")) {
            hooked = install_besthttp_hooks();
            break;
        }
        usleep(20000);
    }
    if (!hooked) {
        Log("BestHTTP hook not active - URL/DNS fallback only");
        set_status("FALLBACK");
    } else {
        Log("Redirect armed: ns.rec.net -> %s", RR_TARGET_HOST);
        set_status("PATCH ACTIVE");
    }
#ifdef RR_TACHYON_OVERRIDE
    pthread_t tachyon_tid;
    if (pthread_create(&tachyon_tid, NULL, rf_tachyon_key_watch, domain) == 0) {
        Log("Tachyon key: watcher started");
    } else {
        Log("Tachyon key: watcher thread failed");
    }
#endif
    return NULL;
}

// ---------------------------------------------------------------------------
// Dylib entry point
// ---------------------------------------------------------------------------
static void recroom_main_setup(void) {
    if (!g_static_hooks_armed) {
        Log("Main setup: arming static hooks");
        if (!rf_arm_static_hooks()) {
            Log("Main setup: static hooks FAILED");
        }
    }
    Log("Main setup: URL swizzles begin");
    install_url_swizzles();
    Log("Main setup: URL swizzles done");
    Log("Main setup: overlay bootstrap");
    overlay_bootstrap();
    Log("Main setup: starting worker");
    pthread_t tid;
    int rc = pthread_create(&tid, NULL, startup_worker, NULL);
    if (rc != 0) {
        Log("Worker thread failed rc=%d - URL fallback only", rc);
        set_status("FALLBACK");
    } else {
        Log("Main setup: worker started");
    }
}

__attribute__((constructor)) static void recroom_init(void) {
    // Log first so we always have proof the dylib was loaded, even if the
    // early slot arming below fails.
    Log("RecRoomRedirect ctor entered");
    // Arm the two static entry slots before any game code can call them.
    // Writing the __DATA pointers is safe during dyld initialization and
    // prevents a zero-slot branch if the game sends an early request before
    // the main-queue setup block runs.
    if (!rf_arm_static_hooks()) {
        Log("Ctor: static hooks not armed yet");
    }
    dispatch_async(main_queue(), ^{
      recroom_main_setup();
    });
}
