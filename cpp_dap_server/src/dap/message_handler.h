#pragma once

#include "dap/protocol.h"
#include <functional>
#include <memory>
#include <map>
#include <string>
#include <mutex>
#include <atomic>

namespace dap {

/**
 * @brief Session state enum
 */
enum class SessionState {
    NotInitialized,     ///< Before initialize request
    Initialized,        ///< After initialize, before launch
    Launching,          ///< Launch in progress
    Attaching,          ///< Attach in progress
    Running,            ///< Debuggee is running
    Stopped,            ///< Debuggee is stopped (at breakpoint, etc.)
    Terminating,        ///< Terminate in progress
    Terminated          ///< Session ended
};

/**
 * @brief Message handler context
 *
 * Provides context information to request handlers.
 */
struct HandlerContext {
    SessionState state;              ///< Current session state
    std::string programPath;         ///< Program being debugged
    std::string pythonPath;          ///< Python interpreter path
    std::string workingDirectory;    ///< Working directory
    bool stopOnEntry;                ///< Stop at program entry
    int serverPort;                  ///< Server port for communication

    HandlerContext()
        : state(SessionState::NotInitialized)
        , stopOnEntry(false)
        , serverPort(0)
    {}
};

/**
 * @brief Enhanced message handler for DAP requests
 *
 * Provides request dispatching, state management, and error handling.
 * Maintains session context and validates state transitions.
 */
class MessageHandler {
public:
    MessageHandler();
    ~MessageHandler() = default;

    /**
     * @brief Register a request handler with state validation
     *
     * @param command DAP command name
     * @param handler Handler function
     * @param requiredState Minimum required state (or NotInitialized for any state)
     */
    void registerHandler(
        const std::string& command,
        RequestHandler handler,
        SessionState requiredState = SessionState::NotInitialized
    );

    /**
     * @brief Handle a request with state validation
     *
     * Validates session state before dispatching to handler.
     * Automatically sends error response if state is invalid.
     *
     * @param request Request to handle
     * @return Response Response from handler or error response
     */
    Response handleRequest(const Request& request);

    /**
     * @brief Get current session state
     *
     * @return SessionState Current state
     */
    SessionState getState() const { return state_; }

    /**
     * @brief Set session state
     *
     * @param state New state
     */
    void setState(SessionState state) { state_ = state; }

    /**
     * @brief Get handler context (read-only)
     *
     * @return const HandlerContext& Current context
     */
    const HandlerContext& getContext() const { return context_; }

    /**
     * @brief Get mutable handler context
     *
     * @return HandlerContext& Current context
     */
    HandlerContext& getContext() { return context_; }

    /**
     * @brief Check if a state transition is valid
     *
     * @param from Current state
     * @param to Target state
     * @return true Transition is valid
     * @return false Transition is invalid
     */
    bool isValidTransition(SessionState from, SessionState to) const;

    /**
     * @brief Get state name as string (for debugging)
     *
     * @param state State to convert
     * @return std::string State name
     */
    static std::string stateToString(SessionState state);

private:
    struct HandlerInfo {
        RequestHandler handler;
        SessionState requiredState;
    };

    std::map<std::string, HandlerInfo> handlers_;
    std::atomic<SessionState> state_;
    HandlerContext context_;
    std::mutex mutex_;  ///< For thread-safe state changes

    // Next sequence number for responses
    std::atomic<int> nextSeq_{1};

    /**
     * @brief Create an error response
     *
     * @param request Original request
     * @param errorMessage Error message
     * @return Response Error response
     */
    Response createErrorResponse(const Request& request, const std::string& errorMessage);
};

} // namespace dap
