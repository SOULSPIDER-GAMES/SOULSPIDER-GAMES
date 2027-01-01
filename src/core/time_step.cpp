#include "time_step.h"
#include <windows.h>
#include <utility>
struct TimeStep::ClockState { LARGE_INTEGER frequency={}; LARGE_INTEGER lastTime={}; };
TimeStep::~TimeStep(){ delete clock_; }
TimeStep::TimeStep(TimeStep&& other) noexcept : clock_(other.clock_), accumulator_(other.accumulator_){other.clock_=nullptr;other.accumulator_=0.0;}
TimeStep& TimeStep::operator=(TimeStep&& other) noexcept { if(this!=&other){delete clock_;clock_=other.clock_;accumulator_=other.accumulator_;other.clock_=nullptr;other.accumulator_=0.0;}return *this;}
void TimeStep::Initialize(){if(!clock_)clock_=new ClockState();QueryPerformanceFrequency(&clock_->frequency);QueryPerformanceCounter(&clock_->lastTime);accumulator_=0.0;}
double TimeStep::AdvanceFrame(){LARGE_INTEGER currentTime={};QueryPerformanceCounter(&currentTime);double frameTime=static_cast<double>(currentTime.QuadPart-clock_->lastTime.QuadPart)/static_cast<double>(clock_->frequency.QuadPart);clock_->lastTime=currentTime;if(frameTime>MAX_FRAME_DELTA)frameTime=MAX_FRAME_DELTA;accumulator_+=frameTime;return frameTime;}
bool TimeStep::HasFixedStep()const{return accumulator_>=FIXED_TIMESTEP;}
void TimeStep::ConsumeFixedStep(){accumulator_-=FIXED_TIMESTEP;}
void TimeStep::DropExcessBacklog(int fixedSteps){if(fixedSteps==MAX_FIXED_STEPS&&accumulator_>=FIXED_TIMESTEP)accumulator_=0.0;}
