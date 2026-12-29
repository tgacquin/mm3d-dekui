// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/inventory_interpolation.h"

namespace MM3D::PerfectInterpolation {

using namespace InventoryInterpolation;

// The native layout batches adjacent copies of the lettering whenever their
// opacity matches. Track individual rectangles so splitting a batch does not
// restart the entrance or confuse the lettering with its highlight.
class History {
    using Row = std::array<float, 4>;

    struct Sample {
        Row x, y, z, u, v;
        float alpha;
        bool used = false;
    };

    std::vector<Sample> previous, current;
    Key key{};
    U64 frame{};

public:
    void Reset() {
        previous.clear();
        current.clear();
        frame = 0;
    }

    std::optional<Pose> Apply(U64 next, const Key& identity, const Values& values,
                              unsigned vertices, const Tev& tev) {
        const auto alpha = FileSelectInterpolation::GlowAlpha(tev);
        if (!alpha || vertices == 0 || vertices % 6 || vertices > 24)
            return {};
        if (identity != key || frame != next) {
            previous.clear();
            if (identity == key && frame + 1 == next)
                previous.swap(current);
            current.clear();
            frame = next;
            key = identity;
        }
        const unsigned count = vertices / 6;
        if (current.size() + count > 32)
            return {};
        Pose half;
        half.values = values;
        half.alpha = *alpha;
        std::optional<float> previous_alpha;
        bool shared_alpha = true, changed = false;
        for (unsigned q = 0; q < count; ++q) {
            const unsigned r = 10 + 4 * q, uv = 94 - 2 * q;
            if (values[r] != Row{0, 3, float(uv), 1})
                return {};
            Sample sample{values[r + 1], values[r + 2],  values[r + 3],
                          values[uv],    values[uv + 1], *alpha};
            // Reject distant candidates, new layers, and ties between distinguishable poses.
            Sample* best = nullptr;
            float best_score = std::numeric_limits<float>::infinity();
            bool tied = false;
            for (auto& old : previous) {
                if (old.used || old.u != sample.u || old.v != sample.v || old.z != sample.z)
                    continue;
                const float dx = std::abs(old.x[0] - sample.x[0]),
                            dy = std::abs(old.y[0] - sample.y[0]);
                const float dw = std::abs(old.x[3] - sample.x[3]),
                            dh = std::abs(old.y[2] - sample.y[2]);
                const float da = std::abs(old.alpha - sample.alpha);
                // The exit copies slide +18.75 and -20.5 pixels per native frame.
                const float max_dx = old.y == sample.y && dw == 0 ? 21.f : 16.f;
                if (dx > max_dx || dy > 16 || dw > 32 || dh > 8 || da > .25f)
                    continue;
                const float score = dx + dy + dw * .5f + dh + da * 32.f;
                if (score < best_score) {
                    best = &old;
                    best_score = score;
                    tied = false;
                } else if (score == best_score && best &&
                           (best->x != old.x || best->y != old.y || best->alpha != old.alpha))
                    tied = true;
            }
            current.push_back(sample);
            if (!best || tied) {
                shared_alpha = false;
                continue;
            }
            best->used = true;
            if (previous_alpha && *previous_alpha != best->alpha)
                shared_alpha = false;
            previous_alpha = best->alpha;
            for (unsigned axis = 0; axis < 2; ++axis) {
                const Row& old = axis ? best->y : best->x;
                const unsigned row = r + 1 + axis;
                if (old == values[row])
                    continue;
                half.rows[row] = true;
                changed = true;
                for (unsigned c = 0; c < 4; ++c)
                    half.values[row][c] = (old[c] + values[row][c]) * .5f;
            }
        }
        if (shared_alpha && previous_alpha && *previous_alpha != *alpha) {
            half.alpha = (*previous_alpha + *alpha) * .5f;
            changed = true;
        }
        return changed ? std::optional{half} : std::nullopt;
    }
};
}
