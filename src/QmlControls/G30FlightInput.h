#pragma once

#include <algorithm>
#include <cmath>

namespace G30FlightInput {
inline bool validChannel(int value)
{
    return value >= 1000 && value <= 2000;
}

inline bool centered(int value)
{
    return std::abs(value - 1500) <= 20;
}

// Two percent deadband, rescaled so the measured endpoints still reach full input.
inline float axis(int value)
{
    const float valueNormalized = std::clamp((value - 1500) / 450.0f, -1.0f, 1.0f);
    constexpr float deadband = 0.02f;
    if (std::abs(valueNormalized) <= deadband) {
        return 0.0f;
    }
    return std::copysign((std::abs(valueNormalized) - deadband) / (1.0f - deadband), valueNormalized);
}

inline bool enablePose(int ch1, int ch2, int ch3, int ch4, bool armed, bool stabilized)
{
    return centered(ch1) && centered(ch2) && centered(ch4) &&
           (centered(ch3) || (!armed && stabilized && validChannel(ch3) && ch3 <= 1070));
}

inline float wireThrust(float normalized, bool acfly)
{
    return acfly ? normalized * 2.0f - 1.0f : normalized;
}

struct Axes
{
    float roll;
    float pitch;
    float yaw;
    float thrust;
};

inline Axes map(int ch1, int ch2, int ch3, int ch4)
{
    return {axis(ch1), -axis(ch2), axis(ch4), (axis(ch3) + 1.0f) * 0.5f};
}
}  // namespace G30FlightInput
