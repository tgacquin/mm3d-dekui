// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <dynarmic/interface/A32/a32.h>
#include "mm3d/rumble_observer.h"

namespace {
using namespace MM3D::Rumble;
void Check(bool condition, const char* reason) {
    if (!condition) throw std::runtime_error(reason);
}
struct Words {
    std::map<std::uint32_t, std::uint32_t> words;
    std::optional<std::uint32_t> Read32OrNullopt(std::uint32_t address) const {
        const auto it = words.find(address);
        if (it == words.end()) return {};
        return it->second;
    }
};

void CheckCues() {
    using namespace std::chrono_literals;
    Mixer mix;
    const Clock::time_point start{};
    for (int i = 0; i < 64; ++i) mix.Request({50, 12, 5}, start);
    mix.Request({255, 12, 5}, start);
    Check(mix.Sample(start) == 50 * 257, "full request buffer");
    mix.Request({200, 10, 5, true}, start);
    mix.Request({10, 3, 10, true}, start);
    Check(mix.Sample(start) == 10 * 257, "weaker override takes priority");
    Check(mix.Sample(start, 0) == 0 && mix.Sample(start, 50) == 10 * 257 / 2,
          "strength applies to the active override");
    Check(mix.Sample(start + 300ms, 25) == 20 * 257 / 4, "strength scales the decaying normal cue");
    Check(mix.Sample(start + 100ms) == 50 * 257, "normal envelope resumes");
    Check(mix.Sample(start + 300ms) == 20 * 257, "60 Hz envelope");
    Check(mix.Sample(start + 1s) == 0, "motors stop");
    Words mem;
    for (unsigned stage = 0; stage < 13; ++stage)
        Check(EventCue(Event::FileProgress, stage, 0, mem).intensity ==
              (stage == 2 || stage == 11 ? 176 : 0), "file progress animation routing");
    const unsigned actor = 0x180000, play = 0x280000, pond = 0x380000;
    const auto cue = [&](Event e, unsigned value = 0) { return EventCue(e, actor, value, mem); };
    Check(!cue(Event::Damage).intensity && !cue(Event::ActorQuake).intensity, "missing actor fields");
    mem.words[actor+0x98] = std::bit_cast<unsigned>(250000.f);
    Check(cue(Event::ActorQuake, 5).intensity == 128, "distance attenuation");
    mem.words[actor+0x30c] = std::bit_cast<unsigned>(65.f);
    mem.words[actor+0x288] = pond;
    mem.words[pond+0x490] = 0x100;
    Check(cue(Event::FishBite, 22).intensity == 60 && cue(Event::FishBite, 22).hold == 66,
          "sinking lure bite duration");
    mem.words[pond+0x490] = 0;
    Check(cue(Event::FishLoach).intensity == 180 && cue(Event::FishLoach).hold == 90, "second bite");
    Check(cue(Event::FishHook).override_request && cue(Event::FishJump).intensity == 255, "hook and jump");

    mem.words[pond+0x494] = 1u << 16;
    int strong = 0, tired = 0;
    for (unsigned frame = 0; frame < 600; ++frame) {
        mem.words[pond+0x4bc] = frame << 16;
        const auto fresh = cue(Event::FishFight, 46), weak = cue(Event::FishFight, 45);
        if (fresh.intensity) {
            Check(frame >= 60 && frame % 12 == 0 && fresh.intensity == 230, "active fight timing");
            ++strong;
        }
        if (weak.intensity) {
            Check(frame % 24 == 0 && weak.intensity == 172, "tired fish");
            ++tired;
        }
    }
    Check(strong > tired && tired > 0, "both fishing fight phases produce pulses");
    mem.words[actor] = 0x17c;
    mem.words[actor+0x98] = 0;
    for (unsigned type : {1u, 2u, 3u}) {
        const unsigned flag = type == 2 ? 5 : 37;
        const unsigned offset = type == 1 ? 0x2314 : type == 2 ? 0x2304 : 0x22f8;
        mem.words[actor+0x1c] = type << 7 | flag;
        Clear();
        for (bool collected : {true, false}) {
            mem.words[play+offset] = collected ? 1u << 5 : 0;
            unsigned count = 0;
            for (unsigned i=1; i<=120; ++i) {
                mem.words[play+0x138] = i;
                count += EventCue(Event::Dowsing, actor, play, mem).intensity > 0;
            }
            Check(collected ? count == 0 : count > 0, "secret pulse respects native scene flags");
        }
    }
    mem.words[actor] = 10u << 16 | 1;
    mem.words[actor+4] = 3u << 24 | 42u << 16 | 30u;
    mem.words[actor+8] = 2;
    mem.words[pond+32] = 10;
    mem.words[play+0x138] = 63;
    const auto script = [&] { return EventCue(Event::Cutscene, actor, pond, mem, play); };
    Check(script().intensity == 42 && script().hold == 3 && script().decay == 2, "cutscene entry");
    mem.words[pond+32] = 11;
    Check(!script().intensity, "cutscene cue occurs once");
    mem.words[actor]++;
    mem.words[play+0x138]++;
    Check(script().intensity == 42, "periodic cutscene cue");
    mem.words[pond+32] = 31;
    Check(!script().intensity, "periodic cue stays in range");

    SecretDetector single, overlap;
    int pulses = 0;
    for (unsigned frame = 0; frame < 180; ++frame) {
        const bool a = single.Update(play, frame, 400);
        const bool b = overlap.Update(play, frame, 20000);
        const bool c = overlap.Update(play, frame, 400);
        Check(a == (b || c) && !(b && c), "overlapping secrets use nearest distance once");
        pulses += a;
    }
    Check(pulses >= 5, "nearby secret pulses repeatedly");
}

struct Guest final : Dynarmic::A32::UserCallbacks, Words {
    Dynarmic::A32::Jit* jit{};
    Site site{0x100c, {0xe2811003, 0xe1a02000, 0xef000000}, Event::Release, 0, 1};
    void PreCodeTranslationHook(bool thumb, std::uint32_t pc, Dynarmic::A32::IREmitter& ir) override {
        if (!thumb && pc == site.pc && Matches(site, *this)) Emit(site, *this, ir);
    }
    std::optional<std::uint32_t> MemoryReadCode(std::uint32_t p) override { return Read32OrNullopt(p); }
    std::uint8_t MemoryRead8(std::uint32_t) override { throw std::runtime_error("unexpected read"); }
    std::uint16_t MemoryRead16(std::uint32_t) override { throw std::runtime_error("unexpected read"); }
    std::uint32_t MemoryRead32(std::uint32_t) override { throw std::runtime_error("unexpected read"); }
    std::uint64_t MemoryRead64(std::uint32_t) override { throw std::runtime_error("unexpected read"); }
    void MemoryWrite8(std::uint32_t, std::uint8_t) override { throw std::runtime_error("unexpected write"); }
    void MemoryWrite16(std::uint32_t, std::uint16_t) override { throw std::runtime_error("unexpected write"); }
    void MemoryWrite32(std::uint32_t, std::uint32_t) override { throw std::runtime_error("unexpected write"); }
    void MemoryWrite64(std::uint32_t, std::uint64_t) override { throw std::runtime_error("unexpected write"); }
    void InterpreterFallback(std::uint32_t, size_t) override { throw std::runtime_error("unexpected fallback"); }
    void CallSVC(std::uint32_t) override { jit->HaltExecution(); }
    void ExceptionRaised(std::uint32_t, Dynarmic::A32::Exception) override { throw std::runtime_error("guest exception"); }
    void AddTicks(std::uint64_t) override {}
    std::uint64_t GetTicksRemaining() override { return 100; }
};

void CheckJit() {
    Guest guest;
    guest.words = {{0x1000,0xe3530000}, {0x1004,0x0a000002}, {0x1008,0xe2840001}};
    for (unsigned i=0; i<3; ++i) guest.words[guest.site.pc+4*i] = guest.site.words[i];
    Check(Matches(guest.site, guest), "match three guest instructions");
    guest.words[0x1010]++;
    Check(!Matches(guest.site, guest), "reject mismatched guest instruction");
    guest.words[0x1010]--;
    Dynarmic::A32::UserConfig config;
    config.callbacks = &guest;
    config.code_cache_size = 16 * 1024 * 1024;
    Dynarmic::A32::Jit jit(config);
    guest.jit = &jit;
    for (const bool active : {true, false}) for (const bool take : {true, false}) {
        enabled.store(active);
        Clear();
        jit.Regs() = {};
        jit.Regs()[1] = 5;
        jit.Regs()[3] = take;
        jit.Regs()[15] = 0x1000;
        jit.SetCpsr(0x10);
        jit.Run();
        Check(jit.Regs()[1] == (take ? 8u : 5u) && jit.Regs()[2] == unsigned(take),
              "instrumented guest retains register values");
        Check((jit.Cpsr() >> 28) == (take ? 2u : 6u), "instrumentation preserves flags");
        Check(Sample() == (take && active ? 65535 : 0), "executed hook sees live register");
    }
    enabled.store(true);
}

void CheckImage(const char* filename) {
    std::ifstream file(filename, std::ios::binary);
    Check(file.good(), "open supported game image");
    for (const auto& site : Sites) {
        file.seekg(site.pc - 0x100000);
        std::array<std::uint32_t,3> words;
        file.read(reinterpret_cast<char*>(words.data()), sizeof(words));
        Check(file.good() && words == site.words && FindSite(site.pc) == &site, "native fingerprint");
    }
    std::cout << std::size(Sites) << " guest instruction sites verified\n";
}
}
int main(int argc, char** argv) {
    try {
        CheckCues();
        CheckJit();
        if (argc == 2) CheckImage(argv[1]);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
