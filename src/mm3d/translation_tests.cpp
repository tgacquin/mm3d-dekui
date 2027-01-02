// SPDX-License-Identifier: GPL-2.0-or-later
#include "mm3d/translation.h"
#include "mm3d/beaver_race_text.h"
#include "mm3d/doggy_racetrack_text.h"
#include "mm3d/notebook_popups.h"
#include "mm3d/boss_titles.h"
#include "mm3d/classic_bombers.h"
#include "mm3d/classic_well.h"
#include "mm3d/classic_anju_dialogue.h"
#include "mm3d/classic_deku_palace.h"
#include "mm3d/classic_koume_text.h"
#include "mm3d/classic_stone_mask_resources.h"
#include "mm3d/classic_spider_house_dialogue.h"
#include "mm3d/classic_tatl_dialogue.h"
#include "mm3d/classic_well_dialogue.h"
#include "mm3d/classic_bomber_fan.h"
#include "common/hash.h"
#include "mm3d/hud_sampling.h"
#include "mm3d/game_folder.h"
#include "mm3d/hd_font.h"
#include "mm3d/counter_font.h"
#include "mm3d/prompt_text.h"
#include "mm3d/single_screen_text.h"
#include "mm3d/classic_double_time.h"
#include "mm3d/prices.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtEndian>
#include <cstdlib>
#include <iostream>

namespace T = MM3D::Translation;
namespace Bombers = MM3D::ClassicBombers;
namespace Popups = MM3D::NotebookPopups;
using T::U32;
void Check(bool ok, const char* reason) {
    if (!ok) { std::cerr << reason << '\n'; std::exit(1); }
}
QByteArray Read(const QString& path) {
    QFile f(path); Check(f.open(QIODevice::ReadOnly), "read fixture"); return f.readAll();
}
void Write(const QString& path, const QByteArray& bytes) {
    Check(QDir().mkpath(QFileInfo(path).absolutePath()), "fixture directory");
    QFile f(path); Check(f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size(), "write fixture");
}
U32 Word(const QByteArray& bytes, U32 offset) { return qFromLittleEndian<U32>(bytes.constData() + offset); }
void Put(QByteArray& bytes, U32 offset, U32 value) { qToLittleEndian(value, bytes.data() + offset); }
QByteArray Synthetic(const QByteArray& sample = "translated-", bool bombers = false, bool notebook = false) {
    std::map<U32, std::pair<U32,U32>> ids{{0x0008,{0x3fffffff,0}}, {0xc01,{0x3fffffff,0xff0001}},
                                       {0x1b8a,{0x3fffffff,0}}, {MM3D::OwlSword::WaterfallId,{0x3fffffff,0xff0300}}};
    for (const auto& r : MM3D::SingleScreenText::Replacements) ids.emplace(r.id, std::pair{0x3fffffffu,0u});
    for (const auto& r : MM3D::Prices::Messages) ids.emplace(r.id, std::pair{r.metadata,0u});
    if (notebook) {
        for (const auto id : Popups::notices) {
            if (!id) continue;
            const auto style = id == 0x2169 ? 0x360u : (id == 0x2151 || id >= 0x4e47) ? 0u : 0x60u;
            ids[id] = {0x3fffffff, 0xcc0000 | style};
        }
        for (U32 id = 0x52d1; id <= 0x530e; ++id)
            ids[id] = {0x3fffffff, 0xff0060};
    }
    if (bombers) {
        for (const U32 id : {0x70d, 0x70e, 0x737, 0x73e, 0x73f, 0x741, 0x742, 0x2053})
            ids[id] = {0x3fffffff, 0xff0000};
        ids[0x740] = ids[0x70c] = {0x3fffffff, 0xff1001};
        ids[0x738] = {0x3fffffff, 0xff0001};
        ids[0x50] = {0x3fffffff, 0x6d1020};
        ids[0x2163] = {0x3fffffff, 0xcc0060};
        for (U32 id = 0x8000; ids.size() < Bombers::OriginalCount; ++id)
            ids.emplace(id, std::pair{0x3fffffffu, 0u});
    }
    QByteArray bytes(16 + ids.size() * 20, '\0');
    Put(bytes,0,0x47534d47); Put(bytes,4,1); Put(bytes,8,U32(ids.size())); Put(bytes,12,8);
    U32 row = 16;
    for (const auto& [id, attrs] : ids) {
        Put(bytes,row,id); Put(bytes,row+4,attrs.first); Put(bytes,row+8,attrs.second);
        QByteArray text = id == 0x09e3 ? QByteArray("Foto: \x7f\0%\0 \0!\x7f\0\0",16)
            : sample + QByteArray::number(id) + QByteArray("\x7f\0\0\0",4);
        if (notebook && Popups::IsRumor(id)) {
            text = QByteArray::fromHex("7f003200c1070001e9007f00310000007f000000");
            text.append((id % 7) * 2, '\0');
        } else if (notebook && id && std::find(std::begin(Popups::notices), std::end(Popups::notices),
                                               id) != std::end(Popups::notices)) {
            text = QByteArray::fromHex("e9007f0000000000");
        }
        if (id == Bombers::NotebookRules) {
            const auto rules = Bombers::Dialogue::Encode({id, "1. Open\f2. Share\f3. Explore"});
            text = QByteArray(reinterpret_cast<const char*>(rules.data()), rules.size());
        }
        const auto size = (text.size()+1)&~1;
        Put(bytes,row+12,U32(bytes.size())); Put(bytes,row+16,U32(size));
        bytes.append(text); if (text.size()!=size) bytes.append('\0'); row+=20;
    }
    return bytes;
}
struct Memory {
    static constexpr U32 Base=0x200000, Self=0x180000;
    QByteArray bytes;
    U32 denied=0;
    unsigned writes=0;
    explicit Memory(QByteArray data):bytes(std::move(data)) {}
    std::optional<U32> Read(U32 at) const {
        if (at==denied) return {};
        if (at==MM3D::ClassicKoume::Slot) return 0;
        if (at==MM3D::GuestAddress::KoumeRecordWord) return 30u << 16;
        if (at==Self+4) return Base;
        if (at==Self+8) return Base+16;
        if (at==Self+12) return U32(bytes.size());
        if (at==Self+16) return 20;
        if (at<Base || at-Base+4>bytes.size()) return {};
        return Word(bytes,at-Base);
    }
    void Write(U32 at,U32 value) {
        Check(Read(at).has_value() && at>=Base,"write to invalid memory");
        Put(bytes,at-Base,value); ++writes;
    }
    U32 Row(U32 id) const {
        for (U32 i=0;i<Word(bytes,8);++i) if ((Word(bytes,16+i*20)&65535)==id) return 16+i*20;
        std::abort();
    }
};
void CheckBeaverRaceText(const QByteArray& original, MM3D::FanText::Language fan) {
    namespace Race = MM3D::BeaverRaceText;
    Race::Hook hook;
    Memory m(original);
    hook.Message(m, Memory::Self, false, fan);
    Check(!m.writes, "normal beaver races keep their dialogue");
    hook.Message(m, Memory::Self, true, fan);
    Check(m.writes && hook.archive.swapped, "all seven beaver rule messages fit");
    for (auto id : Race::Rules) {
        const U32 entry = m.Row(id);
        const auto offset = Word(original, entry + 12);
        const auto old = original.mid(offset, Word(original, entry + 16));
        const auto text = m.bytes.mid(offset, Word(m.bytes, entry + 16));
        const int seconds = id == 0x10d1 || id == 0x10d4 ? 31 : id == 0x10e8 ? 25 :
                            id == 0x10fa || id == 0x1107 ? 29 : 21;
        const bool japanese = Word(original, 12) == 1;
        QByteArray digits;
        for (char digit : QByteArray::number(seconds)) {
            if (japanese) {
                digits.append(char(0x10 + digit - '0'));
                digits.append(char(0xff));
            } else {
                digits.append(digit);
            }
        }
        Check(text.count(digits) == (id == 0x10e8 ? 2 : 1), "correct start time per beaver and round");
        Check(Race::Localize(Word(original, 12), fan).timer.find('\n') == std::string_view::npos,
              "beaver dialogue gives only the starting time");
        const int prefix = id == 0x10d4 ? old.indexOf(QByteArray::fromHex("7f000200")) + 4 : 8;
        const auto end = old.indexOf(QByteArray::fromHex("3100"), prefix);
        Check(text != old && text.size() <= old.size() && text.startsWith(old.left(prefix)) &&
                  end >= prefix && text.endsWith(old.mid(end)),
              "keep the beaver voice, bottle offer and race continuation");
    }
    hook.Message(m, Memory::Self, false, fan);
    Check(m.bytes == original, "restore all beaver dialogue byte for byte");
}

void CheckBeaverRaceLocales() {
    namespace Race = MM3D::BeaverRaceText;
    namespace Fan = MM3D::FanText;
    constexpr U32 count = std::size(Race::Rules), header = 16 + count * 20, capacity = 256;
    QByteArray bytes(header + count * capacity, 0);
    Put(bytes, 0, 0x47534d47); Put(bytes, 4, 1); Put(bytes, 8, count);
    for (U32 i = 0; i < count; ++i) {
        const U32 row = 16 + i * 20, offset = header + i * capacity;
        Put(bytes, row, Race::Rules[i]);
        Put(bytes, row + 12, offset); Put(bytes, row + 16, capacity);
        Put(bytes, offset, 0x32007f);
        Put(bytes, offset + 4, i < 2 ? 0x01000370 : 0x0100036f);
        if (i == 1)
            Put(bytes, offset + 12, 0x2007f);
        Put(bytes, offset + capacity - 12, 0x31007f);
        Put(bytes, offset + capacity - 8, 1);
        Put(bytes, offset + capacity - 4, 0x7f);
    }
    for (U32 language : {1, 2, 4, 8, 16, 32, 64, 128, 256}) {
        Put(bytes, 12, language);
        CheckBeaverRaceText(bytes, Fan::Off);
    }
    Put(bytes, 12, 2);
    for (unsigned fan = 1; fan < Fan::Count; ++fan)
        CheckBeaverRaceText(bytes, static_cast<Fan::Language>(fan));
    Put(bytes, header + (count - 1) * capacity, 0);
    Memory m(bytes);
    Race::Hook hook;
    hook.Message(m, Memory::Self, true, Fan::Off);
    Check(!m.writes, "unknown beaver dialogue prevents partial edits");
}

void CheckDogRaceText(const QByteArray& original, MM3D::FanText::Language fan) {
    namespace D = MM3D::DoggyRacetrackText;
    Memory m(original);
    D::Hook hook;
    hook.Message(m, Memory::Self, false, fan);
    Check(!m.writes, "normal racetrack leaves messages untouched");
    hook.Message(m, Memory::Self, true, fan);
    Check(m.writes && hook.archive.swapped, "both racetrack rule messages fit");
    const auto writes = m.writes;
    hook.Message(m, Memory::Self, true, fan);
    Check(m.writes == writes, "no repeated race message writes");
    for (const auto id : {D::Sign, D::Rules}) {
        const auto row = m.Row(id);
        const U32 offset = Word(original, row + 12);
        const auto old = original.mid(offset, Word(original, row + 16));
        const auto text = m.bytes.mid(offset, Word(m.bytes, row + 16));
        const auto page = old.indexOf(QByteArray::fromHex("7f000200"));
        Check(page >= 0 && text.startsWith(old.left(page + 4)) && text != old,
              "keep the track title and Mamamu Yan's voiced opening");
        if (id == D::Sign) {
            const auto pageBreak = QByteArray::fromHex("7f000200");
            Check(text.count(pageBreak) == 3 &&
                      text.mid(page + 4).count(QByteArray::fromHex("310001007f000200")) == 2,
                  "four racetrack sign pages with native continuation commands");
            if (Word(original, 12) == 1 && old.contains(QByteArray::fromHex("7f003b00"))) {
                Check(text.contains(QByteArray::fromHex("11ff5eff13ff")) &&
                          !text.contains(QByteArray::fromHex("5eff15ff")) &&
                          text.count(QByteArray::fromHex("7f003b00")) ==
                              old.count(QByteArray::fromHex("7f003b00")),
                      "Japanese sign keeps furigana and ends the payout range at third");
            }
            if (!fan && (Word(original, 12) == 2 || Word(original, 12) == 16)) {
                const auto payouts = text.indexOf(pageBreak, page + 4);
                const auto bonus = text.lastIndexOf(pageBreak);
                const auto entry = text.mid(page + 4, payouts - page - 4);
                const auto table = text.mid(payouts + 4, bonus - payouts - 4);
                Check(entry.contains("places first through third.") && entry.contains("10 Rupees"),
                      "sign keeps entry instructions and the minimum bet");
                Check(table.contains("1st: Triple your bet") && table.contains("2nd: Double your bet") &&
                          table.contains("3rd: Keep your bet") && !table.contains("5th"),
                      "sign keeps the payout table and limits refunds to third");
                Check(text.mid(bonus).contains("Finish 1st") && text.mid(bonus).contains("150 Rupees"),
                      "sign explains both bonus requirements on its last page");
            }
        }
        Check(text.endsWith(QByteArray::fromHex(id == D::Sign ? "310000007f000000" : "2b0001007f000000")),
              "sign closes and host continues to betting");
        Check(text.contains(Word(original, 12) == 1 ? QByteArray::fromHex("11ff15ff10ff") : QByteArray("150")),
              "localized prize requirement");
    }
    hook.Message(m, Memory::Self, false, fan);
    Check(m.bytes == original, "restore original racetrack messages byte for byte");
}

void CheckDogRaceLocales() {
    namespace D = MM3D::DoggyRacetrackText;
    namespace Fan = MM3D::FanText;
    constexpr U32 rowSize = 768; // Four pages, including multi-byte fan translations.
    QByteArray bytes(56 + 2 * rowSize, 0);
    Put(bytes, 0, 0x47534d47); Put(bytes, 4, 1); Put(bytes, 8, 2);
    for (U32 i = 0; i < 2; ++i) {
        const U32 row = 16 + 20 * i, offset = 56 + i * rowSize;
        Put(bytes, row, i ? D::Rules : D::Sign);
        Put(bytes, row + 12, offset); Put(bytes, row + 16, rowSize);
        Put(bytes, offset + 8, 0x2007f);
    }
    for (U32 language : {1, 2, 4, 8, 16, 32, 64, 128, 256}) {
        Put(bytes, 12, language);
        CheckDogRaceText(bytes, Fan::Off);
    }
    Put(bytes, 12, 2);
    for (unsigned fan = 1; fan < Fan::Count; ++fan)
        CheckDogRaceText(bytes, static_cast<Fan::Language>(fan));
    Put(bytes, 52, 16); // Insufficient space in the second row.
    Memory m(bytes);
    D::Hook hook;
    hook.Message(m, Memory::Self, true, Fan::Off);
    Check(m.writes == 0, "leave both racetrack rows alone if one cannot fit");
}

void Dispatch(Memory& m,U32 id,T::Kind kind,unsigned variant) {
    switch (kind) {
    case T::Kind::Controls:
        if (id==0x1b94) MM3D::ClassicDoubleTime::enabled.store(variant!=0);
        MM3D::SingleScreenText::enabled.store(variant!=0);
        MM3D::StickControls::enabled.store(variant==2);
        Check(MM3D::SingleScreenText::Apply(m,Memory::Self,id),"control dispatch"); break;
    case T::Kind::Owl:
        if (id == MM3D::OwlSword::WaterfallId) {
            MM3D::OwlSword::enabled = variant != 0;
            Check(MM3D::SingleScreenText::Apply(m,Memory::Self,id),"waterfall owl dispatch");
            break;
        }
        MM3D::ClassicSaving::enabled.store(variant==1);
        MM3D::ClassicSaving::resume_text_active.store(variant==2);
        Check(MM3D::SingleScreenText::Apply(m,Memory::Self,id),"owl dispatch"); break;
    case T::Kind::Song:
        Check(MM3D::ClassicDoubleTime::Text(m,Memory::Self,int(variant)-1),"song dispatch"); break;
    case T::Kind::Price: MM3D::Prices::Message(m,Memory::Self,id,variant+1); break;
    }
}
void Exercise(const std::string& directory) {
    const auto mounted=T::Mount(directory);
    Check(!mounted.empty(),"mount translation");
    const auto pack=T::active.load();
    for (const auto& [language,archive] : pack->archives) {
        const auto slot=language==2?"use.gmsg":language==4?"usf.gmsg":"uss.gmsg";
        const auto bytes=Read(QString::fromStdString(mounted)+"message/us/"+slot);
        Check(Word(bytes,12)==language,"slot header normalized");
        for (const auto& [id,e] : archive.entries) {
            Memory m(bytes); Check(T::Owns(m,Memory::Self),"owns prepared archive");
            const auto row=m.Row(id);
            for (unsigned round=0;round<2;++round) for (unsigned v=0;v<e.variants.size();++v) {
                auto expected=bytes;
                expected.replace(e.offset,e.capacity,e.variants[v].text.data(),int(e.capacity));
                Put(expected,row+4,e.variants[v].metadata); Put(expected,row+8,e.variants[v].flags);
                Dispatch(m,id,e.kind,v);
                Check(m.bytes==expected,"exact adaptation; unrelated bytes must survive");
                m.writes=0; Dispatch(m,id,e.kind,v); Check(m.writes==0,"idempotent adaptation");
            }
            if(e.kind==T::Kind::Controls) {
                for(unsigned mode:{1u,3u,2u,0u}) {
                    MM3D::ControlSwap::start_select=mode&1; MM3D::ControlSwap::shoulders=mode&2;
                    const unsigned index=unsigned(e.variants.size()-1);
                    Dispatch(m,id,e.kind,index);
                    const auto& desired=e.Text(index,mode);
                    Check(bytes.size()==m.bytes.size() && m.bytes.mid(e.offset,e.capacity)==
                        QByteArray(desired.data(),int(desired.size())),"imported physical instructions");
                }
            }
            Dispatch(m,id,e.kind,0); Check(m.bytes==bytes,"restore translated original");
            for (unsigned scenario=0;scenario<5;++scenario) {
                Memory bad(bytes);
                if (scenario==0) bad.bytes[e.offset]=char(bad.bytes[e.offset]^1);
                if (scenario==1) Put(bad.bytes,row+4,Word(bad.bytes,row+4)^1);
                if (scenario==2) Put(bad.bytes,row+16,e.capacity+4);
                if (scenario==3) bad.denied=(Memory::Base+e.offset+e.capacity-1)&~3u;
                if (scenario==4) Put(bad.bytes,row+8,Word(bad.bytes,row+8)^1);
                const auto before=bad.bytes;
                Check(!T::Apply(bad,Memory::Self,id,e.kind,1),"reject unknown payload/attributes/unreadable memory");
                Check(bad.writes==0 && before==bad.bytes,"preflight failure makes no writes");
            }
        }
        Memory unrelated(bytes);
        Check(!MM3D::SingleScreenText::Apply(unrelated,Memory::Self,8),"unrelated controls untouched");
        MM3D::Prices::Message(unrelated,Memory::Self,8,3);
        Check(unrelated.bytes==bytes && !unrelated.writes,"unrelated translation untouched");
    }
    Check(T::SetEnabled(directory,false) && !T::Requested(directory),"disable preference");
    Check(T::active.load()==pack,"disable does not mutate active session");
    Check(T::Mount(directory).empty() && !T::active.load(),"next session disabled");
    Check(T::SetEnabled(directory,true),"reenable pack");
    Check(!T::Mount(directory).empty(),"next session reenabled");
}
void CheckBomberLayer(const std::string& directory, MM3D::FanText::Language language) {
    const auto before = T::active.load();
    Bombers::requested = true;
    Check(!T::Mount(directory).empty(), "mount translated Bomber session");
    const auto pack = T::active.load();
    for (const auto& [slot, archive] : pack->archives) {
        const auto file = slot == 2 ? "use.gmsg" : slot == 4 ? "usf.gmsg" : "uss.gmsg";
        const auto read = [&](const auto& layer) {
            return Read(QString::fromStdString(layer->romfs) + "message/us/" + file);
        };
        Memory original(read(before)), current(read(pack));
        Check(archive.count == Bombers::Count && !T::IncompatibleBomberPack(current, Memory::Self),
              "translated Bomber session recognized");
        Check(T::IncompatibleBomberPack(original, Memory::Self), "reject unexpanded dialogue");
        auto payload = [](const Memory& m, U32 id) {
            const auto row = m.Row(id);
            return m.bytes.mid(Word(m.bytes, row + 12), Word(m.bytes, row + 16));
        };
        const auto rules = payload(original, Bombers::NotebookRules);
        if (MM3D::ClassicWell::requested) {
            namespace Fan = MM3D::ClassicFan;
            for (const auto& clue : MM3D::ClassicWell::Clues) {
                const auto expected = Bombers::Dialogue::Encode({clue.id, Fan::Text(clue.id, language)});
                Check(payload(current, clue.id) ==
                          QByteArray(reinterpret_cast<const char*>(expected.data()), expected.size()),
                      "localized Well clue with native item selection");
            }
            Bombers::Bytes data(current.bytes.begin(), current.bytes.end());
            Check(MM3D::ClassicStoneMask::PrepareLocalized(data, slot, true, language), "Shiro");
            Check(MM3D::ClassicTatl::PrepareLocalized(data, slot, true, language), "Tatl");
            Check(MM3D::ClassicSpiderHouse::PrepareLocalized(data, slot, true, language), "Spider House");
            Check(Fan::OwlQuestion(data, slot, language), "owl question");
            Check(MM3D::ClassicDekuPalace::RemoveShortcutHint(data, slot), "bean seller");
            Check(MM3D::ClassicAnjuKafei::PrepareDialogue(data, slot, true, language), "inn");
            Check(data.size() == archive.archive_size, "preserve mounted archive size");
            Memory patched(QByteArray(reinterpret_cast<const char*>(data.data()), data.size()));
            Check(T::Owns(patched, Memory::Self), "localized archive still belongs to pack");
            for (const U32 id : {0x28a3, 0x28a4, 0x936, 0x1091})
                Check(payload(patched, id).count(QByteArray("\x7f\0\x02\0", 4)) + 1 ==
                          payload(current, id).count(QByteArray("\x7f\0\x02\0", 4)),
                      "only the obsolete hint page is removed");
            const auto before_rewards = patched.bytes;
            namespace K = MM3D::ClassicKoume;
            K::Text rewards;
            MM3D::RewardHistory history;
            history.SelectSlot(0);
            history.koume_swapped = true;
            rewards.Message(patched, Memory::Self, K::GraveText, history, language);
            for (const auto id : {K::CruiseText, K::GraveText}) {
                const auto note = Fan::Note(id, language);
                Check(payload(patched, id) ==
                          QByteArray(reinterpret_cast<const char*>(note.data()), note.size()),
                      "both translated notes follow the swapped reward");
            }
            const auto swapped = patched.bytes;
            MM3D::KoumeTargets::enabled = true;
            rewards.Message(patched, Memory::Self, K::CruiseText, history, language);
            Check(payload(patched, K::CruiseText).contains("30"), "translated hard cruise score");
            MM3D::KoumeTargets::enabled = false;
            rewards.Message(patched, Memory::Self, K::CruiseText, history, language);
            Check(patched.bytes == swapped, "restore imported 20-hit note with swapped reward");
            history.SelectSlot(1);
            rewards.Message(patched, Memory::Self, K::CruiseText, history, language);
            Check(patched.bytes == before_rewards, "another slot restores the exact imported notes");
        }
        Check(rules.count(QByteArray("\x7f\0\x02\0", 4)) == 2, "original three-page explanation");
        Check(payload(current, Bombers::NotebookRules) == rules, "localized Notebook reminder");
        for (const auto& english : Bombers::Dialogue::Lines) {
            const auto line = Bombers::Dialogue::LocalizeFan(english, language);
            const auto expected = line.id == Bombers::JimRules ? rules :
                                  line.source ? payload(original, line.source) : [&]() {
                const auto encoded = Bombers::Dialogue::Encode(line);
                return QByteArray(reinterpret_cast<const char*>(encoded.data()), encoded.size());
            }();
            Check(!expected.isEmpty() && payload(current, line.id) == expected, "localized Bomber row");
        }
        for (const U32 id : {0x50, 0x70c, 0x738, 0x73e, 0x73f, 0x740, 0x741, 0x742, 0x2053, 0x2163})
            Check(payload(current, id) == payload(original, id), "keep imported quest messages");
        for (const auto& [id, entry] : archive.entries) {
            Check(Word(current.bytes, current.Row(id) + 12) == entry.offset,
                  "runtime variants follow the expanded index");
            if (entry.variants.size() > 1) {
                Check(T::Apply(current, Memory::Self, id, entry.kind, 1) &&
                      T::Apply(current, Memory::Self, id, entry.kind, 0),
                      "switch and restore variants alongside Bomber rows");
            }
        }
        Check(current.bytes == read(pack), "variant round trip preserves all Bomber messages");
    }
    Bombers::requested = false;
    Bombers::disable_rumors = true;
    Check(!T::Mount(directory).empty(), "mount rumor setting without Classic Bombers");
    const auto standalone = T::active.load();
    for (const auto& [slot, archive] : standalone->archives) {
        Check(archive.bomber_compatible && archive.count == Bombers::Count,
              "standalone rumor setting includes translated human greeting");
        const auto file = slot == 2 ? "use.gmsg" : slot == 4 ? "usf.gmsg" : "uss.gmsg";
        Check(Read(QString::fromStdString(pack->romfs) + "message/us/" + file) ==
                  Read(QString::fromStdString(standalone->romfs) + "message/us/" + file),
              "both settings use the same translated dialogue");
    }
    Bombers::disable_rumors = false;
    Check(!T::Mount(directory).empty(), "restart without classic dialogue");
    const auto restored = T::active.load();
    for (const auto& [slot, archive] : restored->archives)
        Check(archive.count == Bombers::OriginalCount, "private rows removed on restart");
}

void BomberTranslations(const QString& root) {
    namespace Fan = MM3D::FanText;
    const auto input = root + "/bomber-input";
    const auto path = input + "/message/us/usf.gmsg";
    const auto directory = (root + "/bomber-config").toStdString();
    auto bytes = Synthetic("translated-", true);
    Write(path, bytes);
    Check(T::Import(input.toStdString(), directory).empty(), "import Bomber fixture");
    for (unsigned i = 1; i < Fan::Count; ++i) {
        const auto language = static_cast<Fan::Language>(i);
        Check(T::SetLanguage(directory, language) && !T::Mount(directory).empty(), "select fan language");
        CheckBomberLayer(directory, language);
    }
    // A private ID collision must leave the imported script usable.
    Put(bytes, Memory(bytes).Row(0x70e), 0x710);
    Write(path, bytes);
    Bombers::requested = true;
    Check(T::Import(input.toStdString(), directory).empty() &&
          T::SetLanguage(directory, Fan::Polish) && !T::Mount(directory).empty(), "mount conflicting pack");
    const auto& archive = T::active.load()->archives.at(4);
    Check(!archive.bomber_compatible && archive.count == Bombers::OriginalCount, "preserve conflicting pack");
    Bombers::requested = false;
    T::active.store(nullptr);
}
void NotebookTranslations(const QString& root) {
    const auto input = root + "/notebook-input";
    const auto directory = (root + "/notebook-config").toStdString();
    const auto fixture = Synthetic("translated-", true, true);
    const auto french = input + "/message/us/usf.gmsg";
    Write(input + "/message/us/use.gmsg", fixture);
    const auto mount = [&](bool selected, bool compatible) {
        Popups::StartSession(MM3D::Region::USA, selected);
        const auto path = T::Mount(directory);
        Check(!path.empty() && T::active.load()->SupportsNotebook() == compatible,
              "translation remains mounted with correct Notebook availability");
        Check(Popups::enabled == (selected && compatible), "Notebook runtime matches pack");
        return QString::fromStdString(path) + "message/us/";
    };
    Write(french, fixture);
    Check(T::Import(input.toStdString(), directory).empty(), "import Notebook pack");
    for (const auto language : {MM3D::FanText::Off, MM3D::FanText::Polish}) {
        Check(T::SetLanguage(directory, language), "set Notebook pack language");
        Bombers::requested = language != MM3D::FanText::Off;
        const auto original = mount(false, true);
        const auto english = Read(original + "use.gmsg");
        const auto other = Read(original + "usf.gmsg");
        const auto session = mount(true, true);
        for (bool first : {false, true}) {
            Memory expected(first ? english : other);
            Check(Word(expected.bytes, 8) == (Bombers::requested ? Bombers::Count : Bombers::OriginalCount),
                  "Notebook supports both original and expanded Bomber tables");
            for (auto id : Popups::notices) {
                if (id) Put(expected.bytes, expected.Row(id) + 8, 0xcc0000);
            }
            for (U32 id = 0x52d1; id <= 0x530e; ++id) {
                const auto row = expected.Row(id), start = Word(expected.bytes, row + 12);
                Put(expected.bytes, row + 8, 0xff0000);
                Put(expected.bytes, row + 12, start + 8);
                Put(expected.bytes, row + 16, 12 + (id % 7) * 2);
                expected.bytes[start + 12] = 0x2b;
            }
            Check(Read(session + (first ? "use.gmsg" : "usf.gmsg")) == expected.bytes,
                  "only style, sound and closing command change, including padded rumors");
        }
        const auto restored = mount(false, true);
        Check(Read(restored + "use.gmsg") == english && Read(restored + "usf.gmsg") == other &&
              Read(french) == fixture, "restart restores both slots and preserves input");
    }
    Bombers::requested = false;
    const auto row = Memory(fixture).Row(0x530e);
    const auto start = Word(fixture, row + 12);
    for (unsigned fault = 0; fault < 5; ++fault) {
        auto bad = fixture;
        switch (fault) {
        case 0: bad[start + 12] = 0x2b; break; // unexpected command
        case 1: bad[start + Word(bad, row + 16) - 1] = 1; break; // invalid trailing byte
        case 2: Put(bad, row, 0x530f); break; // missing rumor
        case 3: Put(bad, Memory(bad).Row(0x2163) + 8, 0xff0001); break; // incompatible notice
        case 4: // A shared payload must never be edited through a second message.
            const auto alias = Memory(bad).Row(8);
            Put(bad, alias + 12, start);
            Put(bad, alias + 16, Word(bad, row + 16));
            break;
        }
        Write(french, bad);
        Check(T::Import(input.toStdString(), directory).empty(), "import pack with unsupported notices");
        const auto before = mount(false, false);
        const auto english = Read(before + "use.gmsg"), other = Read(before + "usf.gmsg");
        const auto after = mount(true, false);
        Check(Read(after + "use.gmsg") == english && Read(after + "usf.gmsg") == other,
              "one incompatible slot leaves all slots unchanged");
    }
    Popups::StartSession(0, false);
    T::active.store(nullptr);
}
// The same place can appear in a centered banner and an edge-aligned map label.
// Measure the final bottom-up texture, including the outline, at each HD scale.
void MapAnchors(std::span<const std::uint8_t> pixels, float scale) {
    const auto at = [scale](int p) { return int(MM3D::HDFont::PixelBoundary(p, scale)); };
    const auto check = [&](int x, int y, int width, int height, int edge) {
        const int start = at(x), end = at(x + width);
        int left = end, right = start;
        for (int row = at(y); row < at(y + height); ++row) {
            for (int col = start; col < end; ++col) {
                if (pixels[4 * ((at(256) - 1 - row) * at(512) + col) + 3] < 64)
                    continue;
                left = std::min(left, col);
                right = std::max(right, col + 1);
            }
        }
        Check(left < right && left > start && right < end, "map label inside cell");
        if (edge < 0)
            Check(left - start <= at(3), "left-aligned map label");
        else if (edge > 0)
            Check(end - right <= at(3), "right-aligned map label");
        else
            Check(std::abs((left - start) - (end - right)) <= at(2), "centered map label");
    };
    check(0, 57, 144, 19, -1);   // Gorman Track
    check(0, 76, 144, 19, 0);    // Milk Road banner
    check(144, 19, 130, 19, 0);  // Swamp banner
    check(144, 114, 130, 19, MM3D::FanText::Japanese() ? 1 : 0); // Deku Palace
    check(144, 133, 130, 19, -1); // Milk Road
    check(144, 152, 130, 19, 1);  // Swamp
}

void CustomMenuArtwork() {
    namespace Counter = MM3D::CounterFont;
    namespace Font = MM3D::HDFont;
    // Check every texel without a GPU, including the gaps that contain pack artwork.
    const auto coverage = [](int variant, unsigned types, unsigned width, unsigned height) {
        std::vector<bool> mask(width * height);
        Counter::ForEachHudTextRegion(variant, types, false, [&](Counter::Region r) {
            Check(r.x + r.width <= width && r.y + r.height <= height, "text outside menu texture");
            for (unsigned y = r.y; y < r.y + r.height; ++y)
                std::fill_n(mask.begin() + y * width + r.x, r.width, true);
        });
        return mask;
    };
    for (int variant = Counter::PictogramFirst; variant < Counter::HudClockFirst; ++variant) {
        const auto digits = coverage(variant, Font::PromptNumbers, 256, 128);
        const auto captions = coverage(variant, Font::MenuDays, 256, 128);
        for (unsigned y = 0; y < 128; ++y) for (unsigned x = 0; x < 256; ++x) {
            const unsigned at = y * 256 + x;
            Check(digits[at] == (x >= 96 && y >= 64 && y < 80) &&
                  captions[at] == (x < 192 && y >= 96),
                  "preserve alarm sun, moon and button icons");
        }
    }
    for (int variant = Counter::MenuTitleFirst; variant < Counter::MenuDayFirst; ++variant) {
        const auto titles = coverage(variant, Font::AllTypes, 512, 128);
        const auto off = coverage(variant, Font::AllTypes & ~Font::MenuTitles, 512, 128);
        for (unsigned y = 0; y < 128; ++y) for (unsigned x = 0; x < 512; ++x) {
            const bool pane = x < 432 && y >= 32 && (x < 288 || y >= 56);
            const bool icon = x < 28 && y >= 56 && y < 104;
            const unsigned at = y * 512 + x;
            Check(titles[at] == (pane && !icon) && !off[at], "preserve Notebook and navigation icons");
        }
    }
    for (int variant = Counter::FileDetailFirst; variant < Counter::PictogramFirst; ++variant) {
        const auto labels = coverage(variant, Font::FileLabels, 512, 256);
        const auto numbers = coverage(variant, Font::FileNumbers, 512, 256);
        for (unsigned y = 0; y < 256; ++y) for (unsigned x = 0; x < 512; ++x) {
            const auto inside = [=](Counter::Region r) {
                return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
            };
            const unsigned at = y * 512 + x;
            Check(labels[at] == (inside(Counter::FileMasks) || inside(Counter::FileDay(0)) ||
                                 inside(Counter::FileDay(1)) || inside(Counter::FileDay(2))) &&
                  numbers[at] == (inside(Counter::MaskSuffix) || inside(Counter::SlotBadges)),
                  "preserve file stones, hearts and prompt frame");
        }
    }
}

void RegionalBossTitles() {
    namespace Fan = MM3D::FanText;
    namespace Font = MM3D::HDFont;
    namespace Boss = MM3D::BossTitles;
    Check(!Fan::HasArtwork() && Fan::Boss(0) < 0, "stock cartridge and unknown texture");
    Check(Fan::BossScale(false,true,4.f)==0 && Fan::BossScale(true,false,4.f)==0,
          "stock cards when HD text or boss titles are off");
    constexpr std::array japanese{0x07bf4c6696106a0fULL, 0x548d25ac2b6b0925ULL,
        0x2a849d705c6d937bULL, 0xc8fd0bb66b9dc3e0ULL, 0x28180be54ab557f7ULL,
        0x45e7df0b271bd5ecULL, 0x2fc69b5388ee6cccULL};
    unsigned count=0;
    for (const auto& card : Boss::Cards) {
        const int index=Fan::Boss(card.hash);
        Check(index>=0 && &Boss::Cards[index]==&card, "unique boss texture cache key");
        if (card.hash==japanese.at(card.index)) continue;
        ++count;
        for (const float scale : Font::TextScales) {
            const unsigned width=(card.index<4 ? 256 : 512)*scale, height=64*scale;
            std::vector<std::uint8_t> pixels(width*height*4);
            Check(Fan::BossScale(true,true,scale)==scale && Fan::PaintBoss(index,pixels,scale),
                  "regional boss title at selected resolution");
            bool ink=false;
            for (unsigned y=0; y<height; ++y) {
                for (unsigned x=0; x<width; ++x) {
                    if (!pixels[(y*width+x)*4+3]) continue;
                    ink=true;
                    Check(x && y && x+1<width && y+1<height, "boss title fits inside the card");
                }
            }
            Check(ink,"visible boss title");
        }
    }
    Check(count==46,"all distinct USA and PAL boss cards");
}

void Artwork() {
    namespace Fan = MM3D::FanText;
    namespace Font = MM3D::HDFont;
    const auto saved = Font::text_scale.load();
    struct Sheet {const char* name; int width, height;};
    const Sheet sheets[] = {
        {"MenuTitle",512,128},{"MenuDay",128,32},{"WorldMap",512,256},{"HudClock",512,256},
        {"Pictogram",256,128},{"FileDetails",512,256},{"NoPicture",512,256},
        {"PressStart",256,128},{"Countdown",128,128},{"Perfect",256,64}};
    for (const auto scale : Font::TextScales) {
        Check(Fan::Scale(false,scale)==1.f && Fan::Scale(true,scale)==scale,"HD resolution selection");
        const auto pixels = [scale](int w, int h) {
            return std::vector<std::uint8_t>(size_t(w*scale)*size_t(h*scale)*4);
        };
        for (auto [name,w,h] : sheets) {
            auto out=pixels(w,h);
            Check(Fan::Paint(name,out,scale) && std::ranges::any_of(out,[](auto b){return b!=0;}),
                  "localized sheet pixels");
            if (std::string_view(name) == "WorldMap")
                MapAnchors(out, scale);
        }
        const float fallback=Fan::Current() ? 1.f : 0.f;
        Check(Fan::BossScale(true,false,scale)==fallback && Fan::BossScale(false,true,scale)==fallback,
              "preserve imported names at native resolution");
        for (int i=0;i<7;++i) {
            auto boss=pixels((Fan::Japanese() || i<4) ? 256 : 512,64), dawn=pixels(256,i<4?64:32);
            const auto& cards=MM3D::BossTitles::Cards;
            const auto card=std::ranges::find(cards,i,&MM3D::BossTitles::Card::index);
            Check(card!=cards.end() && Fan::PaintBoss(Fan::Boss(card->hash),boss,scale) &&
                  Fan::PaintDawn(i,dawn,scale),"localized cards");
        }
        if (Fan::Japanese()) continue;
        std::vector<std::uint8_t> latin;
        for (unsigned i=0;i<3;++i) {
            unsigned h=i==2 && Fan::Current()!=Fan::Arabic ? 128 : 256;
            std::vector<std::uint8_t> alpha(size_t(256*scale)*size_t(h*scale));
            Check(Fan::Glyphs(i,h,alpha,scale)==(Fan::Current()!=Fan::Chinese),"verified font pages");
            if (Fan::Current()!=Fan::Polish) continue;
            if (i==0) latin=std::move(alpha);
            if (i!=1) continue;
            // The Polish font stores ć and ś on page 1. Below the acute accent,
            // the alpha masks must match the c and s on page 0 at every scale.
            const int stride=int(256*scale), cw=int(16*scale), ch=int(18*scale);
            for (auto [plain,accented]:{std::pair{0x43,0x07},std::pair{0x53,0x3f}}) {
                bool mark=false,body=false;
                for (int y=0;y<ch;++y) for (int x=0;x<cw;++x) {
                    const auto pixel=[&](const auto& sheet,int cell) {
                        return sheet[(cell/16*ch+y)*stride+cell%16*cw+x];
                    };
                    if (y<int(6*scale)) mark|=pixel(alpha,accented)>0;
                    else {
                        const auto ink=pixel(latin,plain);
                        // Qt's smooth scaler rounds by one alpha level at 1.5x and 3x
                        // depending on the cell's position in the atlas.
                        const int tolerance=(scale==1.5f || scale==3.f)?1:0;
                        Check(std::abs(int(ink)-pixel(alpha,accented))<=tolerance,"Polish base glyph weight");
                        body|=ink>0;
                    }
                }
                Check(mark && body,"Polish accent and base visible");
            }
        }
    }
    Check(Font::text_scale.load()==saved,"HD preference unchanged");
}

// Offsets are specific to the SHA-verified Japanese Rev 1 cartridge.
void JapaneseArtwork(const QString& rom) {
    namespace Font = MM3D::HDFont;
    namespace Counter = MM3D::CounterFont;
    namespace Fan = MM3D::FanText;
    using Sheet = Counter::Sheet;
    MM3D::Region::active_title = MM3D::Region::Japan;
    Check(!Fan::Current() && Fan::HasArtwork(), "Japanese artwork without a fan pack");
    Artwork();
    QFile file(rom);
    Check(file.open(QIODevice::ReadOnly), "Japanese artwork fixture");
    std::vector<std::uint8_t> data;
    const auto read = [&](unsigned at, unsigned size) {
        data.resize(size);
        Check(file.seek(at) && file.read(reinterpret_cast<char*>(data.data()),size)==size,"texture read");
    };
    struct Page { unsigned at, width, height; };
    constexpr Page pages[] = {
        {0xb65cc60,1024,128},{0xb66cc60,1024,128},{0xb67cc60,1024,1024},
        {0xb6fcc60,1024,256},{0xb71dae0,256,128}};
    unsigned index = Font::LatinPages;
    for (auto [at,w,h] : pages) {
        read(at,w*h/2);
        Check(Font::Identify(data,w)==int(index),"Japanese font recognition");
        const auto full = Font::MakeAlpha(index,data);
        for (float scale : Font::TextScales) {
            const auto alpha = Font::MakeAlpha(index,data,scale);
            Check(alpha.size()==size_t(w*scale)*size_t(h*scale) &&
                  std::ranges::any_of(alpha,[](auto a){return a && a%17;}),
                  "Japanese HD body and reading guides");
            const auto ratio = scale * Font::OutlineScale / Font::Scale;
            std::vector<std::uint8_t> outline(size_t(w*ratio)*size_t(h*ratio)*4);
            Check(Font::MakeNameOutline(index,full,outline,scale),"Japanese name outline size");
            bool ink=false, border=false;
            for (size_t i=0;i<outline.size() && !(ink && border);i+=4) {
                if (outline[i+3]<100) continue;
                ink |= outline[i]>180;
                border |= outline[i]<64;
            }
            Check(ink && border,"Japanese name face and outline");
        }
        data[0] ^= 1;
        Check(Font::Identify(data,w)<0,"unknown glyph order must stay native");
        ++index;
    }
    struct Texture { Sheet kind; unsigned at, w, h, bpp; };
    constexpr Texture textures[] = {
        {Sheet::FileDetails,0xaa629a4,512,256,4},{Sheet::MenuTitle,0xaae6bd8,512,128,1},
        {Sheet::MenuDay,0xaaf6c20,128,32,1},{Sheet::Pictogram,0xab07cb0,256,128,2},
        {Sheet::Countdown,0xab27dd0,128,128,1},{Sheet::HudClock,0xab2beb4,512,256,1},
        {Sheet::Perfect,0xab6ea8c,256,64,1},{Sheet::NoPicture,0xab72cb8,512,256,1},
        {Sheet::WorldMap,0xabb2d90,512,256,1},{Sheet::PressStart,0xac02efc,256,128,1}};
    for (auto [kind,at,w,h,bpp] : textures) {
        read(at,w*h*bpp);
        Check(Counter::Identify(kind,data)>=0,"Japanese texture recognition");
        if (kind==Sheet::Pictogram) {
            namespace Hud=MM3D::HudSampling;
            const auto hash=Common::ComputeHash64(data.data(),data.size());
            Check(Hud::MatchesAtlas(w,h,Hud::RGBA4,hash),"Japanese song buttons and choice cursor filtering");
        }
        if (kind==Sheet::Perfect || kind==Sheet::Countdown) {
            namespace Hud=MM3D::HudSampling;
            const auto hash=Common::ComputeHash64(data.data(),data.size());
            Check(Hud::MinigameLettering(w,h,Hud::ETC1A4,hash) && Fan::Boss(hash)<0,
                  "Japanese minigame texture must bypass boss cards");
        }
        for (float scale : Font::TextScales) {
            std::vector<std::uint8_t> rgba(size_t(w*scale)*size_t(h*scale)*4);
            Check(Counter::MakeImage(kind,data,true,rgba,Font::BaseStrokeRadius,true,false,true,scale),
                  "Japanese texture replacement");
            const auto review = qEnvironmentVariable("DEKUI_JP_REVIEW_DIR");
            if (scale==4 && !review.isEmpty()) {
                // Local review of the final upload including shared HD and native layers.
                QFile out(QDir(review).filePath(QString::number(int(kind))+".rgba"));
                Check(out.open(QIODevice::WriteOnly) &&
                      out.write(reinterpret_cast<const char*>(rgba.data()),rgba.size())==qint64(rgba.size()),
                      "Japanese review texture export");
            }
        }
    }
    MM3D::Region::active_title = MM3D::Region::USA;
    Check(!Fan::HasArtwork() && Counter::Identify(Sheet::PressStart,data)<0,"Japanese region isolation");
}

// Optional private cartridge fixture. Exercise real hooks, including restoring all native rows.
void Japanese(const QString& rom,const QString& user) {
    namespace Folder=MM3D::GameFolder;
    Check(MM3D::PromptText::JapaneseSpan("はい")==std::string("\x6f\x30\x44\x30",4),"Japanese UTF-16 choices");
    QByteArray digest;
    Check(Folder::VerifyCartridge(rom,digest).isEmpty() && digest==Folder::JapanHash,"Japanese cartridge");
    Check(Folder::ValidateSetup(user,digest).isEmpty(),"Japanese setup");
    const auto data=Read(user+"load/mods/00040000000D6E00/romfs/message/jp/jpj.gmsg");
    const auto dir=Word(data,data.size()-16), count=Word(data,data.size()-12);
    Check(count==167 && Word(data,12)==1,"Japanese message directory");
    Memory m(data);
    for (unsigned i=0;i<count;++i) {
        const auto at=dir+16*i,id=Word(data,at),row=Word(data,at+4),table=Word(data,at+8),n=Word(data,at+12);
        const auto kind=id==0xc01 ? T::Kind::Owl : id==0x1b8a ? T::Kind::Song :
                        n==3 ? T::Kind::Price : T::Kind::Controls;
        for (unsigned v=n;v-->0;) {
            if (kind==T::Kind::Controls) {
                MM3D::ControlSwap::start_select=v&1;
                MM3D::ControlSwap::shoulders=v&2;
            }
            Dispatch(m,id,kind,kind==T::Kind::Controls ? v/4 : v);
            Check(m.bytes.mid(row+4,16)==data.mid(table+16*v,16),"Japanese variant metadata");
            if (kind==T::Kind::Song && v) {
                const auto raw=m.bytes.mid(Word(m.bytes,row+12),Word(m.bytes,row+16));
                const auto original=data.mid(Word(data,table+8),Word(data,table+12));
                const auto lineBreak=QByteArray::fromHex("7f000100");
                const auto choices=original.indexOf(lineBreak);
                Check(choices>0 && raw.count(lineBreak)==2 && raw.endsWith(original.mid(choices)),
                      "Japanese Double Time needs one question row and both original choice rows");
            }
        }
    }
    Check(m.bytes==data,"Japanese original fully restored");
    JapaneseArtwork(rom);
}
void Detection(const QString& base) {
    namespace Fan = MM3D::FanText;
    const auto input = base + "/samples", config = base + "/detect";
    const auto directory = config.toStdString();
    const auto check = [&](const QByteArray& sample, Fan::Language expected) {
        Write(input + "/message/us/use.gmsg", Synthetic(sample));
        Check(T::Import(input.toStdString(), directory).empty(), "sample pack imports");
        const auto choice = T::PreferredLanguage(directory);
        Check(choice.automatic && choice.resolved == expected, "detect unfamiliar archive");
    };
    check("você não uma são isso também ", Fan::Portuguese);
    check("что это меня тебе если тебя ", Fan::Russian);
    check("من في على هذا هذه إلى ", Fan::Arabic);
    check("这个时候你见过他们吗 ", Fan::Chinese);
    check("nie nie nie nie nie ", Fan::Off);
    check("nie się że jest mnie dla что это меня тебе если тебя ", Fan::Off);
    check("nie się że jest mnie dla ", Fan::Polish);
    Check(!T::Mount(directory).empty() && Fan::Current() == Fan::Polish, "mount detected language");
    Check(T::SetLanguage(directory, Fan::Off) && !T::PreferredLanguage(directory).automatic &&
          Fan::Current() == Fan::Polish, "defer explicit English override");
    Check(!T::Mount(directory).empty() && Fan::Current() == Fan::Off, "mount English override");
    const auto path = config + "/translations/selection.json";
    auto legacy = QJsonDocument::fromJson(Read(path)).object();
    legacy.remove("language");
    legacy.remove("detected");
    Write(path, QJsonDocument(legacy).toJson());
    Check(!T::PreferredLanguage(directory).automatic && T::PreferredLanguage(directory).resolved == Fan::Off,
          "preserve legacy selection");
    Check(T::SetLanguage(directory, std::nullopt) && T::PreferredLanguage(directory).automatic &&
          T::PreferredLanguage(directory).resolved == Fan::Polish, "detect on legacy opt-in");
    Write(input + "/message/us/usf.gmsg", Synthetic("что это меня тебе если тебя "));
    check("nie się że jest mnie dla ", Fan::Off);
    T::active.store(nullptr);
}

void GameLanguageSlots(const QString& base) {
    namespace Player = MM3D::PlayerSettings;
    namespace Fan = MM3D::FanText;
    constexpr int english = 1, french = 2, spanish = 5;
    const auto input = base + "/slots";
    const auto profile = (base + "/slot-profile").toStdString();
    const auto polish = Synthetic("nie się że jest mnie dla ");
    const auto mount = [&](int saved, int expected) {
        Check(!T::Mount(profile).empty(), "mount slot test pack");
        const auto language = T::active.GameLanguage(saved);
        Check(language == expected, "select a compatible game language");
        Player::boot_text_language = Player::BootTextLanguage(language);
        Check(Fan::Current() == Fan::Polish, "game and DekUI artwork use the same slot");
    };
    Player::game_language = spanish;
    Write(input + "/message/us/use.gmsg", polish);
    Check(T::Import(input.toStdString(), profile).empty(), "English slot import");
    mount(spanish, english);
    Check(Player::game_language == spanish, "keep saved Spanish preference");
    Check(T::SetEnabled(profile, false) && T::active.GameLanguage(spanish) == english,
          "disabled pack stays pinned until restart");
    Check(T::Mount(profile).empty() && T::active.GameLanguage(spanish) == spanish,
          "restore Spanish on next boot");
    Write(input + "/message/us/usf.gmsg", polish);
    Check(T::Import(input.toStdString(), profile).empty(), "two-slot import");
    mount(french, french);
    Check(T::active.GameLanguage(english) == french, "defer saved language changes until restart");
    mount(spanish, english);
    Check(QFile::remove(input + "/message/us/use.gmsg"), "remove English fixture");
    Write(input + "/message/us/uss.gmsg", polish);
    Check(T::Import(input.toStdString(), profile).empty(), "French and Spanish import");
    mount(english, french);
    mount(spanish, spanish);
    Check(QFile::remove(input + "/message/us/usf.gmsg"), "remove French fixture");
    Check(T::Import(input.toStdString(), profile).empty(), "Spanish-only import");
    mount(english, spanish);
    T::active.store(nullptr);
    Player::game_language = english;
    Player::boot_text_language = Player::BootTextLanguage(english);
}

int main(int argc,char** argv) {
    QCoreApplication app(argc,argv);
    CheckBeaverRaceLocales();
    CheckDogRaceLocales();
    if (argc >= 4 && (std::string_view(argv[1]) == "--racetrack" ||
                      std::string_view(argv[1]) == "--beaver")) {
        const auto fan = static_cast<MM3D::FanText::Language>(std::stoi(argv[2]));
        for (int i = 3; i < argc; ++i) {
            std::cout << argv[i] << std::endl;
            const auto bytes = Read(QString::fromUtf8(argv[i]));
            if (std::string_view(argv[1]) == "--beaver")
                CheckBeaverRaceText(bytes, fan);
            else
                CheckDogRaceText(bytes, fan);
        }
        return 0;
    }
    for (const auto& line : MM3D::ClassicFan::Lines)
        for (const auto text : line.translations)
            Check(!text.empty() && !Bombers::Dialogue::Encode({line.id, text}).empty(),
                  "each Classic line encodes for every fan profile");
    if (argc==4 && std::string_view(argv[1])=="--japan") {
        Japanese(argv[2],argv[3]);
        std::cout << "Japanese cartridge, dialogue and HD artwork passed.\n";
        return 0;
    }
    QTemporaryDir temp; Check(temp.isValid(),"temporary root");
    CustomMenuArtwork();
    RegionalBossTitles();
    BomberTranslations(temp.path());
    NotebookTranslations(temp.path());
    Detection(temp.path());
    GameLanguageSlots(temp.path());
    const auto input=temp.path()+"/input", config=temp.path()+"/config";
    const auto directory=config.toStdString();
    Check(!T::Requested(directory) && !T::Installed(directory) && T::Mount(directory).empty(),"default off");
    const auto original=Synthetic(); Write(input+"/message/us/use.gmsg",original);
    Write(input+"/message/us/font.gzf","opaque font fixture");
    Write(input+"/menu/daytelop/label.ctxb","opaque texture fixture");
    Write(input+"/code.bin","ignored"); Write(input+"/message/us/use.gmsg.bak","ignored");
    Check(T::Import(input.toStdString(),directory).empty(),"synthetic import");
    Check(!T::active.load(),"import does not change active session");
    Exercise(directory);
    Check(T::active.GameLanguage(5) == 1, "unrecognized pack still selects its game slot");
    const auto pack=T::active.load(); Check(pack->archives.size()==1,"partial slot support");
    Check(!pack->archives.at(2).entries.contains(0x09e3),
          "boat prompt belongs to the imported translation");
    Check(Read(QString::fromStdString(pack->romfs)+"message/us/font.gzf")=="opaque font fixture",
        "fonts beneath message/us are copied, not parsed as archives");
    Check(Read(QString::fromStdString(pack->romfs)+"menu/daytelop/label.ctxb")=="opaque texture fixture",
        "menu texture preserved");
    Check(!QFileInfo::exists(QString::fromStdString(pack->romfs)+"code.bin"),"unrelated code ignored");
    Memory other(original); Check(!T::Owns(other,Memory::Self),"unimported slot follows stock handling");
    namespace Fan = MM3D::FanText;
    Check(Fan::Current()==Fan::Off && T::PreferredLanguage(directory).automatic &&
          T::PreferredLanguage(directory).resolved==Fan::Off,"unclear dialogue defaults to English");
    for (unsigned n=1; n<Fan::Count; ++n) {
        auto before=T::active.load();
        const auto language=static_cast<Fan::Language>(n);
        Check(T::SetLanguage(directory,language) && !T::PreferredLanguage(directory).automatic &&
              T::PreferredLanguage(directory).resolved==language,"save preference");
        Check(T::active.load()==before && Fan::Current()!=language,"change deferred until restart");
        Exercise(directory);
        Check(Fan::Current()==language && Fan::ForSlot(4)==Fan::Off,"localized active slot only");
        Artwork();
        Check(MM3D::PromptText::Translate(2,"Items")!="Items" &&
              MM3D::PromptText::Translate(4,"Items")=="Inventaire","prompt slot isolation");
        const auto localized=T::active.load();
        const auto& edits=localized->archives.at(2).entries;
        if (language == Fan::Chinese)
            Check(edits.at(MM3D::OwlSword::WaterfallId).variants[1].text.find("敲击") != std::string::npos,
                  "Chinese owl explains striking the statue");
        Check(edits.contains(0x09e3) && edits.at(0xc01).variants[1].text !=
              pack->archives.at(2).entries.at(0xc01).variants[1].text,"localized boat and owl");
    }
    Check(T::SetLanguage(directory,Fan::Off) && T::Mount(directory)==pack->romfs,"restore original layer");
    Check(Fan::Current()==Fan::Off && Fan::slots_mask.load()==0 &&
          MM3D::PromptText::Translate(2,"Items")=="Items","legacy session clears fan state");
    T::active.store(pack);
    const auto selection=Read(config+"/translations/selection.json");
    Write(input+"/message/us/use.gmsg","bad archive");
    Check(!T::Import(input.toStdString(),directory).empty(),"reject malformed archive");
    Check(Read(config+"/translations/selection.json")==selection && T::active.load()==pack,"failed import preserves selection and session");
    Write(QString::fromStdString(pack->romfs)+"code.bin","unlisted");
    Check(T::Mount(directory).empty(),"reject tampered mounted pack");
    Check(T::active.GameLanguage(5) == 5, "failed mount leaves Spanish active");
    // Optional local fixture: never copied into the repository or shipped.
    if (argc>=2) {
        const auto real=(temp.path()+"/real").toStdString();
        const auto error=T::Import(argv[1],real);
        if (!error.empty()) std::cerr << error << '\n';
        Check(error.empty(),"provided pack imports");
        if (argc==3) {
            const auto language=static_cast<Fan::Language>(std::stoi(argv[2]));
            const auto choice = T::PreferredLanguage(real);
            Check(choice.automatic && choice.resolved == language, "detect provided pack language");
        }
        Exercise(real);
        if (argc == 3) {
            MM3D::ClassicWell::requested = true;
            CheckBomberLayer(real, static_cast<Fan::Language>(std::stoi(argv[2])));
            MM3D::ClassicWell::requested = false;
            MM3D::PlayerSettings::boot_text_language =
                MM3D::PlayerSettings::BootTextLanguage(T::active.GameLanguage(5));
            Check(Fan::Current() == static_cast<Fan::Language>(std::stoi(argv[2])),
                  "provided pack active with Spanish saved");
        }
        std::cout << "Provided pack passed all message variants and restart checks.\n";
    }
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(ANDROID)
    {
        const auto language = argc == 3 ? static_cast<Fan::Language>(std::stoi(argv[2])) : Fan::Polish;
        const auto source = argc == 3 ? std::string(argv[1]) : input.toStdString();
        const auto normal = (temp.path()+"/normal").toStdString();
        Check(T::PreparePreview("invalid",source).size() && !T::PreviewActive(),"unknown preview rejected");
        if (argc != 3) Write(input+"/message/us/use.gmsg",original);
        Check(T::PreparePreview(Fan::Codes[language],source).empty(),"preview import");
        Check(T::PreviewActive() && !T::Mount(normal).empty() && Fan::ForSlot(2)==language,"preview USA English slot");
        Check(!T::Requested(normal) && !T::Installed(normal),"preview leaves profile alone");
        T::active.store(nullptr);
        Check(T::PreparePreview("en",{}).empty() && T::Mount(normal).empty() && !Fan::Current(),"English preview");
        Check(T::active.GameLanguage(5) == 1, "English preview overrides Spanish without a pack");
    }
#endif
    std::cout << "Translation import/runtime checks passed.\n";
}
