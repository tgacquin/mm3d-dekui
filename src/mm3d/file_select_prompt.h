// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/items_map_prompt.h"
#include "mm3d/native_file_select.h"
#include "mm3d/options_menu.h"

namespace MM3D::FileSelectPrompt {

using namespace NativeInventory;
using Options = OcarinaPrompt::Options;
inline std::atomic<float> x{0}, y{0}, scale{1}, icon_scale{1}, spacing{22};
inline std::atomic<bool> enabled{true};

inline void Apply(const Options& o) {
    enabled = o.enabled;
    x = o.x;
    y = o.y;
    scale = o.scale;
    icon_scale = o.icon_scale;
    spacing = o.spacing;
}

struct Hook {
    ItemsMapPrompt::Hook source;

    template <class Memory>
    U32 Root(Memory& memory, const NativeFileSelect::Hook& files, const OptionsMenu::Hook& options,
             U32 layout, U32 sp, U32 content, bool wide) {
        auto& prompt = source.prompt;
        prompt.pass = ~0u;
        // Options replaces the file panel. Append once, to its visible top copy,
        // and never to the retained bottom layouts used for native input.
        const bool option = options.panel && options.pass == 3 && layout == options.panel &&
                            LayoutNamed(memory, layout, "MenuOption");
        const bool file = !options.panel && files.active && files.pass == 3 &&
                          layout == files.panel && LayoutNamed(memory, layout, "FileSelect");
        if (enabled && (option || file)) {
            prompt.icon = prompt.text = 0;
            prompt.texture = prompt.Parts(memory);
            NativeInventory::Hook helper;
            const std::string alphabet = std::string(PromptText::Get(memory, "Select")) +
                                         std::string(PromptText::Get(memory, "Back"));
            source.Templates(memory, helper, layout, alphabet);
            if (file && files.summary)
                source.Templates(memory, helper, files.summary, alphabet);
            // Options labels may be textured. Its native help window supplies
            // the same font before gameplay has ever been entered.
            if (!prompt.text && memory.Read(0x1c527c) == 0xe59f0004u &&
                memory.Read(0x1c5280) == 0xe8bd8070u &&
                memory.Read(0x1c5288) == GuestAddress::MessageManager) {
                auto window = memory.Read(GuestAddress::MessageWindowPointer);
                if (window && LayoutNamed(memory, *window, "MessageWindow"))
                    source.Templates(memory, helper, *window, alphabet);
            }
            if (prompt.icon && prompt.text && prompt.texture) {
                prompt.panel = layout;
                prompt.pass = 3;
                prompt.native_alpha =
                    file ? files.prompt_opacity : NativeStartup::BottomVisibility(memory);
            }
        }
        OcarinaPrompt::PairPrompt pair{
            {true, x.load(), y.load(), scale.load(), icon_scale.load(), spacing.load()},
            content,
            {"Select", "Back"},
            {112, 128}}; // Native atlas: A at112, B at128.
        NameKeyboard::PromptBounds bounds;
        const bool keyboard = file && NameKeyboard::Snapshot().fade > 0;
        if (keyboard)
            pair.bounds = &bounds;
        const auto root = prompt.Root(memory, layout, sp, wide, nullptr, &pair);
        if (keyboard) {
            std::scoped_lock lock(NameKeyboard::mutex);
            NameKeyboard::keyboard.view.prompts = bounds;
        }
        return root == layout + 8 ? content : root;
    }

    template <class Memory>
    U32 End(Memory& memory) {
        return source.prompt.End(memory);
    }
};
}
