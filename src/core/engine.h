#pragma once
#include <memory>
#include "engine_config.h"
struct EngineImpl;
class Engine {
public:
    Engine();
    ~Engine();
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;
    Engine(Engine &&) noexcept;
    Engine &operator=(Engine &&) noexcept;
    void Init();
    void Run();
    void Shutdown();
private:
    std::unique_ptr<EngineImpl> impl_;
};
