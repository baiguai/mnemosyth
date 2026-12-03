#pragma once

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <limits.h>
#endif


/*!
    Get Path Separator

    !_method

    ----

    For Windows - \ and for Linux - /
*/
std::string PathSep()
{
#ifdef _WIN32
    return "\\";
#else
    return "/";
#endif
}
//!


/*!
    Get Executable Path

    !_method

    ----

    This returns the app's directory, including a trailing \ or /
*/
std::string GetExecutableDirectory()
{
#ifdef _WIN32
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, MAX_PATH);

    // Find the last \ or /
    char* lastSlash = nullptr;
    for (char* p = path; *p != '\0'; ++p)
    {
        if (p == PathSep() || p == '/')
        {
            lastSlash = p;
        }
    }

    if (lastSlash)
    {
        // Add the trailing slash
        *(lastSlash + 1) = '\0';
        return std::string(path) + PathSep();
    }
#else
    char path[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (len == -1) return "";
    path[len] = '\0';

    // Find the last /
    char* lastSlash = nullptr;
    for (char* p = path; *p != '\0'; ++p)
    {
        if (*p == PathSep())
        {
            lastSlash = p;
        }
    }

    if (lastSlash)
    {
        // Add the trailing slash
        *(lastSlash + 1) = '\0';
        return std::string(path) + PathSep();
    }
 #endif

    // We should never hit this
    return "";
}
//!
