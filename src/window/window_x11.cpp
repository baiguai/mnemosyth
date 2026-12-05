#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <X11/Xutil.h>
#include <cstdio>
#include <string>
#include <vector>

#include "window_manager.hpp"
#include "../input/key_combo.hpp"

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

        struct HotkeyGrab
        {
            KeyCode code { 0 };
            unsigned int modifiers { 0 };
            std::string token;
        };
        std::vector<HotkeyGrab> hotkeyGrabs;
    };
//<<
//!

/*!m
    Key Sym From Name
*/
    KeySym KeySymFromName(const std::string& key)
    {
        if (key == "Esc") return XK_Escape;

        if (key.size() == 1)
        {
            const char ch = key[0];
            if (ch >= 'a' && ch <= 'z') return XK_a + (ch - 'a');
            if (ch >= 'A' && ch <= 'Z') return XK_A + (ch - 'A');
            if (ch >= '0' && ch <= '9') return static_cast<KeySym>(ch);
        }

        return XStringToKeysym(key.c_str());
    }
//!

/*!m
    XModifierMask
*/
    unsigned int XModifierMask(unsigned modifiers)
    {
        unsigned int mask = 0;

        if (modifiers & mnemosyth::input::ModCtrl)  mask |= ControlMask;
        if (modifiers & mnemosyth::input::ModAlt)   mask |= Mod1Mask;
        if (modifiers & mnemosyth::input::ModShift) mask |= ShiftMask;
        if (modifiers & mnemosyth::input::ModSuper) mask |= Mod4Mask;

        return mask;
    }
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
            if (impl_->display && impl_->root)
            {
                XUngrabKey(impl_->display, AnyKey, AnyModifier, impl_->root);
            }
            
            impl_->hotkeyGrabs.clear();
            impl_->root = 0;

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

        XSelectInput(impl_->display, impl_->root, KeyPressMask);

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
    Register Global Hotkeys
*/
    void WindowManager::registerGlobalHotkeys(const std::vector<std::string>& combos)
    {
        if (!impl_->display || !impl_->root) return;

        XUngrabKey(impl_->display, AnyKey, AnyModifier, impl_->root);
        impl_->hotkeyGrabs.clear();

        const unsigned int lockVariants[] =
        {
            0,
            LockMask,
            Mod2Mask,
            LockMask | Mod2Mask
        };

        for (const auto& text : combos)
        {
            const auto combo = mnemosyth::input::ParseKeyCombo(text);
            if (!combo) continue;

            const KeySym sym = KeySymFromName(combo->key);
            if (sym == NoSymbol) continue;

            const KeyCode code = XKeysymToKeycode(impl_->display, sym);
            if (code == 0) continue;

            const unsigned int modifiers = XModifierMask(combo->modifiers);
            const std::string token = mnemosyth::input::KeyComboToString(*combo);

            for (unsigned int lock : lockVariants)
            {
                XGrabKey(impl_->display, code, modifiers | lock, impl_->root,
                         False, GrabModeAsync, GrabModeAsync);
            }

            impl_->hotkeyGrabs.push_back({ code, modifiers, token });
        }

        XFlush(impl_->display);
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
        
            if (ev.type != KeyPress) continue;
        
            const unsigned int state =
                ev.xkey.state & (ShiftMask | ControlMask | Mod1Mask | Mod4Mask);
        
            bool handledGlobal = false;
        
            for (const auto& grab : impl_->hotkeyGrabs)
            {
                if (ev.xkey.keycode == grab.code && state == grab.modifiers)
                {
                    if (key_handler_) key_handler_(grab.token);
                    handledGlobal = true;
                    break;
                }
            }
        
            if (handledGlobal) continue;
        
            if (ev.xkey.window == impl_->window && key_handler_)
            {
                key_handler_(KeyToken(ev));
            }
        }
    }
//!
