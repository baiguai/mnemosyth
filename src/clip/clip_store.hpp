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
        Mark Node Struct

        A folder or clip in the bookmark tree. Folders may contain other
        folders or clips; clips carry a snapshot of their text.
    */
    //>>
    struct MarkNode
    {
        enum class Kind
        {
            Folder,
            Clip
        };

        Kind kind { Kind::Clip };
        std::string name;
        std::string text;
        std::vector<MarkNode> children;
    };
    //<<
    //!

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
            explicit ClipStore(std::filesystem::path clips_dir,
                               std::size_t max_clips = 500);
            ~ClipStore();

            ClipStore(const ClipStore&) = delete;
            ClipStore& operator=(const ClipStore&) = delete;

            bool Open(std::string& error);
            bool Save(std::string& error);
            bool Add(std::string text, std::string& error);
            bool UpdateAt(std::size_t clipIndex, std::string text,
                          std::string& error);
            bool PinAt(std::size_t clipIndex, std::string& error);
            bool PinSelected(std::string& error);
            bool DeleteAt(std::size_t clipIndex, std::string& error);
            bool DeleteSelected(std::string& error);
            bool UnpinPinnedAtDisplayIndex(std::size_t displayIndex, std::string& error);
            bool SetMaxClips(std::size_t max_clips, std::string& error);

            bool AddMarkClip(std::size_t clipIndex, std::string& error);
            bool AddMarkFolder(const std::string& name, std::string& error);
            bool EnterMarkFolder(std::size_t childIndex, std::string& error);
            bool EnterMarkPath(const std::vector<std::size_t>& path);
            void ParentMarkFolder();
            bool DeleteMarkAt(std::size_t childIndex, std::string& error);
            bool DeleteMarkPath(const std::vector<std::size_t>& path,
                                std::string& error);
            bool MoveMarkPath(const std::vector<std::size_t>& path,
                              int direction, std::string& error);
            bool MoveMarkOut(const std::vector<std::size_t>& path,
                             std::vector<std::size_t>& newPath,
                             std::string& error);
            bool MoveMarkIn(const std::vector<std::size_t>& path,
                            std::vector<std::size_t>& newPath,
                            std::string& error);
            const std::vector<MarkNode>& MarkChildren() const;
            const MarkNode* MarkNodeAt(const std::vector<std::size_t>& path) const;
            const MarkNode& MarkRoot() const { return mark_root_; }
            const std::vector<std::size_t>& MarkCurrentPath() const
            {
                return mark_path_;
            }
            std::string MarkPath() const;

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
            void TrimToMaxClips();
            std::vector<std::string> BuildDisplayRows(bool pinnedOnly) const;
            MarkNode* CurrentMarkFolder();
            const MarkNode* CurrentMarkFolder() const;

            std::filesystem::path clips_dir_;
            std::filesystem::path key_path_;
            std::filesystem::path vault_path_;

            mnemosyth::crypto::Key key_ { };
            bool key_loaded_ { false };

            std::vector<Clip> clips_;
            std::size_t selected_ { 0 };
            std::size_t max_clips_ { 500 };

            MarkNode mark_root_ { MarkNode::Kind::Folder, "", "", { } };
            std::vector<std::size_t> mark_path_;
            //<<
    };
    //!
}
