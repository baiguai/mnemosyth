#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <X11/Xutil.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>
#include <X11/extensions/Xfixes.h>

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
        XFontStruct* font { nullptr };
        int screen { 0 };

        //| Clipboard Monitoring
        //>>
        Atom clipboardAtom { 0 };
        Atom utf8Atom { 0 };
        Atom stringAtom { 0 };
        Atom targetsAtom { 0 };
        Atom incrAtom { 0 };
        Atom clipboardPropertyAtom { 0 };

        int xfixesEventBase { -1 };
        bool clipboardMonitoring { false };
        //<<

        std::vector<std::string> listRows;
        std::size_t listSelected { 0 };
        int listOffset { 0 };
        std::string modeLabel { "NORMAL" };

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
        if (impl_->font && impl_->display)
        {
            XFreeFont(impl_->display, impl_->font);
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

        impl_->clipboardAtom = 0;
        impl_->utf8Atom = 0;
        impl_->stringAtom = 0;
        impl_->targetsAtom = 0;
        impl_->incrAtom = 0;
        impl_->clipboardPropertyAtom = 0;
        impl_->xfixesEventBase = -1;
        impl_->clipboardMonitoring = false;

        impl_->gc = nullptr;
        impl_->font = nullptr;
        impl_->window = 0;
        impl_->display = nullptr;
        impl_->listRows.clear();
        impl_->listSelected = 0;
        impl_->listOffset = 0;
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
        attrs.event_mask = ExposureMask | KeyPressMask | StructureNotifyMask | PropertyChangeMask;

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
        impl_->font = XLoadQueryFont(impl_->display, "fixed");

        if (impl_->font)
        {
            XSetFont(impl_->display, impl_->gc, impl_->font->fid);
        }

        Atom wmType = XInternAtom(impl_->display, "_NET_WM_WINDOW_TYPE", False);
        Atom wmDialog = XInternAtom(impl_->display, "_NET_WM_WINDOW_TYPE_DIALOG", False);
        XChangeProperty(impl_->display, impl_->window, wmType, XA_ATOM, 32, PropModeReplace, (unsigned char*)&wmDialog, 1);

        XFlush(impl_->display);

        impl_->clipboardAtom = XInternAtom(
            impl_->display, "CLIPBOARD", False);
        impl_->utf8Atom = XInternAtom(
            impl_->display, "UTF8_STRING", False);
        impl_->stringAtom = XInternAtom(
            impl_->display, "STRING", False);
        impl_->targetsAtom = XInternAtom(
            impl_->display, "TARGETS", False);
        impl_->incrAtom = XInternAtom(
            impl_->display, "INCR", False);
        impl_->clipboardPropertyAtom = XInternAtom(
            impl_->display, "MNEMOSYTH_CLIPBOARD", False);
        
        int xfixesErrorBase = 0;
        
        if (XFixesQueryExtension(
                impl_->display,
                &impl_->xfixesEventBase,
                &xfixesErrorBase))
        {
            impl_->clipboardMonitoring = true;
        
            XFixesSelectSelectionInput(
                impl_->display,
                impl_->window,
                impl_->clipboardAtom,
                XFixesSetSelectionOwnerNotifyMask);
        }
        else
        {
            impl_->xfixesEventBase = -1;
            impl_->clipboardMonitoring = false;
        
            std::fprintf(stderr,
                "Warning: XFixes extension unavailable; clipboard monitoring disabled\n");
        }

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
    Set List Content
*/
    void WindowManager::setList(std::vector<std::string> rows, std::size_t selected)
    {
        if (!impl_) return;

        impl_->listRows = std::move(rows);
        impl_->listOffset = 0;

        if (impl_->listRows.empty())
        {
            impl_->listSelected = 0;
        }
        else
        {
            impl_->listSelected = std::min(selected, impl_->listRows.size() - 1);
        }

        refresh();
    }
//!

/*!m
    Refresh Window
*/
    void WindowManager::refresh()
    {
        if (!impl_ || !impl_->display || !impl_->window) return;

        if (visible_)
        {
            drawList();
            XFlush(impl_->display);
        }
    }
//!

/*!m
    Set Mode

    Updates the mode label shown in the bottom status bar.
*/
    void WindowManager::setMode(const std::string& mode)
    {
        if (!impl_) return;

        impl_->modeLabel = mode;
        refresh();
    }
//!

/*!m
    Draw Clip List

    Draws the scrollable clip rows and the bottom mode status bar.
*/
    void WindowManager::drawList()
    {
        if (!impl_->display || !impl_->window || !impl_->gc) return;

        XWindowAttributes attrs{};
        if (!XGetWindowAttributes(impl_->display, impl_->window, &attrs)) return;

        const int width = attrs.width;
        const int height = attrs.height;
        const int left = 12;
        const int top = 12;

        XSetForeground(impl_->display, impl_->gc, BlackPixel(impl_->display, impl_->screen));
        XFillRectangle(impl_->display, impl_->window, impl_->gc, 0, 0, width, height);
        XSetForeground(impl_->display, impl_->gc, WhitePixel(impl_->display, impl_->screen));

        const int line_height = impl_->font
            ? impl_->font->ascent + impl_->font->descent + 6
            : 16;

        const int status_height = line_height + 8;
        const int list_bottom = height - status_height - top;

        auto draw_status_bar = [&]()
        {
            const int separator_y = height - status_height;
            XSetForeground(impl_->display, impl_->gc,
                           WhitePixel(impl_->display, impl_->screen));
            XDrawLine(impl_->display, impl_->window, impl_->gc,
                      left, separator_y, width - left, separator_y);

            const int baseline = separator_y + 4
                + (impl_->font ? impl_->font->ascent : line_height - 4);
            XDrawString(impl_->display, impl_->window, impl_->gc,
                        left, baseline, impl_->modeLabel.c_str(),
                        static_cast<int>(impl_->modeLabel.size()));
        };

        if (impl_->listRows.empty())
        {
            const char* text = "No clips saved.";
            XDrawString(impl_->display, impl_->window, impl_->gc,
                        left, top + line_height, text, 15);
            draw_status_bar();
            return;
        }

        const int visible_rows = std::max(
            1, (list_bottom - top) / line_height);

        if (static_cast<int>(impl_->listSelected) < impl_->listOffset)
        {
            impl_->listOffset = static_cast<int>(impl_->listSelected);
        }
        else if (static_cast<int>(impl_->listSelected)
                 >= impl_->listOffset + visible_rows)
        {
            impl_->listOffset = static_cast<int>(impl_->listSelected)
                              - visible_rows + 1;
        }

        const int max_offset = std::max(
            0, static_cast<int>(impl_->listRows.size()) - visible_rows);
        impl_->listOffset = std::clamp(impl_->listOffset, 0, max_offset);

        const int max_text_width = std::max(1, width - left * 2);

        for (int row = 0; row < visible_rows; ++row)
        {
            const int index = impl_->listOffset + row;
            if (index >= static_cast<int>(impl_->listRows.size())) break;

            std::string text = impl_->listRows[static_cast<std::size_t>(index)];
            const int baseline = top + row * line_height
                + (impl_->font ? impl_->font->ascent : line_height - 4);

            if (impl_->font)
            {
                while (!text.empty()
                       && XTextWidth(impl_->font, text.c_str(),
                                     static_cast<int>(text.size())) > max_text_width)
                {
                    text.pop_back();
                }

                if (text.size() < impl_->listRows[static_cast<std::size_t>(index)].size())
                {
                    if (text.size() >= 3)
                    {
                        text.resize(text.size() - 3);
                        text += "...";
                    }
                    else
                    {
                        text += ".";
                    }
                }
            }

            if (index == static_cast<int>(impl_->listSelected))
            {
                XSetForeground(impl_->display, impl_->gc,
                               WhitePixel(impl_->display, impl_->screen));
                const int highlight_top = baseline
                    - (impl_->font ? impl_->font->ascent : line_height - 4) - 3;
                XFillRectangle(impl_->display, impl_->window, impl_->gc,
                               left - 4, highlight_top,
                               width - left * 2 + 8, line_height);
                XSetForeground(impl_->display, impl_->gc,
                               BlackPixel(impl_->display, impl_->screen));
            }
            else
            {
                XSetForeground(impl_->display, impl_->gc,
                               WhitePixel(impl_->display, impl_->screen));
            }

            XDrawString(impl_->display, impl_->window, impl_->gc,
                        left, baseline, text.c_str(),
                        static_cast<int>(text.size()));
        }

        draw_status_bar();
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

            if (ev.type == Expose)
            {
                drawList();
                XFlush(impl_->display);
                continue;
            }

            if (ev.type == ConfigureNotify)
            {
                drawList();
                XFlush(impl_->display);
                continue;
            }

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
