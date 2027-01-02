// Copyright 2020-2026 Citra Emulator Project / Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the license.txt file included.

#include <algorithm>
#include <cstring>
#include "common/alignment.h"
#include "common/archives.h"
#include "common/assert.h"
#include "common/common_paths.h"
#include "common/file_util.h"
#include "common/string_util.h"
#include "common/swap.h"
#include "core/file_sys/layered_fs.h"
#include "core/file_sys/patch.h"
#ifdef ENABLE_MM3D_PRESENTATION
#include "mm3d/classic_anju_dialogue.h"
#include "mm3d/classic_deku_palace.h"
#include "mm3d/classic_deku_shrine.h"
#include "mm3d/classic_goron_elder.h"
#include "mm3d/classic_bombers.h"
#include "mm3d/classic_bomber_scene.h"
#include "mm3d/classic_soaring_dialogue.h"
#include "mm3d/classic_well.h"
#include "mm3d/classic_well_dialogue.h"
#include "mm3d/classic_soaring_resources.h"
#include "mm3d/classic_spider_house_dialogue.h"
#include "mm3d/classic_stone_mask_resources.h"
#include "mm3d/classic_tatl.h"
#include "mm3d/classic_tatl_dialogue.h"
#include "mm3d/classic_tatl_scene.h"
#include "mm3d/classic_bank.h"
#include "mm3d/classic_bank_dialogue.h"
#include "mm3d/classic_bomber_locations.h"
#include "mm3d/classic_stray_fairies.h"
#include "mm3d/translation.h"
#include "mm3d/notebook_popup_dialogue.h"
#include "mm3d/odolwa_arena.h"
#include "mm3d/poe_preview.h"
#endif

SERIALIZE_EXPORT_IMPL(FileSys::LayeredFS)

namespace FileSys {

struct FileRelocationInfo {
    int type;                      // 0 - none, 1 - replaced / created, 2 - patched, 3 - removed
    u64 original_offset;           // Type 0. Offset is absolute
    std::string replace_file_path; // Type 1
    std::vector<u8> patched_file;  // Type 2
    u64 size;                      // Relocated file size
};
struct LayeredFS::File {
    std::string name;
    std::string path;
    FileRelocationInfo relocation{};
#ifdef ENABLE_MM3D_PRESENTATION
    std::vector<u8> classic_tower;
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
    bool poe_preview = false;
#endif
#endif
    Directory* parent;
};

struct DirectoryMetadata {
    u32_le parent_directory_offset;
    u32_le next_sibling_offset;
    u32_le first_child_directory_offset;
    u32_le first_file_offset;
    u32_le hash_bucket_next;
    u32_le name_length;
    // Followed by a name of name length (aligned up to 4)
};
static_assert(sizeof(DirectoryMetadata) == 0x18, "Size of DirectoryMetadata is not correct");

struct FileMetadata {
    u32_le parent_directory_offset;
    u32_le next_sibling_offset;
    u64_le file_data_offset;
    u64_le file_data_length;
    u32_le hash_bucket_next;
    u32_le name_length;
    // Followed by a name of name length (aligned up to 4)
};
static_assert(sizeof(FileMetadata) == 0x20, "Size of FileMetadata is not correct");

LayeredFS::LayeredFS() = default;

LayeredFS::LayeredFS(std::shared_ptr<RomFSReader> romfs_, std::string patch_path_,
                     std::string patch_ext_path_, bool load_relocations_)
    : romfs(std::move(romfs_)), patch_path(std::move(patch_path_)),
      patch_ext_path(std::move(patch_ext_path_)), load_relocations(load_relocations_) {
    Load();
}

void LayeredFS::Load() {
    romfs->ReadFile(0, sizeof(header), reinterpret_cast<u8*>(&header));

    ASSERT_MSG(header.header_length == sizeof(header), "Header size is incorrect");

    // TODO: is root always the first directory in table?
    root.parent = &root;
    LoadDirectory(root, 0);

    if (load_relocations) {
        LoadRelocations();
        LoadExtRelocations();
#ifdef ENABLE_MM3D_PRESENTATION
        const bool usa = patch_path.ends_with("/0004000000125500/romfs/");
        const bool europe = patch_path.ends_with("/0004000000125600/romfs/");
        const bool japan = patch_path.ends_with("/00040000000D6E00/romfs/");
        const auto read = [](const FileRelocationInfo& file) -> std::vector<u8> {
            if (file.type != 1 || file.size > 2 * 1024 * 1024)
                return {};
            FileUtil::IOFile input(file.replace_file_path, "rb");
            std::vector<u8> bytes(file.size);
            if (!input.IsOpen() || input.ReadBytes(bytes.data(), bytes.size()) != bytes.size())
                return {};
            return bytes;
        };
        // Commit each feature's resources together, including every language
        // that can be selected without rebooting.
        struct Pending {
            FileRelocationInfo* file;
            std::vector<u8> bytes;
        };
        std::vector<Pending> pending;
        const auto commit = [&] {
            for (auto& entry : pending) {
                entry.file->type = 2;
                entry.file->size = entry.bytes.size();
                entry.file->patched_file = std::move(entry.bytes);
            }
            pending.clear();
        };
        const auto load = [&](const char* path, bool include_patched = false) -> Pending {
            const auto found = file_path_map.find(path);
            if (found == file_path_map.end())
                return {};
            auto& file = found->second->relocation;
            if (file.type == 1)
                return {&file, read(file)};
            if (include_patched && file.type == 2)
                return {&file, file.patched_file};
            if (file.type != 0 || file.size > 2 * 1024 * 1024)
                return {};
            std::vector<u8> bytes(file.size);
            if (romfs->ReadFile(file.original_offset, bytes.size(), bytes.data()) != bytes.size())
                return {};
            return {&file, std::move(bytes)};
        };
        if ((usa || europe || japan) && MM3D::ClassicDekuShrine::compatible) {
            namespace Shrine = MM3D::ClassicDekuShrine;
            auto room = load(Shrine::Room);
            if (Shrine::Prepare(room.bytes, load(Shrine::WallArchive).bytes)) {
                pending.push_back(std::move(room));
                commit();
                Shrine::enabled = true;
            }
        }
        if ((usa || europe || japan) && MM3D::OdolwaArena::Enabled()) {
            auto room = load(MM3D::OdolwaArena::Room);
            if (MM3D::OdolwaArena::Prepare(room.bytes)) {
                pending.push_back(std::move(room));
                commit();
            }
        }
        if ((usa || europe || japan) &&
            (MM3D::ClassicBombers::NeedsDialogue() || MM3D::ClassicBomberLocations::requested ||
             MM3D::NotebookPopups::requested ||
             MM3D::ClassicStoneMask::requested || MM3D::ClassicStrayFairies::requested ||
             MM3D::ClassicDekuPalace::requested || MM3D::ClassicSpiderHouse::enabled ||
             MM3D::ClassicSoaring::requested || MM3D::ClassicTatl::requested ||
             MM3D::ClassicGoronElder::requested ||
             MM3D::ClassicWell::enabled)) {
            const auto pack = MM3D::Translation::active.load();
            const auto messages = usa ? "/message/us/" : europe ? "/message/eu/" : "/message/jp/";
            const auto tower = file_path_map.find("/scenes/z2_insidetower_info.zsi");
            std::vector<u8> scene;
            if (MM3D::ClassicBombers::requested && tower != file_path_map.end())
                scene = MM3D::ClassicBombers::SkipSalesmanGift(read(tower->second->relocation));
            // Only the Notebook quest requires a matching Clock Tower scene.
            if (MM3D::ClassicBombers::NeedsDialogue() && (!MM3D::ClassicBombers::requested || !scene.empty())) {
                // The imported layer sits above this one. Its messages are
                // merged at mount time, but the Clock Tower still lives here.
                if (pack) {
                    MM3D::ClassicBombers::resources_ready = std::any_of(
                        pack->archives.begin(), pack->archives.end(),
                        [](const auto& entry) { return entry.second.bomber_compatible; });
                } else {
                    for (const auto& [path, file] : file_path_map) {
                        if (!path.starts_with(messages) || !path.ends_with(".gmsg"))
                            continue;
                        auto& archive = file->relocation;
                        auto text = MM3D::ClassicBombers::ExpandDialogue(read(archive));
                        if (text.empty())
                            continue;
                        archive.type = 2;
                        archive.size = text.size();
                        archive.patched_file = std::move(text);
                        MM3D::ClassicBombers::resources_ready = true;
                    }
                }
                if (!scene.empty())
                    tower->second->classic_tower = std::move(scene);
            }
            const auto title = usa ? MM3D::Region::USA
                                   : europe ? MM3D::Region::Europe : MM3D::Region::Japan;
            const auto files = MM3D::NotebookPopups::DialogueFiles(title, pack != nullptr);
            bool well_ready = false;
            const auto prepare_messages = [&](auto prepare, bool english_only = false) {
                for (const auto& entry : files) {
                    if (english_only && MM3D::Region::TextLanguage(entry.language) != 2)
                        continue;
                    const auto found = file_path_map.find(entry.path);
                    if (found == file_path_map.end())
                        return false;
                    auto& file = found->second->relocation;
                    const bool verified = file.type == 2 && (MM3D::ClassicBombers::resources_ready ||
                                                              MM3D::NotebookPopups::enabled ||
                                                              MM3D::ClassicStoneMask::enabled ||
                                                              MM3D::ClassicTatl::enabled ||
                                                              MM3D::ClassicSpiderHouse::dialogue_ready ||
                                                              well_ready);
                    auto bytes = verified ? file.patched_file : read(file);
                    if (!prepare(bytes, entry.language, verified))
                        return false;
                    pending.push_back({&file, std::move(bytes)});
                }
                return true;
            };
            if (MM3D::NotebookPopups::requested && !files.empty() &&
                prepare_messages(MM3D::NotebookPopups::PrepareDialogue)) {
                commit();
                MM3D::NotebookPopups::enabled = true;
            }
            if (MM3D::ClassicSoaring::requested) {
                const auto prepare_swamp = [&](bool clear) {
                    const std::string base = clear ? "/scenes/z2_20sichitai2" : "/scenes/z2_20sichitai";
                    auto scene = load((base + "_info.zsi").c_str());
                    auto entrance = load((base + "_0_info.zsi").c_str());
                    auto ledge = load((base + "_1_info.zsi").c_str());
                    if (!MM3D::ClassicSoaring::Prepare(scene.bytes, entrance.bytes, ledge.bytes, clear))
                        return false;
                    pending.push_back(std::move(scene));
                    pending.push_back(std::move(entrance));
                    pending.push_back(std::move(ledge));
                    return true;
                };
                pending.clear();
                if (prepare_swamp(false) && prepare_swamp(true)) {
                    commit();
                    MM3D::ClassicSoaring::enabled = true;
                }
                pending.clear();
            }
            if (MM3D::ClassicGoronElder::requested) {
                auto islands = load("/scenes/z2_17setugen_0_info.zsi");
                auto village = load("/scenes/z2_10yukiyamanomura_0_info.zsi");
                auto island_scene = load("/scenes/z2_17setugen_info.zsi");
                auto village_scene = load("/scenes/z2_10yukiyamanomura_info.zsi");
                if (MM3D::ClassicGoronElder::Prepare(islands.bytes, village.bytes,
                                                     island_scene.bytes, village_scene.bytes)) {
                    pending.clear();
                    pending.push_back(std::move(islands));
                    pending.push_back(std::move(village));
                    commit();
                    MM3D::ClassicGoronElder::enabled = true;
                }
            }
            if (MM3D::ClassicDekuPalace::requested) {
                auto scene = load("/scenes/kakusiana_info.zsi");
                auto cave = load("/scenes/kakusiana_12_info.zsi");
                auto palace = load("/scenes/z2_22dekucity_0_info.zsi");
                if (MM3D::ClassicDekuPalace::Prepare(scene.bytes, cave.bytes, palace.bytes)) {
                    pending.clear();
                    pending.push_back(std::move(scene));
                    pending.push_back(std::move(cave));
                    pending.push_back(std::move(palace));
                    commit();
                    MM3D::ClassicDekuPalace::enabled = true;
                }
            }
            if (MM3D::ClassicBomberLocations::requested) {
                auto north = load("/scenes/z2_backtown_0_info.zsi");
                auto east = load("/scenes/z2_town_0_info.zsi");
                auto south = load("/scenes/z2_clocktower_0_info.zsi");
                auto pool = load("/scenes/z2_alley_0_info.zsi");
                if (MM3D::ClassicBomberLocations::Prepare(north.bytes, east.bytes, south.bytes,
                                                        pool.bytes)) {
                    pending.clear();
                    pending.push_back(std::move(north));
                    pending.push_back(std::move(east));
                    pending.push_back(std::move(south));
                    pending.push_back(std::move(pool));
                    commit();
                    MM3D::ClassicBomberLocations::enabled = true;
                }
            }
            if (MM3D::ClassicStrayFairies::requested) {
                auto bridge = load("/scenes/z2_miturin_3_info.zsi");
                auto key = load("/scenes/z2_miturin_5_info.zsi");
                auto dragonflies = load("/scenes/z2_miturin_10_info.zsi");
                auto ramp = load("/scenes/z2_hakugin_2_info.zsi");
                if (MM3D::ClassicStrayFairies::Prepare(
                        load("/scenes/z2_miturin_info.zsi").bytes,
                        load("/scenes/z2_hakugin_info.zsi").bytes, bridge.bytes, key.bytes,
                        dragonflies.bytes, ramp.bytes)) {
                    pending.clear();
                    pending.push_back(std::move(bridge));
                    pending.push_back(std::move(key));
                    pending.push_back(std::move(dragonflies));
                    pending.push_back(std::move(ramp));
                    commit();
                    MM3D::ClassicStrayFairies::enabled = true;
                }
            }
            if (MM3D::ClassicStoneMask::requested && !files.empty()) {
                pending.clear();
                auto room = load("/scenes/z2_ikanamae_0_info.zsi");
                auto schedule = load("/layout/schedule/schedule.scd");
                if (MM3D::ClassicStoneMask::PrepareSchedule(schedule.bytes) &&
                    MM3D::ClassicStoneMask::PrepareRoad(load("/scenes/z2_ikanamae_info.zsi").bytes,
                                                       room.bytes) &&
                    prepare_messages(MM3D::ClassicStoneMask::PrepareDialogue)) {
                    pending.push_back(std::move(room));
                    pending.push_back(std::move(schedule));
                    commit();
                    MM3D::ClassicStoneMask::enabled = true;
                }
            }
            if (MM3D::ClassicTatl::requested && !files.empty()) {
                pending.clear();
                if (prepare_messages(MM3D::ClassicTatl::PrepareDialogue)) {
                    commit();
                    MM3D::ClassicTatl::enabled = true;
                }
            }
            if (MM3D::ClassicSpiderHouse::enabled && !files.empty()) {
                pending.clear();
                if (prepare_messages(MM3D::ClassicSpiderHouse::PrepareDialogue)) {
                    commit();
                    MM3D::ClassicSpiderHouse::dialogue_ready = true;
                }
            }
            if (MM3D::ClassicWell::enabled && !files.empty()) {
                pending.clear();
                if (prepare_messages([](auto& data, u32 language, bool verified) {
                        return MM3D::ClassicWell::PrepareClues(data, language, verified, false);
                    })) {
                    commit();
                    well_ready = true;
                }
            }
            if (MM3D::ClassicSoaring::enabled && !files.empty()) {
                pending.clear();
                if (prepare_messages(MM3D::ClassicSoaring::PrepareDialogue, true))
                    commit();
            }
        }
        // Apply dialogue edits on the outermost layer, after translations and
        // earlier edits to the same archives. Stage each feature independently.
        const auto pack = MM3D::Translation::active.load();
        if (pack ? patch_path == pack->romfs : (usa || europe || japan)) {
            const auto title = pack || usa ? MM3D::Region::USA
                                           : europe ? MM3D::Region::Europe : MM3D::Region::Japan;
            const auto stage_dialogue = [&](auto prepare) {
                pending.clear();
                for (const auto& entry : MM3D::NotebookPopups::DialogueFiles(title, false)) {
                    if (pack && !pack->archives.contains(entry.language))
                        continue;
                    auto archive = load(entry.path, true);
                    if (!prepare(archive.bytes, entry.language))
                        return false;
                    pending.push_back(std::move(archive));
                }
                return !pending.empty();
            };
            const auto patch_dialogue = [&](auto prepare) {
                if (!stage_dialogue(prepare))
                    return false;
                commit();
                return true;
            };
            const auto fan = pack ? MM3D::FanText::mounted.load() : MM3D::FanText::Off;
            if (fan) {
                const auto localized = [&](auto prepare) {
                    return patch_dialogue([&](auto& bytes, u32 slot) {
                        return prepare(bytes, slot, true, fan);
                    });
                };
                if (MM3D::ClassicStoneMask::requested) {
                    namespace Stone = MM3D::ClassicStoneMask;
                    auto room = load("/scenes/z2_ikanamae_0_info.zsi", true);
                    auto schedule = load("/layout/schedule/schedule.scd", true);
                    if (Stone::PrepareSchedule(schedule.bytes) &&
                        Stone::PrepareRoad(load("/scenes/z2_ikanamae_info.zsi", true).bytes, room.bytes) &&
                        localized(Stone::PrepareLocalized)) {
                        pending.push_back(std::move(room));
                        pending.push_back(std::move(schedule));
                        commit();
                        Stone::enabled = true;
                    }
                }
                if (MM3D::ClassicTatl::requested && localized(MM3D::ClassicTatl::PrepareLocalized))
                    MM3D::ClassicTatl::enabled = true;
                if (MM3D::ClassicSpiderHouse::enabled &&
                    localized(MM3D::ClassicSpiderHouse::PrepareLocalized))
                    MM3D::ClassicSpiderHouse::dialogue_ready = true;
                if (MM3D::ClassicSoaring::enabled)
                    patch_dialogue([&](auto& bytes, u32 slot) {
                        return MM3D::ClassicFan::OwlQuestion(bytes, slot, fan);
                    });
            }
            if (MM3D::ClassicTatl::enabled) {
                pending.clear();
                auto garden = load("/scenes/z2_22dekucity_1_info.zsi", true);
                if (MM3D::ClassicTatl::SkipPalaceFlightHint(garden.bytes))
                    pending.push_back(std::move(garden));
                // Keep the swamp's first-visit scene introduction.
                auto ledge = load("/scenes/z2_20sichitai_1_info.zsi", true);
                if (MM3D::ClassicTatl::SkipPondTutorial(ledge.bytes))
                    pending.push_back(std::move(ledge));
                commit();
            }
            if (MM3D::ClassicDekuPalace::enabled)
                patch_dialogue(MM3D::ClassicDekuPalace::RemoveShortcutHint);
            if (MM3D::ClassicAnjuKafei::compatible) {
                namespace AK = MM3D::ClassicAnjuKafei;
                pending.clear();
                // Both base and update archives can mount in a single boot.
                // A sparse update may omit resources supplied by the base.
                auto schedule = load("/layout/schedule/schedule.scd", true);
                auto upper = load("/layout/Joker.Main.Play.SubMenu.ScheCharUp.gar", true);
                auto lower = load("/layout/Joker.Main.Play.SubMenu.ScheCharBottom.gar", true);
                if (AK::PrepareSchedule(schedule.bytes) && AK::PrepareBars(upper.bytes, lower.bytes)) {
                    pending.push_back(std::move(schedule));
                    pending.push_back(std::move(upper));
                    pending.push_back(std::move(lower));
                    commit();
                    AK::handoff = true;
                }
                if (patch_dialogue([&](auto& bytes, u32 language) {
                        return AK::PrepareDialogue(bytes, language, pack != nullptr, fan);
                    }))
                    AK::room_key = true;
            }
            // Stage the move on the outer layer so imported dialogue, Bomber
            // locations and earlier notebook edits survive the relocation.
            if (MM3D::ClassicBank::requested) {
                namespace Bank = MM3D::ClassicBank;
                auto west = load("/scenes/z2_ichiba_0_info.zsi", true);
                auto south = load("/scenes/z2_clocktower_0_info.zsi", true);
                auto north = load("/scenes/z2_backtown_0_info.zsi", true);
                auto east = load("/scenes/z2_town_0_info.zsi", true);
                auto tower_scene = load("/scenes/z2_clocktower_info.zsi", true);
                auto schedule = load("/layout/schedule/schedule.scd", true);
                if (Bank::PrepareSchedule(schedule.bytes) &&
                    Bank::Prepare(west.bytes, south.bytes, tower_scene.bytes, north.bytes, east.bytes) &&
                    stage_dialogue([&](auto& bytes, u32 slot) {
                        return Bank::PrepareDirections(bytes, slot, fan);
                    })) {
                    pending.push_back(std::move(west));
                    pending.push_back(std::move(south));
                    pending.push_back(std::move(north));
                    pending.push_back(std::move(east));
                    pending.push_back(std::move(tower_scene));
                    pending.push_back(std::move(schedule));
                    commit();
                    Bank::enabled = true;
                }
            }
        }
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        if (usa || europe || japan) {
            namespace Poe = MM3D::PoePreview;
            auto pool = load(Poe::Room, true);
            if (Poe::Prepare(pool.bytes)) {
                auto& file = *file_path_map.at(Poe::Room);
                file.relocation.type = 2;
                file.relocation.size = pool.bytes.size();
                file.relocation.patched_file = std::move(pool.bytes);
                file.poe_preview = true;
                Poe::ready = true;
            }
        }
#endif
#endif
    }

    RebuildMetadata();
}

LayeredFS::~LayeredFS() = default;

u32 LayeredFS::LoadDirectory(Directory& current, u32 offset) {
    DirectoryMetadata metadata;
    romfs->ReadFile(header.directory_metadata_table.offset + offset, sizeof(metadata),
                    reinterpret_cast<u8*>(&metadata));

    current.name = ReadName(header.directory_metadata_table.offset + offset + sizeof(metadata),
                            metadata.name_length);
    current.path = current.parent->path + current.name + DIR_SEP;
    directory_path_map.emplace(current.path, &current);

    u32 file_offset = metadata.first_file_offset;
    while (file_offset != 0xFFFFFFFF) {
        file_offset = LoadFile(current, file_offset);
    }

    u32 child_directory_offset = metadata.first_child_directory_offset;
    while (child_directory_offset != 0xFFFFFFFF) {
        auto child = std::make_unique<Directory>();
        auto& directory = *child;
        directory.parent = &current;
        current.directories.emplace_back(std::move(child));
        child_directory_offset = LoadDirectory(directory, child_directory_offset);
    }

    return metadata.next_sibling_offset;
}

u32 LayeredFS::LoadFile(Directory& parent, u32 offset) {
    FileMetadata metadata;
    romfs->ReadFile(header.file_metadata_table.offset + offset, sizeof(metadata),
                    reinterpret_cast<u8*>(&metadata));

    auto file = std::make_unique<File>();
    file->name = ReadName(header.file_metadata_table.offset + offset + sizeof(metadata),
                          metadata.name_length);
    file->path = parent.path + file->name;
    file->relocation.original_offset = header.file_data_offset + metadata.file_data_offset;
    file->relocation.size = metadata.file_data_length;
    file->parent = &parent;

    file_path_map.emplace(file->path, file.get());
    parent.files.emplace_back(std::move(file));

    return metadata.next_sibling_offset;
}

std::string LayeredFS::ReadName(u32 offset, u32 name_length) {
    std::vector<u16_le> buffer(name_length / sizeof(u16_le));
    romfs->ReadFile(offset, name_length, reinterpret_cast<u8*>(buffer.data()));

    std::u16string name(buffer.size(), 0);
    std::transform(buffer.begin(), buffer.end(), name.begin(), [](u16_le character) {
        return static_cast<char16_t>(static_cast<u16>(character));
    });
    return Common::UTF16ToUTF8(name);
}

void LayeredFS::LoadRelocations() {
    if (!FileUtil::Exists(patch_path)) {
        return;
    }

    const FileUtil::DirectoryEntryCallable callback =
        [this, &callback]([[maybe_unused]] u64* num_entries_out, const std::string& directory,
                          const std::string& virtual_name) {
            auto* parent = directory_path_map.at(directory.substr(patch_path.size() - 1));

            if (FileUtil::IsDirectory(directory + virtual_name + DIR_SEP)) {
                const auto path =
                    (directory + virtual_name + DIR_SEP).substr(patch_path.size() - 1);
                if (!directory_path_map.count(path)) { // Add this directory
                    auto child_dir = std::make_unique<Directory>();
                    child_dir->name = virtual_name;
                    child_dir->path = path;
                    child_dir->parent = parent;
                    directory_path_map.emplace(path, child_dir.get());
                    parent->directories.emplace_back(std::move(child_dir));
                    LOG_INFO(Service_FS, "LayeredFS created directory {}", path);
                }
                return FileUtil::ForeachDirectoryEntry(nullptr, directory + virtual_name + DIR_SEP,
                                                       callback);
            }

            const auto path = (directory + virtual_name).substr(patch_path.size() - 1);
            if (!file_path_map.count(path)) { // Newly created file
                auto file = std::make_unique<File>();
                file->name = virtual_name;
                file->path = path;
                file->parent = parent;
                file_path_map.emplace(path, file.get());
                parent->files.emplace_back(std::move(file));
                LOG_INFO(Service_FS, "LayeredFS created file {}", path);
            }

            auto* file = file_path_map.at(path);
            file->relocation.type = 1;
            file->relocation.replace_file_path = directory + virtual_name;
            file->relocation.size = FileUtil::GetSize(directory + virtual_name);
            LOG_INFO(Service_FS, "LayeredFS replacement file in use for {}", path);
            return true;
        };

    FileUtil::ForeachDirectoryEntry(nullptr, patch_path, callback);
}

void LayeredFS::LoadExtRelocations() {
    if (!FileUtil::Exists(patch_ext_path)) {
        return;
    }

    if (patch_ext_path.back() == '/' || patch_ext_path.back() == '\\') {
        // ScanDirectoryTree expects a path without trailing '/'
        patch_ext_path.erase(patch_ext_path.size() - 1, 1);
    }

    FileUtil::FSTEntry result;
    FileUtil::ScanDirectoryTree(patch_ext_path, result, 256);

    for (const auto& entry : result.children) {
        if (FileUtil::IsDirectory(entry.physicalName)) {
            continue;
        }

        const auto path = entry.physicalName.substr(patch_ext_path.size());
        if (path.size() >= 5 && path.substr(path.size() - 5) == ".stub") {
            // Remove the corresponding file if exists
            const auto file_path = path.substr(0, path.size() - 5);
            if (file_path_map.count(file_path)) {
                auto& file = *file_path_map[file_path];
                file.relocation.type = 3;
                file.relocation.size = 0;
                file_path_map.erase(file_path);
                LOG_INFO(Service_FS, "LayeredFS removed file {}", file_path);
            } else {
                LOG_WARNING(Service_FS, "LayeredFS file for stub {} not found", path);
            }
        } else if (path.size() >= 4) {
            const auto extension = path.substr(path.size() - 4);
            if (extension != ".ips" && extension != ".bps") {
                LOG_WARNING(Service_FS, "LayeredFS unknown ext file {}", path);
            }

            const auto file_path = path.substr(0, path.size() - 4);
            if (!file_path_map.count(file_path)) {
                LOG_WARNING(Service_FS, "LayeredFS original file for patch {} not found", path);
                continue;
            }

            FileUtil::IOFile patch_file(entry.physicalName, "rb");
            if (!patch_file) {
                LOG_ERROR(Service_FS, "LayeredFS Could not open file {}", entry.physicalName);
                continue;
            }

            const auto size = patch_file.GetSize();
            std::vector<u8> patch(size);
            if (patch_file.ReadBytes(patch.data(), size) != size) {
                LOG_ERROR(Service_FS, "LayeredFS Could not read file {}", entry.physicalName);
                continue;
            }

            auto& file = *file_path_map[file_path];
            std::vector<u8> buffer(file.relocation.size); // Original size
            romfs->ReadFile(file.relocation.original_offset, buffer.size(), buffer.data());

            Loader::ResultStatus ret{};
            if (extension == ".ips") {
                ret = Patch::ApplyIpsPatch(patch, buffer);
            } else {
                ret = Patch::ApplyBpsPatch(patch, buffer);
            }

            if (ret == Loader::ResultStatus::Success) {
                LOG_INFO(Service_FS, "LayeredFS patched file {}", file_path);

                file.relocation.type = 2;
                file.relocation.size = buffer.size();
                file.relocation.patched_file = std::move(buffer);
            } else {
                LOG_ERROR(Service_FS, "LayeredFS failed to patch file {}", file_path);
            }
        } else {
            LOG_WARNING(Service_FS, "LayeredFS unknown ext file {}", path);
        }
    }
}

static std::size_t GetNameSize(const std::string& name) {
    std::u16string u16name = Common::UTF8ToUTF16(name);
    return Common::AlignUp(u16name.size() * 2, 4);
}

void LayeredFS::PrepareBuildDirectory(Directory& current) {
    directory_metadata_offset_map.emplace(&current, static_cast<u32>(current_directory_offset));
    directory_list.emplace_back(&current);
    current_directory_offset += sizeof(DirectoryMetadata) + GetNameSize(current.name);
}

void LayeredFS::PrepareBuildFile(File& current) {
    if (current.relocation.type == 3) { // Deleted files are not counted
        return;
    }
    file_metadata_offset_map.emplace(&current, static_cast<u32>(current_file_offset));
    file_list.emplace_back(&current);
    current_file_offset += sizeof(FileMetadata) + GetNameSize(current.name);
}

void LayeredFS::PrepareBuild(Directory& current) {
    for (const auto& child : current.files) {
        PrepareBuildFile(*child);
    }

    for (const auto& child : current.directories) {
        PrepareBuildDirectory(*child);
    }

    for (const auto& child : current.directories) {
        PrepareBuild(*child);
    }
}

// Implementation from 3dbrew
static u32 CalcHash(const std::string& name, u32 parent_offset) {
    u32 hash = parent_offset ^ 123456789;
    std::u16string u16name = Common::UTF8ToUTF16(name);
    for (char16_t c : u16name) {
        hash = (hash >> 5) | (hash << 27);
        hash ^= static_cast<u16>(c);
    }
    return hash;
}

static std::size_t WriteName(u8* dest, std::u16string name) {
    const auto buffer_size = Common::AlignUp(name.size() * 2, 4);
    std::vector<u16_le> buffer(buffer_size / 2);
    std::transform(name.begin(), name.end(), buffer.begin(), [](char16_t character) {
        return static_cast<u16_le>(static_cast<u16>(character));
    });
    std::memcpy(dest, buffer.data(), buffer_size);

    return buffer_size;
}

void LayeredFS::BuildDirectories() {
    directory_metadata_table.resize(current_directory_offset, 0xFF);

    std::size_t written = 0;
    for (const auto& directory : directory_list) {
        DirectoryMetadata metadata;
        std::memset(&metadata, 0xFF, sizeof(metadata));
        metadata.parent_directory_offset = directory_metadata_offset_map.at(directory->parent);

        if (directory->parent != directory) {
            bool flag = false;
            for (const auto& sibling : directory->parent->directories) {
                if (flag) {
                    metadata.next_sibling_offset = directory_metadata_offset_map.at(sibling.get());
                    break;
                } else if (sibling.get() == directory) {
                    flag = true;
                }
            }
        }

        if (!directory->directories.empty()) {
            metadata.first_child_directory_offset =
                directory_metadata_offset_map.at(directory->directories.front().get());
        }

        if (!directory->files.empty()) {
            metadata.first_file_offset =
                file_metadata_offset_map.at(directory->files.front().get());
        }

        const auto bucket = CalcHash(directory->name, metadata.parent_directory_offset) %
                            directory_hash_table.size();
        metadata.hash_bucket_next = directory_hash_table[bucket];
        directory_hash_table[bucket] = directory_metadata_offset_map.at(directory);

        // Write metadata and name
        std::u16string u16name = Common::UTF8ToUTF16(directory->name);
        metadata.name_length = static_cast<u32_le>(u16name.size() * 2);

        std::memcpy(directory_metadata_table.data() + written, &metadata, sizeof(metadata));
        written += sizeof(metadata);

        written += WriteName(directory_metadata_table.data() + written, u16name);
    }

    ASSERT_MSG(written == directory_metadata_table.size(),
               "Calculated size for directory metadata table is wrong");
}

void LayeredFS::BuildFiles() {
    file_metadata_table.resize(current_file_offset, 0xFF);

    std::size_t written = 0;
    for (const auto& file : file_list) {
        FileMetadata metadata;
        std::memset(&metadata, 0xFF, sizeof(metadata));

        metadata.parent_directory_offset = directory_metadata_offset_map.at(file->parent);

        bool flag = false;
        for (const auto& sibling : file->parent->files) {
            if (sibling->relocation.type == 3) { // removed file
                continue;
            }
            if (flag) {
                metadata.next_sibling_offset = file_metadata_offset_map.at(sibling.get());
                break;
            } else if (sibling.get() == file) {
                flag = true;
            }
        }

        metadata.file_data_offset = current_data_offset;
        metadata.file_data_length = file->relocation.size;
        current_data_offset += Common::AlignUp(metadata.file_data_length, 16);
        if (metadata.file_data_length != 0) {
            data_offset_map.emplace(metadata.file_data_offset, file);
        }

        const auto bucket =
            CalcHash(file->name, metadata.parent_directory_offset) % file_hash_table.size();
        metadata.hash_bucket_next = file_hash_table[bucket];
        file_hash_table[bucket] = file_metadata_offset_map.at(file);

        // Write metadata and name
        std::u16string u16name = Common::UTF8ToUTF16(file->name);
        metadata.name_length = static_cast<u32_le>(u16name.size() * 2);

        std::memcpy(file_metadata_table.data() + written, &metadata, sizeof(metadata));
        written += sizeof(metadata);

        written += WriteName(file_metadata_table.data() + written, u16name);
    }

    ASSERT_MSG(written == file_metadata_table.size(),
               "Calculated size for file metadata table is wrong");
}

// Implementation from 3dbrew
static std::size_t GetHashTableSize(std::size_t entry_count) {
    if (entry_count < 3) {
        return 3;
    } else if (entry_count < 19) {
        return entry_count | 1;
    } else {
        std::size_t count = entry_count;
        while (count % 2 == 0 || count % 3 == 0 || count % 5 == 0 || count % 7 == 0 ||
               count % 11 == 0 || count % 13 == 0 || count % 17 == 0) {
            count++;
        }
        return count;
    }
}

void LayeredFS::RebuildMetadata() {
    PrepareBuildDirectory(root);
    PrepareBuild(root);

    directory_hash_table.resize(GetHashTableSize(directory_list.size()), 0xFFFFFFFF);
    file_hash_table.resize(GetHashTableSize(file_list.size()), 0xFFFFFFFF);

    BuildDirectories();
    BuildFiles();

    // Create header
    RomFSHeader header;
    header.header_length = sizeof(header);
    header.directory_hash_table = {
        /*offset*/ sizeof(header),
        /*length*/ static_cast<u32_le>(directory_hash_table.size() * sizeof(u32_le))};
    header.directory_metadata_table = {
        /*offset*/
        header.directory_hash_table.offset + header.directory_hash_table.length,
        /*length*/ static_cast<u32_le>(directory_metadata_table.size())};
    header.file_hash_table = {
        /*offset*/
        header.directory_metadata_table.offset + header.directory_metadata_table.length,
        /*length*/ static_cast<u32_le>(file_hash_table.size() * sizeof(u32_le))};
    header.file_metadata_table = {/*offset*/ header.file_hash_table.offset +
                                      header.file_hash_table.length,
                                  /*length*/ static_cast<u32_le>(file_metadata_table.size())};
    header.file_data_offset =
        Common::AlignUp(header.file_metadata_table.offset + header.file_metadata_table.length, 16);

    // Write hash table and metadata table
    metadata.resize(header.file_data_offset);
    std::memcpy(metadata.data(), &header, header.header_length);
    std::memcpy(metadata.data() + header.directory_hash_table.offset, directory_hash_table.data(),
                header.directory_hash_table.length);
    std::memcpy(metadata.data() + header.directory_metadata_table.offset,
                directory_metadata_table.data(), header.directory_metadata_table.length);
    std::memcpy(metadata.data() + header.file_hash_table.offset, file_hash_table.data(),
                header.file_hash_table.length);
    std::memcpy(metadata.data() + header.file_metadata_table.offset, file_metadata_table.data(),
                header.file_metadata_table.length);
}

std::size_t LayeredFS::GetSize() const {
    return metadata.size() + current_data_offset;
}

std::size_t LayeredFS::ReadFile(std::size_t offset, std::size_t length, u8* buffer) {
    ASSERT_MSG(offset + length <= GetSize(), "Out of bound");

    std::size_t read_size = 0;
    if (offset < metadata.size()) {
        // First read the metadata
        const auto to_read = std::min(metadata.size() - offset, length);
        std::memcpy(buffer, metadata.data() + offset, to_read);
        read_size += to_read;
        offset = 0;
    } else {
        offset -= metadata.size();
    }

    // Read files
    auto current = (--data_offset_map.upper_bound(offset));
    while (read_size < length) {
        const auto relative_offset = offset - current->first;
        std::size_t to_read{};
        if (current->second->relocation.size > relative_offset) {
            to_read = std::min<std::size_t>(current->second->relocation.size - relative_offset,
                                            length - read_size);
        }
        const auto alignment =
            std::min<std::size_t>(Common::AlignUp(current->second->relocation.size, 16) -
                                      relative_offset,
                                  length - read_size) -
            to_read;

        // Read the file in different ways depending on relocation type
        auto& relocation = current->second->relocation;
#ifdef ENABLE_MM3D_PRESENTATION
        // The tower is shared by every language. Only serve the alternate
        // after the running game has selected a compatible expanded archive.
        const auto& tower = current->second->classic_tower;
        if (!tower.empty() && MM3D::ClassicBombers::status == MM3D::ClassicBombers::Status::On) {
            std::memcpy(buffer + read_size, tower.data() + relative_offset, to_read);
        } else
#endif
        if (relocation.type == 0) { // none
            romfs->ReadFile(relocation.original_offset + relative_offset, to_read,
                            buffer + read_size);
        } else if (relocation.type == 1) { // replace
            FileUtil::IOFile replace_file(relocation.replace_file_path, "rb");
            if (replace_file) {
                replace_file.Seek(relative_offset, SEEK_SET);
                replace_file.ReadBytes(buffer + read_size, to_read);
            } else {
                LOG_ERROR(Service_FS, "Could not open replacement file for {}",
                          current->second->path);
            }
        } else if (relocation.type == 2) { // patch
            std::memcpy(buffer + read_size, relocation.patched_file.data() + relative_offset,
                        to_read);
#if defined(ENABLE_MM3D_PRESENTATION) && !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
            if (current->second->poe_preview)
                MM3D::PoePreview::Apply({buffer + read_size, to_read}, relative_offset);
#endif
        } else {
            UNREACHABLE();
        }

        std::memset(buffer + read_size + to_read, 0, alignment);

        read_size += to_read + alignment;
        offset += to_read + alignment;
        current++;
    }

    return read_size;
}

bool LayeredFS::ExtractDirectory(Directory& current, const std::string& target_path) {
    if (!FileUtil::CreateFullPath(target_path + current.path)) {
        LOG_ERROR(Service_FS, "Could not create path {}", target_path + current.path);
        return false;
    }

    constexpr std::size_t BufferSize = 0x10000;
    std::array<u8, BufferSize> buffer;
    for (const auto& file : current.files) {
        // Extract file
        const auto path = target_path + file->path;
        LOG_INFO(Service_FS, "Extracting {} to {}", file->path, path);

        FileUtil::IOFile target_file(path, "wb");
        if (!target_file) {
            LOG_ERROR(Service_FS, "Could not open file {}", path);
            return false;
        }

        std::size_t written = 0;
        while (written < file->relocation.size) {
            const auto to_read =
                std::min<std::size_t>(buffer.size(), file->relocation.size - written);
            if (romfs->ReadFile(file->relocation.original_offset + written, to_read,
                                buffer.data()) != to_read) {
                LOG_ERROR(Service_FS, "Could not read from RomFS");
                return false;
            }

            if (target_file.WriteBytes(buffer.data(), to_read) != to_read) {
                LOG_ERROR(Service_FS, "Could not write to file {}", path);
                return false;
            }

            written += to_read;
        }
    }

    for (const auto& directory : current.directories) {
        if (!ExtractDirectory(*directory, target_path)) {
            return false;
        }
    }

    return true;
}

bool LayeredFS::DumpRomFS(const std::string& target_path) {
    std::string path = target_path;
    if (path.back() == '/' || path.back() == '\\') {
        path.erase(path.size() - 1, 1);
    }

    return ExtractDirectory(root, path);
}

} // namespace FileSys
