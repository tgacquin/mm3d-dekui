// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace MM3D::BossTitles {

inline std::atomic<float> scale{1.f};

struct Card {
    std::uint64_t hash;
    float u, v;
    int index;
};

// Native ETC1A4 base-level hashes and centers of the nontransparent lettering,
// in PICA texture coordinates. Localizations with identical art share a row.
inline constexpr std::array Cards{
    Card{0x8ff2fa50ea0164a4ULL, 0.50000000f, 0.53125000f, 1}, // goat_eude
    Card{0xdd88746735a8ff66ULL, 0.50195312f, 0.52343750f, 1}, // goat_euen
    Card{0x2d515e8f7d24f82dULL, 0.50000000f, 0.53125000f, 1}, // goat_eues
    Card{0x19ba224402df0dc6ULL, 0.50000000f, 0.50000000f, 1}, // goat_eufr
    Card{0x1b9818c0d5a02fcaULL, 0.50000000f, 0.53125000f, 1}, // goat_euit
    Card{0x548d25ac2b6b0925ULL, 0.50000000f, 0.50000000f, 1}, // goat_jp
    Card{0x7d1e8db09f9c6381ULL, 0.50195312f, 0.52343750f, 1}, // goat_usen
    Card{0x5614dcf32b781a2dULL, 0.50000000f, 0.52343750f, 1}, // goat_uses
    Card{0x2063192e32c274a3ULL, 0.50000000f, 0.48437500f, 2}, // gujorg_eude
    Card{0x07ce86a466deb2ecULL, 0.50000000f, 0.48437500f, 2}, // gujorg_euen
    Card{0x2374329645581512ULL, 0.50195312f, 0.53125000f, 2}, // gujorg_eues
    Card{0x97947d29d431d535ULL, 0.49804688f, 0.49218750f, 2}, // gujorg_eufr
    Card{0x900d42eb291df9a2ULL, 0.50390625f, 0.48437500f, 2}, // gujorg_euit
    Card{0x2a849d705c6d937bULL, 0.50781250f, 0.49218750f, 2}, // gujorg_jp
    Card{0xe185e9181a5e0afaULL, 0.50000000f, 0.48437500f, 2}, // gujorg_usen
    Card{0x1e9d55a760c82a34ULL, 0.50390625f, 0.48437500f, 2}, // gujorg_uses
    Card{0x982300a7adb6634bULL, 0.50000000f, 0.44531250f, 5}, // majora_avatar_eude
    Card{0xeb06b2d06da80949ULL, 0.50000000f, 0.45312500f, 5}, // majora_avatar_euen
    Card{0x29eb0b66701be112ULL, 0.50000000f, 0.53125000f, 5}, // majora_avatar_eues
    Card{0xc5da10bac32b9bcdULL, 0.50195312f, 0.44531250f, 5}, // majora_avatar_eufr
    Card{0xc28dde5a3fe60eb5ULL, 0.50097656f, 0.45312500f, 5}, // majora_avatar_euit
    Card{0x45e7df0b271bd5ecULL, 0.50000000f, 0.50781250f, 5}, // majora_avatar_jp
    Card{0xa41d7647c8d2743dULL, 0.50000000f, 0.47656250f, 5}, // majora_avatar_uses
    Card{0xd25e9acc88967be6ULL, 0.50097656f, 0.44531250f, 6}, // majora_demon_eude
    Card{0xc7227c9fe4d2f8b6ULL, 0.50000000f, 0.45312500f, 6}, // majora_demon_euen
    Card{0x1d6bf92cee16edacULL, 0.50000000f, 0.41406250f, 6}, // majora_demon_eues
    Card{0xbcccba253eb2de5bULL, 0.50000000f, 0.44531250f, 6}, // majora_demon_eufr
    Card{0x420d7387bbfbf508ULL, 0.50000000f, 0.45312500f, 6}, // majora_demon_euit
    Card{0x2fc69b5388ee6cccULL, 0.50000000f, 0.50781250f, 6}, // majora_demon_jp
    Card{0xc3b222a17fa28a18ULL, 0.50097656f, 0.44531250f, 6}, // majora_demon_uses
    Card{0xdb6b68c2e3d5840bULL, 0.50000000f, 0.44531250f, 4}, // majora_mask_eude
    Card{0x56e4d41ba66af067ULL, 0.50000000f, 0.45312500f, 4}, // majora_mask_euen
    Card{0xaa41646040032bd6ULL, 0.50097656f, 0.53125000f, 4}, // majora_mask_eues
    Card{0xf7e6b8a5ec137a5cULL, 0.50097656f, 0.44531250f, 4}, // majora_mask_eufr
    Card{0xb258ca27e73b2becULL, 0.50000000f, 0.44531250f, 4}, // majora_mask_euit
    Card{0x28180be54ab557f7ULL, 0.50000000f, 0.50781250f, 4}, // majora_mask_jp
    Card{0xa6dd762d514f2d5cULL, 0.50097656f, 0.44531250f, 4}, // majora_mask_uses
    Card{0x5f646c29e0306beeULL, 0.50000000f, 0.53125000f, 0}, // odoruwa_eude
    Card{0xfa55d4e547517c53ULL, 0.50000000f, 0.52343750f, 0}, // odoruwa_euen
    Card{0x7d01c42f9afc4f1aULL, 0.50195312f, 0.53125000f, 0}, // odoruwa_eues
    Card{0xf2b186c9e0b7c5c9ULL, 0.50585938f, 0.50000000f, 0}, // odoruwa_eufr
    Card{0x9d0fdcd12be19e8cULL, 0.50195312f, 0.53125000f, 0}, // odoruwa_euit
    Card{0x07bf4c6696106a0fULL, 0.50195312f, 0.50000000f, 0}, // odoruwa_jp
    Card{0x0e71aa694a3f688eULL, 0.50000000f, 0.52343750f, 0}, // odoruwa_usen
    Card{0xe762b307762aa379ULL, 0.50000000f, 0.53125000f, 0}, // odoruwa_uses
    Card{0x506e202ebaef4951ULL, 0.50000000f, 0.53125000f, 3}, // twinmold_eude
    Card{0xdc84e5adcc252f2fULL, 0.49023438f, 0.52343750f, 3}, // twinmold_euen
    Card{0x5ca98f7f14d72796ULL, 0.50000000f, 0.53125000f, 3}, // twinmold_eues
    Card{0x980384338d367af4ULL, 0.50195312f, 0.49218750f, 3}, // twinmold_eufr
    Card{0x99ef23cdf450365aULL, 0.49218750f, 0.53125000f, 3}, // twinmold_euit
    Card{0xc8fd0bb66b9dc3e0ULL, 0.50585938f, 0.49218750f, 3}, // twinmold_jp
    Card{0xec472c30c8fbb368ULL, 0.49023438f, 0.52343750f, 3}, // twinmold_usen
    Card{0xb6508fbbca36514aULL, 0.50195312f, 0.52343750f, 3}, // twinmold_uses
};

struct Draw {
    const Card* card{};
    float scale = 1;

    // Project the artwork's center through the triangle's UV mapping. This
    // gives both halves of the card the same anchor even for cropped textures.
    template <class Vertex>
    void Resize(std::array<Vertex, 3>& vertices) const {
        const auto& a = vertices[0];
        const auto& b = vertices[1];
        const auto& c = vertices[2];
        const float u = a.tc0.x.ToFloat32(), v = a.tc0.y.ToFloat32();
        const float bu = b.tc0.x.ToFloat32() - u, bv = b.tc0.y.ToFloat32() - v;
        const float cu = c.tc0.x.ToFloat32() - u, cv = c.tc0.y.ToFloat32() - v;
        const float det = bu * cv - bv * cu;
        if (std::abs(det) < 1e-8f)
            return;
        const float wb = ((card->u - u) * cv - (card->v - v) * cu) / det;
        const float wc = (bu * (card->v - v) - bv * (card->u - u)) / det;
        const auto center = [&](auto component) {
            const float origin = component(a.pos).ToFloat32();
            return origin + wb * (component(b.pos).ToFloat32() - origin) +
                   wc * (component(c.pos).ToFloat32() - origin);
        };
        const float w = center([](const auto& p) { return p.w; });
        if (!std::isfinite(w) || std::abs(w) < 1e-8f)
            return;
        const float x = center([](const auto& p) { return p.x; }) / w;
        const float y = center([](const auto& p) { return p.y; }) / w;
        if (!std::isfinite(x) || !std::isfinite(y))
            return;
        for (auto& vertex : vertices) {
            auto& p = vertex.pos;
            p.x =
                decltype(p.x)::FromFloat32(std::lerp(x * p.w.ToFloat32(), p.x.ToFloat32(), scale));
            p.y =
                decltype(p.y)::FromFloat32(std::lerp(y * p.w.ToFloat32(), p.y.ToFloat32(), scale));
        }
    }
};
}
