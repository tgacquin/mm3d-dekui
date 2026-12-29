// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <deque>
#include <mutex>

namespace MM3D::PauseQuit {

using Clock = std::chrono::steady_clock;
inline constexpr float FadeSeconds = .45f;
enum class Phase { Idle, Asking, Fading, Black, Releasing };
// Native MM3D menu effects used by file select and the common menus.
enum class Cue : std::uint32_t {
    Silent = 0,
    Open = 0x0100076c,
    Move = 0x010007a5,
    Decide = 0x010007a7,
    Back = 0x010007a8
};

enum class Input { Touch, StickClicks, IrPad, CirclePadPro, Count };

struct View {
    Phase phase{};
    bool yes{};
    Clock::time_point since{};
    std::uint64_t generation{};

    float Progress(Clock::time_point now, float seconds) const {
        return std::clamp(std::chrono::duration<float>(now - since).count() / seconds, 0.f, 1.f);
    }
};

class Prompt {
public:
    float AudioGain() const {
        return audio_gain.load(std::memory_order_relaxed);
    }

    bool Pad(bool on_page, bool settings_open, std::uint32_t buttons, int x, int y,
             Clock::time_point now = Clock::now()) {
        const std::scoped_lock lock(mutex);
        constexpr unsigned A = 1, B = 2, Start = 8, Right = 16, Left = 32;
        unsigned held = buttons & 0x3fff;
        if (x > 55 || (buttons & (1u << 28)))
            held |= Right;
        if (x < -55 || (buttons & (1u << 29)))
            held |= Left;
        const unsigned pressed = held & ~previous;
        previous = held;
        switch (view.phase) {
        case Phase::Idle:
            if (!on_page || settings_open || !(pressed & Start))
                return false;
            view = {Phase::Asking, false, now};
            ready = false;
            cues.push_back(Cue::Open);
            break;
        case Phase::Asking:
            if (!on_page || (!settings_open && (pressed & B))) {
                if (on_page)
                    cues.push_back(Cue::Back);
                else
                    cues.clear();
                view.phase = Phase::Releasing;
            } else if (!settings_open) {
                if (ready && (pressed & A)) {
                    cues.push_back(view.yes ? Cue::Decide : Cue::Back);
                    view.phase = view.yes ? Phase::Fading : Phase::Releasing;
                    view.since = now;
                } else {
                    const unsigned direction = pressed & (Left | Right);
                    if (ready &&
                        ((direction == Right && !view.yes) || (direction == Left && view.yes))) {
                        view.yes = direction == Right;
                        cues.push_back(Cue::Move);
                    }
                }
            }
            break;
        case Phase::Releasing:
            if (!held && std::abs(x) < 40 && std::abs(y) < 40)
                view = {};
            break;
        case Phase::Fading:
            audio_gain.store(1.f - view.Progress(now, FadeSeconds), std::memory_order_relaxed);
            break;
        case Phase::Black:
            break;
        }
        return true;
    }

    void EnableChoices() {
        const std::scoped_lock lock(mutex);
        ready = view.phase == Phase::Asking;
    }

    void Cancel() {
        const std::scoped_lock lock(mutex);
        if (view.phase == Phase::Asking)
            view.phase = Phase::Releasing;
        cues.clear();
    }

    Cue TakeCue() {
        const std::scoped_lock lock(mutex);
        if (cues.empty())
            return Cue::Silent;
        const auto cue = cues.front();
        cues.pop_front();
        return cue;
    }

    View Snapshot() const {
        const std::scoped_lock lock(mutex);
        auto snapshot = view;
        snapshot.generation = generation;
        return snapshot;
    }

    // HID, touch and the extension controllers poll independently. Require each
    // held input to be released before it can reach the underlying pause page.
    bool Filter(Input input, bool held) {
        const std::scoped_lock lock(mutex);
        bool& latched = suppress[static_cast<unsigned>(input)];
        latched = held && (latched || view.phase != Phase::Idle);
        return latched;
    }

    bool PresentedBlack() {
        const std::scoped_lock lock(mutex);
        if (view.phase != Phase::Fading)
            return false;
        view.phase = Phase::Black;
        audio_gain.store(0.f, std::memory_order_relaxed);
        return true;
    }

    void FinishBlack(bool title_loading = false) {
        const std::scoped_lock lock(mutex);
        if (view.phase == Phase::Black) {
            view.phase = Phase::Releasing;
            if (!title_loading)
                audio_gain.store(1.f, std::memory_order_relaxed);
        }
    }

    void DestinationAudioReady() {
        if (AudioGain() != 0.f)
            return;
        const std::scoped_lock lock(mutex);
        if (view.phase == Phase::Releasing || view.phase == Phase::Idle)
            audio_gain.store(1.f, std::memory_order_relaxed);
    }

    void Reset() {
        const std::scoped_lock lock(mutex);
        view = {};
        audio_gain.store(1.f, std::memory_order_relaxed);
        ++generation;
        ready = false;
        previous = 0;
        cues.clear();
        suppress = {};
    }

private:
    std::atomic<float> audio_gain{1.f};
    mutable std::mutex mutex;
    View view{};
    std::deque<Cue> cues;
    std::uint64_t generation{};
    bool ready{};
    unsigned previous{};
    std::array<bool, static_cast<unsigned>(Input::Count)> suppress{};
};

inline Prompt prompt;
} // namespace MM3D::PauseQuit
