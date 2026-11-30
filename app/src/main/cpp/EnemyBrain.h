#pragma once

#include <array>
#include <cmath>

#include "EnemyBrainWeights.h"
#include "GameTypes.h"

namespace psx {

struct EnemyTactics {
    float advance;
    float strafe;
    float attack;
};

inline EnemyTactics inferEnemyTactics(float distanceRatio, bool clear, bool ranged,
                                     bool ready, bool playerExposed) {
    using namespace enemy_brain_weights;
    const std::array<float, 5> inputs{
        clampf(distanceRatio, 0.0f, 2.8f) - 1.0f,
        clear ? 1.0f : -1.0f,
        ranged ? 1.0f : -1.0f,
        ready ? 1.0f : -1.0f,
        playerExposed ? 1.0f : -1.0f
    };

    auto evaluate = [](const auto& weights, const auto& features) {
        float value = weights[features.size()];
        for (size_t i = 0; i < features.size(); ++i) value += weights[i] * features[i];
        return value;
    };

    std::array<float, 8> hidden{};
    for (size_t i = 0; i < hidden.size(); ++i) {
        hidden[i] = std::tanh(evaluate(kHidden[i], inputs));
    }

    return {clampf(evaluate(kOutput[0], hidden), -1.0f, 1.0f),
            clampf(evaluate(kOutput[1], hidden), 0.0f, 1.0f),
            evaluate(kOutput[2], hidden)};
}

}  // namespace psx
