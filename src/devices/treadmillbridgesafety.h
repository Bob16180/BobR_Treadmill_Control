// SPDX-License-Identifier: GPL-3.0
#ifndef TREADMILLBRIDGESAFETY_H
#define TREADMILLBRIDGESAFETY_H

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace TreadmillBridgeSafety {

constexpr double MinimumMovingSpeedKmh = 0.5;
constexpr double MaximumInclineStepPercent = 0.5;
constexpr int InclineStepIntervalMs = 5000;

inline bool machineIsMoving(double speedKmh) {
    return std::isfinite(speedKmh) && speedKmh >= MinimumMovingSpeedKmh;
}

inline bool inclineStepReady(std::int64_t nowMs, std::int64_t lastStepMs) {
    return nowMs >= 0 &&
           (lastStepMs < 0 || (nowMs >= lastStepMs && nowMs - lastStepMs >= InclineStepIntervalMs));
}

inline bool nextInclineTarget(double current, double requested, double minimum, double maximum, double &target) {
    if (!std::isfinite(current) || !std::isfinite(requested) || !std::isfinite(minimum) ||
        !std::isfinite(maximum) || minimum > maximum || current < minimum || current > maximum) {
        return false;
    }

    const double boundedRequest = std::clamp(requested, minimum, maximum);
    const double difference = std::clamp(boundedRequest - current, -MaximumInclineStepPercent,
                                         MaximumInclineStepPercent);
    target = current + difference;
    return true;
}

} // namespace TreadmillBridgeSafety

#endif // TREADMILLBRIDGESAFETY_H
