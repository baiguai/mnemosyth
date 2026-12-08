#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "../crypto/secret_box.hpp"

namespace mnemosyth::clips
{
    /*!
        Clip Struct

        ----
    */
    //>>
    struct Clip
    {
        std::array<unsigned char, 16> id { };
        std::string text;
        std::int64_t created_at { 0 };
        bool pinned { false };
    };
    //<<
    //!

    /*!
        Encrypted Clip Store

        ----
    */
    class ClipStore
    {
        public:
            //>>
            explicit ClipStore(std::filesystem::path clips_dir);
            ~ClipStore();

            ClipStore(const ClipStore&) = delete;
            ClipStore& operator=(const ClipStore&) = delete;

            bool Open(std::string& error);
            bool Save(std::string& error);
            bool Add(std::string text, std::string& error);
            bool PinAt(std::size_t clipIndex, std::string& error);
            bool PinSelected(std::string& error);
            bool DeleteAt(std::size_t clipIndex, std::string& error);
            bool DeleteSelected(std::string& error);
            bool DeletePinnedAtDisplayIndex(std::size_t displayIndex, std::string& error);

            const std::vector<Clip>& Items() const { return clips_; }
            std::vector<std::string> DisplayRows() const;
            std::vector<std::string> PinnedDisplayRows() const;
            std::size_t Selected() const { return selected_; }
            std::size_t DisplaySelected() const;
            std::size_t PinnedCount() const;

            void SelectNext();
            void SelectPrevious();
            void SelectFirst();
            void SelectLast();
            void SelectStorage(std::size_t clipIndex);
            //<<

        private:
            //>>
            bool LoadVault(std::string& error);
            std::vector<std::string> BuildDisplayRows(bool pinnedOnly) const;

            std::filesystem::path clips_dir_;
            std::filesystem::path key_path_;
            std::filesystem::path vault_path_;

            mnemosyth::crypto::Key key_ { };
            bool key_loaded_ { false };

            std::vector<Clip> clips_;
            std::size_t selected_ { 0 };
            //<<
    };
    //!
}
