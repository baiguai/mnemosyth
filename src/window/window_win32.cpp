#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "window_manager.hpp"
#include "../input/key_combo.hpp"

/*>
    Windows Helpers
*/
namespace
{
    /*!m
        Convert UTF-8 to UTF-16
    */
    std::wstring Utf8ToWide(const std::string& text)
    {
        if (text.empty()) return {};

        const int length = MultiByteToWideChar(
            CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
            nullptr, 0);

        if (length <= 0) return {};

        std::wstring result(static_cast<std::size_t>(length), L'\0');
        MultiByteToWideChar(
            CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
            result.data(), length);
        return result;
    }
    //!

    /*!m
        Convert UTF-16 to UTF-8
    */
    std::string WideToUtf8(const std::wstring& text)
    {
        if (text.empty()) return {};

        const int length = WideCharToMultiByte(
            CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
            nullptr, 0, nullptr, nullptr);

        if (length <= 0) return {};

        std::string result(static_cast<std::size_t>(length), '\0');
        WideCharToMultiByte(
            CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
            result.data(), length, nullptr, nullptr);
        return result;
    }
    //!

    /*!m
        Hex Digit
    */
    int HexDigit(char value)
    {
        if (value >= '0' && value <= '9') return value - '0';
        if (value >= 'a' && value <= 'f') return value - 'a' + 10;
        if (value >= 'A' && value <= 'F') return value - 'A' + 10;
        return -1;
    }
    //!

    /*!m
        Theme Colour

        Resolves a theme colour string such as "#1a1a1a" to a GDI COLORREF.
    */
    COLORREF ColorFromHex(const std::string& value, COLORREF fallback)
    {
        if (value.size() == 7 && value[0] == '#')
        {
            const int red = HexDigit(value[1]);
            const int red2 = HexDigit(value[2]);
            const int green = HexDigit(value[3]);
            const int green2 = HexDigit(value[4]);
            const int blue = HexDigit(value[5]);
            const int blue2 = HexDigit(value[6]);

            if (red >= 0 && red2 >= 0 && green >= 0 && green2 >= 0
                && blue >= 0 && blue2 >= 0)
            {
                return RGB(
                    red * 16 + red2,
                    green * 16 + green2,
                    blue * 16 + blue2);
            }
        }

        return fallback;
    }
    //!

    /*!m
        Virtual Key From Name

        Maps a binding key token to a Win32 virtual-key code.
    */
    UINT VirtualKeyFromName(const std::string& key)
    {
        if (key == "Esc") return VK_ESCAPE;
        if (key == "Return") return VK_RETURN;
        if (key == "KP_Enter") return VK_RETURN;
        if (key == "BackSpace") return VK_BACK;
        if (key == "Delete") return VK_DELETE;
        if (key == "Left") return VK_LEFT;
        if (key == "Right") return VK_RIGHT;
        if (key == "Up") return VK_UP;
        if (key == "Down") return VK_DOWN;
        if (key == "Home") return VK_HOME;
        if (key == "End") return VK_END;
        if (key == "Page_Up" || key == "Prior") return VK_PRIOR;
        if (key == "Page_Down" || key == "Next") return VK_NEXT;
        if (key == "Tab") return VK_TAB;
        if (key == "Space") return VK_SPACE;

        if (key.size() == 1)
        {
            const unsigned char ch =
                static_cast<unsigned char>(key[0]);

            if (ch >= 'a' && ch <= 'z')
            {
                return static_cast<UINT>(std::toupper(ch));
            }
            if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9'))
            {
                return static_cast<UINT>(ch);
            }
        }

        return 0;
    }
    //!
}
//!

/*!
    WindowManager Impl Struct
*/
//>>
struct WindowManager::Impl
{
    WindowManager* owner { nullptr };
    HWND hwnd { nullptr };
    HFONT font { nullptr };

    HBRUSH backgroundBrush { nullptr };
    COLORREF backgroundBrushColor { CLR_INVALID };

    //| Clipboard Monitoring
    //>>
    bool clipboardMonitoring { false };
    std::string clipboardText;
    DWORD lastClipboardSequence { 0 };
    //<<

    std::vector<std::string> listRows;
    std::size_t listSelected { 0 };
    int listOffset { 0 };
    std::string modeLabel { "NORMAL" };
    std::string searchLabel;

    struct HotkeyGrab
    {
        int id { 0 };
        std::string token;
    };
    std::vector<HotkeyGrab> hotkeyGrabs;

    static LRESULT CALLBACK StaticWndProc(
        HWND window, UINT message, WPARAM wparam, LPARAM lparam)
    {
        auto* impl = reinterpret_cast<Impl*>(
            GetWindowLongPtrW(window, GWLP_USERDATA));

        if (impl)
        {
            return impl->HandleMessage(window, message, wparam, lparam);
        }

        return DefWindowProcW(window, message, wparam, lparam);
    }

    LRESULT HandleMessage(HWND window, UINT message,
                          WPARAM wparam, LPARAM lparam);

    void draw(HDC device);
    void updateBackgroundBrush();
    void handleClipboardUpdate();
    void handleKeyDown(WPARAM key);
    void handleChar(WPARAM character);
    void emitKey(const std::string& token);
    void emitClipboard(const std::string& text);
};
//<<
//!

/*!m
    Emit Key

    Forwards a key token to the application key handler.
*/
//>>
void WindowManager::Impl::emitKey(const std::string& token)
{
    if (owner && owner->key_handler_)
    {
        owner->key_handler_(token);
    }
}
//<<
//!

/*!m
    Emit Clipboard

    Forwards new clipboard text to the application clipboard handler.
*/
//>>
void WindowManager::Impl::emitClipboard(const std::string& text)
{
    if (owner && owner->clipboard_handler_)
    {
        owner->clipboard_handler_(text);
    }
}
//<<
//!

/*!m
    Update Background Brush
*/
//>>
void WindowManager::Impl::updateBackgroundBrush()
{
    const COLORREF color = ColorFromHex(
        owner ? owner->theme_.background : std::string("#000000"),
        RGB(0, 0, 0));

    if (!backgroundBrush || backgroundBrushColor != color)
    {
        if (backgroundBrush)
        {
            DeleteObject(backgroundBrush);
        }

        backgroundBrush = CreateSolidBrush(color);
        backgroundBrushColor = color;
    }
}
//<<
//!

/*!m
    Handle Key Down

    Maps non-printing keys (and Ctrl combinations) to the same tokens used by
    the X11 backend. Printable characters are handled through WM_CHAR.
*/
//>>
void WindowManager::Impl::handleKeyDown(WPARAM key)
{
    const bool control = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    std::string token;

    switch (key)
    {
        case VK_ESCAPE: token = "Esc"; break;
        case VK_RETURN: token = "Return"; break;
        case VK_BACK: token = "BackSpace"; break;
        case VK_DELETE: token = "Delete"; break;
        case VK_LEFT: token = "Left"; break;
        case VK_RIGHT: token = "Right"; break;
        case VK_UP: token = "Up"; break;
        case VK_DOWN: token = "Down"; break;
        case VK_HOME: token = "Home"; break;
        case VK_END: token = "End"; break;
        case VK_PRIOR: token = "Page_Up"; break;
        case VK_NEXT: token = "Page_Down"; break;
        case VK_TAB: token = "Tab"; break;
        default: break;
    }

    if (!token.empty())
    {
        if (control)
        {
            token = "Ctrl+" + token;
        }

        emitKey(token);
        return;
    }

    if (control && key >= 'A' && key <= 'Z')
    {
        token = "Ctrl+";
        token += static_cast<char>('a' + (key - 'A'));
        emitKey(token);
    }
    else if (control && key >= '0' && key <= '9')
    {
        token = "Ctrl+";
        token += static_cast<char>(key);
        emitKey(token);
    }
}
//<<
//!

/*!m
    Handle Character

    Forwards printable characters produced by WM_CHAR.
*/
//>>
void WindowManager::Impl::handleChar(WPARAM character)
{
    if (GetKeyState(VK_CONTROL) & 0x8000) return;
    if (character < 0x20 || character > 0x7e) return;

    emitKey(std::string(1, static_cast<char>(character)));
}
//<<
//!

/*!m
    Handle Clipboard Update
*/
//>>
void WindowManager::Impl::handleClipboardUpdate()
{
    if (!clipboardMonitoring || !hwnd)
    {
        return;
    }

    if (GetClipboardOwner() == hwnd)
    {
        return;
    }

    const DWORD sequence = GetClipboardSequenceNumber();
    if (sequence != 0 && sequence == lastClipboardSequence)
    {
        return;
    }
    lastClipboardSequence = sequence;

    std::string text;

    if (OpenClipboard(hwnd))
    {
        HANDLE handle = GetClipboardData(CF_UNICODETEXT);

        if (handle)
        {
            const wchar_t* value = static_cast<const wchar_t*>(
                GlobalLock(handle));

            if (value)
            {
                text = WideToUtf8(std::wstring(value));
                GlobalUnlock(handle);
            }
        }
        else
        {
            handle = GetClipboardData(CF_TEXT);

            if (handle)
            {
                const char* value = static_cast<const char*>(
                    GlobalLock(handle));

                if (value)
                {
                    const int wideLength = MultiByteToWideChar(
                        CP_ACP, 0, value, -1, nullptr, 0);

                    if (wideLength > 0)
                    {
                        std::wstring wide(
                            static_cast<std::size_t>(wideLength), L'\0');
                        MultiByteToWideChar(
                            CP_ACP, 0, value, -1,
                            wide.data(), wideLength);
                        wide.resize(
                            static_cast<std::size_t>(wideLength - 1));
                        text = WideToUtf8(wide);
                    }

                    GlobalUnlock(handle);
                }
            }
        }

        CloseClipboard();
    }

    if (text.empty())
    {
        return;
    }

    emitClipboard(text);
}
//<<
//!

/*!m
    Draw Window Contents

    Renders the clip list and the bottom mode status bar with GDI, matching the
    X11 backend's layout, spacing, and theme colours.
*/
//>>
void WindowManager::Impl::draw(HDC target)
{
    if (!target || !hwnd || !owner) return;

    RECT client{};
    if (!GetClientRect(hwnd, &client)) return;

    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) return;

    updateBackgroundBrush();

    HDC memory = CreateCompatibleDC(target);
    HBITMAP bitmap = memory
        ? CreateCompatibleBitmap(target, width, height)
        : nullptr;
    const bool buffered = memory && bitmap;
    HDC device = buffered ? memory : target;

    HGDIOBJ oldBitmap = nullptr;
    if (buffered)
    {
        oldBitmap = SelectObject(memory, bitmap);
    }

    FillRect(device, &client, backgroundBrush);

    HGDIOBJ oldFont = SelectObject(
        device, font ? static_cast<HGDIOBJ>(font) : GetStockObject(SYSTEM_FIXED_FONT));

    SetBkMode(device, TRANSPARENT);

    TEXTMETRICW metrics{};
    GetTextMetricsW(device, &metrics);

    const int ascent = metrics.tmAscent;
    const int lineHeight = metrics.tmAscent + metrics.tmDescent + 6;

    const int left = 12;
    const int top = 12;

    const COLORREF foreground = ColorFromHex(
        owner->theme_.text, RGB(255, 255, 255));
    const COLORREF selection = ColorFromHex(
        owner->theme_.selection, RGB(255, 255, 255));
    const COLORREF selectionText = ColorFromHex(
        owner->theme_.selection_text, RGB(0, 0, 0));
    const COLORREF border = ColorFromHex(
        owner->theme_.border, RGB(255, 255, 255));

    auto measure = [device](const std::wstring& value) -> int
    {
        if (value.empty()) return 0;

        SIZE size{};
        GetTextExtentPoint32W(
            device, value.c_str(), static_cast<int>(value.size()), &size);
        return size.cx;
    };

    auto draw_text = [device](
        int x, int y, const std::wstring& value)
    {
        if (value.empty()) return;

        TextOutW(device, x, y, value.c_str(),
                 static_cast<int>(value.size()));
    };

    const int statusHeight = lineHeight + 8;
    const int listBottom = height - statusHeight - top;

    auto draw_status_bar = [&]()
    {
        const int separatorY = height - statusHeight;

        HPEN pen = CreatePen(PS_SOLID, 1, border);
        HGDIOBJ oldPen = SelectObject(device, pen);
        MoveToEx(device, left, separatorY, nullptr);
        LineTo(device, width - left, separatorY);
        SelectObject(device, oldPen);
        DeleteObject(pen);

        const int textY = separatorY + 4;
        SetTextColor(device, foreground);
        draw_text(left, textY, Utf8ToWide(modeLabel));

        if (!searchLabel.empty())
        {
            std::wstring label = Utf8ToWide(searchLabel);
            int textWidth = measure(label);
            const int modeWidth = measure(Utf8ToWide(modeLabel));
            const int available = width - left * 2 - modeWidth - 16;

            while (!label.empty() && textWidth > available)
            {
                label.erase(label.begin());
                textWidth = measure(label);
            }

            draw_text(width - left - textWidth, textY, label);
        }
    };

    if (listRows.empty())
    {
        SetTextColor(device, foreground);
        draw_text(left, top + lineHeight - ascent,
                  L"No clips saved.");
        draw_status_bar();
    }
    else
    {
        const int visibleRows = std::max(
            1, (listBottom - top) / lineHeight);

        if (static_cast<int>(listSelected) < listOffset)
        {
            listOffset = static_cast<int>(listSelected);
        }
        else if (static_cast<int>(listSelected)
                 >= listOffset + visibleRows)
        {
            listOffset = static_cast<int>(listSelected)
                       - visibleRows + 1;
        }

        const int maxOffset = std::max(
            0, static_cast<int>(listRows.size()) - visibleRows);
        listOffset = std::clamp(listOffset, 0, maxOffset);

        const int maxTextWidth = std::max(1, width - left * 2);

        for (int row = 0; row < visibleRows; ++row)
        {
            const int index = listOffset + row;
            if (index >= static_cast<int>(listRows.size())) break;

            const std::wstring original = Utf8ToWide(
                listRows[static_cast<std::size_t>(index)]);
            std::wstring text = original;

            while (!text.empty() && measure(text) > maxTextWidth)
            {
                text.pop_back();
            }

            if (text.size() < original.size())
            {
                if (text.size() >= 3)
                {
                    text.resize(text.size() - 3);
                    text += L"...";
                }
                else
                {
                    text += L".";
                }
            }

            const int textY = top + row * lineHeight;

            if (index == static_cast<int>(listSelected))
            {
                RECT highlight{
                    left - 4,
                    textY - 3,
                    left - 4 + (width - left * 2 + 8),
                    textY - 3 + lineHeight
                };

                HBRUSH brush = CreateSolidBrush(selection);
                FillRect(device, &highlight, brush);
                DeleteObject(brush);

                SetTextColor(device, selectionText);
            }
            else
            {
                SetTextColor(device, foreground);
            }

            draw_text(left, textY, text);
        }

        draw_status_bar();
    }

    SelectObject(device, oldFont);

    if (buffered)
    {
        BitBlt(target, 0, 0, width, height, memory, 0, 0, SRCCOPY);
        SelectObject(memory, oldBitmap);
    }

    if (bitmap) DeleteObject(bitmap);
    if (memory) DeleteDC(memory);
}
//<<
//!

/*!m
    Handle Message
*/
//>>
LRESULT WindowManager::Impl::HandleMessage(
    HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message)
    {
        case WM_ERASEBKGND:
        {
            HDC device = reinterpret_cast<HDC>(wparam);
            updateBackgroundBrush();

            RECT client{};
            GetClientRect(window, &client);
            FillRect(device, &client, backgroundBrush);
            return 1;
        }

        case WM_PAINT:
        {
            PAINTSTRUCT paint{};
            HDC device = BeginPaint(window, &paint);
            draw(device);
            EndPaint(window, &paint);
            return 0;
        }

        case WM_SIZE:
            InvalidateRect(window, nullptr, FALSE);
            return 0;

        case WM_CLIPBOARDUPDATE:
            handleClipboardUpdate();
            return 0;

        case WM_HOTKEY:
        {
            const int id = static_cast<int>(wparam);

            for (const auto& grab : hotkeyGrabs)
            {
                if (grab.id == id)
                {
                    emitKey(grab.token);
                    break;
                }
            }

            return 0;
        }

        case WM_KEYDOWN:
            handleKeyDown(wparam);
            return 0;

        case WM_CHAR:
            handleChar(wparam);
            return 0;

        case WM_CLOSE:
            if (owner) owner->stop();
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(window, message, wparam, lparam);
    }
}
//<<
//!

/*!c
    Constructor
*/
//>>
WindowManager::WindowManager()
    : impl_(std::make_unique<Impl>())
{
    impl_->owner = this;
}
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
//>>
void WindowManager::destroy()
{
    if (!impl_) return;

    if (impl_->hwnd)
    {
        for (const auto& grab : impl_->hotkeyGrabs)
        {
            UnregisterHotKey(impl_->hwnd, grab.id);
        }
        impl_->hotkeyGrabs.clear();

        if (impl_->clipboardMonitoring)
        {
            RemoveClipboardFormatListener(impl_->hwnd);
        }
        impl_->clipboardMonitoring = false;

        SetWindowLongPtrW(impl_->hwnd, GWLP_USERDATA, 0);
        DestroyWindow(impl_->hwnd);
        impl_->hwnd = nullptr;
    }

    if (impl_->font)
    {
        DeleteObject(impl_->font);
        impl_->font = nullptr;
    }

    if (impl_->backgroundBrush)
    {
        DeleteObject(impl_->backgroundBrush);
        impl_->backgroundBrush = nullptr;
    }
    impl_->backgroundBrushColor = CLR_INVALID;

    impl_->listRows.clear();
    impl_->listSelected = 0;
    impl_->listOffset = 0;
    impl_->clipboardText.clear();
    impl_->lastClipboardSequence = 0;

    visible_ = false;
    running_ = false;
}
//<<
//!

/*!m
    Create Method
*/
//>>
bool WindowManager::create(int width, int height, const char* title)
{
    impl_->owner = this;

    SetProcessDPIAware();

    HINSTANCE instance = GetModuleHandleW(nullptr);
    const wchar_t* className = L"MnemosythWindow";

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = &Impl::StaticWndProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    windowClass.hIconSm = LoadIconW(nullptr, IDI_APPLICATION);
    windowClass.hbrBackground = nullptr;
    windowClass.lpszClassName = className;
    windowClass.style = CS_HREDRAW | CS_VREDRAW;

    RegisterClassExW(&windowClass);

    const DWORD style = WS_OVERLAPPEDWINDOW;
    RECT rect{ 0, 0, width, height };
    AdjustWindowRectEx(&rect, style, FALSE, 0);

    const int windowWidth = rect.right - rect.left;
    const int windowHeight = rect.bottom - rect.top;
    const int screenWidth = GetSystemMetrics(SM_CXSCREEN);
    const int screenHeight = GetSystemMetrics(SM_CYSCREEN);
    const int x = (screenWidth - windowWidth) / 2;
    const int y = (screenHeight - windowHeight) / 2;

    const std::wstring wideTitle = Utf8ToWide(
        title ? title : "Mnemosyth");

    HWND window = CreateWindowExW(
        0, className, wideTitle.c_str(), style,
        x, y, windowWidth, windowHeight,
        nullptr, nullptr, instance, nullptr);

    if (!window) return false;

    impl_->hwnd = window;
    SetWindowLongPtrW(
        window, GWLP_USERDATA,
        reinterpret_cast<LONG_PTR>(impl_.get()));

    impl_->font = CreateFontW(
        -16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");

    if (!impl_->font)
    {
        impl_->font = static_cast<HFONT>(
            GetStockObject(SYSTEM_FIXED_FONT));
    }

    impl_->clipboardMonitoring = clipboard_monitor_;

    if (clipboard_monitor_)
    {
        if (!AddClipboardFormatListener(window))
        {
            impl_->clipboardMonitoring = false;
            std::fprintf(stderr,
                "Warning: could not enable clipboard monitoring\n");
        }
    }

    return true;
}
//<<
//!

/*!m
    Register Global Hotkeys
*/
//>>
void WindowManager::registerGlobalHotkeys(
    const std::vector<std::string>& combos)
{
    if (!impl_ || !impl_->hwnd) return;

    for (const auto& grab : impl_->hotkeyGrabs)
    {
        UnregisterHotKey(impl_->hwnd, grab.id);
    }
    impl_->hotkeyGrabs.clear();

    int nextId = 1;

    for (const auto& text : combos)
    {
        const auto combo = mnemosyth::input::ParseKeyCombo(text);
        if (!combo) continue;

        UINT modifiers = 0;
        if (combo->modifiers & mnemosyth::input::ModCtrl)
        {
            modifiers |= MOD_CONTROL;
        }
        if (combo->modifiers & mnemosyth::input::ModAlt)
        {
            modifiers |= MOD_ALT;
        }
        if (combo->modifiers & mnemosyth::input::ModShift)
        {
            modifiers |= MOD_SHIFT;
        }
        if (combo->modifiers & mnemosyth::input::ModSuper)
        {
            modifiers |= MOD_WIN;
        }

        const UINT key = VirtualKeyFromName(combo->key);
        if (key == 0) continue;

        const int id = nextId++;
        const std::string token =
            mnemosyth::input::KeyComboToString(*combo);

        if (RegisterHotKey(impl_->hwnd, id, modifiers, key))
        {
            impl_->hotkeyGrabs.push_back({ id, token });
        }
        else
        {
            std::fprintf(stderr,
                "Warning: could not register global hotkey %s\n",
                text.c_str());
        }
    }
}
//<<
//!

/*!m
    Set List Content
*/
//>>
void WindowManager::setList(
    std::vector<std::string> rows, std::size_t selected)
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
        impl_->listSelected = std::min(
            selected, impl_->listRows.size() - 1);
    }

    refresh();
}
//<<
//!

/*!m
    Get Window Geometry

    Returns the window's current screen-relative client position and size.
*/
//>>
bool WindowManager::getGeometry(Geometry& geometry) const
{
    if (!impl_ || !impl_->hwnd) return false;

    RECT client{};
    if (!GetClientRect(impl_->hwnd, &client)) return false;

    POINT origin{ 0, 0 };
    if (!ClientToScreen(impl_->hwnd, &origin)) return false;

    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) return false;

    geometry.x = origin.x;
    geometry.y = origin.y;
    geometry.width = width;
    geometry.height = height;
    return true;
}
//<<
//!

/*!m
    Set Window Geometry

    Moves and resizes the window, keeping it within the visible screen bounds.
*/
//>>
void WindowManager::setGeometry(const Geometry& geometry)
{
    if (!impl_ || !impl_->hwnd) return;

    const int screenWidth = GetSystemMetrics(SM_CXSCREEN);
    const int screenHeight = GetSystemMetrics(SM_CYSCREEN);
    const int width = std::max(1, std::min(geometry.width, screenWidth));
    const int height = std::max(1, std::min(geometry.height, screenHeight));
    const int visible = 50;

    const int x = std::clamp(
        geometry.x, -width + visible, screenWidth - visible);
    const int y = std::clamp(
        geometry.y, 0, screenHeight - visible);

    RECT rect{ 0, 0, width, height };
    const DWORD style = static_cast<DWORD>(
        GetWindowLongPtrW(impl_->hwnd, GWL_STYLE));
    const DWORD exStyle = static_cast<DWORD>(
        GetWindowLongPtrW(impl_->hwnd, GWL_EXSTYLE));
    AdjustWindowRectEx(&rect, style, FALSE, exStyle);

    MoveWindow(
        impl_->hwnd,
        x + rect.left,
        y + rect.top,
        rect.right - rect.left,
        rect.bottom - rect.top,
        TRUE);
}
//<<
//!

/*!m
    Refresh Window
*/
//>>
void WindowManager::refresh()
{
    if (!impl_ || !impl_->hwnd) return;

    if (visible_)
    {
        InvalidateRect(impl_->hwnd, nullptr, FALSE);
        UpdateWindow(impl_->hwnd);
    }
}
//<<
//!

/*!m
    Set Mode

    Updates the mode label shown in the bottom status bar.
*/
//>>
void WindowManager::setMode(const std::string& mode)
{
    if (!impl_) return;

    impl_->modeLabel = mode + "    ? - help";
    refresh();
}
//<<
//!

/*!m
    Set Search Label

    Updates the filter prompt shown on the right side of the status bar.
*/
//>>
void WindowManager::setSearch(const std::string& search)
{
    if (!impl_) return;

    impl_->searchLabel = search;
    refresh();
}
//<<
//!

/*!m
    Set Clipboard Text

    Places the supplied text on the Windows clipboard.
*/
//>>
void WindowManager::setClipboardText(const std::string& text)
{
    if (!impl_ || !impl_->hwnd) return;

    impl_->clipboardText = text;

    if (!OpenClipboard(impl_->hwnd)) return;

    EmptyClipboard();

    if (!text.empty())
    {
        const std::wstring wide = Utf8ToWide(text);
        const std::size_t bytes =
            (wide.size() + 1) * sizeof(wchar_t);

        HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);

        if (memory)
        {
            void* destination = GlobalLock(memory);

            if (destination)
            {
                std::memcpy(destination, wide.c_str(), bytes);
                GlobalUnlock(memory);

                if (!SetClipboardData(CF_UNICODETEXT, memory))
                {
                    GlobalFree(memory);
                }
            }
            else
            {
                GlobalFree(memory);
            }
        }
    }

    CloseClipboard();
}
//<<
//!

/*!m
    Draw Clip List
*/
//>>
void WindowManager::drawList()
{
    if (!impl_ || !impl_->hwnd) return;

    HDC device = GetDC(impl_->hwnd);
    if (device)
    {
        impl_->draw(device);
        ReleaseDC(impl_->hwnd, device);
    }
}
//<<
//!

/*!m
    Show Method
*/
//>>
void WindowManager::show()
{
    if (!impl_ || !impl_->hwnd || visible_) return;

    visible_ = true;
    ShowWindow(impl_->hwnd, SW_SHOW);
    SetForegroundWindow(impl_->hwnd);
    SetFocus(impl_->hwnd);

    InvalidateRect(impl_->hwnd, nullptr, FALSE);
    UpdateWindow(impl_->hwnd);
}
//<<
//!

/*!m
    WindowManager Hide Method
*/
//>>
void WindowManager::hide()
{
    if (!impl_ || !impl_->hwnd || !visible_) return;

    visible_ = false;
    ShowWindow(impl_->hwnd, SW_HIDE);
}
//<<
//!

/*!m
    WindowManager Run Method
*/
//>>
void WindowManager::run()
{
    if (!impl_ || !impl_->hwnd) return;

    running_ = true;

    MSG message{};

    while (running_)
    {
        const BOOL result = GetMessageW(&message, nullptr, 0, 0);
        if (result <= 0) break;

        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    running_ = false;
}
//<<
//!
