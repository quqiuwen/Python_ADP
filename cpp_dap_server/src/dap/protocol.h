#pragma once

#include <string>
#include <map>
#include <vector>
#include <memory>
#include <functional>
#include <nlohmann/json.hpp>

namespace dap {

// Forward declarations
class Protocol;
class MessageHandler;

/**
 * @brief DAP Request base class
 */
struct Request {
    int seq;                    ///< Sequence number
    std::string type;           ///< "request"
    std::string command;        ///< Request command (e.g., "initialize", "setBreakpoints")
    nlohmann::json arguments;   ///< Command arguments

    Request() : seq(0), type("request") {}
};

/**
 * @brief DAP Response base class
 */
struct Response {
    int seq;                    ///< Sequence number
    std::string type;           ///< "response"
    int request_seq;            ///< Sequence number of the request
    bool success;               ///< True if request succeeded
    std::string command;        ///< The command requested
    std::string message;        ///< Error message if success is false
    nlohmann::json body;        ///< Response body

    Response() : seq(0), type("response"), request_seq(0), success(true) {}

    nlohmann::json toJson() const {
        nlohmann::json j;
        j["seq"] = seq;
        j["type"] = type;
        j["request_seq"] = request_seq;
        j["success"] = success;
        j["command"] = command;
        if (!message.empty()) {
            j["message"] = message;
        }
        if (!body.is_null()) {
            j["body"] = body;
        }
        return j;
    }
};

/**
 * @brief DAP Event base class
 */
struct Event {
    int seq;                    ///< Sequence number
    std::string type;           ///< "event"
    std::string event;          ///< Event type (e.g., "stopped", "output")
    nlohmann::json body;        ///< Event body

    Event() : seq(0), type("event") {}

    nlohmann::json toJson() const {
        nlohmann::json j;
        j["seq"] = seq;
        j["type"] = type;
        j["event"] = event;
        if (!body.is_null()) {
            j["body"] = body;
        }
        return j;
    }
};

// DAP Data Types

/**
 * @brief Breakpoint information
 */
struct Breakpoint {
    int id = 0;                     ///< Breakpoint identifier
    bool verified = false;          ///< True if breakpoint is set
    std::string line;               ///< Line number as string
    std::string column;             ///< Column as string
    nlohmann::json source;          ///< Source information
    std::string message;            ///< Error message if not verified

    nlohmann::json toJson() const {
        nlohmann::json j;
        if (id != 0) j["id"] = id;
        j["verified"] = verified;
        if (!line.empty()) j["line"] = std::stoi(line);
        if (!column.empty()) j["column"] = std::stoi(column);
        if (!source.is_null()) j["source"] = source;
        if (!message.empty()) j["message"] = message;
        return j;
    }
};

/**
 * @brief Source information
 */
struct Source {
    std::string name;               ///< Short name of the source
    std::string path;               ///< Full path of the source
    int sourceReference = 0;        ///< Reference for retrieving source content
    nlohmann::json presentationHint;
    std::string origin;
    nlohmann::json sources;
    nlohmann::json adapterData;
    std::vector<std::string> checksums;

    nlohmann::json toJson() const {
        nlohmann::json j;
        if (!name.empty()) j["name"] = name;
        if (!path.empty()) j["path"] = path;
        if (sourceReference != 0) j["sourceReference"] = sourceReference;
        if (!presentationHint.is_null()) j["presentationHint"] = presentationHint;
        if (!origin.empty()) j["origin"] = origin;
        if (!sources.is_null()) j["sources"] = sources;
        if (!adapterData.is_null()) j["adapterData"] = adapterData;
        if (!checksums.empty()) j["checksums"] = checksums;
        return j;
    }
};

/**
 * @brief Stack frame information
 */
struct StackFrame {
    int id;                         ///< Frame identifier
    std::string name;               ///< Function/method name
    nlohmann::json source;          ///< Source location
    int line;                       ///< Line number
    int column;                     ///< Column number
    int endLine;                    ///< End line (if known)
    int endColumn;                  ///< End column (if known)
    bool canRestart = false;        ///< Whether frame can be restarted
    std::string instructionPointerReference;

    nlohmann::json toJson() const {
        nlohmann::json j;
        j["id"] = id;
        j["name"] = name;
        if (!source.is_null()) j["source"] = source;
        j["line"] = line;
        j["column"] = column;
        if (endLine > 0) j["endLine"] = endLine;
        if (endColumn > 0) j["endColumn"] = endColumn;
        if (canRestart) j["canRestart"] = true;
        if (!instructionPointerReference.empty()) {
            j["instructionPointerReference"] = instructionPointerReference;
        }
        return j;
    }
};

/**
 * @brief Scope information
 */
struct Scope {
    std::string name;               ///< Name of the scope (e.g., "Locals")
    int variablesReference;         ///< Reference for variable lookup
    bool namedVariables = false;    ///< Number of named variables
    bool indexedVariables = false;  ///< Number of indexed variables
    bool expensive = false;         ///< Expensive to retrieve
    nlohmann::json source;          ///< Optional source location
    int line = 0;                   ///< Optional line number
    int column = 0;                 ///< Optional column number

    nlohmann::json toJson() const {
        nlohmann::json j;
        j["name"] = name;
        j["variablesReference"] = variablesReference;
        if (namedVariables) j["namedVariables"] = namedVariables;
        if (indexedVariables) j["indexedVariables"] = indexedVariables;
        if (expensive) j["expensive"] = true;
        if (!source.is_null()) j["source"] = source;
        if (line > 0) j["line"] = line;
        if (column > 0) j["column"] = column;
        return j;
    }
};

/**
 * @brief Variable information
 */
struct Variable {
    std::string name;               ///< Variable name
    std::string value;              ///< Variable value
    nlohmann::json type;            ///< Optional type name
    int variablesReference = 0;     ///< Reference for child variables
    bool namedVariables = false;    ///< Number of named children
    bool indexedVariables = false;  ///< Number of indexed children
    nlohmann::json evaluateName;    ///< Name for evaluation
    nlohmann::json presentationHint;

    nlohmann::json toJson() const {
        nlohmann::json j;
        j["name"] = name;
        j["value"] = value;
        if (!type.is_null()) j["type"] = type;
        if (variablesReference != 0) j["variablesReference"] = variablesReference;
        if (namedVariables) j["namedVariables"] = namedVariables;
        if (indexedVariables) j["indexedVariables"] = indexedVariables;
        if (!evaluateName.is_null()) j["evaluateName"] = evaluateName;
        if (!presentationHint.is_null()) j["presentationHint"] = presentationHint;
        return j;
    }
};

/**
 * @brief Thread information
 */
struct Thread {
    int id;                         ///< Thread identifier
    std::string name;               ///< Thread name

    nlohmann::json toJson() const {
        nlohmann::json j;
        j["id"] = id;
        j["name"] = name;
        return j;
    }
};

/**
 * @brief Stopped event body
 */
struct StoppedEventBody {
    std::string reason;             ///< Reason for stopping (e.g., "breakpoint", "step")
    std::string description;        ///< Description
    int threadId = 1;               ///< Thread that stopped
    std::string text;               ///< Additional text
    bool allThreadsStopped = true;  ///< Whether all threads stopped

    nlohmann::json toJson() const {
        nlohmann::json j;
        j["reason"] = reason;
        if (!description.empty()) j["description"] = description;
        j["threadId"] = threadId;
        if (!text.empty()) j["text"] = text;
        j["allThreadsStopped"] = allThreadsStopped;
        return j;
    }
};

/**
 * @brief Output event body
 */
struct OutputEventBody {
    std::string output;             ///< Output text
    std::string category = "console"; ///< Output category (console, stdout, stderr)
    nlohmann::json variablesReference;
    nlohmann::json source;
    int line = 0;
    int column = 0;

    nlohmann::json toJson() const {
        nlohmann::json j;
        j["output"] = output;
        j["category"] = category;
        if (!variablesReference.is_null()) {
            j["variablesReference"] = variablesReference;
        }
        if (!source.is_null()) j["source"] = source;
        if (line > 0) j["line"] = line;
        if (column > 0) j["column"] = column;
        return j;
    }
};

/**
 * @brief Request handler function type
 *
 * Parameters: Request, Response to fill
 * Return: true if handled, false otherwise
 */
using RequestHandler = std::function<bool(const Request&, Response&)>;

/**
 * @brief DAP Protocol implementation
 *
 * Handles serialization/deserialization of DAP messages
 * and dispatching requests to handlers.
 */
class Protocol {
public:
    Protocol();
    ~Protocol() = default;

    /**
     * @brief Parse a JSON string into a Request
     *
     * @param jsonStr JSON string from VSCode
     * @return Request Parsed request
     */
    Request parseRequest(const std::string& jsonStr);

    /**
     * @brief Serialize a Response to JSON string
     *
     * @param response Response object
     * @return std::string JSON string with DAP header
     */
    std::string serializeResponse(const Response& response);

    /**
     * @brief Serialize an Event to JSON string
     *
     * @param event Event object
     * @return std::string JSON string with DAP header
     */
    std::string serializeEvent(const Event& event);

    /**
     * @brief Register a request handler for a command
     *
     * @param command DAP command name (e.g., "initialize")
     * @param handler Handler function
     */
    void registerHandler(const std::string& command, RequestHandler handler);

    /**
     * @brief Handle a request
     *
     * Finds and calls the appropriate handler.
     *
     * @param request Request to handle
     * @return Response Response from handler
     */
    Response handleRequest(const Request& request);

    /**
     * @brief Get next sequence number
     *
     * @return int Sequence number
     */
    int nextSeq() { return seqCounter_++; }

private:
    std::map<std::string, RequestHandler> handlers_;
    int seqCounter_ = 1;
};

} // namespace dap
