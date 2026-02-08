#include "communication/tcp_server.h"
#include "dap/protocol.h"
#include "dap/message_handler.h"
#include "dap/logger.h"
#include "pdb/pdb_controller.h"
#include "pdb/pdb_parser.h"
#include "session/breakpoint_manager.h"
#include <iostream>
#include <sstream>
#include <csignal>
#include <memory>
#include <thread>
#include <chrono>

using namespace dap;

// Global flag for signal handling
static std::atomic<bool> g_running(true);

// Global PDB controller
static std::shared_ptr<pdb::PdbController> g_pdbController;
static std::shared_ptr<pdb::PdbParser> g_pdbParser;

// Global breakpoint manager
static std::shared_ptr<session::BreakpointManager> g_breakpointManager;

// Global server for sending events
static std::shared_ptr<communication::TcpServer> g_server;
static std::shared_ptr<Protocol> g_protocol;

// Global logger
static Logger* g_logger = nullptr;

/**
 * @brief Send a stopped event to VSCode
 */
static void sendStoppedEvent(const std::string& reason, const std::string& description = "") {
    if (!g_server || !g_protocol) {
        return;
    }

    Event event;
    event.seq = g_protocol->nextSeq();
    event.event = "stopped";

    nlohmann::json body;
    body["reason"] = reason;
    body["threadId"] = 1;  // Always thread 1 for single-threaded PDB
    body["allThreadsStopped"] = true;

    if (!description.empty()) {
        body["description"] = description;
    }

    event.body = body;

    std::string eventStr = g_protocol->serializeEvent(event);
    if (!eventStr.empty()) {
        g_server->sendMessage(eventStr);
        // Log the sent event
        LOG_SENT(eventStr, "event");
        std::cout << "[EVENT] Sent stopped event: " << reason << std::endl;
    }
}

/**
 * @brief Send an output event to VSCode
 */
static void sendOutputEvent(const std::string& output, const std::string& category = "console") {
    if (!g_server || !g_protocol) {
        return;
    }

    Event event;
    event.seq = g_protocol->nextSeq();
    event.event = "output";

    nlohmann::json body;
    body["output"] = output;
    body["category"] = category;

    event.body = body;

    std::string eventStr = g_protocol->serializeEvent(event);
    if (!eventStr.empty()) {
        g_server->sendMessage(eventStr);
        // Log the sent event
        LOG_SENT(eventStr, "output event");
    }
}

/**
 * @brief Send a terminated event to VSCode
 */
static void sendTerminatedEvent() {
    if (!g_server || !g_protocol) {
        return;
    }

    Event event;
    event.seq = g_protocol->nextSeq();
    event.event = "terminated";

    std::string eventStr = g_protocol->serializeEvent(event);
    if (!eventStr.empty()) {
        g_server->sendMessage(eventStr);
        // Log the sent event
        LOG_SENT(eventStr, "terminated event");
        std::cout << "[EVENT] Sent terminated event" << std::endl;
    }
}

// Forward declarations
static void signalHandler(int signal);

// Helper to set the running flag
static void setRunning(bool value) {
    g_running = value;
}

// Signal handler
static void signalHandler(int signal) {
    std::cout << "\n[SERVER] Received signal " << signal << ", shutting down..." << std::endl;
    setRunning(false);
}

/**
 * @brief Create enhanced capabilities for initialize response
 */
static nlohmann::json createCapabilities() {
    nlohmann::json capabilities;

    // Configuration support
    capabilities["supportsConfigurationDoneRequest"] = true;

    // Restart support (not supported by PDB)
    capabilities["supportsRestartRequest"] = false;
    capabilities["supportsRestartFrame"] = false;

    // Step targets (not supported)
    capabilities["supportsStepInTargetsRequest"] = false;
    capabilities["supportsGotoTargetsRequest"] = false;

    // Evaluation
    capabilities["supportsEvaluateForHovers"] = true;

    // Breakpoints
    capabilities["supportsConditionalBreakpoints"] = false;  // TODO: Phase 4+
    capabilities["supportsHitConditionalBreakpoints"] = false;
    capabilities["supportsLogPoints"] = false;  // TODO: Phase 4+
    capabilities["supportsFunctionBreakpoints"] = false;

    // Data inspection
    capabilities["supportsSetVariable"] = false;  // TODO: Phase 6+
    capabilities["supportsReadMemoryRequest"] = false;
    capabilities["supportsWriteMemoryRequest"] = false;
    capabilities["supportsDisassembleRequest"] = false;

    // Stepping
    capabilities["supportsStepBack"] = false;
    capabilities["supportsSteppingGranularity"] = false;

    // Stack traces
    capabilities["supportsStackTraceRequest"] = true;
    capabilities["supportsDelayedStackTraceLoading"] = false;

    // Termination
    capabilities["supportsTerminateRequest"] = true;
    capabilities["supportsTerminateDebuggee"] = true;

    // Exceptions
    capabilities["supportsExceptionFilterOptions"] = false;  // TODO: Phase 7+
    capabilities["exceptionBreakpointFilters"] = nlohmann::json::array();

    // Value formatting
    capabilities["supportsValueFormattingOptions"] = false;

    // Modules
    capabilities["supportsModulesRequest"] = false;

    // Performance
    capabilities["supportsProgressReporting"] = false;

    return capabilities;
}

/**
 * @brief Register all DAP request handlers
 */
static void registerHandlers(
    std::shared_ptr<Protocol> protocol,
    std::shared_ptr<MessageHandler> handler,
    std::shared_ptr<communication::TcpServer> server) {
    // Initialize handler
    protocol->registerHandler("initialize", [handler](const Request& req, Response& res) {
        std::cout << "[INIT] Handling 'initialize' request" << std::endl;

        // Parse arguments for information
        std::string clientId;
        std::string clientName;
        if (req.arguments.contains("clientID")) {
            clientId = req.arguments["clientID"];
        }
        if (req.arguments.contains("clientName")) {
            clientName = req.arguments["clientName"];
        }

        std::cout << "[INIT] Client: " << clientName << " (" << clientId << ")" << std::endl;

        // Check path format
        if (req.arguments.contains("pathFormat")) {
            std::string pathFormat = req.arguments["pathFormat"];
            std::cout << "[INIT] Path format: " << pathFormat << std::endl;
        }

        // Check lines start at 1
        if (req.arguments.contains("linesStartAt1")) {
            bool linesStartAt1 = req.arguments["linesStartAt1"];
            std::cout << "[INIT] Lines start at 1: " << (linesStartAt1 ? "yes" : "no") << std::endl;
        }

        // Check columns start at 1
        if (req.arguments.contains("columnsStartAt1")) {
            bool columnsStartAt1 = req.arguments["columnsStartAt1"];
            std::cout << "[INIT] Columns start at 1: " << (columnsStartAt1 ? "yes" : "no") << std::endl;
        }

        // Update state
        if (handler->getState() == SessionState::NotInitialized) {
            handler->setState(SessionState::Initialized);
            std::cout << "[INIT] State: NotInitialized -> Initialized" << std::endl;
        }

        // Build capabilities response
        res.body = createCapabilities();
        res.success = true;

        std::cout << "[INIT] Initialize completed successfully" << std::endl;
        return true;
    });

    // Launch handler
    protocol->registerHandler("launch", [handler](const Request& req, Response& res) {
        std::cout << "[LAUNCH] Handling 'launch' request" << std::endl;

        // Validate state
        if (handler->getState() != SessionState::Initialized) {
            res.success = false;
            res.message = "Cannot launch: session not initialized";
            std::cerr << "[LAUNCH] ERROR: " << res.message << std::endl;
            sendOutputEvent("Error: " + res.message + "\n", "stderr");
            return true;
        }

        // Parse launch arguments
        HandlerContext& ctx = handler->getContext();

        if (req.arguments.contains("program")) {
            ctx.programPath = req.arguments["program"];
            std::cout << "[LAUNCH] Program: " << ctx.programPath << std::endl;
        } else {
            res.success = false;
            res.message = "Missing required argument 'program'";
            std::cerr << "[LAUNCH] ERROR: " << res.message << std::endl;
            sendOutputEvent("Error: " + res.message + "\n", "stderr");
            return true;
        }

        if (req.arguments.contains("pythonPath")) {
            ctx.pythonPath = req.arguments["pythonPath"];
            std::cout << "[LAUNCH] Python path: " << ctx.pythonPath << std::endl;
        } else {
            ctx.pythonPath = "python3";  // Default
            std::cout << "[LAUNCH] Python path: (default) " << ctx.pythonPath << std::endl;
        }

        if (req.arguments.contains("cwd")) {
            ctx.workingDirectory = req.arguments["cwd"];
            std::cout << "[LAUNCH] Working directory: " << ctx.workingDirectory << std::endl;
        }

        if (req.arguments.contains("stopOnEntry")) {
            ctx.stopOnEntry = req.arguments["stopOnEntry"];
            std::cout << "[LAUNCH] Stop on entry: " << (ctx.stopOnEntry ? "yes" : "no") << std::endl;
        }

        if (req.arguments.contains("args")) {
            if (req.arguments["args"].is_array()) {
                std::cout << "[LAUNCH] Arguments: ";
                for (const auto& arg : req.arguments["args"]) {
                    std::cout << arg.get<std::string>() << " ";
                }
                std::cout << std::endl;
            }
        }

        // Spawn PDB process
        handler->setState(SessionState::Launching);
        std::cout << "[LAUNCH] State: Initialized -> Launching" << std::endl;

        // Create PDB controller if not exists
        if (!g_pdbController) {
            g_pdbController = std::make_shared<pdb::PdbController>();
            g_pdbParser = std::make_shared<pdb::PdbParser>();

            // Set exit callback to detect PDB crashes/exits
            g_pdbController->setExitCallback([](const pdb::ProcessExitStatus& status) {
                std::cout << "[LAUNCH] PDB process exited" << std::endl;

                if (status.signaled) {
                    // Process crashed (signal)
                    std::string errorMsg = "Debuggee process terminated by signal: " + std::to_string(status.signal);
                    std::cerr << "[LAUNCH] ERROR: " << errorMsg << std::endl;
                    sendOutputEvent(errorMsg + "\n", "stderr");
                    sendStoppedEvent("exception", "Process crashed");
                } else if (status.exitCode != 0) {
                    // Process exited with non-zero code
                    std::string errorMsg = "Debuggee process exited with code: " + std::to_string(status.exitCode);
                    std::cerr << "[LAUNCH] WARNING: " << errorMsg << std::endl;
                    sendOutputEvent(errorMsg + "\n", "console");
                    sendTerminatedEvent();
                } else {
                    // Normal exit
                    std::cout << "[LAUNCH] Process exited normally" << std::endl;
                    sendTerminatedEvent();
                }
            });

            // Set output callback to capture program output and detect program completion/stops
            g_pdbController->setOutputCallback([handler](const std::string& output) {
                // Debug: log all PDB output
                if (!output.empty()) {
                    std::cout << "[OUTPUT DEBUG] Received: " << output.substr(0, std::min(size_t(50), output.length())) << "..." << std::endl;
                }

                // Check for program completion first
                if (output.find("The program finished") != std::string::npos) {
                    std::cout << "[OUTPUT] Program finished detected, state=" << (int)handler->getState() << std::endl;
                    // Program has finished - send terminated event
                    if (handler->getState() == SessionState::Running) {
                        handler->setState(SessionState::Terminated);
                        sendTerminatedEvent();
                    }
                    return;
                }

                // Check for PDB prompt appearing while running - means program stopped
                if (handler->getState() == SessionState::Running &&
                    output.find("(Pdb)") != std::string::npos) {
                    std::cout << "[OUTPUT] PDB prompt detected while running - program stopped" << std::endl;
                    handler->setState(SessionState::Stopped);
                    sendStoppedEvent("breakpoint", "Program stopped");
                    // Don't return - continue processing to filter out the prompt
                }

                // Only forward actual program print() output to VSCode
                // PDB internal output (like stack traces, breakpoints) should not be forwarded

                // Skip PDB internal output patterns:
                // - Stack frames (e.g., "> /path/to/file.py(123)function()")
                // - "(Pdb)" prompts
                // - "Restarting" messages
                // - Lines starting with "> " (PDB frame markers)
                // - Breakpoint confirmation messages

                if (output.empty()) {
                    return;
                }

                // Check for PDB internal patterns
                if (output.find("(Pdb)") != std::string::npos ||
                    output.find("> /") == 0 ||
                    output.find("Restarting") != std::string::npos ||
                    output.find("Breakpoint ") != std::string::npos ||
                    output.find("Deleted breakpoint ") != std::string::npos ||
                    output.find("(Pdb)") == 0) {
                    return;  // Skip PDB internal output
                }

                // Check if it looks like a stack trace line (contains "run()" or similar at the end)
                // e.g., "/path/to/bdb.py(580)run()\n"
                size_t lastParen = output.rfind(')');
                if (lastParen != std::string::npos && lastParen < output.length() - 2) {
                    size_t secondLastParen = output.rfind('(', lastParen - 1);
                    if (secondLastParen != std::string::npos) {
                        // Check if there's a function name after the last paren
                        std::string afterLastParen = output.substr(lastParen + 1);
                        if (afterLastParen.find_first_not_of(" \t\n\r") != std::string::npos) {
                            // Likely a stack trace line
                            return;
                        }
                    }
                }

                // If we get here, it's likely actual program output
                // Trim whitespace
                size_t start = output.find_first_not_of(" \t\n\r");
                size_t end = output.find_last_not_of(" \t\n\r");
                if (start != std::string::npos && end != std::string::npos) {
                    std::string trimmed = output.substr(start, end - start + 1);
                    if (!trimmed.empty()) {
                        sendOutputEvent(trimmed + "\n", "stdout");
                    }
                }
            });
        }

        // Build arguments list
        std::vector<std::string> args;
        if (req.arguments.contains("args") && req.arguments["args"].is_array()) {
            for (const auto& arg : req.arguments["args"]) {
                args.push_back(arg.get<std::string>());
            }
        }

        // Start the PDB process
        if (!g_pdbController->start(ctx.pythonPath, ctx.programPath, args, ctx.workingDirectory)) {
            res.success = false;
            res.message = "Failed to start PDB process. Check that the Python path is correct.";
            std::cerr << "[LAUNCH] ERROR: Failed to start PDB" << std::endl;
            sendOutputEvent("Error: Failed to start Python debugger. Path: " + ctx.pythonPath + "\n", "stderr");
            handler->setState(SessionState::Initialized);  // Reset state
            return true;
        }

        std::cout << "[LAUNCH] PDB process started" << std::endl;

        // Wait for PDB to be ready (at prompt)
        int retries = 50;  // 5 seconds
        while (retries-- > 0 && !g_pdbController->isAtPrompt()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        if (!g_pdbController->isAtPrompt()) {
            std::cerr << "[LAUNCH] WARNING: PDB not at prompt after launch" << std::endl;
        }

        // Transition to appropriate state based on stopOnEntry
        if (ctx.stopOnEntry) {
            handler->setState(SessionState::Stopped);
            std::cout << "[LAUNCH] State: Launching -> Stopped (stopOnEntry=true)" << std::endl;
        } else {
            // Send continue command to start execution
            g_pdbController->sendCommand("continue");
            handler->setState(SessionState::Running);
            std::cout << "[LAUNCH] State: Launching -> Running (stopOnEntry=false)" << std::endl;
        }

        res.success = true;
        std::cout << "[LAUNCH] Launch completed successfully" << std::endl;
        return true;
    });

    // Attach handler
    protocol->registerHandler("attach", [handler](const Request& req, Response& res) {
        std::cout << "[ATTACH] Handling 'attach' request" << std::endl;

        // Validate state
        if (handler->getState() != SessionState::Initialized) {
            res.success = false;
            res.message = "Cannot attach: session not initialized";
            std::cerr << "[ATTACH] ERROR: " << res.message << std::endl;
            return true;
        }

        // Parse attach arguments
        HandlerContext& ctx = handler->getContext();

        if (req.arguments.contains("host")) {
            std::string host = req.arguments["host"];
            std::cout << "[ATTACH] Host: " << host << std::endl;
        }

        if (req.arguments.contains("port")) {
            int port = req.arguments["port"];
            std::cout << "[ATTACH] Port: " << port << std::endl;
        }

        // TODO: Implement attach functionality
        res.success = false;
        res.message = "Attach not yet implemented (will be added in Phase 3)";
        std::cerr << "[ATTACH] ERROR: " << res.message << std::endl;
        return true;
    });

    // ConfigurationDone handler
    protocol->registerHandler("configurationDone", [handler](const Request& req, Response& res) {
        std::cout << "[CONFIG] Handling 'configurationDone' request" << std::endl;

        // This can be called after launch/attach
        SessionState state = handler->getState();
        if (state != SessionState::Running && state != SessionState::Stopped) {
            res.success = false;
            res.message = "Configuration done called in invalid state: " +
                         MessageHandler::stateToString(state);
            std::cerr << "[CONFIG] ERROR: " << res.message << std::endl;
            return true;
        }

        std::cout << "[CONFIG] Configuration completed" << std::endl;
        std::cout << "[CONFIG] Current state: " << MessageHandler::stateToString(state) << std::endl;

        res.success = true;
        return true;
    });

    // Disconnect handler
    protocol->registerHandler("disconnect", [handler](const Request& req, Response& res) {
        std::cout << "[DISCONNECT] Handling 'disconnect' request" << std::endl;

        SessionState state = handler->getState();
        std::cout << "[DISCONNECT] Current state: " << MessageHandler::stateToString(state) << std::endl;

        // Clear breakpoints
        if (g_breakpointManager) {
            g_breakpointManager->clearAll();
        }

        // Stop PDB process if running
        if (g_pdbController && g_pdbController->isRunning()) {
            std::cout << "[DISCONNECT] Stopping PDB process..." << std::endl;
            g_pdbController->stop();
        }

        handler->setState(SessionState::Terminated);
        std::cout << "[DISCONNECT] State: -> Terminated" << std::endl;

        setRunning(false);
        res.success = true;
        return true;
    });

    // Terminate handler
    protocol->registerHandler("terminate", [handler](const Request& req, Response& res) {
        std::cout << "[TERMINATE] Handling 'terminate' request" << std::endl;

        SessionState state = handler->getState();
        std::cout << "[TERMINATE] Current state: " << MessageHandler::stateToString(state) << std::endl;

        // Clear breakpoints
        if (g_breakpointManager) {
            g_breakpointManager->clearAll();
        }

        // Stop PDB process if running
        if (g_pdbController && g_pdbController->isRunning()) {
            std::cout << "[TERMINATE] Stopping PDB process..." << std::endl;
            g_pdbController->stop();
        }

        handler->setState(SessionState::Terminated);
        std::cout << "[TERMINATE] State: -> Terminated" << std::endl;

        setRunning(false);
        res.success = true;
        return true;
    });

    // SetBreakpoints handler
    protocol->registerHandler("setBreakpoints", [](const Request& req, Response& res) {
        std::cout << "[BREAKPOINTS] Handling 'setBreakpoints' request" << std::endl;

        // Create breakpoint manager if not exists
        if (!g_breakpointManager) {
            g_breakpointManager = std::make_shared<session::BreakpointManager>();

            // Set callback for setting breakpoints in PDB
            g_breakpointManager->setSetBreakpointCallback([](
                const std::string& sourcePath,
                int line,
                int& pdbNumber) -> bool
            {
                if (!g_pdbController || !g_pdbController->isRunning()) {
                    std::cerr << "[BREAKPOINTS] PDB not running" << std::endl;
                    sendOutputEvent("Error: Cannot set breakpoint - debugger not running\n", "stderr");
                    return false;
                }

                if (!g_pdbController->isAtPrompt()) {
                    std::cerr << "[BREAKPOINTS] PDB not at prompt" << std::endl;
                    return false;
                }

                // Send break command to PDB
                std::string cmd = "break " + sourcePath + ":" + std::to_string(line);
                if (!g_pdbController->sendCommand(cmd)) {
                    std::cerr << "[BREAKPOINTS] Failed to send break command" << std::endl;
                    sendOutputEvent("Error: Failed to set breakpoint at " + sourcePath + ":" + std::to_string(line) + "\n", "stderr");
                    return false;
                }

                // Wait for response and parse confirmation
                int retries = 50;  // 5 seconds
                while (retries-- > 0 && !g_pdbController->isAtPrompt()) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                }

                // Get output and parse for breakpoint number
                std::string output = g_pdbController->getOutput();
                g_pdbController->clearOutput();

                if (!g_pdbParser) {
                    g_pdbParser = std::make_shared<pdb::PdbParser>();
                }

                pdbNumber = g_pdbParser->parseBreakpointConfirmation(output);

                return (pdbNumber >= 0);
            });
        }

        // Parse source path
        if (!req.arguments.contains("source")) {
            res.success = false;
            res.message = "Missing 'source' argument";
            return true;
        }

        std::string sourcePath = req.arguments["source"]["path"];
        std::cout << "[BREAKPOINTS] Source: " << sourcePath << std::endl;

        // Parse breakpoint lines
        std::vector<int> lines;
        if (req.arguments.contains("breakpoints") && req.arguments["breakpoints"].is_array()) {
            for (const auto& bp : req.arguments["breakpoints"]) {
                if (bp.contains("line")) {
                    lines.push_back(bp["line"]);
                }
            }
        }

        std::cout << "[BREAKPOINTS] Requested " << lines.size() << " breakpoints" << std::endl;

        // Set breakpoints using manager
        std::vector<session::BreakpointInfo> bpInfos =
            g_breakpointManager->setBreakpoints(sourcePath, lines);

        // Build DAP response
        nlohmann::json body;
        nlohmann::json breakpoints = nlohmann::json::array();

        for (const auto& bpInfo : bpInfos) {
            nlohmann::json breakpoint;
            breakpoint["id"] = bpInfo.id;
            breakpoint["verified"] = (bpInfo.state == session::BreakpointState::Confirmed);
            breakpoint["line"] = bpInfo.line;

            if (!bpInfo.errorMessage.empty()) {
                breakpoint["message"] = bpInfo.errorMessage;
            }

            // Add source information
            nlohmann::json source;
            source["path"] = bpInfo.sourcePath;
            breakpoint["source"] = source;

            breakpoints.push_back(breakpoint);
        }

        body["breakpoints"] = breakpoints;
        res.body = body;
        res.success = true;

        std::cout << "[BREAKPOINTS] Set " << breakpoints.size() << " breakpoints" << std::endl;
        return true;
    });

    // Threads handler
    protocol->registerHandler("threads", [](const Request& req, Response& res) {
        std::cout << "[THREADS] Handling 'threads' request" << std::endl;

        nlohmann::json body;
        nlohmann::json threads = nlohmann::json::array();

        nlohmann::json thread;
        thread["id"] = 1;
        thread["name"] = "Main Thread";
        threads.push_back(thread);

        body["threads"] = threads;
        res.body = body;
        res.success = true;

        return true;
    });

    // StackTrace handler
    protocol->registerHandler("stackTrace", [](const Request& req, Response& res) {
        std::cout << "[STACK] Handling 'stackTrace' request" << std::endl;

        if (!g_pdbController || !g_pdbController->isRunning()) {
            res.success = false;
            res.message = "PDB not running";
            return true;
        }

        if (!g_pdbController->isAtPrompt()) {
            res.success = false;
            res.message = "Program is running (not at prompt)";
            return true;
        }

        // Ensure parser exists
        if (!g_pdbParser) {
            g_pdbParser = std::make_shared<pdb::PdbParser>();
        }

        // Send 'where' command to PDB
        if (!g_pdbController->sendCommand("where")) {
            res.success = false;
            res.message = "Failed to send 'where' command to PDB";
            return true;
        }

        // Wait for PDB response
        int retries = 50;  // 5 seconds
        while (retries-- > 0 && !g_pdbController->isAtPrompt()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        // Get output and parse
        std::string output = g_pdbController->getOutput();
        g_pdbController->clearOutput();

        std::vector<pdb::PdbStackFrame> frames = g_pdbParser->parseStackTrace(output);

        // Convert to DAP StackFrames
        nlohmann::json body;
        nlohmann::json stackFrames = nlohmann::json::array();

        for (const auto& pdbFrame : frames) {
            nlohmann::json stackFrame;
            stackFrame["id"] = pdbFrame.frameNumber;
            stackFrame["name"] = pdbFrame.function;
            stackFrame["line"] = pdbFrame.line;
            stackFrame["column"] = 1;  // PDB doesn't provide column info

            nlohmann::json source;
            source["path"] = pdbFrame.filename;
            source["name"] = pdbFrame.filename;  // Just filename for display
            stackFrame["source"] = source;

            stackFrames.push_back(stackFrame);
        }

        body["stackFrames"] = stackFrames;
        body["totalFrames"] = static_cast<int>(frames.size());

        // Handle startFrame and levels arguments
        int startFrame = 0;
        int levels = 0;

        if (req.arguments.contains("startFrame")) {
            startFrame = req.arguments["startFrame"];
        }
        if (req.arguments.contains("levels")) {
            levels = req.arguments["levels"];
        }

        // Apply slicing if requested
        if (levels > 0 && startFrame + levels < static_cast<int>(stackFrames.size())) {
            // Slice the array
            auto it = stackFrames.begin();
            std::advance(it, startFrame);
            stackFrames = nlohmann::json::array();
            for (int i = 0; i < levels && it != stackFrames.end(); ++i, ++it) {
                stackFrames.push_back(*it);
            }
            body["stackFrames"] = stackFrames;
        }

        res.body = body;
        res.success = true;

        std::cout << "[STACK] Returning " << stackFrames.size() << " stack frames" << std::endl;
        return true;
    });

    // Scopes handler
    protocol->registerHandler("scopes", [handler](const Request& req, Response& res) {
        std::cout << "[SCOPES] Handling 'scopes' request" << std::endl;

        if (!g_pdbController || !g_pdbController->isRunning()) {
            // Return empty scopes if PDB not running
            nlohmann::json body;
            nlohmann::json scopes = nlohmann::json::array();
            body["scopes"] = scopes;
            res.body = body;
            res.success = true;
            return true;
        }

        // Get stack frame ID from request
        int frameId = 0;
        if (req.arguments.contains("frameId")) {
            frameId = req.arguments["frameId"];
        }

        std::cout << "[SCOPES] Frame ID: " << frameId << std::endl;

        // Build scopes list
        nlohmann::json body;
        nlohmann::json scopes = nlohmann::json::array();

        // Locals scope
        {
            nlohmann::json localsScope;
            localsScope["name"] = "Locals";
            localsScope["variablesReference"] = 1000 + frameId;  // Unique ref per frame
            localsScope["presentationHint"] = "locals";
            localsScope["expensive"] = false;
            scopes.push_back(localsScope);
        }

        // Arguments scope (if frame 0)
        if (frameId == 0) {
            nlohmann::json argsScope;
            argsScope["name"] = "Arguments";
            argsScope["variablesReference"] = 2000 + frameId;
            argsScope["presentationHint"] = "arguments";
            argsScope["expensive"] = false;
            scopes.push_back(argsScope);
        }

        // Globals scope (read-only)
        {
            nlohmann::json globalsScope;
            globalsScope["name"] = "Globals";
            globalsScope["variablesReference"] = 3000 + frameId;
            globalsScope["presentationHint"] = "globals";
            globalsScope["expensive"] = true;  // Globals can be large
            scopes.push_back(globalsScope);
        }

        body["scopes"] = scopes;
        res.body = body;
        res.success = true;

        std::cout << "[SCOPES] Returning " << scopes.size() << " scopes" << std::endl;
        return true;
    });

    // Variables handler
    protocol->registerHandler("variables", [](const Request& req, Response& res) {
        std::cout << "[VARIABLES] Handling 'variables' request" << std::endl;

        if (!g_pdbController || !g_pdbController->isRunning()) {
            // Return empty variables if PDB not running
            nlohmann::json body;
            nlohmann::json variables = nlohmann::json::array();
            body["variables"] = variables;
            res.body = body;
            res.success = true;
            return true;
        }

        if (!g_pdbParser) {
            g_pdbParser = std::make_shared<pdb::PdbParser>();
        }

        // Get variables reference
        int variablesReference = 0;
        if (req.arguments.contains("variablesReference")) {
            variablesReference = req.arguments["variablesReference"];
        }

        std::cout << "[VARIABLES] Variables reference: " << variablesReference << std::endl;

        // Determine scope type based on reference
        // 1000-1999: Locals (by frame ID)
        // 2000-2999: Arguments (frame 0 only)
        // 3000-3999: Globals (by frame ID)
        int frameId = 0;
        std::string scopeType = "locals";

        if (variablesReference >= 1000 && variablesReference < 2000) {
            frameId = variablesReference - 1000;
            scopeType = "locals";
        } else if (variablesReference >= 2000 && variablesReference < 3000) {
            frameId = variablesReference - 2000;
            scopeType = "arguments";
        } else if (variablesReference >= 3000 && variablesReference < 4000) {
            frameId = variablesReference - 3000;
            scopeType = "globals";
        }

        std::cout << "[VARIABLES] Scope: " << scopeType << ", Frame: " << frameId << std::endl;

        nlohmann::json body;
        nlohmann::json variables = nlohmann::json::array();

        if (scopeType == "locals") {
            // Get locals using PDB 'locals' command
            if (!g_pdbController->isAtPrompt()) {
                res.success = false;
                res.message = "PDB not at prompt";
                return true;
            }

            if (!g_pdbController->sendCommand("locals")) {
                res.success = false;
                res.message = "Failed to send 'locals' command to PDB";
                return true;
            }

            // Wait for PDB response
            int retries = 50;
            while (retries-- > 0 && !g_pdbController->isAtPrompt()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }

            std::string output = g_pdbController->getOutput();
            g_pdbController->clearOutput();

            std::vector<pdb::PdbVariable> pdbVars = g_pdbParser->parseVariableList(output);

            for (const auto& pdbVar : pdbVars) {
                nlohmann::json variable;
                variable["name"] = pdbVar.name;
                variable["value"] = pdbVar.value;
                if (!pdbVar.type.empty()) {
                    variable["type"] = pdbVar.type;
                }
                variable["variablesReference"] = 0;  // No children for now

                variables.push_back(variable);
            }

        } else if (scopeType == "arguments") {
            // Get arguments using PDB 'args' command
            if (!g_pdbController->isAtPrompt()) {
                res.success = false;
                res.message = "PDB not at prompt";
                return true;
            }

            if (!g_pdbController->sendCommand("args")) {
                res.success = false;
                res.message = "Failed to send 'args' command to PDB";
                return true;
            }

            // Wait for PDB response
            int retries = 50;
            while (retries-- > 0 && !g_pdbController->isAtPrompt()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }

            std::string output = g_pdbController->getOutput();
            g_pdbController->clearOutput();

            std::vector<pdb::PdbVariable> pdbVars = g_pdbParser->parseVariableList(output);

            for (const auto& pdbVar : pdbVars) {
                nlohmann::json variable;
                variable["name"] = pdbVar.name;
                variable["value"] = pdbVar.value;
                if (!pdbVar.type.empty()) {
                    variable["type"] = pdbVar.type;
                }
                variable["variablesReference"] = 0;

                variables.push_back(variable);
            }

        } else if (scopeType == "globals") {
            // Globals - return empty for now (too many)
            std::cout << "[VARIABLES] Globals not implemented (too many variables)" << std::endl;
        }

        body["variables"] = variables;
        res.body = body;
        res.success = true;

        std::cout << "[VARIABLES] Returning " << variables.size() << " variables" << std::endl;
        return true;
    });

    // Continue handler
    protocol->registerHandler("continue", [handler](const Request& req, Response& res) {
        std::cout << "[CONTROL] Handling 'continue' request" << std::endl;

        if (!g_pdbController || !g_pdbController->isRunning()) {
            res.success = false;
            res.message = "PDB not running";
            sendOutputEvent("Error: Cannot continue - debugger not running\n", "stderr");
            return true;
        }

        if (!g_pdbController->isAtPrompt()) {
            res.success = false;
            res.message = "PDB not at prompt (program running)";
            sendOutputEvent("Error: Cannot continue - program is already running\n", "stderr");
            return true;
        }

        // Send continue command to PDB
        if (!g_pdbController->sendCommand("continue")) {
            res.success = false;
            res.message = "Failed to send continue command to PDB";
            sendOutputEvent("Error: Failed to continue program\n", "stderr");
            return true;
        }

        std::cout << "[CONTROL] Program continuing" << std::endl;
        handler->setState(SessionState::Running);

        nlohmann::json body;
        body["allThreadsContinued"] = true;
        res.body = body;
        res.success = true;

        // Note: In a full implementation, we'd asynchronously monitor PDB
        // and send a stopped event when it hits a breakpoint or completes.
        // For Phase 5, the client will send another request when ready.

        return true;
    });

    // Next (step over) handler
    protocol->registerHandler("next", [handler](const Request& req, Response& res) {
        std::cout << "[CONTROL] Handling 'next' (step over) request" << std::endl;

        if (!g_pdbController || !g_pdbController->isRunning()) {
            res.success = false;
            res.message = "PDB not running";
            sendOutputEvent("Error: Cannot step - debugger not running\n", "stderr");
            return true;
        }

        if (!g_pdbController->isAtPrompt()) {
            res.success = false;
            res.message = "PDB not at prompt (program running)";
            return true;
        }

        // Send next command to PDB
        if (!g_pdbController->sendCommand("next")) {
            res.success = false;
            res.message = "Failed to send next command to PDB";
            sendOutputEvent("Error: Failed to step over\n", "stderr");
            return true;
        }

        std::cout << "[CONTROL] Stepping over" << std::endl;

        // Wait for PDB to complete the step and return to prompt
        int retries = 100;  // 10 seconds
        while (retries-- > 0 && !g_pdbController->isAtPrompt()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        if (g_pdbController->isAtPrompt()) {
            std::cout << "[CONTROL] Step completed" << std::endl;
            handler->setState(SessionState::Stopped);
            sendStoppedEvent("step", "Step completed");
        } else {
            std::cerr << "[CONTROL] WARNING: Step did not complete" << std::endl;
            sendOutputEvent("Warning: Step operation timed out\n", "stderr");
        }

        res.success = true;
        return true;
    });

    // StepIn handler
    protocol->registerHandler("stepIn", [handler](const Request& req, Response& res) {
        std::cout << "[CONTROL] Handling 'stepIn' request" << std::endl;

        if (!g_pdbController || !g_pdbController->isRunning()) {
            res.success = false;
            res.message = "PDB not running";
            return true;
        }

        if (!g_pdbController->isAtPrompt()) {
            res.success = false;
            res.message = "PDB not at prompt (program running)";
            return true;
        }

        // Send step command to PDB
        if (!g_pdbController->sendCommand("step")) {
            res.success = false;
            res.message = "Failed to send step command to PDB";
            return true;
        }

        std::cout << "[CONTROL] Stepping into" << std::endl;

        // Wait for PDB to complete the step and return to prompt
        int retries = 100;  // 10 seconds
        while (retries-- > 0 && !g_pdbController->isAtPrompt()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        if (g_pdbController->isAtPrompt()) {
            std::cout << "[CONTROL] Step completed" << std::endl;
            handler->setState(SessionState::Stopped);
            sendStoppedEvent("step", "Step completed");
        } else {
            std::cerr << "[CONTROL] WARNING: Step did not complete" << std::endl;
        }

        res.success = true;
        return true;
    });

    // StepOut handler
    protocol->registerHandler("stepOut", [handler](const Request& req, Response& res) {
        std::cout << "[CONTROL] Handling 'stepOut' request" << std::endl;

        if (!g_pdbController || !g_pdbController->isRunning()) {
            res.success = false;
            res.message = "PDB not running";
            return true;
        }

        if (!g_pdbController->isAtPrompt()) {
            res.success = false;
            res.message = "PDB not at prompt (program running)";
            return true;
        }

        // Send return command to PDB
        if (!g_pdbController->sendCommand("return")) {
            res.success = false;
            res.message = "Failed to send return command to PDB";
            return true;
        }

        std::cout << "[CONTROL] Stepping out" << std::endl;

        // Wait for PDB to complete the step and return to prompt
        int retries = 100;  // 10 seconds
        while (retries-- > 0 && !g_pdbController->isAtPrompt()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        if (g_pdbController->isAtPrompt()) {
            std::cout << "[CONTROL] Step completed" << std::endl;
            handler->setState(SessionState::Stopped);
            sendStoppedEvent("step", "Step completed");
        } else {
            std::cerr << "[CONTROL] WARNING: Step did not complete" << std::endl;
        }

        res.success = true;
        return true;
    });

    // Pause handler
    protocol->registerHandler("pause", [handler](const Request& req, Response& res) {
        std::cout << "[CONTROL] Handling 'pause' request" << std::endl;

        if (!g_pdbController || !g_pdbController->isRunning()) {
            res.success = false;
            res.message = "PDB not running";
            return true;
        }

        if (g_pdbController->isAtPrompt()) {
            res.success = false;
            res.message = "Program already stopped";
            return true;
        }

        // Send SIGINT to PDB to interrupt it
        int pid = g_pdbController->getPid();
        if (pid < 0) {
            res.success = false;
            res.message = "Invalid PDB process ID";
            return true;
        }

#ifdef _WIN32
        // Windows: GenerateConsoleCtrlEvent
        // TODO: Windows implementation
        res.success = false;
        res.message = "Pause not yet implemented on Windows";
        return true;
#else
        // Unix: Send SIGINT
        if (kill(pid, SIGINT) < 0) {
            res.success = false;
            res.message = "Failed to send interrupt signal";
            return true;
        }
#endif

        std::cout << "[CONTROL] Sent interrupt signal to PDB (PID: " << pid << ")" << std::endl;

        // Wait for PDB to return to prompt
        int retries = 50;  // 5 seconds
        while (retries-- > 0 && !g_pdbController->isAtPrompt()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        if (g_pdbController->isAtPrompt()) {
            std::cout << "[CONTROL] Program paused" << std::endl;
        } else {
            std::cerr << "[CONTROL] WARNING: PDB did not return to prompt after interrupt" << std::endl;
        }

        res.success = true;
        return true;
    });

    // Evaluate handler
    protocol->registerHandler("evaluate", [](const Request& req, Response& res) {
        std::cout << "[EVALUATE] Handling 'evaluate' request" << std::endl;

        if (!g_pdbController || !g_pdbController->isRunning()) {
            nlohmann::json body;
            body["result"] = "<PDB not running>";
            body["variablesReference"] = 0;
            res.body = body;
            res.success = false;
            res.message = "PDB not running";
            return true;
        }

        if (!req.arguments.contains("expression")) {
            res.success = false;
            res.message = "Missing 'expression' argument";
            return true;
        }

        std::string expression = req.arguments["expression"];
        std::cout << "[EVALUATE] Expression: " << expression << std::endl;

        // Determine context (frame, watch context ID, etc.)
        std::string context = "watch";
        if (req.arguments.contains("context")) {
            context = req.arguments["context"];
        }

        // Send expression to PDB using 'p' command
        if (!g_pdbController->isAtPrompt()) {
            nlohmann::json body;
            body["result"] = "<Program is running>";
            body["variablesReference"] = 0;
            res.body = body;
            res.success = false;
            res.message = "Program is running (not at prompt)";
            return true;
        }

        if (!g_pdbParser) {
            g_pdbParser = std::make_shared<pdb::PdbParser>();
        }

        // Send the expression to PDB
        std::string cmd = "p " + expression;
        if (!g_pdbController->sendCommand(cmd)) {
            nlohmann::json body;
            body["result"] = "<Failed to send command to PDB>";
            body["variablesReference"] = 0;
            res.body = body;
            res.success = false;
            res.message = "Failed to send evaluate command to PDB";
            return true;
        }

        // Wait for PDB response
        int retries = 50;
        while (retries-- > 0 && !g_pdbController->isAtPrompt()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        // Get output and parse
        std::string output = g_pdbController->getOutput();
        g_pdbController->clearOutput();

        pdb::PdbVariable var = g_pdbParser->parseVariable(output);

        nlohmann::json body;
        body["result"] = var.value;
        body["variablesReference"] = 0;  // TODO: Support for complex types with children

        // Try to infer type from value
        if (!var.type.empty()) {
            body["type"] = var.type;
        } else {
            // Basic type inference
            if (var.value == "True" || var.value == "False") {
                body["type"] = "bool";
            } else if (var.value.find("\"") != std::string::npos ||
                       var.value.find("'") != std::string::npos) {
                body["type"] = "str";
            } else {
                body["type"] = "unknown";
            }
        }

        res.body = body;
        res.success = true;

        std::cout << "[EVALUATE] Result: " << var.value << " (type: " << body["type"].get<std::string>() << ")" << std::endl;
        return true;
    });
}

/**
 * @brief Main entry point for the Python DAP Server
 *
 * Usage: python-dap-server [port]
 *
 * If port is specified, the server will listen on that port.
 * If port is 0 or not specified, an available port will be auto-assigned.
 *
 * The server will print its listening port to stdout for the VSCode extension to read.
 *
 * @param argc Argument count
 * @param argv Argument values
 * @return int Exit code
 */
int main(int argc, char* argv[]) {
    // Parse command line arguments
    int port = 0;  // Auto-assign port
    if (argc > 1) {
        try {
            port = std::stoi(argv[1]);
        } catch (...) {
            std::cerr << "Invalid port number: " << argv[1] << std::endl;
            return 1;
        }
    }

    // Setup signal handlers
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    // Initialize logger
    Logger& logger = Logger::getInstance();
    std::string logFile = "logs/dap_server.log";
    if (!logger.init(logFile)) {
        std::cerr << "Warning: Failed to initialize logger, continuing without logging" << std::endl;
    }
    g_logger = &logger;

    LOG("DAP Server starting...");

    // Create protocol and message handler
    auto protocol = std::make_shared<Protocol>();
    auto handler = std::make_shared<MessageHandler>();

    // Store globals for event sending
    g_protocol = protocol;

    // Create TCP server
    auto server = std::make_shared<communication::TcpServer>(port);
    g_server = server;

    LOG("TCP server created");

    // Register all DAP handlers (now that server exists)
    registerHandlers(protocol, handler, server);

    // Set up message callback
    server->setMessageCallback([protocol, server](const std::string& message) {
        // Log the received message
        LOG_RECEIVED(message, "request");

        // Parse the request
        Request request = protocol->parseRequest(message);

        if (!request.command.empty()) {
            std::cout << "\n[RECV] " << request.command << " (seq=" << request.seq << ")" << std::endl;

            // Handle the request
            Response response = protocol->handleRequest(request);

            // Send response
            std::string responseStr = protocol->serializeResponse(response);
            if (!responseStr.empty()) {
                server->sendMessage(responseStr);
                // Log the sent response
                LOG_SENT(responseStr, "response");
                std::cout << "[SEND] " << response.command << " (seq=" << response.seq
                         << ", success=" << (response.success ? "true" : "false") << ")" << std::endl;
            }
        }
    });

    // Set up error callback
    server->setErrorCallback([](const std::string& error) {
        std::cerr << "[ERROR] " << error << std::endl;
    });

    // Start the server
    if (!server->start()) {
        std::cerr << "[ERROR] Failed to start server" << std::endl;
        return 1;
    }

    // Print the port number so VSCode extension can read it
    std::cout << "[SERVER] Python DAP Server listening on port " << server->getPort() << std::endl;
    std::cout << "[SERVER] Waiting for VSCode connection..." << std::endl;

    // Wait for client connection
    while (g_running.load() && !server->isConnected()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    if (server->isConnected()) {
        std::cout << "[SERVER] Client connected!" << std::endl;
    }

    // Keep running until signal received
    while (g_running.load() && server->isRunning()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    // Stop the server
    server->stop();
    std::cout << "[SERVER] Server stopped." << std::endl;

    // Close logger
    if (g_logger) {
        g_logger->close();
    }

    return 0;
}
