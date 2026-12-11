// SPDX-License-Identifier: GPL-2.0-or-later
#include "mm3d/player_defaults_editor.h"

#include <QFile>
#include <QJsonDocument>
#include <QLockFile>
#include <QSaveFile>
#include <imgui.h>

namespace MM3D {
namespace {
const QString defaultsPath = QStringLiteral(MM3D_SOURCE_ROOT "/tools/mm3d/player-defaults.json");
const QString basePath = QStringLiteral(MM3D_SOURCE_ROOT "/resources/mm3d/defaults/presentation.json");

QJsonObject WithOverrides(QJsonObject base, const QJsonObject& overrides) {
    for (auto it = overrides.begin(); it != overrides.end(); ++it)
        base.insert(it.key(), it.value());
    return base;
}
}

void PlayerDefaultsDraft::Load() {
    ready = false;
    QFile shipped(basePath), overrides(defaultsPath);
    if (!shipped.open(QIODevice::ReadOnly) || !overrides.open(QIODevice::ReadOnly)) {
        status = "Could not read player defaults from the source checkout.";
        return;
    }
    const auto source = QJsonDocument::fromJson(shipped.readAll()).object();
    original = overrides.readAll();
    stored = QJsonDocument::fromJson(original).object();
    Settings baseline;
    presentation = {};
    if (stored.value("version").toInt() != 1 || !stored.value("frontend").isObject() ||
        !stored.value("presentation").isObject() || !baseline.Load(source) ||
        !presentation.Load(WithOverrides(source, stored.value("presentation").toObject()))) {
        status = "Invalid player defaults file.";
        return;
    }
    base = baseline.Values();
    initial = presentation.Values();
    frontend_base = {{"Renderer/resolution_factor", 4}, {"Renderer/use_hw_shader", false},
                     {"Renderer/async_shader_compilation", false}, {"Renderer/use_vsync", true},
                     {"Renderer/use_disk_shader_cache", true}, {"Utility/custom_textures", false},
                     {"Audio/volume", 1.0}};
    frontend = WithOverrides(frontend_base, stored.value("frontend").toObject());
    status.clear();
    ready = true;
}

void PlayerDefaultsDraft::Save() {
    if (!ready) return;
    QLockFile lock(defaultsPath + ".lock");
    QFile existing(defaultsPath);
    if (!lock.tryLock(0) || !existing.open(QIODevice::ReadOnly) || existing.readAll() != original) {
        status = "Defaults changed on disk or are locked. Reload before saving.";
        return;
    }
    existing.close();
    const auto current = presentation.Values();
    auto overrides = stored.value("presentation").toObject();
    for (auto it = current.begin(); it != current.end(); ++it) {
        // The same file supplies the fixed appearance for existing player installations.
        if (it.key().startsWith("minimap_parchment_")) {
            overrides.insert(it.key(), it.value());
            continue;
        }
        if (it.value() == initial.value(it.key())) continue;
        if (it.value() == base.value(it.key())) overrides.remove(it.key());
        else overrides.insert(it.key(), it.value());
    }
    // Older profiles inherit the pass setting from ammo when it is absent.
    if (overrides.contains("hd_ammo_enabled"))
        overrides.insert("hd_fishing_pass_enabled", presentation.ammo_numbers.fishing_pass_enabled);
    overrides.remove("fix_bloom");
    overrides.remove("hd_pictograph_photos");
    if (overrides.contains("hud_player_layout"))
        overrides.insert("player_hud_layout_version", HudAdjustments::LayoutVersion);
    if (overrides.contains("hle_audio_accuracy"))
        overrides.insert("hle_audio_mode_version", 1);
    auto front = frontend;
    for (auto it = frontend_base.begin(); it != frontend_base.end(); ++it)
        if (it.value() == front.value(it.key())) front.remove(it.key());
    const QJsonObject next{{"version", 1}, {"presentation", overrides}, {"frontend", front}};
    const auto data = QJsonDocument(next).toJson();
    QSaveFile file(defaultsPath);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        status = "Could not save player defaults to the source checkout.";
        return;
    }
    original = data;
    stored = next;
    initial = current;
    status = "Saved for new desktop installations.";
}

void PlayerDefaultsDraft::ShowProfileActionHint() {
    status = "This action uses the current installation. Open F2 to use it.";
}

void PlayerDefaultsDraft::DrawActions(const Settings& running) {
    ImGui::BeginDisabled(!ready);
    if (ImGui::Button("Save player defaults")) {
        const bool enabled = presentation.minimap_parchment.enabled;
        presentation.minimap_parchment = running.minimap_parchment;
        presentation.minimap_parchment.enabled = enabled;
        Save();
    }
    ImGui::SameLine();
    if (ImGui::Button("Use current F2 HUD layout")) {
        presentation.player_hud.player = running.player_hud.player;
        status = "Current F2 HUD layout copied into the draft.";
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Reload from disk")) Load();
    if (!status.isEmpty()) ImGui::Text("%s", status.toUtf8().constData());
}
} // namespace MM3D
