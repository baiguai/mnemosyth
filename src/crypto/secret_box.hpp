#pragma once

#include <array>
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace mnemosyth::crypto
{
    /*!
        Secret Box Key

        ----
    */
    //>>
    using Key = std::array<unsigned char, 32>;
    //<<
    //!

    /*!
        Secret Box Operations

        ----
    */
    //>>
    bool Initialize(std::string& error);
    bool LoadOrCreateKey(const std::filesystem::path& path, Key& key, std::string& error);
    bool Encrypt(const Key& key, const std::vector<unsigned char>& plain,
                 std::vector<unsigned char>& sealed, std::string& error);
    bool Decrypt(const Key& key, const std::vector<unsigned char>& sealed,
                 std::vector<unsigned char>& plain, std::string& error);
    void RandomBytes(void* data, std::size_t size);
    void ClearKey(Key& key);

    bool ReadFile(const std::filesystem::path& path,
                  std::vector<unsigned char>& data, std::string& error);
    bool WriteFileAtomic(const std::filesystem::path& path,
                         const std::vector<unsigned char>& data,
                         std::string& error);
    //<<
    //!
}
