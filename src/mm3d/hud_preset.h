// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QString>
#include <atomic>
#include <memory>
#include <mutex>

namespace MM3D {
struct Settings;
namespace HudPreset {
QString Export(const Settings& settings, const QString& path);
QString Import(Settings& settings, const QString& path, const QString& profile_path);

// Qt owns the native dialog. Only the requesting overlay can consume its result,
// so a dialog left open during shutdown cannot modify a subsequent game.
enum class Action { ImportHud, ExportHud, ImportClock, ImportClockZip, ImportClockFolder };
struct Dialog {
    explicit Dialog(Action action_) : action(action_) {}
    const Action action;
    QString path;
    std::atomic<bool> ready{false};
};
inline std::mutex dialog_mutex;
inline std::weak_ptr<Dialog> pending;
inline std::shared_ptr<Dialog> RequestDialog(Action action) {
    auto dialog = std::make_shared<Dialog>(action);
    std::scoped_lock lock(dialog_mutex);
    pending = dialog;
    return dialog;
}
inline std::shared_ptr<Dialog> TakeDialog() {
    std::scoped_lock lock(dialog_mutex);
    auto dialog = pending.lock();
    pending.reset();
    return dialog;
}
}
}
