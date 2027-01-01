#pragma once

#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace blockverse {

struct FixedStepResult final {
    double frameDeltaSeconds{0.0};
    std::size_t fixedSteps{0};
    double interpolationAlpha{0.0};
    double droppedTimeSeconds{0.0};
};

class FixedStepClock final {
public:
    explicit FixedStepClock(
        double fixedStepSeconds = 1.0 / 60.0,
        double maxFrameDeltaSeconds = 0.25,
        std::size_t maxStepsPerFrame = 8)
        : fixedStepSeconds_(fixedStepSeconds),
          maxFrameDeltaSeconds_(maxFrameDeltaSeconds),
          maxStepsPerFrame_(maxStepsPerFrame) {
        if (!std::isfinite(fixedStepSeconds_) || fixedStepSeconds_ <= 0.0) {
            throw std::invalid_argument("Fixed timestep must be finite and greater than zero.");
        }
        if (!std::isfinite(maxFrameDeltaSeconds_) ||
            maxFrameDeltaSeconds_ < fixedStepSeconds_) {
            throw std::invalid_argument("Maximum frame delta must be finite and at least one fixed step.");
        }
        if (maxStepsPerFrame_ == 0) {
            throw std::invalid_argument("Maximum fixed steps per frame must be greater than zero.");
        }
    }

    [[nodiscard]] FixedStepResult advance(double rawDeltaSeconds) {
        if (!std::isfinite(rawDeltaSeconds) || rawDeltaSeconds < 0.0) {
            throw std::invalid_argument("Frame delta must be finite and non-negative.");
        }

        FixedStepResult result;
        result.frameDeltaSeconds =
            rawDeltaSeconds < maxFrameDeltaSeconds_ ? rawDeltaSeconds : maxFrameDeltaSeconds_;
        result.droppedTimeSeconds = rawDeltaSeconds - result.frameDeltaSeconds;
        accumulatorSeconds_ += result.frameDeltaSeconds;

        constexpr double epsilon = 1.0e-12;
        while (accumulatorSeconds_ + epsilon >= fixedStepSeconds_ &&
               result.fixedSteps < maxStepsPerFrame_) {
            accumulatorSeconds_ -= fixedStepSeconds_;
            ++result.fixedSteps;
        }

        // Prevent a long pause from creating an unbounded catch-up backlog.
        if (accumulatorSeconds_ + epsilon >= fixedStepSeconds_) {
            const double remainder = std::fmod(accumulatorSeconds_, fixedStepSeconds_);
            result.droppedTimeSeconds += accumulatorSeconds_ - remainder;
            accumulatorSeconds_ = remainder;
        }

        result.interpolationAlpha = accumulatorSeconds_ / fixedStepSeconds_;
        return result;
    }

    void reset() noexcept { accumulatorSeconds_ = 0.0; }

    [[nodiscard]] double fixedStepSeconds() const noexcept { return fixedStepSeconds_; }
    [[nodiscard]] double accumulatedSeconds() const noexcept { return accumulatorSeconds_; }

private:
    double fixedStepSeconds_;
    double maxFrameDeltaSeconds_;
    std::size_t maxStepsPerFrame_;
    double accumulatorSeconds_{0.0};
};

} // namespace blockverse
