// SPDX-License-Identifier: GPL-2.0-or-later
#include "mm3d/counter_font.h"
#include "mm3d/hd_font.h"
#include "mm3d/fan_text.h"
#include "mm3d/hud_sampling.h"
#include "common/color.h"
#include "counter_font_data.h"
#include <QCryptographicHash>
#include <QtEndian>
#include "video_core/utils.h"
#include "video_core/texture/texture_decode.h"
#include <algorithm>
#include <cmath>
#include <array>
#include <cstring>

namespace MM3D::CounterFont {

namespace {
constexpr int Scale = HDFont::Scale;
constexpr std::array Digests{
    "e0de95f8d604e0eb93129d62d7c6188aa66275dfc82171d5be2cd9e509cc5f5e",
    "bc31017745ed027605e292cb94a0360dc4e2a0dc413575a190c6f4b5bca29916",
    "b73ad4cffd1c42dfb2f1d804ed1e0d2e9417cc26c3f0f2e43887a659e2d94121",
    "3b6bb835143b6cf90bc760de60d5b485818328a9ee5f0b2affb0d00eb7db6349",
    "f49254bb17274c6c07638e965074c12d493fbe557b3a32d57da8f21392ec4e87",
    "9716b9c781c1bbfed9d7907c1b8fdd7901462af0a5a09ef18c1d63422dbbad9a",
    "66ee6e849528feb2bbcc428286b1ed798b459139d0971a19aca48131f33d211c",
    "92da3c5742b3939b492a0bf51a8cc2b825d03a7c76a92b23a983f3a668585154",
    "46a87d276235bcff049a2f2766cc97da260ed553b1b319e8d39c459ea2088ae1",
    "a4bcfe1824ae6ccae8934dc763e9f681c4efc7252956d31a6f5e149e4859f8b5",
    "d8babadabce77ead1f9cd651535a6c0f2faf72225a1c7599acd62d687af9131a",
    "2eae5875ba1abf59bb231406b1b6e9780c1d225b36fe822e8d836a6fd60be8e4",
    "03c4933c689b673b3a78500dae661ded2bb1233a205a0c991053bbded9615efd",
    "cef6d451c13ea19e6bc9ff6444003109bdccc0e4cc9140814a024df1879577f9",
    "a7349c68da741d2b8478ac1b5be9364a1975bc8afd734dc4d0291e94e80cecf8",
    "06e970a80d1e403f16c98d32ab7dab78fbfb28b70b9bd4c0dfcbceb8e9491a2a",
    "70b7248fea1c47d9f5769616d79f0659c12437b9efea496e3e6feedd12d98c96",
    "fadaeb90f76762c15a80aa5febf5093cc0f362a186aa472d086e6a93b097653b",
    "8603e5581274e981d6f11ca2dd0ce282b3e59e40f3db0cdaba0b081c98ae315c",
    "91c1f32ff7966941b267668bb3a3ac67c10cbb007243a1e216d1345d2ef6598b",
    "dcd6863ebf9c44ea6ac98a10d0a7148894b84d23f6cafd27ade456f62170e1a8",
    "46030bf9125c752deb8f045bcd9117a29a1e74a7a46eafaab1ab9942022cc626",
    "0342c8af73f84f1e46589c794a363117a06c0e98cd0cfc3896066f2939c23a57",
    "acaa7003d5f6030b7bb1a41df6e6709367ff9b99873caee24e819ec3934082d0",
    "7876e747e226cb30d35d11d2d587bd25d4563828c5bba88b09b8e64cb176037c",
    "6ced9b9714ba7d5eeb3f1a20754de6a00bc92221f72221cee7add06dbc3711be",
    "a01b1cafbdbefef18cd2799690bd8a277e4716443fbacf9784fe87ba7eaf002e",
    "8bc0fe572133fdce526f19713f0e0b70573d08ab49926e7a3ae65e653bace9c6",
    "c160326b079c8f2b4e14c8425a9e2336e125b5793dd368279e320fb5eba26c2f",
    "542aef19dc14a6abc7d6fdf398c84313632c558c4e6ffdcfbd3f188691e5e93c",
    "cd966d4d3016dd482cb91a7ff32debf156810b3e2e0a3a0ace284ee69a7f0cd0",
    "c721339b8285eb0e5296073661aa6e619fb45200bf91eb12ce8ca82998bb9f6a", // No Picture US-English
    "848dd11548fe7e8dbceeb7f11b7c54d7bd6cd866331169f6f3a1ae76491e83ce", // No Picture US-French
    "43a5a4249ffcdbfdbac37be8f01f55b6d7ed5b954c40adeaea5e90fe2cb270cb", // No Picture US-Spanish
    "30becb0b3b90758208bcfc8ce02a7c19ba0291ad0fdb22a172016bac2b384128", // No Picture EU-French
    "42b84aeb24c9c6c9575226675b750143b56fae5bc134b6d5eaf310bf74fc0b26", // No Picture EU-German
    "11ba7acf21ec767b02539021fd1091f2a0f8384ef0ea9eea02464aa5d8f37641", // No Picture EU-Italian
    "8641897b8f15345ccec103f5c247054dad198232c0793b97be5ca3f2621f9478",
    "232ce4c5c16c22a3869922b57dc5bf25c1641f1b23ed43c9af31f1e856b183f3",
    "4a1469948f652a89ff9f35ad83d781aff7ebf09c649a64ba75eaffdf0c93c5ed",
    "2d8eba952b8ff0b493b72caea9803e114d6d1d1411c311aa8cbf53dc8d478f9b",
    "45ec350217efa92dc87a91c05b50809ecd30628677251904065302c8043ff55d",
    "510b3ae874830b56db1ae29597f4bd96b4fe3fdd85a835d2735f65d2671c541d",
    "89022ce7a38a7d323ca33b8afe05648091727ed5aa0e00f191733a8512df6630",
    "897722384ea3afbb2f294b2854957fe309678177e05c320d689f178b47c0cfa8",
    "0719022c43ec611d78a597859892339aa945d712f47a9ef48290cc9f45731845",
    "f118a64032f2af7ab9c200e900ba224a2668d6ed78bbd41f4359f2838cf6a3dc",
    "0fce56ded78d3e150a9fcc3657424c0e4517513bee153567afdb8ce138d99834",
    "5b5cb054a0bbb73a29c9102177fb40ec7269f48030acfe3ba9bc2cb70a139e94",
    "86172d1afac77e8272bee8f8391d93025ab9fa5c3d7cd2debdf0a5c87714e4ac",
    "7c12fc57e23a594c9ffaa19947e0dbd52b521b8859f6c7dcd2670929f7ad8e3e",
    "b90d9675942e1e6d39b7f0da35e00fe41da9a88bb01b106139b4a77a99ba9acb",
    "6001c27fc9073206cc7d125eef61d3cd9507e2b36a0d6c2509d37c5a749a38e3",
    "14844ed237754ab4ea88118ff64ada7644a2e9c39925cc247187a030a5ccfe64",
    "03ecfa4e61fe2939e839f2643a90cd9139e20c3dcc246c6ea846f500a9ea2ff7", // Countdown US_English
    "2d02a2625682ef3891ce9f75626d5a87bccaf45b51018d5a65457784ee8ddca4", // Countdown US_French
    "cf16df61f862659e6cd7d52874b1d81ab186b5fa4b49d9fcfaa5329e3f8742cb", // Countdown US_Spanish
    "701ddffd7e9a2363d9024f4e43fc11ecae9f503ac96849881c1471c3dc418547", // Countdown EU_French
    "2e3505b9abf2945010cde9fef5d4f3523cdbd410af29ddc2725f091bab356f4b", // Countdown EU_German
    "44b039b0e6861ad2f751e67bd9578b0088e777e8bd6e0a3d0719fef477b32d34", // Countdown EU_Italian
    "d1dd0c5547483db7cffe3e997754dceb50e5e8eeb5886462d4a6398ff1b49973", // Perfect US_English
    "798cac766908918fa3f671d8639a08a22ec3d6bbd695456fa7cf524c3ceb3dea", // Perfect US_French
    "a6c9becc32da5c009446ddbc1f48fb30f8714957d78b1be245b9b43902f097eb", // Perfect US_Spanish
    "dca7de66d96590cf3d02da758ccdef62f80702070e27149ea549ea67b846712a", // Perfect EU_French
    "81f3b9f67d21fca8ae18d92c67c890958e9d52713ad0cc8a22e8a0f03954fc0b", // Perfect EU_German
    "c51c7f2a8dd4613575cad784a0ef116a1bc7e0a76388de1f6ef4a9892d218097", // Perfect EU_Italian
    "730144a8cf9a488e9746eed1acdbfdf99b86ab32f94176ab8314a0048e79fc50", // Perfect EU_Spanish
};
static_assert(Digests.size() == Variants);

struct LabelPatch {
    Sheet sheet;
    Region region;
};

constexpr std::array LabelPatches{LabelPatch{Sheet::FileDetails, FileMasks},
                                  LabelPatch{Sheet::FileDetails, FileDay(0)},
                                  LabelPatch{Sheet::MenuTitle, EventNotesText},
                                  LabelPatch{Sheet::MenuTitle, {144, 104, 144, 24}},
                                  LabelPatch{Sheet::MenuTitle, {144, 80, 144, 24}},
                                  LabelPatch{Sheet::MenuTitle, {144, 56, 144, 24}},
                                  LabelPatch{Sheet::MenuTitle, {0, 104, 144, 24}},
                                  LabelPatch{Sheet::MenuTitle, {28, 56, 116, 24}},
                                  LabelPatch{Sheet::MenuTitle, DoubleTimeTitle},
                                  LabelPatch{Sheet::MenuTitle, {144, 32, 144, 24}},
                                  LabelPatch{Sheet::MenuTitle, {288, 56, 144, 24}},
                                  LabelPatch{Sheet::MenuTitle, {288, 80, 144, 24}},
                                  LabelPatch{Sheet::MenuTitle, {288, 104, 144, 24}},
                                  LabelPatch{Sheet::MenuDay, {0, 0, 42, 24}},
                                  LabelPatch{Sheet::MenuDay, {42, 0, 42, 24}},
                                  LabelPatch{Sheet::MenuDay, {84, 0, 42, 24}}};

constexpr size_t PatchBytes(Region r) {
    return size_t(r.width) * r.height * Scale * Scale * 2;
}

const QByteArray& LabelData() {
    static const QByteArray data = qUncompress(MenuLettering, sizeof(MenuLettering));
    return data;
}

constexpr size_t LocaleStride = [] {
    size_t total = 0;
    for (auto patch : LabelPatches)
        total += PatchBytes(patch.region);
    return total;
}();
constexpr size_t ClockOffset = LabelLocales * LocaleStride;
constexpr size_t FileDaysOffset = ClockOffset + PatchBytes(MenuClockInk);
constexpr size_t LabelBytes = FileDaysOffset + 4 * PatchBytes(FileDay(1));

void CopyLabel(const u8* src, Region cell, Region target, std::span<u8> rgba, float scale) {
    const unsigned left =
        HDFont::PixelBoundary(cell.x, scale) - HDFont::PixelBoundary(target.x, scale);
    const unsigned y = HDFont::PixelBoundary(target.y + target.height, scale) -
                       HDFont::PixelBoundary(cell.y, scale) - 1;
    const unsigned stride = (HDFont::PixelBoundary(target.x + target.width, scale) -
                             HDFont::PixelBoundary(target.x, scale)) *
                            4;
    auto* top = rgba.data() + y * stride + left * 4;
    HDFont::CopyInk({src, PatchBytes(cell)}, cell.width * Scale, cell.height * Scale, scale, top,
                    -std::ptrdiff_t(stride), cell.x, cell.y);
}

bool PaintFinalHours(unsigned atlas_width, unsigned atlas_height, float scale, std::span<u8> rgba) {
    static const auto art = qUncompress(FinalHoursArt, sizeof(FinalHoursArt));
    size_t offset = 0;
    for (const float level : HDFont::TextScales) {
        const unsigned rows = HDFont::PixelBoundary(FinalHoursStrip.height, level);
        const unsigned pitch = 4 * HDFont::PixelBoundary(FinalHoursStrip.width, level);
        if (level == scale) {
            if (offset + rows * pitch > size_t(art.size()))
                return false;
            const unsigned stride = 4 * HDFont::PixelBoundary(atlas_width, scale);
            const unsigned top = HDFont::PixelBoundary(atlas_height - FinalHoursStrip.y, scale) - 1;
            for (unsigned y = 0; y < rows; ++y)
                std::memcpy(rgba.data() + (top - y) * stride, art.constData() + offset + y * pitch,
                            pitch);
            return true;
        }
        offset += rows * pitch;
    }
    return false;
}

bool PaintWorldMap(int variant, Region target, std::span<u8> rgba, float scale) {
    static constexpr std::array<std::span<const u8>, RegionalLabelLocales> artwork{
        WorldMapLabelsEN, WorldMapLabelsFR,    WorldMapLabelsES,   WorldMapLabelsDE,
        WorldMapLabelsIT, WorldMapLabelsEU_FR, WorldMapLabelsEU_ES};
    const int locale = variant - WorldMapFirst;
    if (locale < 0 || locale >= int(artwork.size()))
        return false;
    const auto compressed = artwork[locale];
    const auto pixels = qUncompress(compressed.data(), compressed.size());
    constexpr size_t expected = [] {
        size_t bytes = 0;
        for (auto column : WorldMapColumns)
            bytes += column.rows * PatchBytes(column.first);
        return bytes;
    }();
    if (pixels.size() != expected)
        return false;
    const auto* src = reinterpret_cast<const u8*>(pixels.constData());
    for (auto [cell, rows] : WorldMapColumns) {
        for (unsigned row = 0; row < rows; ++row) {
            CopyLabel(src, cell, target, rgba, scale);
            src += PatchBytes(cell);
            cell.y += cell.height;
        }
    }
    return true;
}

bool PaintActionPrompts(int variant, Region target, std::span<u8> rgba, float scale,
                        unsigned types) {
    constexpr size_t tile_bytes = PatchBytes(ActionRegion(0, 0));
    constexpr size_t stride = [] {
        size_t count = 0;
        for (unsigned row = 0; row < ActionRows; ++row)
            count += ActionColumns(row);
        return count * tile_bytes;
    }();
    // Keep only the uploaded surface resident between atlas builds.
    const auto data = qUncompress(ActionPrompts, sizeof(ActionPrompts));
    constexpr size_t digit_bytes = PatchBytes(ActionDigitRegion(0));
    if (variant < HudClockFirst || variant >= WorldMapFirst ||
        data.size() != RegionalLabelLocales * stride + ActionDigitCount * digit_bytes)
        return false;
    const auto* bytes = reinterpret_cast<const u8*>(data.constData());
    if (variant != NativeHud && (types & HDFont::ActionLabels)) {
        const int locale =
            variant >= PalHudFirst ? LabelLocales + variant - PalHudFirst : variant - HudClockFirst;
        auto* src = bytes + locale * stride;
        for (unsigned row = 0; row < ActionRows; ++row) {
            for (unsigned col = 0; col < ActionColumns(row); ++col) {
                CopyLabel(src, ActionRegion(col, row), target, rgba, scale);
                src += tile_bytes;
            }
        }
    }
    if (variant != NativeHud && (types & HDFont::WorldMap)) {
        const int locale =
            variant >= PalHudFirst ? 1 + variant - PalHudFirst : variant - HudClockFirst;
        constexpr size_t size = PatchBytes(NoMapLabel);
        static const auto labels = qUncompress(NoMapArt, sizeof(NoMapArt));
        if (locale < 0 || locale >= LabelLocales || labels.size() != size * LabelLocales)
            return false;
        CopyLabel(reinterpret_cast<const u8*>(labels.constData()) + locale * size, NoMapLabel,
                  target, rgba, scale);
    }
    if (!(types & HDFont::ActionNumbers))
        return true;
    const auto* digits = bytes + RegionalLabelLocales * stride;
    for (unsigned index = 0; index < ActionDigitCount; ++index)
        CopyLabel(digits + index * digit_bytes, ActionDigitRegion(index), target, rgba, scale);
    return true;
}

bool PaintLabels(Sheet sheet, int variant, int width, int height, std::span<u8> rgba, float scale) {
    const auto& data = LabelData();
    // The regional sheets retain their native artwork and share only the authored lettering.
    const int first = sheet == Sheet::FileDetails && variant >= PalFileDetailFirst
                          ? PalFileDetailFirst
                      : sheet == Sheet::MenuDay && variant == PalEnglishDay ? PalEnglishDay
                      : sheet == Sheet::FileDetails                         ? FileDetailFirst
                      : sheet == Sheet::MenuTitle                           ? MenuTitleFirst
                                                                            : MenuDayFirst;
    const int locale = variant - first;
    if (locale < 0 || locale >= LabelLocales || data.size() != LabelBytes)
        return false;
    const auto* src = reinterpret_cast<const u8*>(data.constData()) + locale * LocaleStride;
    for (const auto& patch : LabelPatches) {
        const Region r = patch.region;
        if (patch.sheet == sheet)
            CopyLabel(src, r, {0, 0, unsigned(width), unsigned(height)}, rgba, scale);
        // File select has a dedicated first-day patch. Its remaining days
        // use the same localized lettering as the green banner, centered
        // in a 44-pixel pane instead of the banner's 42-pixel pane.
        if (sheet == Sheet::FileDetails && patch.sheet == Sheet::MenuDay && r.x != 0) {
            const Region cell = FileDay(r.x / r.width);
            const Region ink{cell.x + (cell.width - r.width) / 2, cell.y, r.width, r.height};
            if (locale < 3) {
                CopyLabel(src, ink, {0, 0, unsigned(width), unsigned(height)}, rgba, scale);
            } else {
                // The European file stone positions the ordinals independently of the banner.
                const size_t index = 2 * (locale - 3) + r.x / r.width - 1;
                const auto* file_day = reinterpret_cast<const u8*>(data.constData()) +
                                       FileDaysOffset + index * PatchBytes(cell);
                CopyLabel(file_day, cell, {0, 0, unsigned(width), unsigned(height)}, rgba, scale);
            }
        }
        src += PatchBytes(r);
    }
    return true;
}

int FindVariant(std::span<const std::uint8_t> tiled, int first, int end) {
    const auto hash = QCryptographicHash::hash(
                          QByteArrayView(reinterpret_cast<const char*>(tiled.data()), tiled.size()),
                          QCryptographicHash::Sha256)
                          .toHex();
    // These Japanese sheets use the same cell rectangles as the first
    // variant of each family. Keep the original controls and non-text art.
    if (FanText::Japanese()) {
        struct SheetKey {
            int variant;
            const char* digest;
        };

        constexpr SheetKey keys[] = {
            {FileDetailFirst, "d79befdae1dfbcaea299eb07a3681b1a5327d55055c3a91987c07a512bed1f1c"},
            {PictogramFirst, "4e7d90d627864b4145bf950c634346f455a6f42e7cf804a9b25e5ee64653e183"},
            {HudClockFirst, "5f5c741fe8782378727ecae9e3be4322a17ef8e6eb373bd8535d594f9786435e"},
            {WorldMapFirst, "70465609b183947d2c33548d71493a7e9c0ba65258bd8c6e77d02da817526b99"},
            {NoPictureFirst, "593c520d84cb2414e94cb734bef8bba92aba5d35f301a528e0c4e13992ed7518"},
            {MenuTitleFirst, "f1ac73a2828052546569c8a06b69481808abc04f706969b1a16b686b41a059f1"},
            {MenuDayFirst, "ef5cab4c7542b80ba695a597d0146924b3bb118fbb8c77566f8513a401c6efb0"},
            {PressStartFirst, "7ea28670868c2c8b5e730832eb5cf39fd44ff39a3d011aa5cd414668c1c5e5fe"},
            {PerfectFirst, "704227f4dd8478209ea223daf0fb46454eba34f406d27373ae0107364ed67c09"},
        };
        for (const auto& key : keys)
            if (first <= key.variant && key.variant < end && hash == key.digest)
                return key.variant;
    }
    for (int i = first; i < end; ++i)
        if (hash == Digests[i])
            return i;
    return -1;
}
}

int IdentifyHudMapOrPhoto(std::span<const std::uint8_t> tiled) {
    return FindVariant(tiled, HudClockFirst, MenuTitleFirst);
}

int Identify(Sheet sheet, std::span<const std::uint8_t> tiled) {
    int first, end;
    switch (sheet) {
    case Sheet::Numbers:
        first = 0;
        end = 1;
        break;
    case Sheet::Timestamp:
        first = 1;
        end = 2;
        break;
    case Sheet::FileDetails:
        first = FileDetailFirst;
        end = PictogramFirst;
        break;
    case Sheet::Pictogram:
        first = PictogramFirst;
        end = HudClockFirst;
        break;
    case Sheet::HudClock:
        first = HudClockFirst;
        end = WorldMapFirst;
        break;
    case Sheet::WorldMap:
        first = WorldMapFirst;
        end = NoPictureFirst;
        break;
    case Sheet::NoPicture:
        first = NoPictureFirst;
        end = MenuTitleFirst;
        break;
    case Sheet::MenuTitle:
        first = MenuTitleFirst;
        end = MenuDayFirst;
        break;
    case Sheet::MenuDay:
        first = MenuDayFirst;
        end = PressStartFirst;
        break;
    case Sheet::PressStart:
        first = PressStartFirst;
        end = CountdownFirst;
        break;
    case Sheet::Countdown:
        first = CountdownFirst;
        end = PerfectFirst;
        break;
    case Sheet::Perfect:
        first = PerfectFirst;
        end = Variants;
        break;
    default:
        return -1;
    }
    return FindVariant(tiled, first, end);
}

static bool BaseImage(Sheet sheet, std::span<const std::uint8_t> tiled, bool linear,
                      std::span<std::uint8_t> bottom_up_rgba, int border, bool items_enabled,
                      bool menu_clock, bool hud_clock, float scale, bool swap_shoulders,
                      bool native_only, unsigned types, int glow_percent) {
    if (!std::ranges::count(HDFont::TextScales, scale))
        return false;
    if (sheet == Sheet::Countdown || sheet == Sheet::Perfect) {
        const int page = Identify(sheet, tiled);
        if (page < CountdownFirst || !(types & HDFont::MinigameLettering))
            return false;
        // Each block is a bottom-up RGBA upload at one supported text resolution.
        const size_t index =
            size_t(page - CountdownFirst) * HDFont::TextScales.size() + HDFont::ScaleIndex(scale);
        const auto begin = qFromBigEndian<quint32>(MinigameArt + 4 * index);
        const auto end = qFromBigEndian<quint32>(MinigameArt + 4 * (index + 1));
        if (end > sizeof(MinigameArt) || end <= begin)
            return false;
        const auto pixels = qUncompress(MinigameArt + begin, end - begin);
        if (pixels.isEmpty() || size_t(pixels.size()) != bottom_up_rgba.size())
            return false;
        std::memcpy(bottom_up_rgba.data(), pixels.constData(), bottom_up_rgba.size());
        return true;
    }
    const bool details = sheet == Sheet::FileDetails;
    const bool pictogram = sheet == Sheet::Pictogram;
    const bool clock = sheet == Sheet::HudClock;
    const bool title = sheet == Sheet::MenuTitle;
    const bool day = sheet == Sheet::MenuDay;
    const bool map = sheet == Sheet::WorldMap;
    const bool press = sheet == Sheet::PressStart;
    const bool photo = sheet == Sheet::NoPicture;
    const bool etc = clock || map || title || day || press || photo;
    const int width = (details || clock || map || title || photo) ? 512
                      : (pictogram || press)                      ? 256
                                                                  : 128;
    const int height = (details || clock || map || photo) ? 256 : day ? 32 : 128;
    const int bpp = details ? 4 : (pictogram || sheet == Sheet::Timestamp) ? 2 : 1;
    if (tiled.size() != size_t(width * height * bpp) ||
        bottom_up_rgba.size() != size_t(width * height * scale * scale * 4))
        return false;

    std::vector<Common::Vec4<u8>> native(width * height);
    Pica::Texture::TextureInfo etc_texture{};
    if (etc) {
        etc_texture.width = width;
        etc_texture.height = height;
        etc_texture.format = Pica::TexturingRegs::TextureFormat::ETC1A4;
        etc_texture.SetDefaultStride();
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (etc) {
                native[y * width + x] =
                    Pica::Texture::LookupTexture(tiled.data(), x, y, etc_texture);
                continue;
            }
            const auto offset = VideoCore::GetMortonOffset(x, y, bpp) + (y / 8) * width * 8 * bpp;
            const auto* pixel = tiled.data() + offset;
            using namespace Common::Color;
            native[y * width + x] = details                     ? DecodeRGBA8(pixel)
                                    : pictogram                 ? DecodeRGBA4(pixel)
                                    : sheet == Sheet::Timestamp ? DecodeRGB5A1(pixel)
                                                                : DecodeIA4(pixel);
        }
    }

    // A clock/digit batch can also contain a score icon. Clean the native
    // copy before interpolating it into the HD page, just as for an ordinary upload.
    const int clock_variant = clock ? Identify(sheet, tiled) : -1;
    if (clock_variant == NativeHud) {
        HudSampling::CleanMinigameIconEdges(0, 0, width, height, [&](unsigned x, unsigned y) {
            return native[y * width + x].AsArray();
        });
    }
    if (pictogram && swap_shoulders) {
        for (unsigned y = 0; y < ShoulderLR.height; ++y) {
            const auto lr = native.begin() + (y + ShoulderLR.y) * width + ShoulderLR.x;
            const auto z = native.begin() + (y + ShoulderZLZR.y) * width + ShoulderZLZR.x;
            std::swap_ranges(lr, lr + ShoulderLR.width, z);
        }
    }

    // Mixed layout batches may sample native artwork beside the redrawn cells.
    // Follow the active sampler when expanding that artwork onto the host surface.
    const int hd_width = width * scale, hd_height = height * scale;
    const auto output_row = [&](int y) {
        return bottom_up_rgba.data() + (hd_height - 1 - y) * hd_width * 4;
    };
    const auto sample = [&](int x, int y) -> const Common::Vec4<u8>& {
        return native[std::clamp(y, 0, height - 1) * width + std::clamp(x, 0, width - 1)];
    };
    for (int y = 0; y < hd_height; ++y) {
        auto* dest = output_row(y);
        const float sy = (y + .5f) / scale - .5f;
        const int iy = static_cast<int>(std::floor(sy));
        for (int x = 0; x < hd_width; ++x) {
            auto color = native[int((y + .5f) / scale) * width + int((x + .5f) / scale)];
            if (linear) {
                const float sx = (x + .5f) / scale - .5f;
                const int ix = static_cast<int>(std::floor(sx));
                color =
                    Common::BilinearInterp(sample(ix, iy), sample(ix + 1, iy), sample(ix, iy + 1),
                                           sample(ix + 1, iy + 1), sx - ix, sy - iy)
                        .Cast<u8>();
            }
            std::memcpy(dest + x * 4, color.AsArray(), 4);
        }
    }
    if (native_only)
        return true;
    if (photo) {
        if (!(types & HDFont::NoPicture))
            return true;
        const int variant = Identify(sheet, tiled) - NoPictureFirst;
        constexpr size_t stride = PatchBytes(NoPictureLabel);
        static const auto ink = qUncompress(NoPictureArt, sizeof(NoPictureArt));
        if (variant < 0 || variant >= MenuTitleFirst - NoPictureFirst ||
            ink.size() != (MenuTitleFirst - NoPictureFirst) * stride)
            return false;
        CopyLabel(reinterpret_cast<const u8*>(ink.constData()) + variant * stride, NoPictureLabel,
                  {0, 0, unsigned(width), unsigned(height)}, bottom_up_rgba, scale);
        return true;
    }
    if (pictogram && (types & HDFont::MenuDays)) {
        const int variant = Identify(sheet, tiled) - PictogramFirst;
        constexpr std::array<int, PictogramVariants> locales{0, 1, 2, 3, 4, 1, 2};
        static const auto ink = qUncompress(DoubleTimeArt, sizeof(DoubleTimeArt));
        constexpr auto size = PatchBytes(DoubleTimeCaptions);
        if (variant < 0 || variant >= PictogramVariants || ink.size() != LabelLocales * size)
            return false;
        CopyLabel(reinterpret_cast<const u8*>(ink.constData()) + locales[variant] * size,
                  DoubleTimeCaptions, {0, 0, 256, 128}, bottom_up_rgba, scale);
    }
    if (press) {
        const int variant = Identify(sheet, tiled) - PressStartFirst;
        constexpr Region idle{0, 0, 208, 32}, flash{0, 32, 208, 32}, target{0, 0, 256, 128};
        constexpr size_t cell_bytes = PatchBytes(idle);
        // Two intensity/alpha cells followed by face-only and wide-glow alpha masks.
        constexpr size_t stride = 3 * cell_bytes;
        static const auto ink = qUncompress(PressStartArt, sizeof(PressStartArt));
        if (variant < 0 || variant >= PressStartVariants ||
            ink.size() != PressStartVariants * stride)
            return false;
        const auto* base = reinterpret_cast<const u8*>(ink.constData()) + variant * stride;
        CopyLabel(base, idle, target, bottom_up_rgba, scale);
        const auto* pressed = base + cell_bytes;
        if (glow_percent == 100) {
            CopyLabel(pressed, flash, target, bottom_up_rgba, scale);
            return true;
        }
        glow_percent = std::clamp(glow_percent, 0, MaxPressGlowPercent);
        const bool wider = glow_percent > 100;
        const auto* endpoint = pressed + cell_bytes + (wider ? cell_bytes / 2 : 0);
        const int range = wider ? MaxPressGlowPercent - 100 : 100;
        const int weight = std::abs(glow_percent - 100);
        std::vector<u8> adjusted(pressed, pressed + cell_bytes);
        for (size_t i = 0; i < cell_bytes / 2; ++i) {
            auto& alpha = adjusted[2 * i + 1];
            alpha = (alpha * (range - weight) + endpoint[i] * weight + range / 2) / range;
        }
        CopyLabel(adjusted.data(), flash, target, bottom_up_rgba, scale);
        return true;
    }
    if (map)
        return PaintWorldMap(Identify(sheet, tiled), {0, 0, unsigned(width), unsigned(height)},
                             bottom_up_rgba, scale);
    if (((details && (types & HDFont::FileLabels)) || title || day) &&
        !PaintLabels(sheet, Identify(sheet, tiled), width, height, bottom_up_rgba, scale))
        return false;
    if (clock) {
        const int variant = clock_variant;
        if (variant < HudClockFirst)
            return false;
        if (!PaintActionPrompts(variant, {0, 0, unsigned(width), unsigned(height)}, bottom_up_rgba,
                                scale, types))
            return false;
        if (!hud_clock)
            return true;
        if (!PaintFinalHours(width, height, scale, bottom_up_rgba))
            return false;
    }
    return day || title ||
           PaintArtwork(sheet, {0, 0, unsigned(width), unsigned(height)}, border, bottom_up_rgba,
                        items_enabled, menu_clock, scale, types);
}

bool MakeImage(Sheet sheet, std::span<const std::uint8_t> tiled, bool linear,
               std::span<std::uint8_t> bottom_up_rgba, int border, bool items_enabled,
               bool menu_clock, bool hud_clock, float scale, bool swap_shoulders, bool native_only,
               unsigned types, int glow_percent) {
    if (!BaseImage(sheet, tiled, linear, bottom_up_rgba, border, items_enabled, menu_clock,
                   hud_clock, scale, swap_shoulders, native_only, types, glow_percent))
        return false;
#ifndef ANDROID
    if (!native_only && FanText::HasArtwork()) {
        const char* name = nullptr;
        switch (sheet) {
        case Sheet::MenuTitle:
            name = "MenuTitle";
            break;
        case Sheet::MenuDay:
            name = "MenuDay";
            break;
        case Sheet::WorldMap:
            name = "WorldMap";
            break;
        case Sheet::HudClock:
            if (Identify(sheet, tiled) != NativeHud)
                name = "HudClock";
            break;
        case Sheet::Pictogram:
            if (types & HDFont::MenuDays)
                name = "Pictogram";
            break;
        case Sheet::FileDetails:
            if (types & HDFont::FileLabels)
                name = "FileDetails";
            break;
        case Sheet::NoPicture:
            if (types & HDFont::NoPicture)
                name = "NoPicture";
            break;
        case Sheet::PressStart:
            name = "PressStart";
            break;
        case Sheet::Countdown:
            // Japan uses the same complete, resolution-specific 3-2-1-Go! page as US English.
            if (!FanText::Japanese())
                name = "Countdown";
            break;
        case Sheet::Perfect:
            name = "Perfect";
            break;
        default:
            break;
        }
        if (name)
            return FanText::Paint(name, bottom_up_rgba, scale, types, glow_percent);
    }
#endif
    return true;
}

static void PaintGlyph(const u8* ia, Region cell, int border, Region target, std::span<u8> rgba,
                       float scale) {
    const size_t count = PatchBytes(cell) / 2;
    std::vector<u8> face(count), coverage(count), ink(2 * count);
    for (size_t i = 0; i < count; ++i)
        face[i] = ia[2 * i + 1];
    HDFont::StrokeGlyph(face, cell.width * Scale, coverage, border);
    for (size_t i = 0; i < count; ++i) {
        const unsigned a = coverage[i];
        ink[2 * i] = a ? (255u * face[i] + a / 2) / a : 0;
        ink[2 * i + 1] = a;
    }
    CopyLabel(ink.data(), cell, target, rgba, scale);
}

bool PaintArtwork(Sheet sheet, Region region, int border, std::span<std::uint8_t> bottom_up_rgba,
                  bool items_enabled, bool menu_clock, float scale, unsigned types) {
    if (!std::ranges::count(HDFont::TextScales, scale))
        return false;
    using HDFont::PixelBoundary;
    const unsigned width =
        PixelBoundary(region.x + region.width, scale) - PixelBoundary(region.x, scale);
    const unsigned height =
        PixelBoundary(region.y + region.height, scale) - PixelBoundary(region.y, scale);
    if (bottom_up_rgba.size() != size_t(width) * height * 4)
        return false;
    border = std::clamp(border, 0, MaxStrokeRadius);
    static const QByteArray artwork = qUncompress(SariaCounterArt, sizeof(SariaCounterArt));
    if (artwork.isEmpty())
        return false;
    const auto* p = reinterpret_cast<const std::uint8_t*>(artwork.constData());
    const auto* end = p + artwork.size();
    const auto word = [](const std::uint8_t* at) { return int(at[0]) | int(at[1]) << 8; };
    while (p < end) {
        if (end - p < 9)
            return false;
        const auto target = static_cast<Sheet>(*p);
        const Region cell{unsigned(word(p + 1)), unsigned(word(p + 3)), unsigned(word(p + 5)),
                          unsigned(word(p + 7))};
        const int x = int(cell.x) - int(region.x), y = int(cell.y) - int(region.y);
        const int w = int(cell.width), h = int(cell.height);
        p += 9;
        const size_t size = PatchBytes(cell);
        if (size > size_t(end - p))
            return false;
        const bool item = target == Sheet::ItemFaces && sheet == Sheet::Numbers && items_enabled;
        const int rw = int(region.width), rh = int(region.height);
        const bool include = target == sheet &&
                             (sheet != Sheet::Numbers || (types & HDFont::Counters)) &&
                             (sheet != Sheet::FileDetails || (types & HDFont::FileNumbers)) &&
                             (sheet != Sheet::Pictogram || (types & HDFont::PromptNumbers));
        if ((item || include) && x < rw && y < rh && x + w > 0 && y + h > 0) {
            if (x < 0 || y < 0 || x + w > rw || y + h > rh)
                return false;
            if (target == Sheet::Timestamp || target == Sheet::HudClock)
                CopyLabel(p, cell, region, bottom_up_rgba, scale);
            else
                PaintGlyph(p, cell, border, region, bottom_up_rgba, scale);
        }
        p += size;
    }
    if (menu_clock && sheet == Sheet::Numbers && region.x == 0 &&
        region.width == MenuClockInk.width && region.y <= MenuClockInk.y &&
        region.y + region.height >= MenuClockInk.y + MenuClockInk.height) {
        const auto& data = LabelData();
        if (data.size() != LabelBytes)
            return false;
        const auto* pixels = reinterpret_cast<const u8*>(data.constData()) + ClockOffset;
        CopyLabel(pixels, MenuClockInk, region, bottom_up_rgba, scale);
    }
    return true;
}
}
