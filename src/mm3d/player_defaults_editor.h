// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "mm3d/settings.h"

namespace MM3D {
struct PlayerDefaultsDraft {
    Settings presentation;
    QJsonObject frontend;
    bool ready = false;

    void Load();
    void Save();
    void ShowProfileActionHint();
    void DrawActions(const Settings& running);

private:
    QJsonObject base, initial, stored, frontend_base;
    QByteArray original;
    QString status;
};
}
