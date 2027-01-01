// SPDX-License-Identifier: GPL-2.0-or-later
#include "mm3d/ocarina_preview.h"

#include <map>
#include <stdexcept>
#include <utility>

namespace {
using namespace MM3D::HoldUpPreview;

void Check(bool ok) {
    if (!ok)
        throw std::runtime_error("Item preview regression");
}

constexpr U32 player = 0x8000000, game = 0x8400000, save = 0x7752d8;
struct Memory {
    std::map<U32, U32> words{
        {save + 60, 48}, {game + 0x20dc, player}, {game + 0x13c, 0x402},
        {player, 0x020000}, {player + 0x1ff, 4}, {player + 0xe14, 0x1fcb34},
        {player + 0x94, 1},
    };
    U32 Read32(U32 addr) const {
        auto it = words.find(addr);
        return it == words.end() ? 0 : it->second;
    }
    U32 Read16(U32 addr) const { return Read32(addr) & 65535; }
    U32 Read8(U32 addr) const { return Read32(addr) & 255; }
    U32 Read32OrNullopt(U32 addr) const { return Read32(addr); }
    void Write8(U32 addr, U32 value) { words[addr] = value; }
    void Write16(U32 addr, U32 value) { words[addr] = value; }
};
} // namespace

int main() {
    Memory m;
    std::array<U32, 16> r{};
    std::array<U32, 64> fp{};
    Hook hook;
    auto run = [&](Site site, Frame frame) {
        r[15] = Sites[site][0] + 4;
        hook.Handle(m, r, fp, site, frame);
        return r[15];
    };
    auto offer = [&](Frame frame) {
        r[0] = save;
        r[4] = player;
        r[6] = game;
        return run(Offer, frame);
    };
    auto message = [&](Frame frame) {
        r[5] = player;
        r[6] = player + 0x900;
        r[7] = game;
        Check(run(Message, frame) == Sites[Message][0] + 4);
    };
    auto grant = [&](const Item& item, bool preview) {
        r[4] = Table + 8 * item.id;
        m.words[r[4]] = item.entry;
        Check(run(Grant, 120) == (preview ? 0x231110 : Sites[Grant][0] + 4));
        Check(r[1] == (item.entry & 255));
    };
    auto draw = [&](U32 model) {
        r[0] = game;
        r[1] = player;
        r[3] = model;
        Check(run(Draw, 125) == Sites[Draw][0] + 4 && r[4] == player);
    };
    auto lower = [&](Frame frame, bool preview) {
        r[4] = player;
        r[6] = game;
        r[7] = player + 0x11e00;
        Check(run(Lower, frame) == (preview ? 0x21cc68 : Sites[Lower][0] + 4));
        if (preview)
            Check(!r[10] && !r[11]);
    };

    // No preview request. Real offers, including chest IDs, keep their native behavior.
    m.words[player + 0x91c] = 0xffff;
    message(100);
    Check(r[0] == 0xffffffff);
    m.words[player + 0x91c] = Items[1].id;
    message(101);
    grant(Items[1], false);
    m.words[player + 0x91c] = 0;
    lower(102, false);

    for (unsigned i = 0; i < std::size(Items); ++i) {
        const auto& item = Items[i];
        const U32 model = item.entry >> 16;
        for (bool missed_cue : {false, true}) {
            m = {};
            Request(i, false, 100);
            Check(offer(101) == 0x22f240 && phase == Phase::Playing);
            Check(r[7] == Table + 8 * item.id && m.Read16(player + 0x91c) == item.id);
            Check(!m.Read32(player + 0x920));
            m.words[player + 0xe14] = 0x21cb10;
            if (!missed_cue)
                m.words[player + 0x11e92] = model;
            message(119);
            Check(r[0] == item.id && m.Read16(player + 0x11e92) == model);
            grant(Items[(i + 1) % std::size(Items)], false);
            grant(item, true);
            Check(hook.textbox);
            draw(model);
            Check(!hook.drawable);
            m.words[player + 0x318] = 0x8002000;
            draw(model + 1);
            Check(!hook.drawable);
            draw(model);
            Check(hook.drawable);
            // The player can keep reading past the old preview timeout.
            for (Frame frame = 130; frame < 1024; ++frame) {
                message(frame);
                Poll(frame);
                Check(phase == Phase::Playing && r[0] == item.id);
            }
            m.Write16(player + 0x91c, 0); // Native dismissal.
            message(1024);
            Check(!r[0] && !m.Read16(player + 0x91c));
            lower(1025, true);
            if (item.id == 150)
                Check(!m.Read16(player + 0x11e92));
            Check(phase == Phase::Finished && !hook.item);
            message(1026);
            grant(item, false);
        }
    }

    m = {};
    Request(0, true, 100);
    m.words[player + 0x1ff] = 3;
    offer(101);
    Check(phase == Phase::Pending && r[0] == 48);
    m.words[player + 0x1ff] = 4;
    m.words[player + 0x920] = 0x8004000;
    offer(102);
    Check(phase == Phase::Pending && !m.Read16(player + 0x91c));
    m.words[player + 0x920] = 0;
    m.words[game + 0xc529] = 20;
    offer(103);
    Check(phase == Phase::Pending);
    Poll(191);
    Check(phase == Phase::Blocked);

    // Returning to idle should release only our own synthetic ID.
    for (bool new_giver : {false, true}) {
        m = {};
        Request(0, true, 100);
        offer(101);
        if (new_giver)
            m.words[player + 0x920] = 0x8004000;
        offer(104);
        Check(phase == Phase::Blocked && !hook.item);
        Check(m.Read16(player + 0x91c) == (new_giver ? Items[0].id : 0));
    }

    for (bool stop : {false, true}) {
        m = {};
        Request(1, true, 100);
        offer(101);
        message(119);
        if (stop)
            Stop(); // Finish this textbox and suppress the grant even after Stop.
        grant(Items[1], true);
        m.words[player + 0x314] = 0x8002000;
        draw(Items[1].entry >> 16);
        m.Write16(player + 0x91c, 0);
        lower(140, true);
        Check(phase == (stop ? Phase::Finished : Phase::Pending));
        Stop();
        Check(phase == Phase::Finished);
    }
    m = {};
    Request(1, true, 100);
    offer(101);
    message(119);
    grant(Items[1], true);
    m.Write16(player + 0x91c, 0);
    lower(130, true);
    Check(phase == Phase::NoModel && !hook.item);
    m = {};
    r[0] = save;
    Check(!MM3D::OcarinaPreview::Start(m, r) && m.words == Memory{}.words);
}
