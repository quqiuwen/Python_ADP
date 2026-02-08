#include "dap/message_handler.h"
#include <iostream>
#include <sstream>

namespace dap {

// Valid state transitions
static const std::map<std::pair<SessionState, SessionState>, bool> validTransitions = {
    // From NotInitialized
    {{SessionState::NotInitialized, SessionState::Initialized}, true},

    // From Initialized
    {{SessionState::Initialized, SessionState::Launching}, true},
    {{SessionState::Initialized, SessionState::Attaching}, true},
    {{SessionState::Initialized, SessionState::Terminated}, true},

    // From Launching
    {{SessionState::Launching, SessionState::Running}, true},
    {{SessionState::Launching, SessionState::Stopped}, true},  // stopOnEntry
    {{SessionState::Launching, SessionState::Terminated}, true},

    // From Attaching
    {{SessionState::Attaching, SessionState::Running}, true},
    {{SessionState::Attaching, SessionState::Stopped}, true},
    {{SessionState::Attaching, SessionState::Terminated}, true},

    // From Running
    {{SessionState::Running, SessionState::Stopped}, true},
    {{SessionState::Running, SessionState::Terminating}, true},
    {{SessionState::Running, SessionState::Terminated}, true},

    // From Stopped
    {{SessionState::Stopped, SessionState::Running}, true},
    {{SessionState::Stopped, SessionState::Terminating}, true},
    {{SessionState::Stopped, SessionState::Terminated}, true},

    // From Terminating
    {{SessionState::Terminating, SessionState::Terminated}, true},

    // From Terminated - no valid transitions
};

MessageHandler::MessageHandler()
    : state_(SessionState::NotInitialized)
{
}

void MessageHandler::registerHandler(
    const std::string& command,
    RequestHandler handler,
    SessionState requiredState)
{
    HandlerInfo info;
    info.handler = std::move(handler);
    info.requiredState = requiredState;
    handlers_[command] = info;
}

Response MessageHandler::handleRequest(const Request& request) {
    std::lock_guard<std::mutex> lock(mutex_);

    Response response;
    response.seq = nextSeq_++;
    response.type = "response";
    response.request_seq = request.seq;
    response.command = request.command;

    // Find handler
    auto it = handlers_.find(request.command);
    if (it == handlers_.end()) {
        return createErrorResponse(request, "Unknown command: " + request.command);
    }

    const HandlerInfo& handlerInfo = it->second;

    // Check state requirement
    if (handlerInfo.requiredState != SessionState::NotInitialized) {
        if (state_ != handlerInfo.requiredState) {
            std::ostringstream oss;
            oss << "Command '" << request.command
                << "' requires state " << stateToString(handlerInfo.requiredState)
                << " but current state is " << stateToString(state_);
            return createErrorResponse(request, oss.str());
        }
    }

    // Call handler
    try {
        bool handled = handlerInfo.handler(request, response);
        if (!handled) {
            response.success = false;
            response.message = "Request not handled properly";
        }
    } catch (const std::exception& e) {
        response.success = false;
        response.message = std::string("Exception: ") + e.what();
    }

    return response;
}

bool MessageHandler::isValidTransition(SessionState from, SessionState to) const {
    auto key = std::make_pair(from, to);
    auto it = validTransitions.find(key);
    return it != validTransitions.end() && it->second;
}

std::string MessageHandler::stateToString(SessionState state) {
    switch (state) {
        case SessionState::NotInitialized: return "NotInitialized";
        case SessionState::Initialized: return "Initialized";
        case SessionState::Launching: return "Launching";
        case SessionState::Attaching: return "Attaching";
        case SessionState::Running: return "Running";
        case SessionState::Stopped: return "Stopped";
        case SessionState::Terminating: return "Terminating";
        case SessionState::Terminated: return "Terminated";
        default: return "Unknown";
    }
}

Response MessageHandler::createErrorResponse(const Request& request, const std::string& errorMessage) {
    Response response;
    response.seq = nextSeq_++;
    response.type = "response";
    response.request_seq = request.seq;
    response.command = request.command;
    response.success = false;
    response.message = errorMessage;
    return response;
}

} // namespace dap
