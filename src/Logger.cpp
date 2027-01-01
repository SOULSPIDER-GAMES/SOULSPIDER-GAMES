#include "Logger.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>

namespace
{
    std::mutex g_logMutex;
    std::ofstream g_logFile;
    bool g_initialized = false;

    const char *LevelName(LogLevel level)
    {
        switch (level)
        {
        case LogLevel::Trace:    return "TRACE";
        case LogLevel::Info:     return "INFO";
        case LogLevel::Warning:  return "WARN";
        case LogLevel::Error:    return "ERROR";
        case LogLevel::Critical: return "CRITICAL";
        default:                 return "UNKNOWN";
        }
    }
}

bool Logger::Initialize(const std::string &filePath)
{
    std::lock_guard<std::mutex> lock(g_logMutex);

    if (g_initialized)
        return g_logFile.is_open();

    std::error_code error;
    const std::filesystem::path path(filePath);
    if (path.has_parent_path())
        std::filesystem::create_directories(path.parent_path(), error);

    g_logFile.open(path, std::ios::out | std::ios::app);
    g_initialized = true;

    const bool fileReady = g_logFile.is_open();
    // Do not call Write() here: Initialize already owns the mutex.
    std::cout << "[SoulSpiderCore][INFO] Logger initialized";
    if (!fileReady)
        std::cout << " (file logging unavailable: " << filePath << ")";
    std::cout << '\n';

    if (fileReady)
        g_logFile << "[SoulSpiderCore][INFO] Logger initialized\n";

    return fileReady;
}

void Logger::Shutdown()
{
    Write(LogLevel::Info, "Logger shutdown");
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (g_logFile.is_open())
    {
        g_logFile.flush();
        g_logFile.close();
    }
    g_initialized = false;
}

void Logger::Write(LogLevel level, const std::string &message)
{
    std::lock_guard<std::mutex> lock(g_logMutex);

    const auto now = std::chrono::system_clock::now();
    const std::time_t time = std::chrono::system_clock::to_time_t(now);
    const std::tm *localTime = std::localtime(&time);

    std::ostringstream line;
    if (localTime)
        line << '[' << std::put_time(localTime, "%Y-%m-%d %H:%M:%S") << ']';
    line << '[' << LevelName(level) << "] " << message;

    const std::string output = line.str();
    std::cout << output << '\n';
    if (g_logFile.is_open())
    {
        g_logFile << output << '\n';
        g_logFile.flush();
    }
}

void Logger::Trace(const std::string &message)    { Write(LogLevel::Trace, message); }
void Logger::Info(const std::string &message)     { Write(LogLevel::Info, message); }
void Logger::Warning(const std::string &message)  { Write(LogLevel::Warning, message); }
void Logger::Error(const std::string &message)    { Write(LogLevel::Error, message); }
void Logger::Critical(const std::string &message) { Write(LogLevel::Critical, message); }
