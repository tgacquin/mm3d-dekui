// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/menu_sound.h"
#include "mm3d/prompt_text.h"
#include "mm3d/ui_layout.h"

namespace MM3D::PopupWindow {

using U32 = std::uint32_t;
// File select resolves Joker.Main.PopupWindow in the common layout archive and
// creates a fresh instance. Its mode 10 is the native red No / blue Yes layout.
constexpr std::uint32_t LayoutManager = 0x7cdc9c, ResourceName = 0x5b6594;
constexpr std::uint32_t Find = 0x16a014, Create = 0x16962c, Release = 0x169634;
constexpr std::uint32_t SetMessage = 0x5ffd3c, SetMode = 0x5ffd4c;
constexpr std::uint32_t Open = 0x5ff6d4, SetCursor = 0x5ff488, Tick = 0x161ae8;
constexpr unsigned EraseQuestion = 0x5724;

constexpr U32 YesNo = 10, Saving = 11, Complete = 12;
constexpr U32 Close = 0x5ff794, ShowMode = 0x5ff854;

inline std::string Encode(unsigned language, const PromptText::Entry& text) {
    auto lines = PromptText::Translate(language, text);
    std::string message;
    for (;;) {
        const auto end = lines.find('\n');
        const auto line = lines.substr(0, end);
        if (language == 1)
            message.append(PromptText::JapaneseSpan(line));
        else
            message.append(line);
        message.push_back(0x7f);
        if (message.size() % 2)
            message.push_back(0); // align the GMSG command
        message.push_back(end == lines.npos ? 0 : 1);
        message.push_back(0);
        if (end == lines.npos)
            return message;
        lines.remove_prefix(end + 1);
    }
}

template <class Memory>
bool NativeCodeMatches(Memory& memory) {
    for (auto [address, word] : std::array<std::pair<std::uint32_t, std::uint32_t>, 17>{
             {{ResourceName, 0x656b6f4a},
              {ResourceName + 12, 0x7075706f},
              {0x5b64c0, 0xebeeced3},
              {0x5ba518, 0xebeebc43},
              {0x5ba2c0, 0xebeebcdb},
              {MenuSound::TextArgument, 0xe1a01005},
              {SetMessage, 0xe5900178},
              {0x1b87b0, LayoutManager},
              {0x5ffde8, 0x61eec8},
              {0x61eec8 + 10 * 4, 2},
              {0x61ee60 + 10 * 8, 1},
              {0x61ee64 + 10 * 8, 2},
              {Open, 0xe92d4070},
              {SetCursor, 0xe92d4070},
              {Tick, 0xe92d4030},
              {0x5ffb30, 0xe92d4fff},
              {0x5ffd10, 0xeeb00a69}}})
        if (memory.Read(address) != word)
            return false;
    return true;
}

// Temporarily replace just this popup's formatted string. Its decoder and
// localized buttons still come from the active game's message archive.
struct Message {
    U32 stack{}, text_span{}, text_size{};
    bool supplied{};

    template <class Memory, class Registers>
    bool Prepare(Memory& memory, Registers& regs, U32 layout, const std::string& text) {
        text_size = static_cast<U32>(text.size());
        stack = regs[13];
        text_span = stack - ((12 + text_size + 7) & ~7u);
        if (!NativeInventory::LayoutNamed(memory, layout, "PopupWindow") ||
            memory.Read(layout) != NativeMenuRate::PopupVtable ||
            !memory.Read(layout + 0x178).value_or(0) || !memory.Read(text_span) ||
            !memory.Read(stack - 4))
            return false;
        regs[13] = text_span;
        for (unsigned i = 0; i < text_size; i += 4) {
            U32 word = 0;
            for (unsigned j = 0; j < 4 && i + j < text_size; ++j)
                word |= U32(static_cast<unsigned char>(text[i + j])) << (8 * j);
            memory.Write(text_span + 12 + i, word);
        }
        supplied = false;
        return true;
    }

    template <class Memory, class Registers>
    void TextArgument(Memory& memory, Registers& regs) {
        regs[1] = regs[5]; // displaced MOV
        if (regs[9] != EraseQuestion ||
            regs[4] != memory.Read(LayoutManager + 0xc4) || regs[13] >= text_span ||
            stack - regs[13] > 4096)
            return;
        const U32 span = text_span;
        const auto decoder = memory.Read(regs[5]);
        if (!decoder || !*decoder)
            return;
        memory.Write(span, *decoder);
        memory.Write(span + 4, span + 12);
        memory.Write(span + 8, text_size);
        regs[1] = span;
        supplied = true;
    }

    template <class Registers>
    bool Finish(Registers& regs) {
        regs[13] = stack;
        return regs[0] && supplied;
    }
};

template <class Memory>
U32 Phase(Memory& memory, U32 layout) {
    return (memory.Read(layout + 0x174).value_or(0) >> 8) & 255;
}

template <class Memory>
void Queue(Memory& memory, U32 manager, U32 screen, U32 layout) {
    if (screen != 3 || !layout || memory.Read(layout) != NativeMenuRate::PopupVtable)
        return;
    // Last priority on the top screen.
    const U32 queue = memory.Read(manager + 20).value_or(0);
    if (!NativeInventory::Pointer(queue, DrawQueue::Size))
        return;
    const U32 count = memory.Read(DrawQueue::Count(queue, DrawQueue::LastPriority)).value_or(32);
    const U32 total = memory.Read(queue + DrawQueue::Total).value_or(512);
    if (count >= 32 || total >= 512)
        return;
    const U32 bucket = DrawQueue::Entry(queue, DrawQueue::LastPriority, 0);
    for (U32 i = 0; i < count; ++i)
        if (memory.Read(bucket + 4 * i) == layout)
            return;
    memory.Write(bucket + 4 * count, layout);
    memory.Write(DrawQueue::Count(queue, DrawQueue::LastPriority), count + 1);
    memory.Write(queue + DrawQueue::Total, total + 1);
}
} // namespace MM3D::PopupWindow
