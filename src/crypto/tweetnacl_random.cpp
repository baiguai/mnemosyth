#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include <windows.h>
#include <bcrypt.h>

#include <cstddef>
#include <cstdlib>

/*!m
    Random Bytes

    System CSPRNG used by the bundled TweetNaCl fallback when libsodium is not
    available (for example on a MinGW cross-build targeting Windows).
*/
extern "C" void randombytes(unsigned char* data, unsigned long long size)
{
    while (size > 0)
    {
        const ULONG chunk = size > 0xFFFFFFFFull
            ? 0xFFFFFFFFul
            : static_cast<ULONG>(size);

        if (BCryptGenRandom(
                nullptr, data, chunk,
                BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
        {
            std::abort();
        }

        data += chunk;
        size -= chunk;
    }
}
