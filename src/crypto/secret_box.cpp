#include "secret_box.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <system_error>

#ifndef MNEMOSYTH_HAVE_SODIUM
#define MNEMOSYTH_HAVE_SODIUM 0
#endif

#if MNEMOSYTH_HAVE_SODIUM
#include <sodium.h>
#endif

namespace mnemosyth::crypto
{
    namespace
    {
        /*!m
            Set Owner Only Permissions
        */
        void SetOwnerOnly(const std::filesystem::path& path)
        {
            std::error_code ec;
            std::filesystem::permissions(
                path,
                std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
                std::filesystem::perm_options::replace,
                ec);
        }
        //!
    }

    /*!m
        Initialize Crypto Library
    */
    bool Initialize(std::string& error)
    {
#if MNEMOSYTH_HAVE_SODIUM
        if (sodium_init() < 0)
        {
            error = "libsodium initialization failed";
            return false;
        }

        return true;
#else
        error = "libsodium support was not compiled in";
        return false;
#endif
    }
    //!

    /*!m
        Load Or Create Key
    */
    bool LoadOrCreateKey(const std::filesystem::path& path, Key& key, std::string& error)
    {
        if (std::filesystem::exists(path))
        {
            std::vector<unsigned char> bytes;
            if (!ReadFile(path, bytes, error)) return false;

            if (bytes.size() != key.size())
            {
                error = "invalid encryption key file: " + path.string();
                return false;
            }

            std::copy(bytes.begin(), bytes.end(), key.begin());
            return true;
        }

        RandomBytes(key.data(), key.size());

        std::vector<unsigned char> bytes(key.begin(), key.end());
        if (!WriteFileAtomic(path, bytes, error)) return false;

        return true;
    }
    //!

    /*!m
        Encrypt Plain Text
    */
    bool Encrypt(const Key& key, const std::vector<unsigned char>& plain,
                 std::vector<unsigned char>& sealed, std::string& error)
    {
#if MNEMOSYTH_HAVE_SODIUM
        constexpr std::size_t nonce_size = crypto_secretbox_NONCEBYTES;
        constexpr std::size_t mac_size = crypto_secretbox_MACBYTES;

        sealed.assign(nonce_size + mac_size + plain.size(), 0);
        randombytes_buf(sealed.data(), nonce_size);

        const unsigned char* message = plain.empty() ? nullptr : plain.data();
        if (crypto_secretbox_easy(
                sealed.data() + nonce_size,
                message,
                plain.size(),
                sealed.data(),
                key.data()) != 0)
        {
            error = "encryption failed";
            sealed.clear();
            return false;
        }

        return true;
#else
        (void)key;
        (void)plain;
        sealed.clear();
        error = "libsodium support was not compiled in";
        return false;
#endif
    }
    //!

    /*!m
        Decrypt Sealed Text
    */
    bool Decrypt(const Key& key, const std::vector<unsigned char>& sealed,
                 std::vector<unsigned char>& plain, std::string& error)
    {
#if MNEMOSYTH_HAVE_SODIUM
        constexpr std::size_t nonce_size = crypto_secretbox_NONCEBYTES;
        constexpr std::size_t mac_size = crypto_secretbox_MACBYTES;

        if (sealed.size() < nonce_size + mac_size)
        {
            error = "encrypted data is truncated";
            return false;
        }

        plain.assign(sealed.size() - nonce_size - mac_size, 0);
        unsigned char* message = plain.empty() ? nullptr : plain.data();

        if (crypto_secretbox_open_easy(
                message,
                sealed.data() + nonce_size,
                sealed.size() - nonce_size,
                sealed.data(),
                key.data()) != 0)
        {
            error = "decryption failed: wrong key or corrupted data";
            plain.clear();
            return false;
        }

        return true;
#else
        (void)key;
        (void)sealed;
        plain.clear();
        error = "libsodium support was not compiled in";
        return false;
#endif
    }
    //!

    /*!m
        Generate Random Bytes
    */
    void RandomBytes(void* data, std::size_t size)
    {
#if MNEMOSYTH_HAVE_SODIUM
        randombytes_buf(data, size);
#else
        std::fill_n(static_cast<unsigned char*>(data), size, 0);
#endif
    }
    //!

    /*!m
        Clear Key Material
    */
    void ClearKey(Key& key)
    {
#if MNEMOSYTH_HAVE_SODIUM
        sodium_memzero(key.data(), key.size());
#else
        std::fill(key.begin(), key.end(), 0);
#endif
    }
    //!

    /*!m
        Read Binary File
    */
    bool ReadFile(const std::filesystem::path& path,
                  std::vector<unsigned char>& data, std::string& error)
    {
        std::ifstream input(path, std::ios::binary);
        if (!input.is_open())
        {
            error = "cannot open file: " + path.string();
            return false;
        }

        data.assign(
            std::istreambuf_iterator<char>(input),
            std::istreambuf_iterator<char>());

        if (!input.good() && !input.eof())
        {
            error = "cannot read file: " + path.string();
            return false;
        }

        return true;
    }
    //!

    /*!m
        Write Binary File Atomically
    */
    bool WriteFileAtomic(const std::filesystem::path& path,
                         const std::vector<unsigned char>& data,
                         std::string& error)
    {
        std::error_code ec;
        const auto parent = path.parent_path();
        if (!parent.empty())
        {
            std::filesystem::create_directories(parent, ec);
            if (ec)
            {
                error = "cannot create directory: " + parent.string();
                return false;
            }
        }

        std::filesystem::path temporary = path;
        temporary += ".tmp";

        {
            std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
            if (!output.is_open())
            {
                error = "cannot open temporary file: " + temporary.string();
                return false;
            }

            if (!data.empty())
            {
                output.write(
                    reinterpret_cast<const char*>(data.data()),
                    static_cast<std::streamsize>(data.size()));
            }

            output.flush();
            if (!output)
            {
                error = "cannot write temporary file: " + temporary.string();
                std::filesystem::remove(temporary, ec);
                return false;
            }
        }

        SetOwnerOnly(temporary);

        std::filesystem::rename(temporary, path, ec);
        if (ec)
        {
            std::filesystem::remove(temporary, ec);
            error = "cannot replace file: " + path.string();
            return false;
        }

        SetOwnerOnly(path);
        return true;
    }
    //!
}
