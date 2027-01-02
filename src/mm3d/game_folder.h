// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/region.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtEndian>

namespace MM3D::GameFolder {

inline constexpr auto JapanHash =
    "661da9d2a316edf7e8ac862067415f1936c36aa09833c396b69f482654465b57";
inline constexpr auto EuropeHash =
    "a26108ef34b49df421cca20eda1b4f38f596ebef9ac6b9c70a64245be055a722";
inline constexpr auto Hash = "9c756279e3ec00bb9009f92ca2e7b9ec8b1fcdfcd9de057658b209caa24323da";

inline bool LauncherManaged() {
    return qEnvironmentVariable("RECOMPLAUNCHER") == QStringLiteral("1");
}

// Root holds portable data outside the mounted AppImage or signed app.
inline QString PortableRoot() {
    // AppImage mounts its executable read-only; use the folder holding the image.
    const auto appimage = qEnvironmentVariable("APPIMAGE");
#ifdef Q_OS_LINUX
    // When running an extracted AppImage, AppRun may enter usr/bin before
    // executing us, so find its top level independently of the working directory.
    if (appimage.isEmpty()) {
        QDir dir(QCoreApplication::applicationDirPath());
        if (dir.dirName() == QStringLiteral("bin") && dir.cdUp() &&
            dir.dirName() == QStringLiteral("usr") && dir.cdUp() &&
            dir.exists(QStringLiteral("recomplauncher.json")))
            return dir.absolutePath();
    }
#endif
#ifdef Q_OS_MACOS
    // The executable is inside Dekui.app/Contents/MacOS; portable data and
    // the user's game belong beside the app, outside its signed contents.
    QDir bundle(QCoreApplication::applicationDirPath());
    if (bundle.dirName() == QStringLiteral("MacOS") && bundle.cdUp() &&
        bundle.dirName() == QStringLiteral("Contents") && bundle.cdUp() &&
        bundle.dirName().endsWith(QStringLiteral(".app")) && bundle.cdUp())
        return bundle.absolutePath();
#endif
    return appimage.isEmpty() ? QCoreApplication::applicationDirPath()
                              : QFileInfo(appimage).absolutePath();
}

inline QString Root() {
    return LauncherManaged() ? qEnvironmentVariable("RECOMPLAUNCHER_DATA") : PortableRoot();
}

inline QString PackageRoot() {
#ifdef Q_OS_LINUX
    const auto appdir = qEnvironmentVariable("APPDIR");
    if (!appdir.isEmpty() &&
        QFileInfo::exists(appdir + QStringLiteral("/tools/mm3d/graphical_setup.py")))
        return appdir;
#endif
    return PortableRoot();
}

inline QString selected_rom;

inline QString Configure(const QStringList& arguments, const QDir& invocation_dir) {
    if (LauncherManaged() && !QDir::isAbsolutePath(Root()))
        return QStringLiteral("RecompLauncher must supply an absolute RECOMPLAUNCHER_DATA folder.");

    for (int i = 1; i < arguments.size(); ++i) {
        QString path;
        if (arguments[i] == QStringLiteral("--game")) {
            if (i + 1 < arguments.size())
                path = arguments[++i];
        } else if (arguments[i].startsWith(QStringLiteral("--game=")))
            path = arguments[i].mid(7);
        else
            continue;
        if (path.isEmpty() || !selected_rom.isEmpty() ||
            !QFileInfo(invocation_dir.absoluteFilePath(path)).isFile()) {
            if (LauncherManaged()) {
                const auto action = QStringLiteral(
                    "Open Easy Setup in RecompLauncher and select your game file again.");
                return path.isEmpty() || !selected_rom.isEmpty()
                           ? action
                           : QStringLiteral(
                                 "DekUI could not find the selected game file “%1”.\n\n%2")
                                 .arg(QFileInfo(path).fileName(), action);
            }
            return QStringLiteral(
                "Pass one existing decrypted USA, European or Japanese Rev 1 .cci or .3ds file with --game.");
        }
        selected_rom = invocation_dir.absoluteFilePath(path);
    }
    return {};
}

inline QStringList GameFiles(const QString& root) {
    QStringList candidates;
    for (const auto& file : QDir(root).entryInfoList(QDir::Files, QDir::Name)) {
        const auto suffix = file.suffix().toLower();
        if (suffix == QStringLiteral("cci") || suffix == QStringLiteral("3ds"))
            candidates.push_back(file.fileName());
    }
    return candidates;
}

inline QString FindRom(const QString& root) {
    const auto candidates = GameFiles(root);
    if (candidates.size() == 1)
        return QDir(root).absoluteFilePath(candidates.front());
    if (!candidates.empty())
        return {}; // Never silently choose between games.
    // Preserve existing portable installations without moving their game/saves.
    const auto legacy = root + QStringLiteral("/game/mm3d.cci");
    return QFileInfo(legacy).isFile() ? legacy : QString{};
}

inline QString Rom() {
    return selected_rom.isEmpty() ? FindRom(Root()) : selected_rom;
}

inline QString MissingGameMessage(const QString& root = Root()) {
    const auto candidates = GameFiles(root);
    if (candidates.size() > 1)
        return QStringLiteral(
                   "DekUI found more than one game file in this folder:\n%1\n\n"
                   "Keep the game you want to play here, move the others to another folder, and reopen DekUI.")
            .arg(candidates.join(QLatin1Char('\n')));
    if (LauncherManaged())
        return QStringLiteral(
            "Open Easy Setup in RecompLauncher and select your decrypted USA, European or Japanese Rev 1 cartridge dump (.cci or .3ds).");
    return QStringLiteral(
        "Place exactly one decrypted USA, European or Japanese Rev 1 game-card dump (.cci or .3ds) beside the application, then launch DekUI again.");
}

inline QString User() {
    return Root() + QStringLiteral("/user/");
}

inline QString VerifyCartridge(const QString& path, QByteArray& digest) {
    QFile file(path);
    if (path.isEmpty())
        return MissingGameMessage();
    const auto name = QFileInfo(path).fileName();
    if (!file.open(QIODevice::ReadOnly))
        return QStringLiteral(
                   "DekUI could not open “%1”. Check that the file is accessible and try again.")
            .arg(name);
    const auto invalid_game = [&] {
        return QStringLiteral(
                   "DekUI could not verify “%1”. Use a complete, decrypted USA, European or Japanese "
                   "Rev 1 cartridge dump (.cci or .3ds) from a supported game card.")
            .arg(name);
    };
    const auto header = file.read(512);
    if (header.size() != 512 || header.mid(0x100, 4) != "NCSD")
        return invalid_game();
    const auto word = [&](int at) { return qFromLittleEndian<quint32>(header.constData() + at); };
    const quint64 base = quint64(word(0x120)) * 512, size = quint64(word(0x124)) * 512;
    if (base < 512 || (size != 654643200 && size != 668647424 && size != 650420224) ||
        base + size > quint64(file.size()) || !file.seek(base))
        return invalid_game();
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (quint64 remaining = size; remaining;) {
        const auto bytes = file.read(qint64(qMin<quint64>(remaining, 1024 * 1024)));
        if (bytes.isEmpty())
            return invalid_game();
        hash.addData(bytes);
        remaining -= bytes.size();
    }
    digest = hash.result().toHex();
    if (digest != Hash && digest != EuropeHash && digest != JapanHash)
        return invalid_game();
    return {};
}

// The developer build can link Release/user to a prepared profile. The setup
// helper always appends "user" to its root, so verify the resolved name first.
inline QString DevUpgradeRoot(const QString& user) {
    const auto path = QDir(user).canonicalPath();
    if (path.isEmpty() || QFileInfo(path).fileName() != QStringLiteral("user"))
        return {};
    return QFileInfo(path).absolutePath();
}

inline QString ValidateSetup(const QString& user, const QByteArray& digest,
                             bool* needs_upgrade = nullptr) {
    QFile ready(user + QStringLiteral("setup/ready.json"));
    if (!ready.open(QIODevice::ReadOnly))
        return QStringLiteral(
            "Game setup is incomplete. Preserve your user folder and saves, then try a fresh application folder.");
    const auto setup = QJsonDocument::fromJson(ready.readAll()).object();
    if (setup[QStringLiteral("version")].toInt() != 1 ||
        setup[QStringLiteral("rom_sha256")].toString() != QString::fromLatin1(digest))
        return QStringLiteral(
            "Game setup is incompatible. Keep your saves and prepare a new application folder.");
    if (setup[QStringLiteral("resource_version")].toInt() != 4 ||
        setup[QStringLiteral("layout_version")].toInt() != 12 ||
        (digest == JapanHash &&
         !QFileInfo::exists(
             user + QStringLiteral("load/mods/00040000000D6E00/romfs/message/jp/jpj.gmsg"))) ||
        (digest == EuropeHash &&
         !QFileInfo::exists(
             user + QStringLiteral("load/mods/0004000000125600/romfs/message/eu/eui.gmsg"))) ||
        QFileInfo::exists(user + QStringLiteral("setup/resource-upgrade-pending"))) {
        if (needs_upgrade)
            *needs_upgrade = true;
        return QStringLiteral(
            "Game resource upgrade is incomplete. Close Dekui and launch again to retry. Preserve your user folder and its upgrade backups.");
    }
    return {};
}

inline QString Validate(bool* needs_upgrade = nullptr) {
    if (needs_upgrade)
        *needs_upgrade = false;
    QByteArray digest;
    if (auto error = VerifyCartridge(Rom(), digest); !error.isEmpty())
        return error;
    if (auto error = ValidateSetup(User(), digest, needs_upgrade); !error.isEmpty())
        return error;
    Region::active_title = digest == JapanHash    ? Region::Japan
                           : digest == EuropeHash ? Region::Europe
                                                  : Region::USA;
    return {};
}
}
