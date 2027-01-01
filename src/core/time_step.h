#pragma once

#include <memory>

inline constexpr double FIXED_TIMESTEP = 1.0 / 60.0;
inline constexpr double MAX_FRAME_DELTA = 0.25;
inline constexpr int MAX_FIXED_STEPS = 8;

class TimeStep
{
public:
    TimeStep() = default;
    ~TimeStep();

    TimeStep(const TimeStep &) = delete;
    TimeStep &operator=(const TimeStep &) = delete;
    TimeStep(TimeStep &&) noexcept;
    TimeStep &operator=(TimeStep &&) noexcept;

    void Initialize();
    double AdvanceFrame();
    bool HasFixedStep() const;
    void ConsumeFixedStep();
    void DropExcessBacklog(int fixedSteps);

private:
    struct ClockState;
    std::unique_ptr<ClockState> clock_;
    double accumulator_ = 0.0;
};
