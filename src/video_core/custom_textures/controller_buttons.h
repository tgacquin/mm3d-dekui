// Licensed under GPLv2 or any later version
// Refer to the license.txt file included.
//
// Boutons Xbox / PlayStation dessinés par le code, par-dessus la texture utilisée
// (originale ou pack custom). Aucune image n'est nécessaire.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace ControllerButtons {

enum class Button : unsigned char { A, B, X, Y, L, R, ZL, ZR, Start, Select, RX, RY };
enum class Family { None, Xbox, PlayStation, Steam };

} // namespace ControllerButtons

#include "video_core/custom_textures/controller_buttons_data.h"

namespace ControllerButtons {

inline const Atlas* Find(std::uint64_t hash, unsigned width, unsigned height) {
    for (const Atlas& atlas : ATLASES) {
        if (atlas.hash == hash && atlas.width == width && atlas.height == height) {
            return &atlas;
        }
    }
    return nullptr;
}

struct Color { std::uint8_t r, g, b, a; };

/// Police 5x7 pour les seuls caractères utilisés.
inline bool Ink(char c, int x, int y) {
    static constexpr char CHARS[] = "ABXYLRT12Z";
    static constexpr std::uint8_t ROWS[][7] = {
        {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {17, 17, 10, 4, 10, 17, 17},
        {17, 17, 10, 4, 4, 4, 4},     {16, 16, 16, 16, 16, 16, 31}, {30, 17, 17, 30, 20, 18, 17},
        {31, 4, 4, 4, 4, 4, 4},       {4, 12, 4, 4, 4, 4, 14},      {14, 17, 1, 2, 4, 8, 31},    {31, 1, 2, 4, 8, 16, 31}};
    for (int i = 0; CHARS[i]; ++i) {
        if (CHARS[i] == c) {
            return x >= 0 && x < 5 && y >= 0 && y < 7 && (ROWS[i][y] >> (4 - x) & 1);
        }
    }
    return false;
}

/// Couleur d'un point (u, v) d'un bouton de taille w x h (en pixels d'origine).
inline Color Shade(Family family, Button button, float u, float v, float w, float h) {
    constexpr Color CLEAR{0, 0, 0, 0}, RIM{235, 235, 235, 255};
    const bool steam = family == Family::Steam;
    // Steam : fond bleu nuit. Nintendo : noir.
    const Color DARK{30, 30, 36, 255};
    const bool xbox = family == Family::Xbox;
    const bool face = button <= Button::Y;
    // Fond : disque pour les boutons de façade, rectangle arrondi pour les autres.
    const bool shoulder = button >= Button::L && button <= Button::ZR;
    const float size = std::min(w, h);
    const float half_w = face ? size / 2 : w / 2;
    const float half_h = face ? size / 2 : h / 2;
    const float radius = face ? size / 2 : size * 0.28f;
    const float px = u - w / 2, py = v - h / 2;
    const float qx = std::max(std::abs(px) - (half_w - radius), 0.0f);
    const float qy = std::max(std::abs(py) - (half_h - radius), 0.0f);
    const float edge = std::sqrt(qx * qx + qy * qy) - radius;
    if (edge > 0) {
        return CLEAR;
    }
    if (edge > -std::max(size * 0.08f, 0.6f)) {
        if (shoulder) {
            return DARK;
        }
        return RIM;
    }
    const float nx = px / (size / 2), ny = py / (size / 2); // -1..1

    if (face && family == Family::PlayStation) {
        constexpr float T = 0.14f;
        switch (button) {
        case Button::A: // rond
            return std::abs(std::sqrt(nx * nx + ny * ny) - 0.48f) < T ? Color{225, 228, 238, 255}
                                                                      : DARK;
        case Button::B: // croix
            return std::abs(std::abs(nx) - std::abs(ny)) < T * 1.3f && std::abs(nx) < 0.5f
                       ? Color{225, 228, 238, 255}
                       : DARK;
        case Button::X: { // triangle
            const float d = std::max(ny - 0.3f, 0.87f * std::abs(nx) - 0.5f * ny - 0.3f);
            return d < T / 2 && d > -T * 1.5f ? Color{225, 228, 238, 255} : DARK;
        }
        default: { // carré
            const float d = std::max(std::abs(nx), std::abs(ny)) - 0.43f;
            return std::abs(d) < T ? Color{225, 228, 238, 255} : DARK;
        }
        }
    }
    if (button == Button::Start) { // trois barres
        const bool bar = std::abs(nx) < 0.55f &&
                         (std::abs(ny) < 0.09f || std::abs(std::abs(ny) - 0.36f) < 0.09f);
        return bar ? RIM : DARK;
    }
    if (button == Button::Select) { // deux fenêtres
        const auto frame = [&](float cx, float cy) {
            const float d = std::max(std::abs(nx - cx), std::abs(ny - cy)) - 0.3f;
            return std::abs(d) < 0.09f;
        };
        return frame(-0.15f, -0.12f) || frame(0.18f, 0.18f) ? RIM : DARK;
    }

    const char* text = "";
    Color ink = shoulder ? DARK : RIM;
    // Xbox et Steam partagent la même disposition.
    switch (button) {
    case Button::A: text = "B"; ink = {240, 80, 70, 255}; break;
    case Button::B: text = "A"; ink = {120, 215, 80, 255}; break;
    case Button::X: text = "Y"; ink = {250, 195, 45, 255}; break;
    case Button::Y: text = "X"; ink = {80, 150, 245, 255}; break;
    case Button::L: text = xbox ? "LB" : "L1"; break;
    case Button::R: text = xbox ? "RB" : "R1"; break;
    case Button::ZL: text = xbox ? "LT" : "L2"; break;
    case Button::ZR: text = xbox ? "RT" : "R2"; break;
    default: break;
    }
    if (face && steam) {
        ink = RIM; // lettres blanches
    }
    const int length = text[1] ? 2 : 1;
    const float columns = length * 6.0f - 1.0f;
    // Police au pixel près : un point de la police couvre un nombre entier de pixels d'origine,
    // sinon les lettres se déforment à la résolution de la console.
    const float cell = std::max(1.0f, std::floor(std::min(w * 0.85f / columns, h * 0.75f / 7.0f)));
    const int gx = static_cast<int>(std::floor((u - std::floor((w - columns * cell) / 2)) / cell));
    const int gy = static_cast<int>(std::floor((v - std::floor((h - 7 * cell) / 2)) / cell));
    if (gx >= 0 && gx < length * 6 && Ink(text[gx / 6], gx % 6, gy)) {
        return ink;
    }
    return shoulder ? RIM : DARK;
}

/// Dessine les boutons d'un atlas. L'image est rangée de bas en haut (ordre du GPU).
/// pixel(x, y) renvoie l'adresse RGBA du texel, y compté depuis le haut, ou nullptr.
/// `scale` vaut 1 pour l'original, plus pour un pack HD.
template <class Pixel>
void Paint(const Atlas& atlas, Family family, float scale_x, float scale_y, unsigned bytes,
           Pixel&& pixel) {
    if (family == Family::None) {
        return;
    }
    for (unsigned i = 0; i < atlas.count; ++i) {
        const Box& box = BOXES[atlas.first + i];
        // Les gâchettes ont une taille minimale pour rester lisibles.
        const bool shoulder = box.button >= Button::L && box.button <= Button::ZR;
        const float w = shoulder ? std::max<float>(box.w, 15) : box.w;
        const float h = shoulder ? std::max<float>(box.h, 11) : box.h;
        const float left = std::floor(box.x - (w - box.w) / 2), upper = std::floor(box.y - (h - box.h) / 2);
        const int x0 = static_cast<int>(left * scale_x), y0 = static_cast<int>(upper * scale_y);
        const int x1 = static_cast<int>((left + w) * scale_x);
        const int y1 = static_cast<int>((upper + h) * scale_y);
        for (int y = y0; y < y1; ++y) {
            for (int x = x0; x < x1; ++x) {
                const Color c = Shade(family, box.button, (x + 0.5f) / scale_x - left,
                                      (y + 0.5f) / scale_y - upper, w, h);
                std::uint8_t* out = c.a ? pixel(x, y) : nullptr;
                if (!out) {
                    continue;
                }
                if (bytes == 4) {
                    out[0] = c.r, out[1] = c.g, out[2] = c.b, out[3] = c.a;
                } else if (bytes == 2) { // RGBA4
                    const unsigned v = (c.r >> 4) << 12 | (c.g >> 4) << 8 | (c.b >> 4) << 4 | 0xF;
                    out[0] = v & 0xFF, out[1] = v >> 8;
                }
            }
        }
    }
}

} // namespace ControllerButtons
