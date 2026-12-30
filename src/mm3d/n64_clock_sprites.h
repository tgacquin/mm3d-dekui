// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QImageReader>
#include <QString>
#include <iterator>

namespace MM3D::N64Clock {

struct Sprites {
    enum Sprite {
        Diamond,
        Moon,
        Sun,
        Border,
        Lines,
        Star,
        Hour,
        Digit = Hour + 12,
        Colon = Digit + 10,
        Frame,
        Day,
        Count = Day + 3
    };

    // N64 Rice texture IDs, in Sprite order. The clock uses 12 in place of 0.
    // Only the importer reads Rice names. Installed files use Describe().
    static QString RiceFile(int i) {
        static constexpr const char* ids[] = {
            "9B964006", "C453BD2B", "462949A7", "A3C9D775", "87315E8F", "F1B3E7A5", "2D63FD92",
            "649CCFAF", "D26CF8A3", "FAB07B12", "AAE2F364", "D33280E2", "FE30A3D4", "851E5725",
            "3D4499C3", "5BFC483F", "96075524", "99144C84", "C957C4D4", "592BD4B6", "BF2C69F6",
            "E849B796", "ECAFA24E", "C584A3EB", "0F358C49", "C9DC26A3", "038BD489", "F971D07F",
            "2E1A8685", "C2DDB091", "51ADA9D3", "204E2643", "D63FC223",
        };
        static_assert(std::size(ids) == Count);
        const char* format = "4#0";
        if (i == Frame)
            format = "3#0";
        else if (i <= Sun || i >= Day)
            format = "3#1";
        else if (i >= Digit && i <= Colon)
            format = "4#1";
        return QStringLiteral("ZELDA MAJORA'S MASK#%1#%2_all.png")
            .arg(QString::fromLatin1(ids[i]), QString::fromLatin1(format));
    }

    // 2Ship packs also include 3DS clock art and hours 13–24. Match only the
    // original clock symbols from parameter_static and week_static.
    static QString TwoShipFile(int i) {
        static constexpr const char* face[] = {
            "Diamond", "MoonHour", "SunHour", "Border", "HourLines", "StarMinute",
        };
        static constexpr const char* days[] = {"1st", "2nd", "Final"};
        static_assert(std::size(face) == Hour && std::size(days) == Count - Day);
        if (i < Hour)
            return QStringLiteral("gThreeDayClock%1Tex.png").arg(QString::fromLatin1(face[i]));
        if (i < Digit)
            return QStringLiteral("gThreeDayClockHour%1Tex.png").arg(i == Hour ? 12 : i - Hour);
        if (i < Colon)
            return QStringLiteral("gFinalHoursClockDigit%1Tex.png").arg(i - Digit);
        if (i == Colon)
            return QStringLiteral("gFinalHoursClockColonTex.png");
        if (i == Frame)
            return QStringLiteral("gFinalHoursClockFrameTex.png");
        return QStringLiteral("gClockDay%1Tex.png").arg(QString::fromLatin1(days[i - Day]));
    }

    static constexpr int MaxScale = 8;

    // Import and rendering must agree on which PNGs the HUD can display.
    static QImage ReadPng(int i, QImageReader& reader) {
        const auto [name, w, h] = Describe(i);
        const auto size = reader.size();
        // MM Reloaded adds 16 pixels of bottom padding at 8x.
        // Sample the native 64x48 area without changing the PNG.
        if (i == Border && size == QSize(512, 400))
            reader.setClipRect(QRect(0, 0, 512, 384));
        else if (size.width() < w || size.width() > w * MaxScale || size.width() % w ||
                 size.height() != h * (size.width() / w))
            return {};
        return reader.read().convertToFormat(QImage::Format_RGBA8888);
    }

    struct Part {
        QString name;
        int w, h;
    };

    static Part Describe(int i) {
        switch (i) {
        case Diamond:
            return {"diamond", 40, 32};
        case Moon:
            return {"moon_hour", 24, 24};
        case Sun:
            return {"sun_hour", 24, 24};
        case Border:
            return {"border", 64, 48};
        case Lines:
            return {"hour_lines", 64, 35};
        case Star:
            return {"star_minute", 16, 16};
        case Colon:
            return {"final_colon", 8, 8};
        case Frame:
            return {"final_frame", 80, 13};
        case Day:
            return {"day_1st", 48, 27};
        case Day + 1:
            return {"day_2nd", 48, 27};
        case Day + 2:
            return {"day_final", 48, 27};
        default:
            if (i < Digit)
                return {QString("hour_%1").arg(i == Hour ? 12 : i - Hour), 16, 11};
            return {QString("final_digit_%1").arg(i - Digit), 8, 8};
        }
    }
};
} // namespace MM3D::N64Clock
