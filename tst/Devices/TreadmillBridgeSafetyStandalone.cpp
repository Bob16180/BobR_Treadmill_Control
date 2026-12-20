#include "devices/treadmillbridgesafety.h"

#include <cassert>
#include <limits>

int main() {
    using namespace TreadmillBridgeSafety;

    assert(machineIsMoving(0.5));
    assert(!machineIsMoving(0.49));
    assert(!machineIsMoving(std::numeric_limits<double>::quiet_NaN()));
    assert(!machineIsMoving(std::numeric_limits<double>::infinity()));

    assert(inclineStepReady(0, -1));
    assert(!inclineStepReady(4999, 0));
    assert(inclineStepReady(5000, 0));
    assert(!inclineStepReady(4999, 5000));
    assert(!inclineStepReady(-1, -1));

    double target = 0;
    assert(nextInclineTarget(0, 5, -3, 15, target));
    assert(target == 0.5);
    assert(nextInclineTarget(2, -3, -3, 15, target));
    assert(target == 1.5);
    assert(!nextInclineTarget(16, 5, -3, 15, target));
    assert(!nextInclineTarget(0, 5, 15, -3, target));
    assert(!nextInclineTarget(0, std::numeric_limits<double>::quiet_NaN(), -3, 15, target));
}
