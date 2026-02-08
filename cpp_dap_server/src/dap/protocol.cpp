#include "dap/protocol.h"
#include <iostream>

namespace dap {

Protocol::Protocol() {
    // Register default handlers
}

Request Protocol::parseRequest(const std::string& jsonStr) {
    try {
        nlohmann::json j = nlohmann::json::parse(jsonStr);
        Request req;

        if (j.contains("seq")) req.seq = j["seq"];
        if (j.contains("type")) req.type = j["type"];
        if (j.contains("command")) req.command = j["command"];
        if (j.contains("arguments")) req.arguments = j["arguments"];

        return req;
    } catch (const nlohmann::json::exception& e) {
        std::cerr << "Failed to parse request: " << e.what() << std::endl;
        return Request();
    }
}

std::string Protocol::serializeResponse(const Response& response) {
    try {
        nlohmann::json j = response.toJson();
        std::string content = j.dump();

        // DAP protocol requires Content-Length header
        std::string header = "Content-Length: " + std::to_string(content.length()) + "\r\n\r\n";

        return header + content;
    } catch (const nlohmann::json::exception& e) {
        std::cerr << "Failed to serialize response: " << e.what() << std::endl;
        return "";
    }
}

std::string Protocol::serializeEvent(const Event& event) {
    try {
        nlohmann::json j = event.toJson();
        std::string content = j.dump();

        // DAP protocol requires Content-Length header
        std::string header = "Content-Length: " + std::to_string(content.length()) + "\r\n\r\n";

        return header + content;
    } catch (const nlohmann::json::exception& e) {
        std::cerr << "Failed to serialize event: " << e.what() << std::endl;
        return "";
    }
}

void Protocol::registerHandler(const std::string& command, RequestHandler handler) {
    handlers_[command] = std::move(handler);
}

Response Protocol::handleRequest(const Request& request) {
    Response response;
    response.seq = nextSeq();
    response.type = "response";
    response.request_seq = request.seq;
    response.command = request.command;

    auto it = handlers_.find(request.command);
    if (it != handlers_.end()) {
        try {
            bool handled = it->second(request, response);
            if (!handled) {
                response.success = false;
                response.message = "Request not handled properly";
            }
        } catch (const std::exception& e) {
            response.success = false;
            response.message = std::string("Exception: ") + e.what();
        }
    } else {
        response.success = false;
        response.message = "Unknown command: " + request.command;
    }

    return response;
}

} // namespace dap
