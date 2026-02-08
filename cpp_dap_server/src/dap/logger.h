#pragma once

#include <string>
#include <fstream>
#include <mutex>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <filesystem>

namespace dap {

/**
 * @brief Simple logger for DAP server
 *
 * Logs all DAP messages (requests, responses, events) to a file
 * with timestamps for debugging and analysis.
 */
class Logger {
public:
    /**
     * @brief Get the singleton logger instance
     */
    static Logger& getInstance() {
        static Logger instance;
        return instance;
    }

    /**
     * @brief Initialize the logger with a log file path
     *
     * @param logFile Path to the log file
     * @return true Logger initialized successfully
     */
    bool init(const std::string& logFile);

    /**
     * @brief Close the logger and flush any pending logs
     */
    void close();

    /**
     * @brief Log a received message from VSCode
     *
     * @param message Raw message content
     * @param messageType Type of message (request, response, event)
     */
    void logReceived(const std::string& message, const std::string& messageType = "message");

    /**
     * @brief Log a sent message to VSCode
     *
     * @param message Raw message content
     * @param messageType Type of message (request, response, event)
     */
    void logSent(const std::string& message, const std::string& messageType = "message");

    /**
     * @brief Log a generic message
     *
     * @param message Message to log
     */
    void log(const std::string& message);

    /**
     * @brief Check if logger is enabled
     */
    bool isEnabled() const { return enabled_; }

    /**
     * @brief Enable or disable logging
     */
    void setEnabled(bool enabled) { enabled_ = enabled; }

    // Delete copy constructor and assignment operator
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

private:
    Logger() : enabled_(false) {}
    ~Logger() { close(); }

    /**
     * @brief Get current timestamp as formatted string
     */
    std::string getTimestamp();

    /**
     * @brief Format a message for logging
     */
    std::string formatMessage(const std::string& message, const std::string& direction, const std::string& messageType);

    std::ofstream logFile_;
    std::mutex mutex_;
    bool enabled_;
    std::string logFilePath_;
};

/**
 * @brief Convenience macro for logging received messages
 */
#define LOG_RECEIVED(msg, type) \
    dap::Logger::getInstance().logReceived(msg, type)

/**
 * @brief Convenience macro for logging sent messages
 */
#define LOG_SENT(msg, type) \
    dap::Logger::getInstance().logSent(msg, type)

/**
 * @brief Convenience macro for logging generic messages
 */
#define LOG(msg) \
    dap::Logger::getInstance().log(msg)

} // namespace dap
