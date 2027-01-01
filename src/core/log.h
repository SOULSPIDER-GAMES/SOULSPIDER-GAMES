#pragma once

#include <string>

enum class LogLevel
{
    Trace,
    Info,
    Warning,
    Error,
    Critical
};

class Logger
{
public:
    // Opens the log file and creates its parent directory when needed.
    // Logging still works in the console if the file cannot be opened.
    static bool Initialize(const std::string &filePath = "logs/SoulSpiderCore.log");
    static void Shutdown();

    static void Write(LogLevel level, const std::string &message);
    static void Trace(const std::string &message);
    static void Info(const std::string &message);
    static void Warning(const std::string &message);
    static void Error(const std::string &message);
    static void Critical(const std::string &message);
};
