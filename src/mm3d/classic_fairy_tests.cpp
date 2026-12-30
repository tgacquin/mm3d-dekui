// SPDX-License-Identifier: GPL-2.0-or-later
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include "mm3d/classic_fairy_save.h"
#include "mm3d/classic_koume_text.h"
#include "mm3d/defense_text.h"
#include "mm3d/simple_cheats.h"

namespace {
using namespace MM3D::ClassicFairies;
using MM3D::ClassicFairies::Common;
namespace Snapshot = MM3D::NativeSnapshot;
void Check(bool ok, const char* what) {
    if (!ok) {
        std::cerr << what << '\n';
        std::exit(1);
    }
}
constexpr U32 Owner = 0x900000, Base = 0x2000000, Context = 0xb00000, Play = 0xc00000;
constexpr U32 Player = 0xd00000, Writer = 0xe00000, Save = 0xf00000;
struct Memory {
    std::map<U32, U32> words;
    std::optional<U32> Read(U32 at) const {
        const auto it = words.find(at);
        if (it == words.end())
            return {};
        return it->second;
    }
    void Write(U32 at, U32 value) {
        words[at] = value;
    }
    void Load(U32 at, std::span<const std::uint8_t> bytes) {
        for (unsigned i = 0; i < bytes.size(); i += 4) {
            U32 value = 0;
            std::memcpy(&value, bytes.data() + i, std::min<size_t>(4, bytes.size() - i));
            Write(at + i, value);
        }
    }
    void ByteAt(U32 at, U32 value) {
        auto& w = words[at & ~3u];
        auto shift = (at & 3) * 8;
        w = (w & ~(255u << shift)) | (value << shift);
    }
    Memory() {
        for (const auto& site : Sites) {
            Write(site.pc, site.word);
            Write(site.pc + 4, site.next);
        }
        Write(0x3cd7bc, 0xe5d80267);
        Write(0x3cd7ec, 0xe5d70147);
        Write(0x3becd8, 0xe5c01267);
        Write(0x18da54, 0xe1a04000);
        Write(0x72f5c0, Context);
        Write(Context + 0x16c, Play);
        Write(Play + 0x13c, 0x402);
        Write(Play + 0x20dc, Player);
        Write(Play + 0xaac, 0);
        Write(Play + 0x148, 0x23);
        Write(Player + 0x11db0, 0);
        Write(Common + 0x3684, 0);
        Write(0x72a008, 0);
        Write(Common + 0x13c, 0);
        Write(Owner + 4, Base);
        Write(Base, 1);
    }
};

struct Progress {
    unsigned woodfall, snowhead;
};
constexpr Progress AllProgress[]{{0, 0}, {1, 0}, {0, 1}, {1, 1}};

void CheckRewards() {
    Memory m;
    Check(CodeMatches(m), "Complete instruction profile");
    for (const auto& site : Sites) {
        m.Write(site.pc, 0);
        Check(!CodeMatches(m), "Partial hook set rejected");
        m.Write(site.pc, Instruction(site.pc, site.word));
        Check(CodeMatches(m), "Previously installed hooks accepted");
        m.Write(site.pc, site.word);
    }
    Hook hook;
    for (auto [woodfall, snowhead] : AllProgress) {
        for (bool classic : {false, true}) {
            active = classic;
            m.ByteAt(Magic, woodfall);
            m.ByteAt(Magic - 1, 1);
            m.ByteAt(Spin, 0xa9 | (snowhead << 1));
            const auto before = m.words;
            const auto magic = classic ? snowhead : woodfall;
            const auto spin = classic ? woodfall : snowhead;
            for (unsigned i = 0; i < std::size(Sites); ++i) {
                const auto& site = Sites[i];
                const auto svc = Instruction(site.pc, site.word);
                Check(svc == (0xef000000u | (FirstSVC + i)), "Unique hook dispatch");
                if (site.action == Action::Update)
                    continue;
                std::array<U32, 16> regs{};
                const auto addr = site.action == Action::SpinRead ? Spin : Magic;
                regs[(site.word >> 16) & 15] = addr - (site.word & 4095);
                hook.Handle(m, regs, i);
                const U32 out = regs[(site.word >> 12) & 15];
                if (site.action == Action::MagicRead)
                    Check(out == magic, "Gameplay and HUD magic");
                if (site.action == Action::SpinRead)
                    Check(out == (0xa9 | (spin << 1)), "Only the spin bit changes");
                if (site.action == Action::FountainTarget)
                    Check(regs[1] == Capacity(classic ? snowhead : 1), "Fountain fill");
            }
            Check(before == m.words, "No permanent flags or dungeon counters changed");
            MM3D::SimpleCheats::FillMagic(m);
            Check(Byte(m, Common + MeterFill) == Capacity(magic),
                  "Refill respects current capacity");
        }
    }
    active = false;
}

void CheckToggle() {
    Memory m;
    Hook hook;
    hook.available = true;
    hook.text.self = Owner;
    hook.text.base = Base;
    hook.text.edits.push_back({Base, 1, 2});
    m.ByteAt(Magic, 1);
    m.ByteAt(Spin, 0);
    m.Write(Common + 0x13c, 0x60021234);
    enabled = true;
    for (auto [at, blocked] : std::array<std::pair<U32, U32>, 5>{{{Play + 0x148, 0x26},
                                                                  {Play + 0xaac, 1},
                                                                  {Common + 0x3684, 8},
                                                                  {0x72a008, 2},
                                                                  {Player + 0x11db0, 0x20000}}}) {
        const auto previous = m.Read(at);
        m.Write(at, blocked);
        hook.Update(m, true);
        Check(!active && status == Status::Pending && m.Read(Base) == 1, "Defer in unsafe states");
        m.Write(at, *previous);
    }
    for (int repeat = 0; repeat < 3; ++repeat) {
        enabled = true;
        hook.Update(m, true);
        Check(active && m.Read(Base) == 2 && m.Read(Common + 0x13c) == 0x30001234,
              "Shrink and clamp");
        m.ByteAt(Common + MeterSize, 1);
        enabled = false;
        m.Write(Play + 0x148, 0x26);
        hook.Update(m, true);
        Check(active && m.Read(Base) == 2, "Dismissing option inside fountain waits");
        m.Write(Play + 0x148, 0x23);
        hook.Update(m, true);
        Check(!active && m.Read(Base) == 1 && m.Read(Common + 0x13c) == 0x30001234,
              "No free magic");
        m.ByteAt(Common + MeterSize, 2);
    }
    m.ByteAt(Magic, 0);
    m.ByteAt(Common + MeterSize, 1);
    enabled = true;
    hook.Update(m, true);
    m.ByteAt(Spin, 2);
    hook.Update(m, true);
    Check(Byte(m, Common + MeterSize) == 0, "Snowhead unlock starts meter expansion");
    m.ByteAt(Common + MeterSize, 2);
    m.ByteAt(Common + MeterFill, 96);
    enabled = false;
    hook.Update(m, true);
    Check(Byte(m, Common + MeterFill) == 48, "Disable Snowhead-only double magic safely");
    enabled = true;
    hook.Update(m, true);
    m.ByteAt(Common + MeterSize, 2);
    m.ByteAt(Common + MeterFill, 96);
    m.Write(Base, 99);
    enabled = false;
    hook.Update(m, true);
    Check(!active && status == Status::Unsupported && Byte(m, Common + MeterFill) == 48 &&
              m.Read(Base) == 99,
          "Lost archive ownership safely disables the swap");
    hook.available = true;
    hook.text.swapped = false;
    enabled = true;
    hook.Update(m, true);
    Check(!active && m.Read(Base) == 99, "Unrecognized text never overwritten");
    enabled = false;
}

void CheckSaves() {
    for (auto [woodfall, snowhead] : AllProgress) {
        for (bool owl : {false, true}) {
            std::vector<std::uint8_t> snapshot(Snapshot::Size);
            std::memcpy(snapshot.data(), "MJR\x08\x18\x36\x01\x00", 8);
            snapshot[0x351e] = owl;
            for (auto offset : {0u, CycleBackup}) {
                snapshot[offset + HasMagic] = 1;
                snapshot[offset + Woodfall] = woodfall;
                snapshot[offset + Spin - Common] = 0xb1 | (snowhead << 1);
                snapshot[offset + MeterSize] = 1 + snowhead;
                snapshot[offset + MeterFill] = Capacity(snowhead);
            }
            snapshot[MeterMax] = snapshot[MeterTarget] = Capacity(snowhead);
            auto crc = Snapshot::Checksum(snapshot);
            snapshot[Snapshot::ChecksumOffset] = crc;
            snapshot[Snapshot::ChecksumOffset + 1] = crc >> 8;
            Memory m;
            m.Load(Common, snapshot);
            m.Load(Save, snapshot);
            m.Write(Writer + 8, Save);
            const auto original = m.words;
            active = false;
            PrepareSave(m, Writer);
            Check(original == m.words, "Vanilla saves unchanged");
            active = true;
            m.Write(Writer + 8, Common);
            PrepareSave(m, Writer);
            m.Write(Writer + 8, Save);
            Check(original == m.words, "Reject writes into live data");

            const U32 checksum = Common + Snapshot::ChecksumOffset;
            m.Write(checksum, original.at(checksum) ^ 1);
            PrepareSave(m, Writer);
            m.Write(checksum, original.at(checksum));
            Check(original == m.words, "Leave unrelated file copies alone");

            PrepareSave(m, Writer);
            if (woodfall == snowhead)
                Check(original == m.words, "Neither/both saves unchanged");
            auto saved = snapshot;
            for (unsigned i = 0; i < saved.size(); i += 4) {
                const auto word = *m.Read(Save + i);
                std::memcpy(saved.data() + i, &word, 4);
                Check(m.Read(Common + i) == original.at(Common + i), "Live file remains untouched");
            }
            Check(Snapshot::Valid(saved), "Native checksum");
            for (auto offset : {0u, CycleBackup}) {
                Check(saved[offset + Woodfall] == woodfall &&
                          saved[offset + Spin - Common] == (0xb1 | (snowhead << 1)),
                      "Native ownership preserved");
                Check(saved[offset + MeterSize] == 1 + woodfall &&
                          saved[offset + MeterFill] <= Capacity(woodfall),
                      "Portable meter");
            }
            Check(saved[0x351e] == owl, "Owl/cycle unchanged");
            saved.back() ^= 1;
            const auto invalid = saved;
            Check(!NormalizeSnapshot(saved) && saved == invalid, "Never bless damaged data");
        }
    }
    active = false;
}

void CheckKoumeNotices() {
    namespace K = MM3D::ClassicKoume;
    for (U32 style : {0u, 0x60u}) {
        Memory m;
        K::Text text;
        MM3D::RewardHistory history;
        history.SelectSlot(0);
        history.koume_swapped = true;
        m.Write(K::Slot, 0);
        m.Write(Owner+8, Base+16);
        m.Write(Owner+12, 64);
        m.Write(Owner+16, 20);
        m.Write(Base, 0x47534d47);
        m.Write(Base+4, 1);
        m.Write(Base+8, 2);
        constexpr U32 cruise = Base+16, grave = cruise+20;
        for (U32 entry : {cruise, grave}) {
            m.Write(entry, entry == cruise ? K::CruiseNotice : K::GraveNotice);
            m.Write(entry+8, (entry == cruise ? 0x120000 : 0x700000) | style);
            m.Write(entry+12, entry == cruise ? 56 : 60);
            m.Write(entry+16, 4);
        }
        m.Write(Base+56, 0x7f);
        m.Write(Base+60, 0x7f);
        const auto before = m.words;
        text.Message(m, Owner, K::CruiseNotice, {});
        Check(m.words == before, "unclaimed rewards leave popup icons alone");
        text.Message(m, Owner, K::GraveNotice, history);
        text.Message(m, Owner, K::CruiseNotice, history);
        Check(m.Read(cruise+8) == (0x700000 | style) && m.Read(grave+8) == (0x120000 | style),
              "either popup can come first and both keep their style");
        m.Write(K::Slot, 1);
        text.Message(m, Owner, K::CruiseNotice, history);
        m.Write(K::Slot, 0);
        Check(m.words == before, "a different save sees the original icons");
        m.Write(grave+8, 0xcc0000 | style);
        text.Message(m, Owner, K::CruiseNotice, history);
        Check(m.Read(cruise+8) == (0x120000 | style) && m.Read(grave+8) == (0xcc0000 | style),
              "an unknown icon prevents a partial swap");
    }
}

// Optional integration check using a local, unmodified GMSG.
void CheckCruiseScore() {
    namespace K = MM3D::ClassicKoume;
    Memory m;
    K::Text text;
    constexpr U32 entry = Base + 16, note = Base + 36;
    m.Write(Owner + 8, entry);
    m.Write(Owner + 12, 40);
    m.Write(Owner + 16, 20);
    m.Write(Base, 0x47534d47);
    m.Write(Base + 4, 1);
    m.Write(Base + 8, 1);
    m.Write(entry, K::CruiseText);
    m.Write(entry + 12, note - Base);
    m.Write(entry + 16, 4);
    constexpr U32 record = MM3D::GuestAddress::KoumeRecordWord;
    for (auto [normal, hard] : {std::pair{0x002b3032u, 0x002b3033u}, // 20+
                                std::pair{0xff10ff12u, 0xff10ff13u}}) { // ２０
        m.Write(note, normal);
        MM3D::KoumeTargets::enabled = true;
        m.Write(record, 29 << 16);
        text.Message(m, Owner, K::CruiseText, {});
        Check(m.Read(note) == normal, "earlier win below 30 keeps its original note");
        m.Write(record, 30 << 16);
        const auto before = m.words;
        text.Message(m, Owner, K::CruiseText, {});
        Check(m.Read(note) == hard, "30 hits updates the completed note");
        MM3D::KoumeTargets::enabled = false;
        text.Message(m, Owner, K::CruiseText, {});
        Check(m.words == before, "turning difficulty off restores the note but keeps the record");
    }
}

void CheckKoumeNotes(Memory& m, U32 size) {
    namespace K = MM3D::ClassicKoume;
    K::Text text;
    MM3D::RewardHistory history;
    history.SelectSlot(0);
    history.koume_swapped = true;
    m.Write(K::Slot, 0);
    auto before = m.words;
    auto count = *m.Read(Base + 8);
    const auto cruise = Text::ReadRow(m, Base, size, count, K::CruiseNotice).value().entry;
    const auto grave = Text::ReadRow(m, Base, size, count, K::GraveNotice).value().entry;
    text.Message(m, Owner, K::CruiseNotice, history);
    Check(m.Read(cruise+8) == 0x700060 && m.Read(grave+8) == 0x120060,
          "actual notebook notification rows use the swapped reward icons");
    std::vector<Text::Row> rows;
    for (U32 id = K::CruiseText; id <= K::GraveText; ++id)
        rows.push_back(Text::ReadRow(m, Base, size, count, id).value());
    text.Message(m, Owner, K::GraveText, history);
    Check(text.archive.swapped && m.words != before, "Koume reward notes switched");
    auto read = [&](U32 at) { return (*m.Read(at & ~3u) >> (8 * (at & 3))) & 255; };
    for (auto& row : rows) {
        auto offset = *m.Read(row.entry + 12), length = *m.Read(row.entry + 16);
        Check(offset % 2 == 0 && length % 2 == 0 && offset + length <= size, "note bounds");
        std::string result;
        for (U32 i = 0; i < length; ++i) result.push_back(char(read(Base + offset + i)));
        if (&row == &rows.front() || &row == &rows.back()) {
            Check(result != row.bytes, "each prize changed");
            if (row.bytes.starts_with("You "))
                Check(result.find(&row == &rows.front() ? "Piece of Heart" : "empty bottle") !=
                      std::string::npos, "English note names the correct prize");
        } else {
            Check(result == row.bytes, "unrelated Event Note preserved");
        }
    }
    text.Message(m, Owner, K::CruiseText, {});
    text.Message(m, Owner, K::GraveNotice, {});
    Check(m.words == before, "stock save restores exact original notes and icons");
    constexpr U32 record = MM3D::GuestAddress::KoumeRecordWord;
    m.Write(record, 30 << 16);
    for (bool swap : {false, true}) {
        history.koume_swapped = swap;
        text.Message(m, Owner, K::CruiseText, history);
        const auto normal = m.words;
        const auto at = Base + rows.front().offset;
        MM3D::KoumeTargets::enabled = true;
        text.Message(m, Owner, K::GraveText, history);
        std::string note;
        for (U32 i = 0; i < *m.Read(rows.front().entry + 16); ++i)
            note.push_back(char(read(at + i)));
        Check(note.find("30") != std::string::npos || note.find("più di 29") != std::string::npos ||
                  note.find("\x13\xff\x10\xff") != std::string::npos, "localized hard cruise score");
        MM3D::KoumeTargets::enabled = false;
        text.Message(m, Owner, K::CruiseText, history);
        Check(m.words == normal, "turning off hard mode preserves the selected reward");
    }
    text.Message(m, Owner, K::CruiseText, {});
    m.words.erase(record);
    Check(m.words == before, "score and reward edits are reversible together");
    auto at = Base + rows.front().offset;
    m.Write(at, *m.Read(at) ^ 1);
    auto modified = m.words;
    K::Text unknown;
    unknown.Message(m, Owner, K::CruiseText, history);
    Check(m.words == modified, "leave unrecognized translations alone");
    m.words = std::move(before);
}

void CheckDefense(Memory& m, U32 size, bool chinese = false) {
    namespace D = MM3D::DefenseText;
    const auto before = m.words;
    D::Hook hook;
    hook.Message(m, Owner, D::Reward, false, chinese);
    Check(before == m.words, "Original defense text when disabled");
    hook.Message(m, Owner, D::Note, true, chinese);
    Check(hook.archive.swapped, "Both localized defense messages fit their original storage");
    for (auto id : {D::Reward, D::Note}) {
        const auto row = Text::ReadRow(m, Base, size, *m.Read(Base + 8), id);
        const bool japanese = m.Read(Base + 12) == 1;
        Check((row && row->bytes.find(japanese ? "\x12\xff\x15\xff\x05\xff" : "25%") != std::string::npos) ||
              (row && row->bytes.find("25 %") != std::string::npos), "Localized 25 percent reduction");
    }
    hook.Message(m, Owner, D::Reward, false, chinese);
    Check(before == m.words, "Disabling restores both original messages");
}

void CheckDefenseEncoding() {
    namespace D = MM3D::DefenseText;
    std::string unknown = "custom", note = "note";
    Check(!D::Rewrite(unknown, note, false) && unknown == "custom" && note == "note",
          "Unrecognized text is untouched");
    Memory m;
    m.Write(Owner + 8, Base + 16);
    m.Write(Owner + 12, 512);
    m.Write(Owner + 16, 20);
    m.Write(Base, 0x47534d47);
    m.Write(Base + 4, 1);
    m.Write(Base + 8, 2);
    m.Write(Base + 12, 2);
    for (unsigned i : {0, 1}) {
        const U32 entry = Base + 16 + 20 * i;
        m.Write(entry, i ? D::Note : D::Reward);
        m.Write(entry + 12, 64 + i * 192);
        m.Write(entry + 16, 192);
        for (U32 off = 0; off < 192; off += 4) m.Write(Base + 64 + i * 192 + off, 0);
    }
    m.Write(Base + 64, 0x0027007f);
    m.Write(Base + 80, 0x0029007f);
    m.Write(Base + 84, 10);
    CheckDefense(m, 512, true);
    m.Write(Base + 52, 8);
    D::Hook hook;
    const auto before = m.words;
    hook.Message(m, Owner, D::Reward, true, true);
    Check(before == m.words, "Short Notebook row prevents a partial defense edit");
}

void CheckArchive(std::istream& stream, bool defense_only = false) {
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(stream), {}};
    Memory m;
    m.Load(Base, bytes);
    m.Write(Owner + 8, Base + 16);
    m.Write(Owner + 12, bytes.size());
    m.Write(Owner + 16, 20);
    CheckDefense(m, bytes.size());
    if (defense_only) return;
    CheckKoumeNotes(m, bytes.size());
    const auto before = m.words;
    Hook hook;
    hook.Message(m, Owner);
    Check(hook.available, "Recognized dialogue and Notebook");
    enabled = true;
    hook.Update(m, false);
    Check(active && m.words != before, "Text switched");
    enabled = false;
    hook.Update(m, false);
    Check(!active && m.words == before, "Exact archive restoration");

    // A saved preference must not activate the swap if even one message
    // changed. Keep the original IDs, offsets and sizes intact.
    enabled = true;
    for (U32 id : {0x595, 0x5a3, 0x5162, 0x5163, 0xca, 0xcc}) {
        const auto row = Text::ReadRow(m, Base, bytes.size(), *m.Read(Base + 8), id);
        Check(row.has_value(), "Find original reward message");
        const auto at = Base + row->offset;
        const auto original = *m.Read(at);
        m.Write(at, original ^ 1);
        const auto modified = m.words;
        Hook unsupported;
        unsupported.Message(m, Owner);
        unsupported.Update(m, false);
        Check(!unsupported.available && status == Status::Unsupported && !active &&
                  m.words == modified, "Reject modified reward text without touching the archive");
        m.Write(at, original);
    }
    enabled = false;
}
} // namespace
int main(int argc, char** argv) {
    CheckRewards();
    CheckToggle();
    CheckSaves();
    CheckKoumeNotices();
    CheckCruiseScore();
    CheckDefenseEncoding();
    const bool defense_only = argc > 1 && std::string_view(argv[1]) == "--defense";
    for (int i = defense_only ? 2 : 1; i < argc; ++i) {
        if (std::string(argv[i]) == "-")
            CheckArchive(std::cin);
        else {
            std::ifstream file(argv[i], std::ios::binary);
            std::cout << argv[i] << std::endl;
            CheckArchive(file, defense_only);
        }
    }
    std::cout << "Fairy reward, meter, toggle and snapshot checks passed\n";
}
