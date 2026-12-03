#include <iostream>

#include "window/window_manager.hpp"

//!_coderoot=/Source Code

/*!
    Main Method

    !_method
*/
int main()
{
    WindowManager window;
    if (!window.create(800, 600, "Mnemosyth"))
    {
        std::cerr << "Cannot open display\n";
        return 1;
    }

    window.show();
    window.run();
    window.destroy();

    return 0;
}
//!
