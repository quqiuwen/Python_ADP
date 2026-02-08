#include "session/debug_session.h"
#include <iostream>

namespace dap {
namespace session {

bool DebugSession::initialize(const std::string& program) {
    // TODO: Implement in Phase 4+
    std::cout << "DebugSession::initialize(" << program << ") - STUB" << std::endl;
    program_ = program;
    return true;
}

bool DebugSession::launch() {
    // TODO: Implement in Phase 4+
    std::cout << "DebugSession::launch() - STUB" << std::endl;
    active_ = true;
    return true;
}

void DebugSession::stop() {
    // TODO: Implement in Phase 4+
    std::cout << "DebugSession::stop() - STUB" << std::endl;
    active_ = false;
}

} // namespace session
} // namespace dap
