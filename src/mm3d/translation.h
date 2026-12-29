// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include "mm3d/fan_text.h"
#include <array>
#include "mm3d/control_swap_text.h"
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace MM3D::Translation {

using U32 = std::uint32_t;
enum class Kind { Controls, Owl, Song, Price };

struct Variant {
    std::string text;
    U32 metadata{}, flags{};
};

struct Entry {
    Kind kind{};
    U32 offset{}, capacity{};
    std::vector<Variant> variants;
    std::vector<std::array<std::string, 3>> physical;

    const std::string& Text(unsigned index, unsigned mode) const {
        if (mode && !physical.empty() && !physical[index][mode - 1].empty())
            return physical[index][mode - 1];
        return variants[index].text;
    }
};

struct Archive {
    std::map<U32, Entry> entries;
    U32 archive_size{}, count{};
    bool bomber_compatible = false;
    bool notebook_compatible = false;
};

struct Pack {
    std::map<U32, Archive> archives;
    std::string romfs;
    std::shared_ptr<void> session_files;

    bool SupportsNotebook() const {
        for (const auto& [slot, archive] : archives)
            if (!archive.notebook_compatible)
                return false;
        return !archives.empty();
    }
};

// Published only when mounting the game, never while a dialogue is open.
class SessionPack {
public:
    // Resolve once per mount so changes to the saved preference wait for restart.
    int GameLanguage(int preferred);

    std::shared_ptr<const Pack> load() const {
        const std::lock_guard lock(mutex);
        return value;
    }

    void store(std::shared_ptr<const Pack> pack) {
        const std::lock_guard lock(mutex);
        game_language.reset();
        if (!pack) {
            FanText::mounted.store(FanText::Off);
            FanText::slots_mask.store(0);
        }
        value = std::move(pack);
    }

private:
    mutable std::mutex mutex;
    std::optional<int> game_language;
    std::shared_ptr<const Pack> value;
};

inline SessionPack active;
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(ANDROID)
// Developer launch only. Initialized before the emulation thread starts.
std::string PreparePreview(const std::string& code, const std::string& source);
bool PreviewActive();
#endif
struct LanguageChoice {
    bool automatic = true;
    FanText::Language resolved = FanText::Off;
};

LanguageChoice PreferredLanguage(const std::string& directory);
// A missing override selects auto-detection. Off explicitly selects English.
bool SetLanguage(const std::string& directory, std::optional<FanText::Language> value);
inline std::atomic<bool> import_requested{false};
inline std::atomic<unsigned> preferences_revision{1};
std::string Import(const std::string& source, const std::string& directory);
bool SetEnabled(const std::string& directory, bool enabled);
bool Requested(const std::string& directory);
bool Installed(const std::string& directory);
// Returns a validated, immutable RomFS layer, or nothing when disabled.
std::string Mount(const std::string& directory);

inline std::string RomFS() {
    const auto pack = active.load();
    return pack ? pack->romfs : std::string{};
}

inline bool Pointer(U32 p, U32 size) {
    return p >= 0x100000 && size <= 0x1000000 && p <= 0x40000000 - size;
}

template <class Memory>
const Archive* OwnedArchive(const Pack& pack, Memory& memory, U32 self) {
    if (!Pointer(self, 20))
        return nullptr;
    const auto base = memory.Read(self + 4);
    if (!base || !Pointer(*base, 16))
        return nullptr;
    const auto language = memory.Read(*base + 12);
    if (!language)
        return nullptr;
    const auto slot = pack.archives.find(*language);
    if (slot == pack.archives.end())
        return nullptr;
    const auto& a = slot->second;
    return Pointer(*base, a.archive_size) && memory.Read(self + 8) == *base + 16 &&
                   memory.Read(self + 12) == a.archive_size && memory.Read(self + 16) == 20 &&
                   memory.Read(*base) == 0x47534d47 && memory.Read(*base + 4) == 1 &&
                   memory.Read(*base + 8) == a.count
               ? &a
               : nullptr;
}

template <class Memory>
bool Owns(Memory& memory, U32 self) {
    const auto pack = active.load();
    return pack && OwnedArchive(*pack, memory, self);
}

template <class Memory>
bool IncompatibleBomberPack(Memory& memory, U32 self) {
    const auto pack = active.load();
    if (!pack)
        return false;
    const auto* archive = OwnedArchive(*pack, memory, self);
    return !archive || !archive->bomber_compatible;
}

template <class Memory>
bool Apply(Memory& memory, U32 self, U32 id, Kind kind, unsigned variant) {
    const auto pack = active.load();
    if (!pack || !Pointer(self, 20))
        return false;
    const auto base = memory.Read(self + 4);
    if (!base || !Pointer(*base, 16))
        return false;
    const auto language = memory.Read(*base + 12);
    if (!language)
        return false;
    const auto slot = pack->archives.find(*language);
    if (slot == pack->archives.end())
        return false;
    const auto& archive = slot->second;
    const auto found = archive.entries.find(id);
    if (found == archive.entries.end())
        return false;
    const auto& e = found->second;
    if (kind == Kind::Controls && e.variants.size() == 1)
        variant = 0;
    if (e.kind != kind || variant >= e.variants.size())
        return false;
    if (!Pointer(*base, archive.archive_size) || memory.Read(self + 8) != *base + 16 ||
        memory.Read(self + 12) != archive.archive_size || memory.Read(self + 16) != 20 ||
        memory.Read(*base) != 0x47534d47 || memory.Read(*base + 4) != 1 ||
        memory.Read(*base + 8) != archive.count)
        return false;
    U32 lo = 0, hi = archive.count;
    while (lo < hi) {
        const U32 mid = lo + (hi - lo) / 2, entry = *base + 16 + mid * 20;
        const auto key = memory.Read(entry);
        if (!key)
            return false;
        if ((*key & 65535) < id) {
            lo = mid + 1;
            continue;
        }
        if ((*key & 65535) > id) {
            hi = mid;
            continue;
        }
        if (memory.Read(entry + 12) != e.offset || memory.Read(entry + 16) != e.capacity ||
            e.capacity % 2 || e.offset % 2 || e.offset < 16 + archive.count * 20 ||
            e.offset > archive.archive_size || e.capacity > archive.archive_size - e.offset)
            return false;
        const auto metadata = memory.Read(entry + 4), flags = memory.Read(entry + 8);
        if (!metadata || !flags)
            return false;
        std::string current(e.capacity, '\0');
        const U32 start = *base + e.offset, end = start + e.capacity;
        std::vector<U32> words;
        for (U32 at = start & ~3u; at < end; at += 4) {
            const auto word = memory.Read(at);
            if (!word)
                return false;
            words.push_back(*word);
            for (U32 pos = std::max(at, start); pos < std::min(at + 4, end); ++pos)
                current[pos - start] = char(*word >> (8 * (pos - at)));
        }
        bool recognized = false;
        for (unsigned i = 0; i < e.variants.size(); ++i) {
            const auto& v = e.variants[i];
            if (*metadata != v.metadata || *flags != v.flags)
                continue;
            for (unsigned mode = 0; mode <= (e.physical.empty() ? 0u : 3u); ++mode)
                if (current == e.Text(i, mode)) {
                    recognized = true;
                    break;
                }
        }
        if (!recognized)
            return false;
        const auto& desired = e.variants[variant];
        const auto& text = e.Text(variant, kind == Kind::Controls ? ControlSwap::TextMode() : 0);
        if (text.size() != e.capacity)
            return false;
        if (current == text && *metadata == desired.metadata && *flags == desired.flags)
            return true;
        for (U32 i = 0; i < e.capacity; ++i) {
            const U32 index = (start % 4 + i) / 4, shift = ((start + i) % 4) * 8;
            words[index] = (words[index] & ~(255u << shift)) |
                           (U32(static_cast<unsigned char>(text[i])) << shift);
        }
        for (U32 i = 0; i < words.size(); ++i)
            memory.Write((start & ~3u) + 4 * i, words[i]);
        memory.Write(entry + 4, desired.metadata);
        memory.Write(entry + 8, desired.flags);
        return true;
    }
    return false;
}
}
