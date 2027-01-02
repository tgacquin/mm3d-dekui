// SPDX-License-Identifier: GPL-2.0-or-later
#include "classic_anju_kafei.h"
#include "classic_bank.h"
#include "classic_bombers.h"
#include "classic_deku_palace.h"
#include "classic_deku_shrine.h"
#include "classic_goron_elder.h"
#include "classic_octoroks.h"
#include "classic_spider_house.h"
#include "classic_well.h"
#include "project_restoration_patch.h"
#include "classic_saving.h"
#include "region.h"
#include "notebook_popups.h"
#include "poe_preview.h"
#include "odolwa_arena.h"
#include "classic_save_store.h"
#include <QTemporaryDir>
#include <cstdlib>
#include <iostream>
using namespace MM3D::ClassicSaving;
void Require(bool ok,const char* name){if(!ok){std::cerr<<name<<": "<<Status()<<'\n';std::exit(1);}}
QByteArray Snapshot(bool owl,char id) {
    QByteArray bytes(Store::SnapshotSize,id);bytes.replace(0,4,QByteArray("MJR\x08",4));
    bytes[0x351e]=owl?1:0;bytes[0x1a88]=0;bytes[0x1a89]=0;
    unsigned crc=0x1017;
    for(unsigned char c:bytes){crc^=c;for(int b=0;b<8;++b)crc=(crc>>1)^((crc&1)?0xa001:0);}
    bytes[0x1a88]=crc&255;bytes[0x1a89]=(crc>>8)&255;return bytes;
}
void Write(const QString& path,const QByteArray& bytes){QFile f(path);Require(f.open(QIODevice::WriteOnly),"write fixture");Require(f.write(bytes)==bytes.size(),"fixture bytes");}
QByteArray Read(const QString& path){QFile f(path);Require(f.open(QIODevice::ReadOnly),"read fixture");return f.readAll();}
int main() {
    for(bool classic:{false,true})for(bool pending:{false,true})for(bool dialogue:{false,true}) {
        enabled=classic;resume_notice=pending;resume_text_active=dialogue;
        std::uint32_t buttons=0xffffffff;std::int16_t x=154,y=-154;
        FilterArrivalPad(buttons,x,y);
        Require(buttons==(classic&&pending?0u:0xffffffffu),"arrival buttons scoped to verified pending notice");
        Require(x==(classic&&pending?0:154)&&y==(classic&&pending?0:-154),"arrival stick cannot move or turn Link");
    }
    QTemporaryDir temp;Require(temp.isValid(),"temp");
    namespace P = MM3D::NotebookPopups;
    const auto directory = (temp.path() + "/").toStdString();
    auto profile = temp.filePath("presentation.json");
    namespace PR = MM3D::ProjectRestoration;
    Require(PR::DisabledMask(PR::Defaults) == 0, "default options keep all optional features");
    for (const auto& range : PR::Ranges) {
        if (range.address == 0x1eb660 || range.address == 0x589c4c || range.address == 0x1404e8)
            Require(range.feature == PR::VerifyOnly,
                    "presets preserve transformation skips, the unlocked training door and system audio");
        Require(range.address != 0x1db744 && range.address != 0x116900,
                "presets preserve D-pad and ocarina input hooks");
    }
    for (const auto& edit : PR::Edits)
        Require(edit.address != 0x7d455c, "presets preserve mask visibility");
    PR::Bytes invalid(0x779000, 0xab);
    const auto unchanged = invalid;
    for (unsigned i = 0; i < PR::Count; ++i) {
        auto options = PR::Defaults;
        options[i] = false;
        Require(PR::DisabledMask(options) == (1u << i), "switches are independent");
        bool present = false;
        for (const auto& range : PR::Ranges)
            present |= range.feature == i;
        for (const auto& edit : PR::Edits)
            present |= edit.feature == i;
        Require(present, "each switch has a patch");
    }
    Require(PR::Snapshot(0, {}, 1).Apply(invalid) &&
            !PR::Snapshot(MM3D::Region::USA, {}, 0).Apply(invalid), "validate shared controls only on supported titles");
    Require(!PR::Snapshot(MM3D::Region::USA, {}, 1).Apply(invalid) &&
            !PR::Snapshot(MM3D::Region::Japan, invalid, 1).Apply(invalid) &&
            invalid == unchanged, "reject unknown code without partial changes");
    Write(profile, R"({"project_restoration":{"odolwa":false}})");
    StartSession(MM3D::Region::USA, directory);
    Require(!MM3D::OdolwaArena::Enabled(), "MM3D Odolwa keeps all five flowers");
    Write(profile, R"({"project_restoration":{"odolwa":true}})");
    Require(!MM3D::OdolwaArena::Enabled(), "menu change waits for a restart");
    StartSession(MM3D::Region::USA, directory);
    Require(MM3D::OdolwaArena::Enabled(), "restored Odolwa enables the center flower layout");
    PR::incompatible = true;
    Require(!MM3D::OdolwaArena::Enabled(), "unrecognized code keeps the original arena");
    Write(profile, R"({"classic_octoroks":true,"project_restoration":{"gyorg":false,"ice_arrows":false,"fast_transformations":false,"swordsman_school":false,"console_audio":false,"goht":"bad","arrow_cycling":true,"ocarina_shoulders":false}})");
    for (auto title : {MM3D::Region::Japan, MM3D::Region::Europe, MM3D::Region::USA}) {
        PR::incompatible = true;
        MM3D::PoePreview::enabled = true;
        MM3D::PoePreview::ready = true;
        StartSession(title, directory);
        Require(!MM3D::PoePreview::enabled && !MM3D::PoePreview::ready,
                "Poe preview requires a fresh room check and opt-in each session");
        Require(!PR::incompatible && PR::requested_disabled == ((1u << PR::Gyorg) | (1u << PR::Ice)),
                "only explicit false settings opt out on a supported launch");
        Require(MM3D::OdolwaArena::Enabled(), "other restoration toggles leave Odolwa independent");
        Require(!MM3D::ClassicOctoroks::Enabled(), "Ice Arrows off keeps Octorok hints despite old setting");
    }
    StartSession(0, directory);
    Require(PR::requested_disabled == 0, "other titles ignore Project Restoration settings");
    Write(profile, R"({"classic_octoroks":false,"classic_bank":true,"classic_deku_palace":true,"classic_deku_shrine":true,"classic_goron_elder":true,"classic_spider_house":true,"classic_well":true,"classic_anju_kafei":true})");
    for (auto title : {MM3D::Region::Japan, MM3D::Region::Europe, MM3D::Region::USA}) {
        StartSession(title, directory);
        namespace AK = MM3D::ClassicAnjuKafei;
        Require(AK::requested && !AK::compatible && !AK::room_key && !AK::handoff,
                "Anju and Kafei requires fresh script and resource checks each boot");
        AK::compatible = AK::room_key = AK::handoff = true;
        Require(PR::requested_disabled == 0, "legacy profiles keep all optional features");
        Require(MM3D::ClassicOctoroks::Enabled(), "default Ice Arrows hides Octorok hints despite old setting");
        Require(MM3D::ClassicBank::requested && !MM3D::ClassicBank::enabled,
                "Classic Bank waits for resource validation on each boot");
        MM3D::ClassicBank::enabled = true;
        Require(MM3D::ClassicGoronElder::requested && !MM3D::ClassicGoronElder::enabled,
                "Elder restoration waits for both winter rooms");
        MM3D::ClassicGoronElder::enabled = true;
        namespace Shrine = MM3D::ClassicDekuShrine;
        Require(Shrine::requested && !Shrine::compatible && !Shrine::enabled,
                "Deku Shrine checks code and room on every launch");
        Shrine::compatible = Shrine::enabled = true;
        Require(MM3D::ClassicDekuPalace::requested && !MM3D::ClassicDekuPalace::enabled &&
                MM3D::ClassicSpiderHouse::enabled && MM3D::ClassicWell::requested &&
                !MM3D::ClassicWell::enabled, "restorations start independently of classic saving");
    }
    StartSession(0, directory);
    Require(!MM3D::ClassicAnjuKafei::requested && !MM3D::ClassicAnjuKafei::compatible &&
            !MM3D::ClassicDekuShrine::requested && !MM3D::ClassicDekuShrine::compatible &&
            !MM3D::ClassicDekuShrine::enabled &&
            !MM3D::ClassicBank::requested && !MM3D::ClassicBank::enabled &&
            !MM3D::ClassicGoronElder::requested && !MM3D::ClassicGoronElder::enabled &&
            !MM3D::ClassicDekuPalace::requested && !MM3D::ClassicSpiderHouse::enabled && !MM3D::ClassicWell::requested,
            "unsupported games skip restorations");
    namespace B = MM3D::ClassicBombers;
    Write(profile, R"({"disable_bomber_rumors":true})");
    for (auto region : {MM3D::Region::Japan, MM3D::Region::Europe, MM3D::Region::USA}) {
        StartSession(region, directory);
        Require(B::NeedsDialogue() && !B::requested && B::disable_rumors && !B::RumorsDisabled(),
                "rumor setting waits for validation independently of the Notebook quest");
    }
    StartSession(0, directory);
    Require(!B::NeedsDialogue(), "other games skip Bomber dialogue");
    Write(profile, R"({"classic_bombers":true})");
    StartSession(MM3D::Region::USA, directory);
    Require(!P::requested && !P::enabled, "Classic Bombers does not enable pop-ups");
    Require(B::requested && !B::disable_rumors, "Classic Bombers alone keeps rumors");
    Write(profile, R"({"classic_notebook_popups":true})");
    StartSession(0, directory);
    Require(!P::requested && !P::enabled, "unrelated titles bypass pop-ups");
    for (auto region : {MM3D::Region::Japan, MM3D::Region::Europe, MM3D::Region::USA}) {
        StartSession(region, directory);
        Require(P::requested && !P::enabled, "each region waits for compatible dialogue");
    }
    P::enabled = true;
    for (auto site : P::sites)
        Require(P::Site(site.pc, site.word) && !P::Site(site.pc, site.word ^ 1),
                "only hook matching instructions");
    Require(!P::Site(0x1d76b4, 0xe2804044), "leave native icon selection alone");
    P::q.add(0x213b);
    P::displayed = {1, 2, 0x213b};
    P::Arm(1);
    P::ObserveWindow(1);
    P::held = 1;
    Write(profile, R"({"classic_notebook_popups":false})");
    StartSession(MM3D::Region::USA, directory);
    Require(!P::requested && !P::enabled && !P::gate && !P::held && !P::motionWindow &&
                !P::q.count && !P::displayed.id, "restart clears pending dialogue and input gates");
    for (auto site : P::sites)
        Require(!P::Site(site.pc, site.word), "disabled pop-ups install no instruction hooks");
    const auto check_region = [&](auto title, const QString& low) {
        StartSession(title);
        Require(!BeginWrite(0,Kind::Cycle), "a new session must register its own save paths");
        const auto other = title == MM3D::Region::USA ? "00125600" : "00125500";
        RegisterPath((temp.path()+"/title/00040000/"+other+"/data/00000001/save0.bin").toStdString());
        Require(!BeginWrite(0,Kind::Cycle), "another region cannot register a save slot");
        resume_notice=false;resume_text_active=false;
        enabled=true;
        const QString dir=temp.path()+"/title/00040000/"+low+"/data/00000001";
        Require(QDir().mkpath(dir),"directory");const QString file=dir+"/save0.bin";
        const auto cycle=Snapshot(false,'C'),owl=Snapshot(true,'O');
        Write(file,cycle);RegisterPath(file.toStdString());
        MM3D::RewardHistory history;
        history.slot = 0;
        history.enemy_defeats = 0x8001;
        Require(SaveRewards(history) && LoadRewards(0).enemy_defeats == 0x8001,
                "enemy limits persist independently of the chest option");
        history.NextCycle();
        Require(SaveRewards(history) && LoadRewards(0).Empty(), "reset clears enemy-only history");
        for (unsigned day : {2u, 3u}) {
            history.spider_house_day = day;
            history.enemy_defeats = 9;
            Require(SaveRewards(history) && LoadRewards(0).enemy_defeats == 9 &&
                    LoadRewards(0).spider_house_day == day, "late reward coexists with enemy limits");
            history.NextCycle();
            Require(SaveRewards(history) && LoadRewards(0).spider_house_day == day &&
                    !LoadRewards(0).enemy_defeats && LoadRewards(1).Empty(),
                    "only the late reward survives the reset in the same slot");
        }
        history.koume_swapped = true;
        history.NextCycle();
        Require(SaveRewards(history) && LoadRewards(0).koume_swapped &&
                LoadRewards(0).spider_house_day == 3 && LoadRewards(1).Empty(),
                "Koume order survives resets alongside a late reward");
        history.spider_house_day = 0;
        Require(SaveRewards(history) && LoadRewards(0).koume_swapped && Read(file) == cycle,
                "Koume order alone persists without modifying the native save");
        history.koume_swapped = false;
        Require(SaveRewards(history) && LoadRewards(0).Empty(), "wallet clears the last late reward");
        history.current[20] = 8;
        enabled = false;
        Require(SaveRewards(history) && LoadRewards(0).current[20] == 8 && Read(file) == cycle,
                "ordinary save keeps current chest history without changing native data");
        Require(LoadRewards(1).Empty() && LoadRewards(3).Empty(), "chest history is slot specific");
        StartSession(title);
        RegisterPath(file.toStdString());
        history = LoadRewards(0);
        Require(history.slot == 0 && history.current[20] == 8 && !history.previous[20] && !history.enemy_defeats,
                "quitting and reloading during the same cycle keeps openings pending");
        history.NextCycle();
        Require(SaveRewards(history) && LoadRewards(0).previous[20] == 8, "cycle keeps prior chest flags");
        StartSession(title);
        RegisterPath(file.toStdString());
        history = LoadRewards(0);
        Require(history.previous[20] == 8 && !history.current[20], "repeat cap survives a new session");
        enabled = true;
        Require(!BeginWrite(0,Kind::Owl),"must first cycle save");
        Require(BeginWrite(0,Kind::Cycle)&&FinishWrite(0,Kind::Cycle),"cycle checkpoint");
        Require(BeginWrite(0,Kind::Owl),"armed owl");Write(file,owl);
        Require(FinishWrite(0,Kind::Owl),"suspend committed");
        history.enemy_defeats = 0x8421;
        history.current[18] = 16;
        Require(SaveRewards(history) && LoadRewards(0).current[18] == 16 && LoadRewards(0).enemy_defeats == 0x8421,
                "owl history includes current openings");
        Require(PendingMask()==1,"pending owl marker");
        enabled=false;Require(PendingMask()==0,"disabled classic hides marker");enabled=true;
        auto span=[](const QByteArray& b){return std::span(reinterpret_cast<const std::uint8_t*>(b.data()),size_t(b.size()));};
        Require(Resume(0,span(owl)),"consume actual resume");Require(Read(file)==cycle,"native cycle restored");
        Require(LoadRewards(0).previous[20] == 8 && !LoadRewards(0).current[18] && !LoadRewards(0).enemy_defeats,
                "restored permanent save has its own history");
        Require(PendingMask()==0,"consumed owl marker cleared");
        Require(resume_notice,"verified owl resume arms notice");
        Require(Resume(0,span(owl))&&Read(file)==cycle,"second resume cannot recreate suspend");
        Require(!resume_notice,"repeated load cannot replay notice");
        Require(BeginWrite(0,Kind::Owl),"next suspend");Write(file,owl);Require(FinishWrite(0,Kind::Owl),"next owl");
        const auto replacement=Snapshot(false,'N');Write(file,replacement);
        RegisterPath(file.toStdString());Require(PendingMask()==0,"replacement does not inherit stale marker");
        Require(LoadRewards(0).Empty(), "replacement does not inherit chest flags");
        Require(SaveRewards(history), "bind history to replacement");
        Require(Resume(0,span(replacement))&&Read(file)==replacement,"replaced slot not resurrected");
        Require(!BeginWrite(0,Kind::Owl),"copied slot requires new cycle checkpoint");
        Require(FinishWrite(0,Kind::Cycle),"replacement cycle activates safely");
        auto corrupt=replacement;corrupt[99]^=1;Write(file,corrupt);
        Require(!FinishWrite(0,Kind::Cycle),"reject invalid native CRC");
        Require(!SaveRewards(history) && LoadRewards(0).Empty(), "invalid native save cannot carry history");
        Store store(dir+"/dekui-classic");Store::State state;QString error;
        Require(store.Read(0,state,error)&&state.permanent==replacement,"corrupt save does not replace permanent");
        Write(file,replacement);Require(BeginWrite(0,Kind::Owl),"failure fixture armed");
        Write(file,owl);Require(FinishWrite(0,Kind::Owl),"failure fixture suspend");
        // A failed read/copy may leave old CommonData. A mismatch cannot consume.
        Require(Resume(0,span(cycle))&&Read(file)==owl,"load byte mismatch preserves owl");
        Require(!resume_notice,"mismatch does not arm notice");
        const auto second=dir+"/save1.bin", third=dir+"/save2.bin";
        const auto copiedOwl=Snapshot(true,'P');
        RegisterPath(second.toStdString()); RegisterPath(third.toStdString());
        Write(second,copiedOwl); // A native copy may serialize different padding and CRC.
        Require(CopySlot(0,1),"copy pending owl");
        Require(LoadRewards(1).slot == 1 && LoadRewards(1).current[18] == 16 &&
                LoadRewards(1).enemy_defeats == 0x8421,
                "copy rebinds owl flags to destination");
        Store::State source,copy;
        Require(store.Read(0,source,error)&&store.Read(1,copy,error)&&source.receipt!=copy.receipt &&
                copy.suspend==copiedOwl && copy.permanent==replacement,"independent copied checkpoints");
        Require(PendingMask()==3,"both stones show pending owl");
        Require(Resume(1,span(copiedOwl))&&Read(second)==replacement&&Read(file)==owl,"consume only copy");
        Require(PendingMask()==1&&BeginWrite(1,Kind::Owl),"copy retains its cycle");
        Require(LoadRewards(1).previous[20] == 8, "copied permanent history survives owl consumption");
        Write(third,cycle);
        Require(CopySlot(1,2)&&BeginWrite(2,Kind::Owl),"copy cycle without pending owl");
        Require(LoadRewards(2).previous[20] == 8, "copied cycle retains its own flags");
        Write(dir + "/dekui-classic/save2-cycle.chests", "invalid");
        Require(LoadRewards(2).Empty() && Read(third) == cycle, "bad metadata leaves native data untouched");
        Require(store.Read(2,copy,error)&&copy.permanent==cycle&&copy.suspend.isEmpty(),"cycle-only copy");
        Require(Resume(0,span(owl))&&Read(file)==replacement,"source owl independently resumes");
        Write(second,Snapshot(false,'V'));Write(third,Read(second));
        Require(CopySlot(1,2)&&!BeginWrite(2,Kind::Owl),"ordinary copy retires stale destination checkpoint");
        Require(!CopySlot(1,1)&&!CopySlot(1,3),"invalid copy cannot alter a slot");
    };
    check_region(MM3D::Region::USA, "00125500");
    check_region(MM3D::Region::Europe, "00125600");
    check_region(MM3D::Region::Japan, "000d6e00");
    std::cout<<"Classic native-file coordinator: cycle, owl, consume, repeated resume, copy/erase identity and CRC checks passed.\n";
}
