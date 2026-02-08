#include "dap/logger.h"
#include <iostream>
#include <iomanip>
#include <sstream>

namespace dap {

bool Logger::init(const std::string& logFile) {
    std::lock_guard<std::mutex> lock(mutex_);

    // Close existing file if open
    if (logFile_.is_open()) {
        logFile_.close();
    }

    // Create log directory if it doesn't exist
    std::filesystem::path logPath(logFile);
    if (logPath.has_parent_path()) {
        std::filesystem::path logDir = logPath.parent_path();
        if (!std::filesystem::exists(logDir)) {
            try {
                std::filesystem::create_directories(logDir);
            } catch (const std::exception& e) {
                std::cerr << "[LOGGER] Failed to create log directory: " << e.what() << std::endl;
                return false;
            }
        }
    }

    // Open log file
    logFile_.open(logFile, std::ios::out | std::ios::app);
    if (!logFile_.is_open()) {
        std::cerr << "[LOGGER] Failed to open log file: " << logFile << std::endl;
        return false;
    }

    logFilePath_ = logFile;
    enabled_ = true;

    // Write startup message
    logFile_ << "\n";
    logFile_ << "========================================" << std::endl;
    logFile_ << "DAP Server Log - Session Started" << std::endl;
    logFile_ << "========================================" << std::endl;

    std::cout << "[LOGGER] Logging to file: " << logFile << std::endl;

    return true;
}

void Logger::close() {
    std::lock_guard<std::mutex> lock(mutex_);

    if (logFile_.is_open()) {
        logFile_ << "========================================" << std::endl;
        logFile_ << "DAP Server Log - Session Ended" << std::endl;
        logFile_ << "========================================" << std::endl;
        logFile_.close();
    }

    enabled_ = false;
}

void Logger::logReceived(const std::string& message, const std::string& messageType) {
    if (!enabled_) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    std::string formatted = formatMessage(message, "RECEIVED", messageType);
    logFile_ << formatted << std::endl;
    logFile_.flush();
}

void Logger::logSent(const std::string& message, const std::string& messageType) {
    if (!enabled_) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    std::string formatted = formatMessage(message, "SENT", messageType);
    logFile_ << formatted << std::endl;
    logFile_.flush();
}

void Logger::log(const std::string& message) {
    if (!enabled_) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    logFile_ << "[" << getTimestamp() << "] " << message << std::endl;
    logFile_.flush();
}

std::string Logger::getTimestamp() {
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()
    ) % 1000;

    std::stringstream ss;
    ss << std::put_time(std::localtime(&time_t_now), "%Y-%m-%d %H:%M:%S");
    ss << '.' << std::setfill('0') << std::setw(3) << ms.count();
    return ss.str();
}

std::string Logger::formatMessage(const std::string& message, const std::string& direction, const std::string& messageType) {
    std::stringstream ss;

    // Timestamp
    ss << "[" << getTimestamp() << "] ";

    // Direction
    ss << "[" << direction << "] ";

    // Message type
    if (!messageType.empty()) {
        ss << "[" << messageType << "] ";
    }

    // Message content (truncate if too long)
    const size_t MAX_LENGTH = 500;
    if (message.length() > MAX_LENGTH) {
        ss << message.substr(0, MAX_LENGTH) << "... (truncated, total " << message.length() << " chars)";
    } else {
        ss << message;
    }

    return ss.str();
}

} // namespace dap
