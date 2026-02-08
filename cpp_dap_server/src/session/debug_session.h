#pragma once

#include <string>
#include <memory>

namespace dap {
namespace session {

/**
 * @brief Debug Session Manager
 *
 * Orchestrates the debugging session, coordinating between
 * DAP protocol, PDB controller, breakpoint manager, etc.
 *
 * This is a stub implementation that will be expanded in later phases.
 */
class DebugSession {
public:
    DebugSession() = default;
    ~DebugSession() = default;

    /**
     * @brief Initialize the debug session
     *
     * @param program Path to Python script to debug
     * @return true Session initialized successfully
     * @return false Failed to initialize
     */
    bool initialize(const std::string& program);

    /**
     * @brief Launch the debugger
     *
     * @return true Debugger launched successfully
     * @return false Failed to launch
     */
    bool launch();

    /**
     * @brief Stop the debug session
     */
    void stop();

    /**
     * @brief Check if session is active
     *
     * @return true Session is active
     * @return false Session is not active
     */
    bool isActive() const { return active_; }

private:
    bool active_ = false;
    std::string program_;
};

} // namespace session
} // namespace dap
