#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <X11/Xutil.h>
#include <cstdio>

#include "window_manager.hpp"

/*!
    WindowManager Impl Struct
*/
//>>
    struct WindowManager::Impl
    {
        Display* display { nullptr };
        ::Window window { 0 };
        ::Window root { 0 };
        GC gc { nullptr };
        int screen { 0 };
        KeyCode hotkeyCode { 0 };
        unsigned int hotkeyMods { 0 };
    };
//<<
//!

/*!
    Window X11 Helper Methods
*/
namespace
{
    /*!m
        Key Mapper Helper
    */
    const char* ConfigKeyName(KeySym sym)
    {
        //| ----
        //>>
        switch (sym)
        {
            case XK_Escape:
                return "Esc";
            default:
                return nullptr;
        }
        //<<
    }
    //!

    /*!m
        Key Token Handler
    */
    std::string KeyToken(XEvent& event)
    {
        char buffer[8] = {0};
        KeySym sym = NoSymbol;
        XLookupString(&event.xkey, buffer, sizeof(buffer), &sym, nullptr);

        if (const char* key = ConfigKeyName(sym))
        {
            return key;
        }

        const char* name = XKeysymToString(sym);
        if (name && *name != '\0') return name;
        if (buffer[0] != '\0') return std::string(1, buffer[0]);
        return {};
    }
    //!
}
//!

/*!c
    Constructor
*/
//>>
    WindowManager::WindowManager()
        : impl_(std::make_unique<Impl>())
    {}
//<<
//!

/*!
    Destructor

    ----
*/
//>>
    WindowManager::~WindowManager()
    {
        destroy();
    }
//<<
//!

/*!m
    Destroy Method
*/
    void WindowManager::destroy()
    {
        if (!impl_)
        {
            return;
        }

        if (impl_->gc && impl_->display)
        {
            XFreeGC(impl_->display, impl_->gc);
        }
        if (impl_->window && impl_->display)
        {
            XDestroyWindow(impl_->display, impl_->window);
        }
        if (impl_->display)
        {
            XCloseDisplay(impl_->display);
        }

        impl_->gc = nullptr;
        impl_->window = 0;
        impl_->display = nullptr;
        visible_ = false;
        running_ = false;
    }
//!

/*!m
    Create Method
*/
    bool WindowManager::create(int width, int height, const char* title)
    {
        impl_->display = XOpenDisplay(nullptr);
        if (!impl_->display)
        {
            return false;
        }

        impl_->screen = DefaultScreen(impl_->display);
        impl_->root = RootWindow(impl_->display, impl_->screen);

        const int x = (DisplayWidth(impl_->display, impl_->screen) - width) / 2;
        const int y = (DisplayHeight(impl_->display, impl_->screen) - height) / 2;

        XSetWindowAttributes attrs{};
        // attrs.override_redirect = true;
        attrs.background_pixel = BlackPixel(impl_->display, impl_->screen);
        attrs.event_mask = ExposureMask | KeyPressMask | StructureNotifyMask;

        impl_->window = XCreateWindow(
            impl_->display, impl_->root,
            x, y, width, height, 0,
            CopyFromParent, InputOutput, CopyFromParent,
            CWBackPixel | CWEventMask, &attrs);

        if (!impl_->window)
        {
            return false;
        }

        XStoreName(impl_->display, impl_->window, title ? title : "Mnemosyth");
        impl_->gc = XCreateGC(impl_->display, impl_->window, 0, nullptr);

        Atom wmType = XInternAtom(impl_->display, "_NET_WM_WINDOW_TYPE", False);
        Atom wmDialog = XInternAtom(impl_->display, "_NET_WM_WINDOW_TYPE_DIALOG", False);
        XChangeProperty(impl_->display, impl_->window, wmType, XA_ATOM, 32, PropModeReplace, (unsigned char*)&wmDialog, 1);

        XFlush(impl_->display);

        return true;
    }
//!

/*!m
    Show Method
*/
    void WindowManager::show()
    {
        if (!impl_->display || !impl_->window || visible_)
        {
            return;
        }

        XMapRaised(impl_->display, impl_->window);
        XFlush(impl_->display);
        visible_ = true;
    }
//!

/*!m
    WindowManager Hide Method
*/
    void WindowManager::hide()
    {
        if (impl_->display && impl_->window && !visible_)
        {
            return;
        }

        XUnmapWindow(impl_->display, impl_->window);
        // XSetInputFocus(impl_->display, impl_->window, RevertToParent, CurrentTime);
        XFlush(impl_->display);
        visible_ = false;
    }
//!

/*!m
    WindowManager Run Method
*/
    void WindowManager::run()
    {
        running_ = true;
        XEvent ev;

        while (running_)
        {
            XNextEvent(impl_->display, &ev);

            if (ev.type == KeyPress && key_handler_)
            {
                key_handler_(KeyToken(ev));
            }
        }
    }
//!
