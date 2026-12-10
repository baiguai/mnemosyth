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


/*>
    Structs
*/

/*!
    Clipboard Read Struct
*/
//>>
    constexpr std::size_t MaxClipboardBytes = 1024 * 1024;

    struct ClipboardRead
    {
        std::string buffer;
        Atom target { 0 };
        bool incr { false };
        bool tooLarge { false };
        bool fallbackTried { false };
        ::Window lastOwner { 0 };
        Time lastTimestamp { 0 };
    };
//<<
//!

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
        Atom textAtom { 0 };
        Atom incrAtom { 0 };
        Atom clipboardPropertyAtom { 0 };

        std::string clipboardText;
        ClipboardRead clipboardRead;

        int xfixesEventBase { -1 };
        bool clipboardMonitoring { false };
        //<<

        std::vector<std::string> listRows;
        std::size_t listSelected { 0 };
        int listOffset { 0 };
        std::string modeLabel { "NORMAL" };
        std::string searchLabel;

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

//!


/*>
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
            case XK_question:
                return "?";
            case XK_apostrophe:
                return "'";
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

        const bool control =
            (event.xkey.state & ControlMask) != 0;
        std::string token;

        if (const char* key = ConfigKeyName(sym))
        {
            token = key;
        }
        else
        {
            const unsigned char character =
                static_cast<unsigned char>(buffer[0]);
            if (character >= 0x20 && character <= 0x7e)
            {
                token = std::string(1, static_cast<char>(character));
            }
            else
            {
                const char* name = XKeysymToString(sym);
                if (name && *name != '\0') token = name;
                else if (buffer[0] != '\0')
                {
                    token = std::string(1, buffer[0]);
                }
            }
        }

        if (control && !token.empty()) token = "Ctrl+" + token;
        return token;
    }
    //!

    /*!m
        Finish Clipboard
    */
    void FinishClipboard(
        Display* display,
        ::Window window,
        Atom property,
        ClipboardRead& read,
        const std::function<void(const std::string&)>& handler)
    {
        XDeleteProperty(display, window, property);

        if (!read.tooLarge && !read.buffer.empty() && handler)
        {
            handler(read.buffer);
        }

        read.buffer.clear();
        read.target = 0;
        read.incr = false;
        read.tooLarge = false;
        read.fallbackTried = false;
    }
    //!

    /*!m
        Read Clipboard Property
    */
    void ReadClipboardProperty(
        Display* display,
        ::Window window,
        Atom property,
        Atom utf8Atom,
        Atom stringAtom,
        Atom incrAtom,
        ClipboardRead& read,
        const std::function<void(const std::string&)>& handler)
    {
        Atom actualType = None;
        int actualFormat = 0;
        unsigned long itemCount = 0;
        unsigned long bytesAfter = 0;
        unsigned char* data = nullptr;

        const Status status = XGetWindowProperty(
            display,
            window,
            property,
            0,
            static_cast<long>(MaxClipboardBytes / 4),
            False,
            AnyPropertyType,
            &actualType,
            &actualFormat,
            &itemCount,
            &bytesAfter,
            &data);

        if (status != Success || actualType == None)
        {
            if (data) XFree(data);
            return;
        }

        if (actualType == incrAtom)
        {
            if (data) XFree(data);

            read.incr = true;
            read.buffer.clear();
            read.tooLarge = false;

            XDeleteProperty(display, window, property);
            return;
        }

        if (actualType != utf8Atom && actualType != stringAtom)
        {
            if (data) XFree(data);
            XDeleteProperty(display, window, property);

            read.buffer.clear();
            read.target = 0;
            read.incr = false;
            read.fallbackTried = false;
            return;
        }

        if (actualFormat != 8)
        {
            if (data) XFree(data);
            XDeleteProperty(display, window, property);
            return;
        }

        if (bytesAfter > 0 || itemCount > MaxClipboardBytes)
        {
            read.tooLarge = true;
        }
        else
        {
            read.buffer.assign(
                reinterpret_cast<const char*>(data),
                static_cast<std::size_t>(itemCount));
        }

        if (data) XFree(data);

        FinishClipboard(display, window, property, read, handler);
    }
    //!

    /*!m
        Handle Selection Request
    */
    void HandleSelectionRequest(
        Display* display,
        const XSelectionRequestEvent& event,
        Atom clipboardAtom,
        Atom utf8Atom,
        Atom stringAtom,
        Atom targetsAtom,
        Atom textAtom,
        const std::string& text)
    {
        XSelectionEvent response{};
        response.type = SelectionNotify;
        response.display = event.display;
        response.requestor = event.requestor;
        response.selection = event.selection;
        response.target = event.target;
        response.time = event.time;
        response.property = None;

        if (event.selection == clipboardAtom && event.owner != None)
        {
            const Atom property = event.property != None
                ? event.property
                : event.target;

            if (event.target == targetsAtom)
            {
                Atom targets[] =
                {
                    targetsAtom,
                    utf8Atom,
                    stringAtom,
                    textAtom
                };

                XChangeProperty(
                    display,
                    event.requestor,
                    property,
                    XA_ATOM,
                    32,
                    PropModeReplace,
                    reinterpret_cast<unsigned char*>(targets),
                    static_cast<int>(sizeof(targets) / sizeof(targets[0])));

                response.property = property;
            }
            else if (event.target == utf8Atom)
            {
                XChangeProperty(
                    display,
                    event.requestor,
                    property,
                    utf8Atom,
                    8,
                    PropModeReplace,
                    reinterpret_cast<const unsigned char*>(text.data()),
                    static_cast<int>(text.size()));

                response.property = property;
            }
            else if (event.target == stringAtom
                     || event.target == textAtom
                     || event.target == XA_STRING)
            {
                XChangeProperty(
                    display,
                    event.requestor,
                    property,
                    XA_STRING,
                    8,
                    PropModeReplace,
                    reinterpret_cast<const unsigned char*>(text.data()),
                    static_cast<int>(text.size()));

                response.property = property;
            }
        }

        XSendEvent(
            display,
            event.requestor,
            False,
            NoEventMask,
            reinterpret_cast<XEvent*>(&response));
        XFlush(display);
    }
    //!

    /*!m
        Handle Selection Notify
    */
    void HandleSelectionNotify(
        Display* display,
        ::Window window,
        const XSelectionEvent& event,
        Atom clipboardAtom,
        Atom utf8Atom,
        Atom stringAtom,
        Atom propertyAtom,
        Atom incrAtom,
        ClipboardRead& read,
        const std::function<void(const std::string&)>& handler)
    {
        if (event.requestor != window || event.selection != clipboardAtom)
        {
            return;
        }

        if (event.property == None)
        {
            if (read.target == utf8Atom && !read.fallbackTried)
            {
                read.fallbackTried = true;
                read.target = stringAtom;

                XConvertSelection(
                    display,
                    clipboardAtom,
                    stringAtom,
                    propertyAtom,
                    window,
                    CurrentTime);
                XFlush(display);
            }
            else
            {
                read.target = 0;
                read.fallbackTried = false;
            }

            return;
        }

        if (event.property != propertyAtom) return;

        ReadClipboardProperty(
            display,
            window,
            propertyAtom,
            utf8Atom,
            stringAtom,
            incrAtom,
            read,
            handler);
    }
    //!

    /*!m
        Handle Property Notify
    */
    void HandlePropertyNotify(
        Display* display,
        ::Window window,
        const XPropertyEvent& event,
        Atom propertyAtom,
        ClipboardRead& read,
        const std::function<void(const std::string&)>& handler)
    {
        if (event.window != window || event.atom != propertyAtom) return;
        if (!read.incr || event.state != PropertyNewValue) return;

        Atom actualType = None;
        int actualFormat = 0;
        unsigned long itemCount = 0;
        unsigned long bytesAfter = 0;
        unsigned char* data = nullptr;

        const Status status = XGetWindowProperty(
            display,
            window,
            propertyAtom,
            0,
            static_cast<long>(MaxClipboardBytes / 4),
            True,
            AnyPropertyType,
            &actualType,
            &actualFormat,
            &itemCount,
            &bytesAfter,
            &data);

        if (status != Success || actualType == None)
        {
            if (data) XFree(data);
            return;
        }

        if (actualFormat != 8)
        {
            if (data) XFree(data);
            read.tooLarge = true;
            return;
        }

        const std::size_t length = static_cast<std::size_t>(itemCount);

        if (length == 0)
        {
            if (data) XFree(data);

            FinishClipboard(
                display,
                window,
                propertyAtom,
                read,
                handler);
            return;
        }

        if (!read.tooLarge)
        {
            if (bytesAfter > 0
                || read.buffer.size() + length > MaxClipboardBytes)
            {
                read.tooLarge = true;
                read.buffer.clear();
            }
            else
            {
                read.buffer.append(
                    reinterpret_cast<const char*>(data),
                    length);
            }
        }

        if (data) XFree(data);
    }
    //!
}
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

/*!m
    Theme Pixel

    Resolves a theme colour string such as "#1a1a1a" to an X11 pixel.
*/
    unsigned long ThemePixel(Display* display, int screen,
                             const std::string& value,
                             unsigned long fallback)
    {
        if (!display || value.empty()) return fallback;

        XColor color{};
        const Colormap colormap = DefaultColormap(display, screen);

        if (!XParseColor(display, colormap, value.c_str(), &color))
        {
            return fallback;
        }

        if (!XAllocColor(display, colormap, &color)) return fallback;
        return color.pixel;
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
        impl_->textAtom = 0;
        impl_->incrAtom = 0;
        impl_->clipboardPropertyAtom = 0;
        impl_->clipboardText.clear();
        impl_->clipboardRead = {};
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
        attrs.background_pixel = ThemePixel(
            impl_->display, impl_->screen, theme_.background,
            BlackPixel(impl_->display, impl_->screen));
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
        impl_->textAtom = XInternAtom(
            impl_->display, "TEXT", False);
        impl_->incrAtom = XInternAtom(
            impl_->display, "INCR", False);
        impl_->clipboardPropertyAtom = XInternAtom(
            impl_->display, "MNEMOSYTH_CLIPBOARD", False);
        
        int xfixesErrorBase = 0;

        if (!clipboard_monitor_)
        {
            impl_->xfixesEventBase = -1;
            impl_->clipboardMonitoring = false;
        }
        else if (XFixesQueryExtension(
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
            XFlush(impl_->display);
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
    Get Window Geometry

    Returns the window's current root-relative position and size.
*/
    bool WindowManager::getGeometry(Geometry& geometry) const
    {
        if (!impl_ || !impl_->display || !impl_->window) return false;

        XWindowAttributes attrs{};
        if (!XGetWindowAttributes(
                impl_->display, impl_->window, &attrs))
        {
            return false;
        }

        ::Window child { 0 };
        int rootX = 0;
        int rootY = 0;
        if (!XTranslateCoordinates(
                impl_->display, impl_->window, impl_->root, 0, 0,
                &rootX, &rootY, &child))
        {
            return false;
        }

        if (attrs.width <= 0 || attrs.height <= 0) return false;

        geometry.x = rootX;
        geometry.y = rootY;
        geometry.width = attrs.width;
        geometry.height = attrs.height;
        return true;
    }
//!

/*!m
    Set Window Geometry

    Moves and resizes the window, keeping it within the visible screen bounds.
*/
    void WindowManager::setGeometry(const Geometry& geometry)
    {
        if (!impl_ || !impl_->display || !impl_->window) return;

        const int screenWidth = DisplayWidth(impl_->display, impl_->screen);
        const int screenHeight = DisplayHeight(impl_->display, impl_->screen);
        const int width = std::max(1, std::min(geometry.width, screenWidth));
        const int height = std::max(1, std::min(geometry.height, screenHeight));
        const int visible = 50;

        const int x = std::clamp(
            geometry.x, -width + visible, screenWidth - visible);
        const int y = std::clamp(
            geometry.y, 0, screenHeight - visible);

        XMoveResizeWindow(
            impl_->display, impl_->window, x, y, width, height);
        XFlush(impl_->display);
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

        impl_->modeLabel = mode + "    ? - help";
        refresh();
    }
//!

/*!m
    Set Search Label

    Updates the filter prompt shown on the right side of the status bar.
*/
    void WindowManager::setSearch(const std::string& search)
    {
        if (!impl_) return;

        impl_->searchLabel = search;
        refresh();
    }
//!

/*!m
    Set Clipboard Text

    Takes ownership of the X11 CLIPBOARD selection and serves the supplied
    text to requesting applications.
*/
    void WindowManager::setClipboardText(const std::string& text)
    {
        if (!impl_ || !impl_->display || !impl_->window) return;

        impl_->clipboardText = text;

        XSetSelectionOwner(
            impl_->display,
            impl_->clipboardAtom,
            text.empty() ? None : impl_->window,
            CurrentTime);
        XFlush(impl_->display);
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

        const unsigned long background = ThemePixel(
            impl_->display, impl_->screen, theme_.background,
            BlackPixel(impl_->display, impl_->screen));
        const unsigned long foreground = ThemePixel(
            impl_->display, impl_->screen, theme_.text,
            WhitePixel(impl_->display, impl_->screen));
        const unsigned long selection = ThemePixel(
            impl_->display, impl_->screen, theme_.selection,
            WhitePixel(impl_->display, impl_->screen));
        const unsigned long selection_text = ThemePixel(
            impl_->display, impl_->screen, theme_.selection_text,
            BlackPixel(impl_->display, impl_->screen));
        const unsigned long border = ThemePixel(
            impl_->display, impl_->screen, theme_.border,
            WhitePixel(impl_->display, impl_->screen));

        XSetForeground(impl_->display, impl_->gc, background);
        XFillRectangle(impl_->display, impl_->window, impl_->gc, 0, 0, width, height);
        XSetForeground(impl_->display, impl_->gc, foreground);

        const int line_height = impl_->font
            ? impl_->font->ascent + impl_->font->descent + 6
            : 16;

        const int status_height = line_height + 8;
        const int list_bottom = height - status_height - top;

        auto draw_status_bar = [&]()
        {
            const int separator_y = height - status_height;
            XSetForeground(impl_->display, impl_->gc, border);
            XDrawLine(impl_->display, impl_->window, impl_->gc,
                      left, separator_y, width - left, separator_y);

            const int baseline = separator_y + 4
                + (impl_->font ? impl_->font->ascent : line_height - 4);
            XSetForeground(impl_->display, impl_->gc, foreground);
            XDrawString(impl_->display, impl_->window, impl_->gc,
                        left, baseline, impl_->modeLabel.c_str(),
                        static_cast<int>(impl_->modeLabel.size()));

            if (!impl_->searchLabel.empty())
            {
                std::string label = impl_->searchLabel;
                int textWidth = impl_->font
                    ? XTextWidth(impl_->font, label.c_str(),
                                 static_cast<int>(label.size()))
                    : static_cast<int>(label.size()) * 6;
                const int modeWidth = impl_->font
                    ? XTextWidth(impl_->font, impl_->modeLabel.c_str(),
                                 static_cast<int>(impl_->modeLabel.size()))
                    : static_cast<int>(impl_->modeLabel.size()) * 6;
                const int available = width - left * 2 - modeWidth - 16;

                while (!label.empty() && textWidth > available)
                {
                    label.erase(label.begin());
                    textWidth = impl_->font
                        ? XTextWidth(impl_->font, label.c_str(),
                                     static_cast<int>(label.size()))
                        : static_cast<int>(label.size()) * 6;
                }

                XDrawString(impl_->display, impl_->window, impl_->gc,
                            width - left - textWidth, baseline,
                            label.c_str(), static_cast<int>(label.size()));
            }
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
                XSetForeground(impl_->display, impl_->gc, selection);
                const int highlight_top = baseline
                    - (impl_->font ? impl_->font->ascent : line_height - 4) - 3;
                XFillRectangle(impl_->display, impl_->window, impl_->gc,
                               left - 4, highlight_top,
                               width - left * 2 + 8, line_height);
                XSetForeground(impl_->display, impl_->gc, selection_text);
            }
            else
            {
                XSetForeground(impl_->display, impl_->gc, foreground);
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

            if (impl_->xfixesEventBase >= 0
                && ev.type == impl_->xfixesEventBase + XFixesSelectionNotify)
            {
                const auto* notify =
                    reinterpret_cast<XFixesSelectionNotifyEvent*>(&ev);

                if (!impl_->clipboardMonitoring) continue;
                if (notify->window != impl_->window) continue;
                if (notify->selection != impl_->clipboardAtom) continue;
                if (notify->owner == 0 || notify->owner == impl_->window) continue;

                if (notify->owner == impl_->clipboardRead.lastOwner
                    && notify->selection_timestamp
                       == impl_->clipboardRead.lastTimestamp)
                {
                    continue;
                }

                impl_->clipboardRead.lastOwner = notify->owner;
                impl_->clipboardRead.lastTimestamp = notify->selection_timestamp;
                impl_->clipboardRead.buffer.clear();
                impl_->clipboardRead.incr = false;
                impl_->clipboardRead.tooLarge = false;
                impl_->clipboardRead.fallbackTried = false;
                impl_->clipboardRead.target = impl_->utf8Atom;

                XDeleteProperty(
                    impl_->display,
                    impl_->window,
                    impl_->clipboardPropertyAtom);

                const Time time = notify->selection_timestamp
                    ? notify->selection_timestamp
                    : CurrentTime;

                XConvertSelection(
                    impl_->display,
                    impl_->clipboardAtom,
                    impl_->utf8Atom,
                    impl_->clipboardPropertyAtom,
                    impl_->window,
                    time);

                XFlush(impl_->display);
                continue;
            }

            if (ev.type == SelectionRequest)
            {
                HandleSelectionRequest(
                    impl_->display,
                    ev.xselectionrequest,
                    impl_->clipboardAtom,
                    impl_->utf8Atom,
                    impl_->stringAtom,
                    impl_->targetsAtom,
                    impl_->textAtom,
                    impl_->clipboardText);

                continue;
            }

            if (ev.type == SelectionClear)
            {
                if (ev.xselectionclear.window == impl_->window
                    && ev.xselectionclear.selection == impl_->clipboardAtom)
                {
                    impl_->clipboardText.clear();
                }

                continue;
            }

            if (ev.type == SelectionNotify)
            {
                HandleSelectionNotify(
                    impl_->display,
                    impl_->window,
                    ev.xselection,
                    impl_->clipboardAtom,
                    impl_->utf8Atom,
                    impl_->stringAtom,
                    impl_->clipboardPropertyAtom,
                    impl_->incrAtom,
                    impl_->clipboardRead,
                    clipboard_handler_);

                continue;
            }

            if (ev.type == PropertyNotify)
            {
                HandlePropertyNotify(
                    impl_->display,
                    impl_->window,
                    ev.xproperty,
                    impl_->clipboardPropertyAtom,
                    impl_->clipboardRead,
                    clipboard_handler_);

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
