#include "clip_store.hpp"

#include <algorithm>
#include <ctime>
#include <string_view>
#include <system_error>
#include <utility>

namespace mnemosyth::clips
{
    namespace
    {
        constexpr std::string_view VaultMagic = "MNEMOSYTH_VAULT";
        constexpr std::string_view ClipsMagic = "MNEMOSYTH_CLIPS";
        constexpr std::uint32_t FormatVersion = 2;
        constexpr std::size_t PreviewLimit = 200;

        /*!m
            Append Unsigned Integer
        */
        void AppendU32(std::vector<unsigned char>& data, std::uint32_t value)
        {
            for (int shift = 0; shift < 32; shift += 8)
            {
                data.push_back(static_cast<unsigned char>((value >> shift) & 0xff));
            }
        }
        //!

        /*!m
            Append Unsigned Long Integer
        */
        void AppendU64(std::vector<unsigned char>& data, std::uint64_t value)
        {
            for (int shift = 0; shift < 64; shift += 8)
            {
                data.push_back(static_cast<unsigned char>((value >> shift) & 0xff));
            }
        }
        //!

        /*!m
            Append Magic Marker
        */
        void AppendMagic(std::vector<unsigned char>& data, std::string_view magic)
        {
            data.insert(data.end(), magic.begin(), magic.end());
        }
        //!

        /*!m
            Read Unsigned Integer
        */
        bool ReadU32(const std::vector<unsigned char>& data, std::size_t& position,
                     std::uint32_t& value)
        {
            if (position + 4 > data.size()) return false;

            value = 0;
            for (int shift = 0; shift < 32; shift += 8)
            {
                value |= static_cast<std::uint32_t>(data[position++]) << shift;
            }

            return true;
        }
        //!

        /*!m
            Read Unsigned Long Integer
        */
        bool ReadU64(const std::vector<unsigned char>& data, std::size_t& position,
                     std::uint64_t& value)
        {
            if (position + 8 > data.size()) return false;

            value = 0;
            for (int shift = 0; shift < 64; shift += 8)
            {
                value |= static_cast<std::uint64_t>(data[position++]) << shift;
            }

            return true;
        }
        //!

        /*!m
            Read Magic Marker
        */
        bool ReadMagic(const std::vector<unsigned char>& data, std::size_t& position,
                       std::string_view magic)
        {
            if (position + magic.size() > data.size()) return false;

            if (!std::equal(magic.begin(), magic.end(), data.begin() + position))
            {
                return false;
            }

            position += magic.size();
            return true;
        }
        //!

        /*!m
            Read Text Bytes
        */
        bool ReadText(const std::vector<unsigned char>& data, std::size_t& position,
                      std::uint32_t length, std::string& text)
        {
            if (position + length > data.size()) return false;

            if (length == 0)
            {
                text.clear();
                return true;
            }

            text.assign(
                reinterpret_cast<const char*>(data.data() + position),
                length);
            position += length;
            return true;
        }
        //!

        /*!m
            Append Mark Node
        */
        void AppendMarkNode(std::vector<unsigned char>& data,
                            const MarkNode& node)
        {
            const bool folder = node.kind == MarkNode::Kind::Folder;
            AppendU32(data, folder ? 0 : 1);

            const std::string& value = folder ? node.name : node.text;
            AppendU32(data, static_cast<std::uint32_t>(value.size()));
            data.insert(data.end(), value.begin(), value.end());

            if (!folder) return;

            AppendU32(data, static_cast<std::uint32_t>(node.children.size()));
            for (const auto& child : node.children)
            {
                AppendMarkNode(data, child);
            }
        }
        //!

        /*!m
            Read Mark Node
        */
        bool ReadMarkNode(const std::vector<unsigned char>& data,
                          std::size_t& position, MarkNode& node,
                          unsigned depth, std::uint32_t& budget,
                          std::string& error)
        {
            if (depth > 128)
            {
                error = "mark tree is too deep";
                return false;
            }

            if (budget == 0)
            {
                error = "invalid mark count";
                return false;
            }

            --budget;

            std::uint32_t kind = 0;
            if (!ReadU32(data, position, kind) || kind > 1)
            {
                error = "invalid mark node";
                return false;
            }

            node = MarkNode { };
            node.kind = kind == 0
                ? MarkNode::Kind::Folder
                : MarkNode::Kind::Clip;

            std::uint32_t length = 0;
            std::string value;
            if (!ReadU32(data, position, length)
                || !ReadText(data, position, length, value))
            {
                error = "truncated mark text";
                return false;
            }

            if (node.kind == MarkNode::Kind::Folder)
            {
                node.name = std::move(value);

                std::uint32_t count = 0;
                if (!ReadU32(data, position, count) || count > budget)
                {
                    error = "invalid mark child count";
                    return false;
                }

                node.children.reserve(count);
                for (std::uint32_t i = 0; i < count; ++i)
                {
                    MarkNode child;
                    if (!ReadMarkNode(data, position, child, depth + 1,
                                      budget, error))
                    {
                        return false;
                    }

                    node.children.push_back(std::move(child));
                }
            }
            else
            {
                node.text = std::move(value);
            }

            return true;
        }
        //!
    }

    /*!c
        Clip Store Constructor
    */
    ClipStore::ClipStore(std::filesystem::path clips_dir, std::size_t max_clips)
        : clips_dir_(std::move(clips_dir))
        , max_clips_(max_clips == 0 ? 500 : max_clips)
    {}
    //!

    /*!m
        Clip Store Destructor
    */
    ClipStore::~ClipStore()
    {
        mnemosyth::crypto::ClearKey(key_);
    }
    //!

    /*!m
        Open Encrypted Clip Store
    */
    bool ClipStore::Open(std::string& error)
    {
        clips_.clear();
        selected_ = 0;
        mark_root_ = MarkNode { MarkNode::Kind::Folder, "", "", { } };
        mark_path_.clear();

        std::error_code ec;
        std::filesystem::create_directories(clips_dir_, ec);
        if (ec)
        {
            error = "cannot create clips directory: " + clips_dir_.string();
            return false;
        }

        std::filesystem::permissions(
            clips_dir_,
            std::filesystem::perms::owner_all,
            std::filesystem::perm_options::replace,
            ec);

        key_path_ = clips_dir_ / ".key";
        vault_path_ = clips_dir_ / "vault.bin";

        const bool key_exists = std::filesystem::exists(key_path_);
        const bool vault_exists = std::filesystem::exists(vault_path_);

        if (!key_exists && vault_exists)
        {
            error = "encrypted vault exists but its key is missing: " + key_path_.string();
            return false;
        }

        if (!mnemosyth::crypto::Initialize(error)) return false;
        if (!mnemosyth::crypto::LoadOrCreateKey(key_path_, key_, error)) return false;

        key_loaded_ = true;

        if (!vault_exists) return Save(error);

        if (!LoadVault(error)) return false;

        const std::size_t previousSize = clips_.size();
        TrimToMaxClips();

        return clips_.size() == previousSize || Save(error);
    }
    //!

    /*!m
        Load Encrypted Vault
    */
    bool ClipStore::LoadVault(std::string& error)
    {
        std::vector<unsigned char> file;
        if (!mnemosyth::crypto::ReadFile(vault_path_, file, error)) return false;

        std::size_t position = 0;
        if (!ReadMagic(file, position, VaultMagic))
        {
            error = "invalid vault file: " + vault_path_.string();
            return false;
        }

        std::uint32_t version = 0;
        if (!ReadU32(file, position, version)
            || version < 1 || version > FormatVersion)
        {
            error = "unsupported vault version";
            return false;
        }

        std::vector<unsigned char> sealed(file.begin() + position, file.end());
        std::vector<unsigned char> plain;
        if (!mnemosyth::crypto::Decrypt(key_, sealed, plain, error)) return false;

        position = 0;
        if (!ReadMagic(plain, position, ClipsMagic))
        {
            error = "invalid decrypted clip data";
            return false;
        }

        if (!ReadU32(plain, position, version)
            || version < 1 || version > FormatVersion)
        {
            error = "unsupported clip data version";
            return false;
        }

        std::uint32_t count = 0;
        if (!ReadU32(plain, position, count) || count > 1000000)
        {
            error = "invalid clip count";
            return false;
        }

        std::vector<Clip> loaded;
        loaded.reserve(count);

        for (std::uint32_t i = 0; i < count; ++i)
        {
            Clip clip;

            if (position + clip.id.size() > plain.size())
            {
                error = "truncated clip identifier";
                return false;
            }

            std::copy_n(plain.begin() + position, clip.id.size(), clip.id.begin());
            position += clip.id.size();

            if (position >= plain.size())
            {
                error = "truncated clip flags";
                return false;
            }

            clip.pinned = (plain[position++] & 0x01) != 0;

            std::uint64_t created = 0;
            if (!ReadU64(plain, position, created))
            {
                error = "truncated clip timestamp";
                return false;
            }
            clip.created_at = static_cast<std::int64_t>(created);

            std::uint32_t length = 0;
            if (!ReadU32(plain, position, length))
            {
                error = "truncated clip length";
                return false;
            }

            if (!ReadText(plain, position, length, clip.text))
            {
                error = "truncated clip text";
                return false;
            }

            loaded.push_back(std::move(clip));
        }

        MarkNode root { MarkNode::Kind::Folder, "", "", { } };
        if (version >= 2)
        {
            std::uint32_t budget = 1000000;
            if (!ReadMarkNode(plain, position, root, 0, budget, error))
            {
                return false;
            }

            if (root.kind != MarkNode::Kind::Folder)
            {
                error = "invalid mark root";
                return false;
            }
        }

        clips_ = std::move(loaded);
        selected_ = clips_.empty() ? 0 : clips_.size() - 1;
        mark_root_ = std::move(root);
        mark_path_.clear();
        return true;
    }
    //!

    /*!m
        Save Encrypted Vault
    */
    bool ClipStore::Save(std::string& error)
    {
        if (!key_loaded_)
        {
            error = "clip store is not open";
            return false;
        }

        std::vector<unsigned char> plain;
        AppendMagic(plain, ClipsMagic);
        AppendU32(plain, FormatVersion);
        AppendU32(plain, static_cast<std::uint32_t>(clips_.size()));

        for (const auto& clip : clips_)
        {
            plain.insert(plain.end(), clip.id.begin(), clip.id.end());
            plain.push_back(clip.pinned ? 0x01 : 0x00);
            AppendU64(plain, static_cast<std::uint64_t>(clip.created_at));
            AppendU32(plain, static_cast<std::uint32_t>(clip.text.size()));
            plain.insert(plain.end(), clip.text.begin(), clip.text.end());
        }

        AppendMarkNode(plain, mark_root_);

        std::vector<unsigned char> sealed;
        if (!mnemosyth::crypto::Encrypt(key_, plain, sealed, error)) return false;

        std::vector<unsigned char> file;
        AppendMagic(file, VaultMagic);
        AppendU32(file, FormatVersion);
        file.insert(file.end(), sealed.begin(), sealed.end());

        return mnemosyth::crypto::WriteFileAtomic(vault_path_, file, error);
    }
    //!

    /*!m
        Add Clip

        Moves an existing matching clip to the newest position.
    */
    bool ClipStore::Add(std::string text, std::string& error)
    {
        if (text.empty()) return true;

        std::size_t duplicateIndex = clips_.size();

        for (std::size_t i = 0; i < clips_.size(); ++i)
        {
            if (clips_[i].text == text)
            {
                duplicateIndex = i;
                break;
            }
        }

        if (duplicateIndex < clips_.size()
            && duplicateIndex + 1 == clips_.size())
        {
            selected_ = duplicateIndex;
            return true;
        }

        const auto previousClips = clips_;
        const std::size_t previousSelected = selected_;

        Clip clip;
        const bool hasDuplicate = duplicateIndex < clips_.size();

        if (hasDuplicate)
        {
            clip.id = clips_[duplicateIndex].id;
            clip.pinned = clips_[duplicateIndex].pinned;
            clips_.erase(clips_.begin()
                + static_cast<std::ptrdiff_t>(duplicateIndex));
        }
        else
        {
            mnemosyth::crypto::RandomBytes(clip.id.data(), clip.id.size());
        }

        clip.text = std::move(text);
        clip.created_at = static_cast<std::int64_t>(std::time(nullptr));

        clips_.push_back(std::move(clip));
        selected_ = clips_.size() - 1;

        TrimToMaxClips();

        if (!Save(error))
        {
            clips_ = previousClips;
            selected_ = previousSelected;
            return false;
        }

        return true;
    }
    //!

    /*!m
        Trim Clips To Maximum

        Removes the oldest unpinned clips until the store fits within the
        configured maximum. Pinned clips are preserved even if they exceed it.
    */
    void ClipStore::TrimToMaxClips()
    {
        if (max_clips_ == 0) return;

        while (clips_.size() > max_clips_)
        {
            const auto removable = std::find_if(
                clips_.begin(), clips_.end(),
                [](const Clip& clip) { return !clip.pinned; });

            if (removable == clips_.end()) break;

            const std::size_t index = static_cast<std::size_t>(
                removable - clips_.begin());
            clips_.erase(removable);

            if (selected_ > index)
            {
                --selected_;
            }
            else if (selected_ == index)
            {
                if (clips_.empty()) selected_ = 0;
                else if (index < clips_.size()) selected_ = index;
                else selected_ = clips_.size() - 1;
            }
        }
    }
    //!

    /*!m
        Set Maximum Clips

        Updates the clip limit, trims the store if needed, and persists the
        result.
    */
    bool ClipStore::SetMaxClips(std::size_t max_clips, std::string& error)
    {
        const std::size_t previousMax = max_clips_;
        const auto previousClips = clips_;
        const std::size_t previousSelected = selected_;

        max_clips_ = max_clips == 0 ? 500 : max_clips;
        TrimToMaxClips();

        if (clips_.size() == previousClips.size()) return true;

        if (!Save(error))
        {
            clips_ = previousClips;
            selected_ = previousSelected;
            max_clips_ = previousMax;
            return false;
        }

        return true;
    }
    //!

    /*!m
        Update Clip At Index

        Replaces the text of a clip and persists the vault. The clip identity,
        pin state, and creation time are preserved.
    */
    bool ClipStore::UpdateAt(std::size_t clipIndex, std::string text,
                             std::string& error)
    {
        if (clipIndex >= clips_.size()) return true;

        std::string previous = clips_[clipIndex].text;
        clips_[clipIndex].text = std::move(text);

        if (!Save(error))
        {
            clips_[clipIndex].text = std::move(previous);
            return false;
        }

        return true;
    }
    //!

    /*!m
        Build Display Rows
    */
    std::vector<std::string> ClipStore::BuildDisplayRows(bool pinnedOnly) const
    {
        std::vector<std::string> rows;
        rows.reserve(clips_.size());

        for (auto it = clips_.rbegin(); it != clips_.rend(); ++it)
        {
            const auto& clip = *it;
            if (pinnedOnly && !clip.pinned) continue;

            std::string row;
            if (clip.pinned) row += "* ";

            std::string preview;
            preview.reserve(std::min<std::size_t>(clip.text.size(), PreviewLimit));

            for (char ch : clip.text)
            {
                if (preview.size() >= PreviewLimit)
                {
                    preview += "...";
                    break;
                }

                if (ch == '\n' || ch == '\r' || ch == '\t')
                {
                    preview += ' ';
                }
                else
                {
                    preview += ch;
                }
            }

            if (preview.empty()) preview = "(empty)";
            row += preview;
            rows.push_back(std::move(row));
        }

        return rows;
    }
    //!

    /*!m
        Display Clip Rows
    */
    std::vector<std::string> ClipStore::DisplayRows() const
    {
        return BuildDisplayRows(false);
    }
    //!

    /*!m
        Display Pinned Clip Rows
    */
    std::vector<std::string> ClipStore::PinnedDisplayRows() const
    {
        return BuildDisplayRows(true);
    }
    //!

    /*!m
        Display Selected Clip

        Returns the selected index in newest-first display order.
    */
    std::size_t ClipStore::DisplaySelected() const
    {
        if (clips_.empty()) return 0;
        return clips_.size() - 1 - selected_;
    }
    //!

    /*!m
        Select Next Clip

        Moves down the newest-first display, toward older clips.
    */
    void ClipStore::SelectNext()
    {
        if (selected_ == 0) return;
        --selected_;
    }
    //!

    /*!m
        Select Previous Clip

        Moves up the newest-first display, toward newer clips.
    */
    void ClipStore::SelectPrevious()
    {
        if (clips_.empty()) return;
        if (selected_ + 1 < clips_.size()) ++selected_;
    }
    //!

    /*!m
        Select First Clip

        Moves up to the newest clip.
    */
    void ClipStore::SelectFirst()
    {
        if (clips_.empty()) return;
        selected_ = clips_.size() - 1;
    }
    //!

    /*!m
        Select Last Clip

        Moves down to the oldest clip.
    */
    void ClipStore::SelectLast()
    {
        if (clips_.empty()) return;
        selected_ = 0;
    }
    //!

    /*!m
        Select Storage Index
    */
    void ClipStore::SelectStorage(std::size_t clipIndex)
    {
        if (clipIndex >= clips_.size()) return;
        selected_ = clipIndex;
    }
    //!

    /*!m
        Pinned Clip Count
    */
    std::size_t ClipStore::PinnedCount() const
    {
        std::size_t count = 0;
        for (const auto& clip : clips_)
        {
            if (clip.pinned) ++count;
        }

        return count;
    }
    //!

    /*!m
        Pin Clip At Index

        Marks the clip at the given storage index as pinned and persists it.
    */
    bool ClipStore::PinAt(std::size_t clipIndex, std::string& error)
    {
        if (clipIndex >= clips_.size()) return true;
        if (clips_[clipIndex].pinned) return true;

        clips_[clipIndex].pinned = true;
        if (!Save(error))
        {
            clips_[clipIndex].pinned = false;
            return false;
        }

        return true;
    }
    //!

    /*!m
        Pin Selected Clip

        Marks the currently selected clip as pinned and persists the vault.
    */
    bool ClipStore::PinSelected(std::string& error)
    {
        return PinAt(selected_, error);
    }
    //!

    /*!m
        Delete Clip At Index

        Deletes the clip at the given storage index regardless of its pinned
        state.
    */
    bool ClipStore::DeleteAt(std::size_t clipIndex, std::string& error)
    {
        if (clipIndex >= clips_.size()) return true;

        const std::size_t previousSelected = selected_;
        Clip removed = clips_[clipIndex];

        clips_.erase(clips_.begin() + static_cast<std::ptrdiff_t>(clipIndex));

        if (clips_.empty())
        {
            selected_ = 0;
        }
        else if (clipIndex > 0)
        {
            selected_ = clipIndex - 1;
        }
        else
        {
            selected_ = 0;
        }

        if (!Save(error))
        {
            clips_.insert(
                clips_.begin() + static_cast<std::ptrdiff_t>(clipIndex),
                std::move(removed));
            selected_ = previousSelected;
            return false;
        }

        return true;
    }
    //!

    /*!m
        Delete Selected Clip

        Deletes the currently selected clip regardless of its pinned state.
    */
    bool ClipStore::DeleteSelected(std::string& error)
    {
        return DeleteAt(selected_, error);
    }
    //!
    /*!m
        Unpin Clip At Display Index

        Clears the pinned flag of the clip at the given newest-first pinned
        display index, leaving the clip itself in the store, and persists the
        change.
    */
    bool ClipStore::UnpinPinnedAtDisplayIndex(std::size_t displayIndex,
                                              std::string& error)
    {
        std::vector<std::size_t> pinnedIndices;
        pinnedIndices.reserve(clips_.size());

        for (std::size_t i = clips_.size(); i > 0; --i)
        {
            const std::size_t index = i - 1;
            if (clips_[index].pinned) pinnedIndices.push_back(index);
        }

        if (displayIndex >= pinnedIndices.size()) return true;

        const std::size_t clipIndex = pinnedIndices[displayIndex];
        clips_[clipIndex].pinned = false;

        if (!Save(error))
        {
            clips_[clipIndex].pinned = true;
            return false;
        }

        return true;
    }
    //!

    /*!m
        Current Mark Folder

        Returns the folder at the active mark path.
    */
    MarkNode* ClipStore::CurrentMarkFolder()
    {
        MarkNode* node = &mark_root_;

        for (const std::size_t index : mark_path_)
        {
            if (!node || node->kind != MarkNode::Kind::Folder
                || index >= node->children.size())
            {
                return nullptr;
            }

            node = &node->children[index];
            if (node->kind != MarkNode::Kind::Folder) return nullptr;
        }

        return node;
    }
    //!

    /*!m
        Current Mark Folder Const
    */
    const MarkNode* ClipStore::CurrentMarkFolder() const
    {
        const MarkNode* node = &mark_root_;

        for (const std::size_t index : mark_path_)
        {
            if (!node || node->kind != MarkNode::Kind::Folder
                || index >= node->children.size())
            {
                return nullptr;
            }

            node = &node->children[index];
            if (node->kind != MarkNode::Kind::Folder) return nullptr;
        }

        return node;
    }
    //!

    /*!m
        Mark Children

        Returns the children of the active mark folder.
    */
    const std::vector<MarkNode>& ClipStore::MarkChildren() const
    {
        static const std::vector<MarkNode> empty;
        const MarkNode* folder = CurrentMarkFolder();
        return folder ? folder->children : empty;
    }
    //!

    /*!m
        Mark Node At

        Returns the node at an absolute mark path, or null when the path is
        invalid.
    */
    const MarkNode* ClipStore::MarkNodeAt(
        const std::vector<std::size_t>& path) const
    {
        const MarkNode* node = &mark_root_;

        for (const std::size_t index : path)
        {
            if (node->kind != MarkNode::Kind::Folder
                || index >= node->children.size())
            {
                return nullptr;
            }

            node = &node->children[index];
        }

        return node;
    }
    //!

    /*!m
        Enter Mark Path

        Moves directly to an absolute folder path.
    */
    bool ClipStore::EnterMarkPath(const std::vector<std::size_t>& path)
    {
        const MarkNode* node = MarkNodeAt(path);
        if (!node || node->kind != MarkNode::Kind::Folder) return false;

        mark_path_ = path;
        return true;
    }
    //!

    /*!m
        Delete Mark Path

        Deletes the node at an absolute mark path, including folder children.
        Also keeps the active folder path valid after sibling index shifts.
    */
    bool ClipStore::DeleteMarkPath(const std::vector<std::size_t>& path,
                                   std::string& error)
    {
        if (path.empty()) return true;

        MarkNode* parent = &mark_root_;
        for (std::size_t depth = 0; depth + 1 < path.size(); ++depth)
        {
            const std::size_t index = path[depth];
            if (parent->kind != MarkNode::Kind::Folder
                || index >= parent->children.size())
            {
                return true;
            }

            parent = &parent->children[index];
        }

        if (parent->kind != MarkNode::Kind::Folder) return true;

        const std::size_t childIndex = path.back();
        if (childIndex >= parent->children.size()) return true;

        MarkNode removed = std::move(parent->children[childIndex]);
        parent->children.erase(
            parent->children.begin()
            + static_cast<std::ptrdiff_t>(childIndex));

        if (!Save(error))
        {
            parent->children.insert(
                parent->children.begin()
                + static_cast<std::ptrdiff_t>(childIndex),
                std::move(removed));
            return false;
        }

        if (mark_path_.size() >= path.size()
            && std::equal(path.begin(), path.end(), mark_path_.begin()))
        {
            mark_path_.resize(path.size() - 1);
        }
        else if (mark_path_.size() >= path.size())
        {
            const std::size_t parentDepth = path.size() - 1;
            if (std::equal(path.begin(), path.begin() + parentDepth,
                           mark_path_.begin())
                && mark_path_[parentDepth] > childIndex)
            {
                --mark_path_[parentDepth];
            }
        }

        return true;
    }
    //!

    /*!m
        Move Mark Path

        Reorders the node at an absolute mark path among its siblings. A
        negative direction moves it toward the start of the list, a positive
        direction toward the end. The active folder path is adjusted so it
        continues to reference the same folder after the reorder.
    */
    bool ClipStore::MoveMarkPath(const std::vector<std::size_t>& path,
                                 int direction, std::string& error)
    {
        if (path.empty() || direction == 0) return true;

        const std::size_t childIndex = path.back();
        const std::size_t parentDepth = path.size() - 1;

        MarkNode* parent = &mark_root_;
        for (std::size_t depth = 0; depth < parentDepth; ++depth)
        {
            const std::size_t index = path[depth];
            if (parent->kind != MarkNode::Kind::Folder
                || index >= parent->children.size())
            {
                return true;
            }

            parent = &parent->children[index];
        }

        if (parent->kind != MarkNode::Kind::Folder) return true;
        if (childIndex >= parent->children.size()) return true;

        if (direction < 0 && childIndex == 0) return true;
        if (direction > 0 && childIndex + 1 >= parent->children.size())
        {
            return true;
        }

        const std::size_t targetIndex = direction < 0
            ? childIndex - 1
            : childIndex + 1;

        std::swap(
            parent->children[childIndex],
            parent->children[targetIndex]);

        if (!Save(error))
        {
            std::swap(
                parent->children[childIndex],
                parent->children[targetIndex]);
            return false;
        }

        if (mark_path_.size() > parentDepth
            && std::equal(path.begin(), path.begin() + parentDepth,
                          mark_path_.begin()))
        {
            std::size_t& active = mark_path_[parentDepth];
            if (active == childIndex) active = targetIndex;
            else if (active == targetIndex) active = childIndex;
        }

        return true;
    }
    //!

    /*!m
        Move Mark Out

        Moves the node at the given path into its grandparent folder, placing it
        after the current parent folder. Returns the new path on success.
    */
    bool ClipStore::MoveMarkOut(const std::vector<std::size_t>& path,
                                std::vector<std::size_t>& newPath,
                                std::string& error)
    {
        newPath.clear();
        if (path.size() < 2) return true; // already at root scope

        const std::size_t parentDepth = path.size() - 2;
        const std::size_t parentIndex = path[parentDepth];
        const std::size_t childIndex = path.back();

        MarkNode* grand = &mark_root_;
        for (std::size_t depth = 0; depth < parentDepth; ++depth)
        {
            const std::size_t index = path[depth];
            if (grand->kind != MarkNode::Kind::Folder
                || index >= grand->children.size())
            {
                return true;
            }
            grand = &grand->children[index];
        }

        if (grand->kind != MarkNode::Kind::Folder
            || parentIndex >= grand->children.size())
        {
            return true;
        }

        MarkNode* parent = &grand->children[parentIndex];
        if (parent->kind != MarkNode::Kind::Folder
            || childIndex >= parent->children.size())
        {
            return true;
        }

        MarkNode moving = std::move(parent->children[childIndex]);
        parent->children.erase(
            parent->children.begin()
            + static_cast<std::ptrdiff_t>(childIndex));

        const std::size_t insertIndex = parentIndex + 1;
        grand->children.insert(
            grand->children.begin() + static_cast<std::ptrdiff_t>(insertIndex),
            std::move(moving));

        if (!Save(error))
        {
            MarkNode movedBack = std::move(grand->children[insertIndex]);
            grand->children.erase(
                grand->children.begin()
                + static_cast<std::ptrdiff_t>(insertIndex));

            MarkNode* parentNode = &grand->children[parentIndex];
            parentNode->children.insert(
                parentNode->children.begin()
                + static_cast<std::ptrdiff_t>(childIndex),
                std::move(movedBack));
            return false;
        }

        // Update active mark_path_ if it pointed into moved subtree or was affected by shifts.
        if (mark_path_.size() > parentDepth)
        {
            if (std::equal(path.begin(), path.begin() + parentDepth, mark_path_.begin()))
            {
                auto& activeParent = mark_path_[parentDepth];
                if (mark_path_.size() >= path.size()
                    && std::equal(path.begin(), path.end(), mark_path_.begin()))
                {
                    // active is the moved node or inside it
                    std::vector<std::size_t> suffix(
                        mark_path_.begin() + static_cast<std::ptrdiff_t>(path.size()),
                        mark_path_.end());
                    mark_path_.assign(path.begin(), path.begin() + static_cast<std::ptrdiff_t>(parentDepth));
                    mark_path_.push_back(insertIndex);
                    mark_path_.insert(mark_path_.end(), suffix.begin(), suffix.end());
                }
                else if (activeParent == parentIndex)
                {
                    // active is in the same source parent
                    if (mark_path_.size() > parentDepth + 1)
                    {
                        auto& activeChild = mark_path_[parentDepth + 1];
                        if (activeChild > childIndex)
                        {
                            --activeChild;
                        }
                    }
                }
                else if (activeParent > parentIndex)
                {
                    ++activeParent;
                }
            }
        }

        newPath.assign(path.begin(), path.begin() + static_cast<std::ptrdiff_t>(parentDepth));
        newPath.push_back(insertIndex);
        return true;
    }
    //!

    /*!m
        Move Mark In

        Moves the node at the given path into the folder immediately above it
        within the same parent (the previous sibling), appending to that folder.
        Returns the new path on success.
    */
    bool ClipStore::MoveMarkIn(const std::vector<std::size_t>& path,
                               std::vector<std::size_t>& newPath,
                               std::string& error)
    {
        newPath.clear();
        if (path.empty()) return true;
        const std::size_t childIndex = path.back();
        if (childIndex == 0) return true; // no previous sibling to move into

        const std::size_t parentDepth = path.size() - 1;
        MarkNode* parent = &mark_root_;
        for (std::size_t depth = 0; depth < parentDepth; ++depth)
        {
            const std::size_t index = path[depth];
            if (parent->kind != MarkNode::Kind::Folder
                || index >= parent->children.size())
            {
                return true;
            }
            parent = &parent->children[index];
        }

        if (parent->kind != MarkNode::Kind::Folder
            || childIndex >= parent->children.size())
        {
            return true;
        }

        MarkNode* target = &parent->children[childIndex - 1];
        if (target->kind != MarkNode::Kind::Folder) return true;

        MarkNode moving = std::move(parent->children[childIndex]);
        parent->children.erase(
            parent->children.begin()
            + static_cast<std::ptrdiff_t>(childIndex));

        target->children.push_back(std::move(moving));
        const std::size_t newChildIndex = target->children.size() - 1;

        if (!Save(error))
        {
            MarkNode movedBack = std::move(target->children.back());
            target->children.pop_back();
            parent->children.insert(
                parent->children.begin()
                + static_cast<std::ptrdiff_t>(childIndex),
                std::move(movedBack));
            return false;
        }

        // Update active mark_path_ if it pointed to moved node/subtree.
        if (mark_path_.size() >= path.size()
            && std::equal(path.begin(), path.end(), mark_path_.begin()))
        {
            std::vector<std::size_t> suffix(
                mark_path_.begin() + static_cast<std::ptrdiff_t>(path.size()),
                mark_path_.end());
            mark_path_.assign(path.begin(), path.begin() + static_cast<std::ptrdiff_t>(parentDepth));
            mark_path_.push_back(childIndex - 1);
            mark_path_.push_back(newChildIndex);
            mark_path_.insert(mark_path_.end(), suffix.begin(), suffix.end());
        }
        else if (mark_path_.size() > parentDepth
                 && std::equal(path.begin(), path.begin() + parentDepth, mark_path_.begin())
                 && mark_path_[parentDepth] > childIndex)
        {
            // siblings after moved node shifted left in source parent
            --mark_path_[parentDepth];
        }

        newPath.assign(path.begin(), path.begin() + static_cast<std::ptrdiff_t>(parentDepth));
        newPath.push_back(childIndex - 1);
        newPath.push_back(newChildIndex);
        return true;
    }
    //!

    /*!m
        Mark Path

        Returns a slash-delimited path to the active mark folder.
    */
    std::string ClipStore::MarkPath() const
    {
        std::string path = "/";
        const MarkNode* node = &mark_root_;

        for (const std::size_t index : mark_path_)
        {
            if (node->kind != MarkNode::Kind::Folder
                || index >= node->children.size())
            {
                break;
            }

            node = &node->children[index];
            if (node->kind != MarkNode::Kind::Folder) break;

            path += node->name;
            path += "/";
        }

        return path;
    }
    //!

    /*!m
        Add Mark Clip

        Adds a snapshot of the selected clip to the active mark folder.
    */
    bool ClipStore::AddMarkClip(std::size_t clipIndex, std::string& error)
    {
        if (clipIndex >= clips_.size()) return true;

        MarkNode* folder = CurrentMarkFolder();
        if (!folder) return true;

        MarkNode node;
        node.kind = MarkNode::Kind::Clip;
        node.text = clips_[clipIndex].text;
        folder->children.push_back(std::move(node));

        if (!Save(error))
        {
            folder->children.pop_back();
            return false;
        }

        return true;
    }
    //!

    /*!m
        Add Mark Folder

        Creates a folder in the active mark folder.
    */
    bool ClipStore::AddMarkFolder(const std::string& name, std::string& error)
    {
        if (name.empty()) return true;

        MarkNode* folder = CurrentMarkFolder();
        if (!folder) return true;

        MarkNode node;
        node.kind = MarkNode::Kind::Folder;
        node.name = name;
        folder->children.push_back(std::move(node));

        if (!Save(error))
        {
            folder->children.pop_back();
            return false;
        }

        return true;
    }
    //!

    /*!m
        Enter Mark Folder

        Moves into the selected folder child, if it is a folder.
    */
    bool ClipStore::EnterMarkFolder(std::size_t childIndex, std::string& error)
    {
        (void)error;

        MarkNode* folder = CurrentMarkFolder();
        if (!folder || childIndex >= folder->children.size()) return true;

        if (folder->children[childIndex].kind != MarkNode::Kind::Folder)
        {
            return true;
        }

        mark_path_.push_back(childIndex);
        return true;
    }
    //!

    /*!m
        Parent Mark Folder

        Moves out of the active mark folder, when possible.
    */
    void ClipStore::ParentMarkFolder()
    {
        if (!mark_path_.empty()) mark_path_.pop_back();
    }
    //!

    /*!m
        Delete Mark At

        Deletes a clip or folder child recursively from the active mark folder.
    */
    bool ClipStore::DeleteMarkAt(std::size_t childIndex, std::string& error)
    {
        MarkNode* folder = CurrentMarkFolder();
        if (!folder || childIndex >= folder->children.size()) return true;

        MarkNode removed = std::move(folder->children[childIndex]);
        folder->children.erase(
            folder->children.begin()
            + static_cast<std::ptrdiff_t>(childIndex));

        if (!Save(error))
        {
            folder->children.insert(
                folder->children.begin()
                + static_cast<std::ptrdiff_t>(childIndex),
                std::move(removed));
            return false;
        }

        return true;
    }
    //!

}
