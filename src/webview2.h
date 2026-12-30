// The few WebView2 calls the map page needs, declared for plain C.
// The order of the functions matters: it must match Microsoft's interfaces.
// Slots that aren't used are left as padding.
#ifndef WEBVIEW2_MIN_H
#define WEBVIEW2_MIN_H
#include <windows.h>
#include <objbase.h>
#include <stddef.h>

typedef struct { BYTE A, R, G, B; } WvColor;
typedef struct WvEnv WvEnv;
typedef struct WvController WvController;
typedef struct WebView WebView;
typedef struct WvFailedArgs WvFailedArgs;
typedef struct Handler Handler;

struct WvEnv { const struct WvEnvVtbl {
    void *unknown[3];
    HRESULT (WINAPI *CreateController)(WvEnv *, HWND, Handler *);
} *v; };

struct WvController { const struct WvControllerVtbl {
    HRESULT (WINAPI *QueryInterface)(WvController *, REFIID, void **);
    ULONG (WINAPI *AddRef)(WvController *);
    ULONG (WINAPI *Release)(WvController *);
    void *get_IsVisible;
    HRESULT (WINAPI *put_IsVisible)(WvController *, BOOL);
    void *get_Bounds;
    HRESULT (WINAPI *put_Bounds)(WvController *, RECT);
    void *pad[15];
    HRESULT (WINAPI *put_ParentWindow)(WvController *, HWND);
    HRESULT (WINAPI *NotifyParentWindowPositionChanged)(WvController *);
    HRESULT (WINAPI *Close)(WvController *);
    HRESULT (WINAPI *get_CoreWebView2)(WvController *, WebView **);
    // ICoreWebView2Controller2
    void *get_DefaultBackgroundColor;
    HRESULT (WINAPI *put_DefaultBackgroundColor)(WvController *, WvColor);
} *v; };

struct WebView { const struct WebViewVtbl {
    void *unknown[2];
    ULONG (WINAPI *Release)(WebView *);
    void *pad[2];
    HRESULT (WINAPI *Navigate)(WebView *, LPCWSTR);
    void *pad2[19];
    HRESULT (WINAPI *add_ProcessFailed)(WebView *, Handler *, INT64 *);
} *v; };

struct WvFailedArgs { const struct WvFailedArgsVtbl {
    void *unknown[3];
    HRESULT (WINAPI *get_ProcessFailedKind)(WvFailedArgs *, int *);
} *v; };

// Compile-time check that every function is in the right slot.
#define WV_SLOT(type, fn, n) \
    _Static_assert(offsetof(struct type, fn) == (n) * sizeof(void *), #fn " is in the wrong slot")
WV_SLOT(WvEnvVtbl, CreateController, 3);
WV_SLOT(WvControllerVtbl, put_IsVisible, 4);
WV_SLOT(WvControllerVtbl, put_Bounds, 6);
WV_SLOT(WvControllerVtbl, put_ParentWindow, 22);
WV_SLOT(WvControllerVtbl, Close, 24);
WV_SLOT(WvControllerVtbl, get_CoreWebView2, 25);
WV_SLOT(WvControllerVtbl, put_DefaultBackgroundColor, 27);
WV_SLOT(WebViewVtbl, Navigate, 5);
WV_SLOT(WebViewVtbl, add_ProcessFailed, 25);

// Callback objects that we give to WebView2.
struct Handler {
    const struct HandlerVtbl {
        HRESULT (WINAPI *QueryInterface)(Handler *, REFIID, void **);
        ULONG (WINAPI *AddRef)(Handler *);
        ULONG (WINAPI *Release)(Handler *);
        HRESULT (WINAPI *Invoke)(Handler *, void *, void *);
    } *v;
    const IID *iid;
};

typedef HRESULT (WINAPI *CreateEnvFn)(LPCWSTR browser, LPCWSTR dataFolder, void *options, Handler *);
#endif
