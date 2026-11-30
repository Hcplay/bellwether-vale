#pragma once

#include "GameTypes.h"

namespace psx::vale {

struct Lane {
    Vec2 from;
    Vec2 to;
    float halfWidth;
    bool cobbled;
};

// The old road runs under the pilgrim arch, then narrows and splits at the hearth.
inline constexpr Lane lanes[] = {
    {{0, 17}, {0, 8}, 1.65f, true},
    {{0, 8}, {-1, 2}, 1.70f, true},
    {{-1, 2}, {0, -6}, 1.90f, true},
    {{0, -6}, {-9, -10}, 1.55f, false},
    {{-9, -10}, {-18, -12}, 1.60f, false},
    {{-18, -12}, {-27, -17}, 1.30f, true},
    {{-27, -17}, {-27, -26}, 1.65f, true},
    {{0, -6}, {10, -8}, 1.55f, false},
    {{10, -8}, {17, -15}, 1.35f, false},
    {{17, -15}, {26, -20}, 1.55f, true},
    {{26, -20}, {36, -23}, 1.35f, false},
    {{36, -23}, {43, -37}, 1.35f, false},
    {{0, -6}, {3, -23}, 1.80f, true},
    {{3, -23}, {-2, -36}, 1.80f, true},
    {{-2, -36}, {2, -51}, 1.75f, true},
    {{2, -51}, {0, -72}, 2.15f, true},

    // The longer trails follow the grave wall, the old mill race and the outer ridge.
    {{-27, -21}, {-42, -33}, 1.30f, false},
    {{-42, -33}, {-43, -48}, 1.05f, false},
    {{-43, -48}, {-30, -55}, 1.15f, false},
    {{-30, -55}, {-24, -64}, 1.30f, false},
    {{-24, -64}, {0, -68}, 1.15f, false},
    {{-16, -30}, {-16, -51}, 1.20f, false},
    {{26, -20}, {28, -35}, 1.10f, false},
    {{28, -35}, {28, -47}, 1.20f, false},
    {{28, -47}, {22, -56}, 1.20f, false},
    {{22, -56}, {3, -66}, 1.05f, false},
    {{-27, -21}, {-43, -21}, 1.10f, false},
    {{-43, -21}, {-59, -15}, 1.25f, false},
    {{-59, -15}, {-77, -19}, 1.30f, false},
    {{-77, -19}, {-89, -34}, 1.40f, false},
    {{-89, -34}, {-82, -56}, 1.20f, false},
    {{-82, -56}, {-75, -75}, 1.60f, false},
    {{-75, -75}, {-51, -103}, 1.35f, false},
    {{-51, -103}, {-39, -102}, 1.10f, true},
    {{-39, -102}, {-26, -91}, 1.25f, false},
    {{-26, -91}, {-16, -70}, 1.15f, false},
    {{41, -38}, {57, -40}, 1.20f, false},
    {{57, -40}, {62, -49}, 1.15f, false},
    {{62, -49}, {73, -49}, 1.30f, false},
    {{73, -49}, {86, -68}, 1.20f, false},
    {{86, -68}, {74, -89}, 1.30f, false},
    {{74, -89}, {61, -103}, 1.20f, false},
    {{61, -103}, {45, -106}, 1.20f, false},
    {{45, -106}, {33, -106}, 1.30f, false},
    {{33, -106}, {12, -104}, 1.25f, false},
    {{12, -104}, {-26, -91}, 1.30f, false},
};

inline constexpr float riverCrossings[] = {-23.0f, -47.0f, -106.0f};

struct Grave {
    float x;
    float z;
    float turn;
    float scale;
    bool broken;
};

// Headstones follow the old wall, with the open spaces left between family plots.
inline constexpr Grave graves[] = {
    {-32.0f, -18.8f, -0.28f, 1.53f, false},
    {-33.7f, -18.6f, -0.16f, 1.68f, false},
    {-34.0f, -22.4f,  0.40f, 1.48f, true},
    {-35.5f, -23.2f,  0.12f, 1.58f, false},
    {-37.0f, -24.9f,  0.21f, 1.41f, false},
    {-38.4f, -27.3f,  0.29f, 1.76f, true},
    {-40.3f, -28.0f, -0.12f, 1.59f, false},
    {-37.6f, -17.3f, -0.45f, 1.39f, true},
    {-38.9f, -17.4f, -0.35f, 1.55f, false},
    {-42.3f, -19.2f,  0.25f, 1.73f, false},
    {-44.5f, -24.2f,  0.20f, 1.50f, true},
    {-46.5f, -25.0f,  0.18f, 1.71f, false},
    {-45.3f, -27.6f, -0.30f, 1.40f, true},
    {-48.2f, -30.7f,  0.00f, 1.61f, false},
};

}  // namespace psx::vale
