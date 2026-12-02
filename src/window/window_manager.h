#ifndef WINDOW_MANAGER_H
#define WINDOW_MANAGER_H
#include <iostream>
#include <memory>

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
        //<<
    //!
};
//!

#endif
