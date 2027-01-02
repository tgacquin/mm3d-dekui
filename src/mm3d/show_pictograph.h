// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/guest_addresses.h"
#include "mm3d/items_map_prompt.h"
#include "mm3d/pictograph_entrance.h"
#include "mm3d/ui_layout.h"

namespace MM3D::ShowPictograph {

using namespace NativeInventory;

enum Part : unsigned { Photo, Confirm, Return, Count };

constexpr std::array<ButtonPose, Count> Defaults{{{0, 0, 1}, {0, 0, .8f}, {0, -2, .8f}}};
constexpr std::array<const char*, Count> Keys{"show_pictograph_photo_", "show_pictograph_confirm_",
                                              "show_pictograph_return_"};
using Options = std::array<ButtonPose, Count>;
inline std::array<AtomicButtonPose, Count> poses{{{0, 0, 1}, {0, 0, .8f}, {0, -2, .8f}}};
constexpr int DefaultDimness = 45;
inline std::atomic<int> dimness{DefaultDimness};

inline void Apply(const Options& options, int percent = DefaultDimness,
                  int fade = DefaultDurationMs, int move = DefaultDurationMs,
                  int speed = DefaultSpeed, int ease = DefaultEaseOut) {
    speed_percent = std::clamp(speed, MinSpeed, MaxSpeed);
    ease_out = std::clamp(ease, 0, 100);
    fade_ms = std::clamp(fade, 0, MaxDurationMs);
    move_ms = std::clamp(move, 0, MaxDurationMs);
    dimness = std::clamp(percent, 0, 100);
    for (unsigned i = 0; i < Count; ++i) {
        poses[i].x = options[i].x;
        poses[i].y = options[i].y;
        poses[i].scale = options[i].scale;
    }
}

// This presenter calls the shared A/B acknowledgement routine only in phase 1,
// after the photo decoder has finished. Report acknowledgement at that call
// site so the game closes message 0xff and enters its normal selection phase.
constexpr U32 AcknowledgePC = 0x5c3094;

template <class Memory>
bool IsAcknowledgement(Memory& memory, U32 pc, U32 word) {
    return pc == AcknowledgePC && word == 0xebefaabd && memory.Read(0x5c2d9c) == 0xe3a010ff &&
           memory.Read(0x5c2da4) == 0xebf0301e && memory.Read(pc + 4) == 0xe3500000 &&
           memory.Read(0x5c30b0) == 0xebf03a58;
}

// Only the photo layout's VMOVNE s0,s16. Its sibling layout still uses the
// original frame delta, and MM3D retains control of both menu transitions.
constexpr U32 PhotoStepPC = 0x5c2a50, PhotoStepSVC = 0xfffa9d;

template <class Memory>
bool IsPhotoStep(Memory& memory, U32 pc, U32 word) {
    return pc == PhotoStepPC && word == 0x1eb00a48 && memory.Read(pc - 12) == 0xe5950028 &&
           memory.Read(pc + 4) == 0x1bee7c23 && memory.Read(pc + 8) == 0xe595002c &&
           memory.Read(0x5c2bac) == 0x15d00008;
}

struct Shutter {
    U32 owner = 0, layout = 0;
    std::optional<std::int64_t> opened;
    std::optional<ShutterSample> last;

    template <class Memory>
    void Draw(Memory& memory, NativeInventory::Hook& inv, U32 page, std::int64_t now,
              std::uint64_t frame) {
        if (!layout || page != layout || inv.frames.empty() || inv.GearPhoto(memory, page))
            return;
        const U32 list = memory.Read(page + 0x14c).value_or(0);
        if (memory.Read(page + 0x150) != 1 || !Pointer(list))
            return;
        const U32 player = memory.Read(list).value_or(0),
                  clip = memory.Read(player + 12).value_or(0);
        if (!Pointer(player, 0x18))
            return;
        const U32 name = Pointer(clip, 0x18) ? memory.Read(clip + 8).value_or(0) : 0;
        const bool entering = DialogueScale::Name(memory, name, "in_picture_checking_anim");
        if (DialogueScale::Name(memory, name, "out_picture_checking_anim") ||
            DialogueScale::Name(memory, name, "out_picture_anim")) {
            // The guest owns exit timing and releases the camera when the clip ends.
            // Its unmodified photo/frame draws provide the renderer's two endpoints.
            Publish({frame, {}, {}, true});
            opened.reset();
            last.reset();
            return;
        }
        if (!entering &&
            (!opened || (name && !DialogueScale::Name(memory, name, "idle_picture_anim")))) {
            if (opened)
                ResetSamples();
            opened.reset();
            last.reset();
            return;
        }
        const auto number = [&](U32 at) {
            return std::bit_cast<float>(memory.Read(at).value_or(0x7fc00000));
        };
        // The blackboard starts first. The photo is invisible through authored frame 3.
        if (entering && !(number(player + 0x10) >= 3.f))
            return;
        if (!opened || now < *opened)
            opened = now;
        auto current = EntrancePose::At(now - *opened);
        if ((!entering || number(player + 0x10) >= 9.f) && current.alpha == 1 && current.y == 0 &&
            last && last->current.y == 0 && last->current.alpha == 1) {
            // Seed the closing clip even after a long wait on a settled photo.
            last = ShutterSample{frame, current, current};
            Publish(*last);
            return;
        }
        const U32 all = VisiblePath(memory, page + 8, {"all"});
        if (!all)
            return;
        // The checking clip ends at local (0,-52), scale 1. Resolve that
        // point through the live parent, including the HD width adjustment.
        const float dest_x = number(all + PaneField::TranslateX) - 52 * number(all + PaneField::XY);
        const float dest_y =
            number(all + PaneField::TranslateY) - 52 * number(all + PaneField::YY) + current.y;
        const float parent_alpha = number(all + PaneField::Alpha);
        if (!std::isfinite(parent_alpha))
            return;
        std::vector<NativeInventory::Hook::Write> writes;
        for (const char* group : {"frame_base_g", "picture_left_g", "picture_right_g"}) {
            const U32 node = NotebookPrompt::Hook::Child(memory, all, group);
            if (!node)
                return;
            // Invisible eye branches may have no calculated matrix yet.
            if (!(memory.Read(node + PaneField::Flags).value_or(0) & PaneField::Visible))
                continue;
            const float scale = number(node + 0x98);
            if (!(scale > 0) || !std::isfinite(scale))
                return;
            const float k = 1 / scale;
            std::vector<U32> nodes;
            if (!inv.Transform(memory, node, writes, nodes,
                               {k, 0, 0, k, dest_x - k * number(node + PaneField::TranslateX),
                                dest_y - k * number(node + PaneField::TranslateY)}))
                return;
            for (U32 p : nodes) {
                const float alpha =
                    parent_alpha * current.alpha * (p == node ? 1.f : number(p + 0xd0));
                if (!std::isfinite(alpha) ||
                    !inv.Stage(memory, writes, p + PaneField::Alpha, std::bit_cast<U32>(alpha)))
                    return;
            }
        }
        for (auto w : writes)
            memory.Write(w.address, w.after);
        inv.frames.back().insert(inv.frames.back().end(), writes.begin(), writes.end());
        const auto prev = last && last->frame == frame       ? last->previous
                          : last && last->frame + 1 == frame ? last->current
                                                             : current;
        last = ShutterSample{frame, prev, current};
        Publish(*last);
    }
};

struct Hook : Timing {
    using Write = NativeInventory::Hook::Write;
    ItemsMapPrompt::Hook prompts;
    NativeInventory::Hook helper;
    U32 pass = ~0u, panel = 0, all = 0, empty = 0, photo = 0;
    std::array<U32, 3> native_controls{};
    std::int64_t opened = 0;
    std::optional<std::int64_t> picture_opened, closing;
    float progress = 0, prompt_progress = 0, movement = 0;
    float close_alpha = 1, close_prompt = 1, close_movement = 1;
    bool photo_pending = false, confirmed = false;
    std::vector<std::vector<Write>> frames;

    // MM3D waits for this specific player's out clip to finish before it
    // releases the page. Keep its fully visible first pose during our exit,
    // then let the native update evaluate the endpoint and complete normally.
    template <class Memory>
    U32 LayoutStep(Memory& memory, U32 owner, U32 page, U32 delta, std::int64_t now) {
        if (!panel || panel != page || memory.Read(owner) != NativeMenuRate::ShowPictographVtable ||
            memory.Read(owner + 0x28) != page)
            return delta;
        const U32 player = memory.Read(owner + 0x3c).value_or(0);
        if (!Pointer(player, 0x18) || (memory.Read(player + 8).value_or(0) & 0xffff) != 1)
            return delta;
        const U32 clip = memory.Read(player + 12).value_or(0);
        if (!Pointer(clip, 0x18))
            return delta;
        const U32 duration = memory.Read(clip + 12).value_or(0);
        if (!duration || duration > 0xffff)
            return delta;
        if (memory.Read(owner + 0x44) == clip &&
            (memory.Read(owner + 0x48).value_or(0) & 255) == 3) {
            if (!closing) {
                closing = now;
                // MM3D initializes the result byte to 0xff. Accepting the photo sets it to 0x0d.
                confirmed = ((memory.Read(owner + 0x1c).value_or(0) >> 16) & 255) == 0x0d;
                close_alpha = progress;
                close_prompt = prompt_progress;
                close_movement = movement;
            }
            const auto elapsed = now - *closing;
            if (Fraction(elapsed, fade_ms.load()) <
                    (confirmed ? 1.f : std::max(close_alpha, close_prompt)) ||
                Fraction(elapsed, move_ms.load()) < (confirmed ? 1.f : close_movement))
                return 0;
        } else if (memory.Read(owner + 0x40) != clip)
            return delta;
        // The presenter supplies the visual fade. Evaluate the authored end
        // pose once so the native fade does not multiply it a second time.
        memory.Write(player + 0x10, std::bit_cast<U32>(float(duration)));
        return delta;
    }

    // The game's NPC photo presenter submits MenuPhotoPresen at priority zero
    // on pass 5. Move that one entry before either screen consumes its queue.
    template <class Memory>
    void Pass(Memory& memory, U32 manager, U32 screen, std::int64_t now) {
        pass = screen;
        if (screen != 5)
            return;
        const U32 previous = panel;
        panel = 0;
        auto owner = memory.Read(GuestAddress::CurrentPagePointer).value_or(0);
        if (!Pointer(owner, 0x4c) || memory.Read(owner) != NativeMenuRate::ShowPictographVtable)
            return;
        const U32 page = memory.Read(owner + 0x28).value_or(0);
        if (!LayoutNamed(memory, page, "MenuPhotoPresen"))
            return;
        const U32 bottom = memory.Read(manager + 28).value_or(0),
                  top = memory.Read(manager + 20).value_or(0);
        Buckets from, to;
        if (bottom == top || !helper.ReadQueue(memory, bottom, from) ||
            !helper.ReadQueue(memory, top, to))
            return;
        auto pos = std::find(from[0].begin(), from[0].end(), page);
        if (pos == from[0].end() || to[DrawQueue::LastPriority].size() >= 32)
            return;
        unsigned matches = 0;
        for (const auto& bucket : from)
            matches += std::count(bucket.begin(), bucket.end(), page);
        if (matches != 1)
            return;
        for (const auto& bucket : to)
            if (std::ranges::find(bucket, page) != bucket.end())
                return;
        using Tree = NotebookPrompt::Hook;
        all = Tree::Child(memory, page + 8, "all");
        if (!all)
            return;
        empty = Tree::Child(memory, all, "dotted_line_g");
        photo = Tree::Child(memory, all, "presen_photo");
        native_controls = {Tree::Child(memory, all, "disp_photo_name"),
                           Tree::Child(memory, all, "btn_return_l"),
                           Tree::Child(memory, all, "btn_decide_g")};
        if (!photo || !empty || std::ranges::find(native_controls, 0u) != native_controls.end())
            return;
        auto& prompt = prompts.prompt;
        prompt.texture = prompt.Parts(memory);
        if (previous != page || !prompt.icon || !prompt.text) {
            prompt.icon = prompt.text = 0;
            prompts.Templates(memory, helper, page, "Confirm");
        }
        if (!prompt.icon || !prompt.text || !prompt.texture)
            return;
        const U32 dst =
            DrawQueue::Entry(top, DrawQueue::LastPriority, U32(to[DrawQueue::LastPriority].size()));
        const auto top_total = memory.Read(top + DrawQueue::Total),
                   bottom_total = memory.Read(bottom + DrawQueue::Total);
        if (!memory.Read(dst) || !top_total || !bottom_total)
            return;
        const unsigned index = unsigned(pos - from[0].begin());
        for (unsigned i = index + 1; i < from[0].size(); ++i)
            memory.Write(bottom + 4 + (i - 1) * 4, from[0][i]);
        memory.Write(DrawQueue::Count(bottom, 0), U32(from[0].size() - 1));
        memory.Write(bottom + DrawQueue::Total, *bottom_total - 1);
        memory.Write(dst, page);
        memory.Write(DrawQueue::Count(top, DrawQueue::LastPriority),
                     U32(to[DrawQueue::LastPriority].size() + 1));
        memory.Write(top + DrawQueue::Total, *top_total + 1);
        panel = page;
        if (previous != page || now < opened) {
            opened = now;
            picture_opened.reset();
            closing.reset();
        }

        // Phase zero precedes the native texture assignment. Keep only the
        // populated photo hidden until its native or HD presentation is known.
        const bool populated =
            (memory.Read(photo + PaneField::Flags).value_or(0) & PaneField::Visible) != 0;
        photo_pending = populated && ((memory.Read(owner + 0x48).value_or(0) & 255) == 0 ||
                                      PhotoCapture::loading_layout.load() == page);
        if (!photo_pending && !picture_opened)
            picture_opened = now;
        const int fade = fade_ms.load(), move = move_ms.load();
        if (closing) {
            const auto elapsed = now - *closing;
            const float fade_t = Fraction(elapsed, fade), move_t = Fraction(elapsed, move);
            if (confirmed) {
                movement = close_movement + Move(move_t);
                progress = close_alpha * Fade(1.f - fade_t);
                prompt_progress = close_prompt * Fade(1.f - fade_t);
            } else {
                movement = std::max(0.f, close_movement - move_t);
                progress = std::max(0.f, close_alpha - fade_t);
                prompt_progress = std::max(0.f, close_prompt - fade_t);
            }
        } else {
            const auto elapsed = now - picture_opened.value_or(now);
            progress = photo_pending ? 0.f : Fade(Fraction(elapsed, fade));
            movement = photo_pending ? 0.f : Move(Fraction(elapsed, move));
            prompt_progress = Fade(Fraction(now - opened, fade));
        }
    }

    template <class Memory>
    bool HideInstruction(Memory& memory, U32 layout) const {
        return panel && layout == memory.Read(GuestAddress::MessageWindowPointer).value_or(0) &&
               memory.Read(layout + MessageField::Id) == 0xff &&
               LayoutNamed(memory, layout, "MessageWindow");
    }

    template <class Memory>
    void Begin(Memory& memory, U32 layout, bool wide = false) {
        frames.emplace_back();
        if (pass != 3 || layout != panel)
            return;
        std::vector<Write> writes;
        for (U32 node : native_controls) {
            auto flags = memory.Read(node + PaneField::Flags);
            if (!flags ||
                !helper.Stage(memory, writes, node + PaneField::Flags, *flags & ~PaneField::Visible))
                return;
        }
        const float s = poses[Photo].scale.load();
        // Native bottom-screen photo center is (160,100). Scale around its
        // center, place it above the native dialogue box and apply the entrance rise.
        const NativeInventory::Hook::Affine pose{s,
                                                 0,
                                                 0,
                                                 s,
                                                 200.f - 160.f * s + poses[Photo].x.load(),
                                                 80.f - 100.f * s + poses[Photo].y.load() +
                                                     TravelPixels * (1.f - movement)};
        std::vector<U32> nodes;
        if (!helper.Transform(memory, empty, writes, nodes, pose))
            return;
        const auto empty_nodes = nodes.size();
        auto photo_pose = pose;
        const bool hd_photo = wide && PhotoCapture::layout.load() == layout;
        if (hd_photo) {
            photo_pose.xx = s * 16.f / 15.f;
            photo_pose.tx += 160.f * (s - photo_pose.xx);
        }
        if (!helper.Transform(memory, photo, writes, nodes, photo_pose))
            return;
        if (hd_photo && !helper.PhotoBorder(memory, nodes, writes))
            return;
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            const U32 node = nodes[i];
            const float fade = i >= empty_nodes && photo_pending ? 0.f : progress;
            const auto alpha = memory.Read(node + PaneField::Alpha);
            if (!alpha || !helper.Stage(memory, writes, node + PaneField::Alpha,
                                        std::bit_cast<U32>(std::bit_cast<float>(*alpha) * fade)))
                return;
        }
        for (auto w : writes)
            memory.Write(w.address, w.after);
        frames.back() = std::move(writes);
    }

    template <class Memory>
    U32 Root(Memory& memory, U32 layout, U32 content, U32 sp, bool wide) {
        auto& p = prompts.prompt;
        if (pass != 3 || layout != panel || frames.empty() || frames.back().empty()) {
            p.scratch.frames.emplace_back();
            return content;
        }
        p.panel = panel;
        p.pass = 3;
        p.native_alpha =
            std::bit_cast<float>(memory.Read(all + PaneField::Alpha).value_or(0)) * prompt_progress;
        std::array<ButtonPose, 2> rows{};
        for (unsigned i = 0; i < 2; ++i)
            rows[i] = {poses[i + 1].x.load(), poses[i + 1].y.load(), poses[i + 1].scale.load()};
        OcarinaPrompt::PairPrompt pair{
            {true, 0, 0, 1, 1, 18}, content, {"Confirm", "Return"}, {112, 128}};
        pair.row_poses = &rows;
        pair.fractional = true;
        pair.backdrop_opacity = dimness.load() / 100.f;
        auto root = p.Root(memory, layout, sp, wide, nullptr, &pair);
        return root == layout + 8 ? content : root;
    }

    template <class Memory>
    U32 End(Memory& memory) {
        U32 sp = prompts.prompt.End(memory);
        if (!frames.empty()) {
            for (auto i = frames.back().rbegin(); i != frames.back().rend(); ++i)
                memory.Write(i->address, i->before);
            frames.pop_back();
        }
        return sp;
    }

private:
    using Buckets = NativeInventory::Hook::Buckets;
};
}
