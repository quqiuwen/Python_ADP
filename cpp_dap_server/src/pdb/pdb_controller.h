#pragma once

#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <functional>

namespace dap {
namespace pdb {

/**
 * @brief PDB process exit status
 */
struct ProcessExitStatus {
    int exitCode;
    bool signaled;
    int signal;  // Signal number if signaled
};

/**
 * @brief PDB Process Controller
 *
 * Manages the Python PDB subprocess, handles process creation,
 * communication via stdin/stdout, and process lifecycle.
 *
 * Cross-platform implementation supporting:
 * - Unix (fork/exec with pipes)
 * - Windows (CreateProcess with pipes)
 */
class PdbController {
public:
    /**
     * @brief Output callback type
     *
     * Called when output is received from PDB (both stdout and stderr)
     */
    using OutputCallback = std::function<void(const std::string&)>;

    /**
     * @brief Exit callback type
     *
     * Called when PDB process exits
     */
    using ExitCallback = std::function<void(const ProcessExitStatus&)>;

    PdbController();
    ~PdbController();

    // Non-copyable, non-movable
    PdbController(const PdbController&) = delete;
    PdbController& operator=(const PdbController&) = delete;
    PdbController(PdbController&&) = delete;
    PdbController& operator=(PdbController&&) = delete;

    /**
     * @brief Start Python with PDB for the given script
     *
     * @param pythonPath Path to Python executable
     * @param scriptPath Path to the Python script to debug
     * @param args Command line arguments to pass to the script
     * @param workingDirectory Working directory for the process
     * @return true Process started successfully
     * @return false Failed to start process
     */
    bool start(
        const std::string& pythonPath,
        const std::string& scriptPath,
        const std::vector<std::string>& args = {},
        const std::string& workingDirectory = ""
    );

    /**
     * @brief Stop the PDB process
     *
     * Sends SIGTERM (Unix) or TerminateProcess (Windows)
     * and waits for process to exit.
     */
    void stop();

    /**
     * @brief Send a command to PDB
     *
     * Commands are queued and sent sequentially.
     *
     * @param command Command to send (e.g., "continue", "next")
     * @return true Command queued successfully
     * @return false Failed to queue command
     */
    bool sendCommand(const std::string& command);

    /**
     * @brief Check if PDB is running
     *
     * @return true PDB process is running
     * @return false PDB process is not running
     */
    bool isRunning() const { return running_; }

    /**
     * @brief Check if PDB is waiting for input (at prompt)
     *
     * @return true PDB is at prompt, ready for command
     * @return false PDB is executing
     */
    bool isAtPrompt() const { return atPrompt_; }

    /**
     * @brief Get the process ID
     *
     * @return int Process ID, or -1 if not running
     */
    int getPid() const { return pid_; }

    /**
     * @brief Set the output callback
     *
     * @param callback Function to call when output is received
     */
    void setOutputCallback(OutputCallback callback) {
        outputCallback_ = std::move(callback);
    }

    /**
     * @brief Set the exit callback
     *
     * @param callback Function to call when process exits
     */
    void setExitCallback(ExitCallback callback) {
        exitCallback_ = std::move(callback);
    }

    /**
     * @brief Get accumulated output since last check
     *
     * @return std::string Accumulated output
     */
    std::string getOutput();

    /**
     * @brief Clear the output buffer
     */
    void clearOutput();

private:
    // Process management
    std::atomic<bool> running_;
    std::atomic<bool> atPrompt_;
    int pid_;  // Process ID

    // Pipe file descriptors
    int stdinFd_;   // Write to PDB's stdin
    int stdoutFd_;  // Read from PDB's stdout
    int stderrFd_;  // Read from PDB's stderr

    // Output reading thread
    std::thread outputThread_;
    std::atomic<bool> stopOutputThread_;

    // Process monitoring thread
    std::thread monitorThread_;
    std::atomic<bool> stopMonitorThread_;

    // Output buffer
    std::string outputBuffer_;
    std::mutex outputMutex_;

    // Callbacks
    OutputCallback outputCallback_;
    ExitCallback exitCallback_;

    // Platform-specific implementation
    bool startProcessUnix(
        const std::string& pythonPath,
        const std::string& scriptPath,
        const std::vector<std::string>& args,
        const std::string& workingDirectory
    );

    bool startProcessWindows(
        const std::string& pythonPath,
        const std::string& scriptPath,
        const std::vector<std::string>& args,
        const std::string& workingDirectory
    );

    /**
     * @brief Output reading thread function
     *
     * Continuously reads from stdout and stderr and accumulates output.
     */
    void readOutput();

    /**
     * @brief Process monitoring thread function
     *
     * Monitors the PDB process for exit and calls the exit callback.
     */
    void monitorProcess();

    /**
     * @brief Check if PDB is at prompt based on accumulated output
     */
    void checkPromptState();

    /**
     * @brief Close all pipe file descriptors
     */
    void closePipes();
};

} // namespace pdb
} // namespace dap
