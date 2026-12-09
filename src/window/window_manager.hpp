#pragma once

#include <cstddef>
#include <iostream>
#include <memory>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "../config/config.hpp"

/*!
    Window Manager Class
*/
class WindowManager
{
    /*!
        Public Members
    */
    public:
        //>>
        WindowManager();
        ~WindowManager();

        WindowManager(const WindowManager&) = delete;
        WindowManager& operator=(const WindowManager&) = delete;

        using KeyHandler = std::function<void(const std::string&)>;
        using ClipboardHandler = std::function<void(const std::string&)>;

        struct Geometry
        {
            int x { 0 };
            int y { 0 };
            int width { 0 };
            int height { 0 };
        };

        void registerGlobalHotkeys(const std::vector<std::string>& combos);
        void setKeyHandler(KeyHandler handler) { key_handler_ = std::move(handler); }

        /*!m
            Set Clipboard Handler

            ----
        */
        void setClipboardHandler(ClipboardHandler handler)
        {
            clipboard_handler_ = std::move(handler);
        }
        //!

        void stop() { running_ = false; }

        void setClipboardMonitor(bool enabled)
        {
            clipboard_monitor_ = enabled;
        }

        void setTheme(const mnemosyth::config::ThemeColors& colors)
        {
            theme_ = colors;
            refresh();
        }

        void setMode(const std::string& mode);
        void setSearch(const std::string& search);
        void setClipboardText(const std::string& text);
        void setList(std::vector<std::string> rows, std::size_t selected);
        bool getGeometry(Geometry& geometry) const;
        void setGeometry(const Geometry& geometry);
        void refresh();

        bool create (int width = 800, int height = 600, const char* title = "Mnemosyth");
        void show();
        void hide();
        void toggle() { if (visible_) hide(); else show(); }
        void run();
        void destroy();

        bool isVisible() const { return visible_; }
        bool isRunning() const { return running_; }
        //<<
    //!

    /*!
        Private Members
    */
    private:
        //>>
        struct Impl;
        std::unique_ptr<Impl> impl_;
        bool visible_ { false };
        bool running_ { false };
        bool clipboard_monitor_ { true };
        mnemosyth::config::ThemeColors theme_ { };

        KeyHandler key_handler_;
        ClipboardHandler clipboard_handler_;

        void drawList();
        //<<
    //!
};
//!

