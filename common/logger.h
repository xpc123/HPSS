#ifndef LOGGER_H
#define LOGGER_H

#include <iostream>
#include <sstream>
#include <string>
#include <mutex>
#include <chrono>
#include <iomanip>

namespace simulation {

enum class LogLevel {
    DEBUG,
    INFO,
    WARNING,
    ERROR
};

class Logger {
public:
    static Logger& instance() {
        static Logger logger;
        return logger;
    }
    
    void setLevel(LogLevel level) {
        minLevel_ = level;
    }
    
    void log(LogLevel level, const std::string& message, 
             const char* file = nullptr, int line = -1) {
        if (level < minLevel_) {
            return;
        }
        
        std::lock_guard<std::mutex> lock(mutex_);
        
        // Get current time
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;
        
        // Format: [YYYY-MM-DD HH:MM:SS.mmm] [LEVEL] message
        std::ostringstream oss;
        oss << "[" << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S")
            << "." << std::setfill('0') << std::setw(3) << ms.count()
            << "] [" << levelToString(level) << "] ";
        
        if (file && line >= 0) {
            oss << "[" << file << ":" << line << "] ";
        }
        
        oss << message << std::endl;
        
        // Output to console
        if (level >= LogLevel::ERROR) {
            std::cerr << oss.str();
        } else {
            std::cout << oss.str();
        }
    }

private:
    Logger() : minLevel_(LogLevel::INFO) {}
    
    std::string levelToString(LogLevel level) {
        switch (level) {
            case LogLevel::DEBUG:   return "DEBUG";
            case LogLevel::INFO:    return "INFO ";
            case LogLevel::WARNING: return "WARN ";
            case LogLevel::ERROR:   return "ERROR";
            default:                return "UNKN ";
        }
    }
    
    LogLevel minLevel_;
    std::mutex mutex_;
};

// Convenience macros
#define LOG_DEBUG(msg) do { \
    std::ostringstream oss; \
    oss << msg; \
    simulation::Logger::instance().log(simulation::LogLevel::DEBUG, oss.str(), __FILE__, __LINE__); \
} while(0)

#define LOG_INFO(msg) do { \
    std::ostringstream oss; \
    oss << msg; \
    simulation::Logger::instance().log(simulation::LogLevel::INFO, oss.str()); \
} while(0)

#define LOG_WARNING(msg) do { \
    std::ostringstream oss; \
    oss << msg; \
    simulation::Logger::instance().log(simulation::LogLevel::WARNING, oss.str(), __FILE__, __LINE__); \
} while(0)

#define LOG_ERROR(msg) do { \
    std::ostringstream oss; \
    oss << msg; \
    simulation::Logger::instance().log(simulation::LogLevel::ERROR, oss.str(), __FILE__, __LINE__); \
} while(0)

} // namespace simulation

#endif // LOGGER_H
