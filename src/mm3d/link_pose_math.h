// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/camera_midpoint.h"

namespace MM3D::LinkPoseMath {

using namespace CameraMidpoint;

// The game stores three rows of four floats. Expand supplies the implicit
// last row of the affine matrix, and Flatten drops it again for rendering.
inline Matrix Expand(const std::array<float, 12>& packed) {
    auto matrix = Identity();
    for (unsigned i = 0; i < 12; ++i)
        matrix[i / 4][i % 4] = packed[i];
    return matrix;
}

inline std::array<float, 12> Flatten(const Matrix& matrix) {
    std::array<float, 12> packed{};
    for (unsigned i = 0; i < 12; ++i)
        packed[i] = float(matrix[i / 4][i % 4]);
    return packed;
}

inline std::optional<Matrix> Inverse(const Matrix& matrix) {
    if (!Near(matrix, matrix, 0))
        return {};
    const auto a = matrix[0][0], b = matrix[0][1], c = matrix[0][2], d = matrix[1][0],
               e = matrix[1][1], f = matrix[1][2], g = matrix[2][0], h = matrix[2][1],
               i = matrix[2][2];
    const auto determinant = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    if (std::abs(determinant) < 1e-12)
        return {};
    Matrix inverse = Identity();
    inverse[0] = {(e * i - f * h) / determinant, (c * h - b * i) / determinant,
                  (b * f - c * e) / determinant, 0};
    inverse[1] = {(f * g - d * i) / determinant, (a * i - c * g) / determinant,
                  (c * d - a * f) / determinant, 0};
    inverse[2] = {(d * h - e * g) / determinant, (b * g - a * h) / determinant,
                  (a * e - b * d) / determinant, 0};
    for (unsigned row = 0; row < 3; ++row)
        for (unsigned k = 0; k < 3; ++k)
            inverse[row][3] -= inverse[row][k] * matrix[k][3];
    return inverse;
}

// The rest pose stores scale, Euler angles and translation in that order.
inline Matrix Rest(const std::array<float, 9>& transform) {
    const auto cx = std::cos(transform[3]), cy = std::cos(transform[4]),
               cz = std::cos(transform[5]);
    const auto sx = std::sin(transform[3]), sy = std::sin(transform[4]),
               sz = std::sin(transform[5]);
    Matrix matrix = Identity();
    matrix[0] = {cy * cz * transform[0], (sx * sy * cz - cx * sz) * transform[1],
                 (cx * sy * cz + sx * sz) * transform[2], transform[6]};
    matrix[1] = {cy * sz * transform[0], (sx * sy * sz + cx * cz) * transform[1],
                 (cx * sy * sz - sx * cz) * transform[2], transform[7]};
    matrix[2] = {-sy * transform[0], sx * cy * transform[1], cx * cy * transform[2], transform[8]};
    return matrix;
}

// Separate the scale of each axis before interpolating the rigid transforms.
// A collapsed axis or a sudden scale change makes this pair unsafe to blend.
inline std::optional<Matrix> Half(const Matrix& first, const Matrix& second,
                                  double max_scale_ratio = 2.) {
    Matrix first_rigid = first, second_rigid = second;
    std::array<double, 3> midpoint_scale{};
    for (unsigned column = 0; column < 3; ++column) {
        double first_scale = 0, second_scale = 0;
        for (unsigned row = 0; row < 3; ++row) {
            first_scale += first[row][column] * first[row][column];
            second_scale += second[row][column] * second[row][column];
        }
        first_scale = std::sqrt(first_scale);
        second_scale = std::sqrt(second_scale);
        if (first_scale < 1e-5 || second_scale < 1e-5 ||
            first_scale / second_scale < 1. / max_scale_ratio ||
            first_scale / second_scale > max_scale_ratio)
            return {};
        midpoint_scale[column] = (first_scale + second_scale) / 2;
        for (unsigned row = 0; row < 3; ++row) {
            first_rigid[row][column] /= first_scale;
            second_rigid[row][column] /= second_scale;
        }
    }
    if (!Rigid(first_rigid) || !Rigid(second_rigid))
        return {};
    auto result = Midpoint(first_rigid, second_rigid);
    for (unsigned column = 0; column < 3; ++column)
        for (unsigned row = 0; row < 3; ++row)
            result[row][column] *= midpoint_scale[column];
    return result;
}

// The final column is translation in world units. The basis columns need
// a tighter tolerance so nearby orientations can still be distinguished.
inline bool PaletteNear(const Matrix& a, const Matrix& b) {
    for (unsigned row = 0; row < 3; ++row)
        for (unsigned column = 0; column < 4; ++column)
            if (!std::isfinite(a[row][column]) || !std::isfinite(b[row][column]) ||
                std::abs(a[row][column] - b[row][column]) > (column == 3 ? .03 : 1e-5))
                return false;
    return true;
}
}
