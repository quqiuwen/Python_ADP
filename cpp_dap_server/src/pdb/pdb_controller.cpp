#include "pdb/pdb_controller.h"
#include <iostream>
#include <sstream>
#include <thread>
#include <chrono>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <signal.h>
#include <cstring>

#ifdef _WIN32
    #include <windows.h>
#else
    #include <sys/wait.h>
    #include <unistd.h>
#endif

namespace dap {
namespace pdb {

PdbController::PdbController()
    : running_(false)
    , atPrompt_(false)
    , pid_(-1)
    , stdinFd_(-1)
    , stdoutFd_(-1)
    , stderrFd_(-1)
    , stopOutputThread_(false)
    , stopMonitorThread_(false)
{
}

PdbController::~PdbController() {
    stop();
}

bool PdbController::start(
    const std::string& pythonPath,
    const std::string& scriptPath,
    const std::vector<std::string>& args,
    const std::string& workingDirectory)
{
    if (running_) {
        std::cerr << "[PDB] Process already running" << std::endl;
        return false;
    }

    std::cout << "[PDB] Starting process: " << pythonPath << " -m pdb " << scriptPath << std::endl;

#ifdef _WIN32
    bool success = startProcessWindows(pythonPath, scriptPath, args, workingDirectory);
#else
    bool success = startProcessUnix(pythonPath, scriptPath, args, workingDirectory);
#endif

    if (!success) {
        std::cerr << "[PDB] Failed to start process" << std::endl;
        return false;
    }

    running_ = true;

    // Start output reading thread
    stopOutputThread_ = false;
    outputThread_ = std::thread(&PdbController::readOutput, this);

    // Start process monitoring thread
    stopMonitorThread_ = false;
    monitorThread_ = std::thread(&PdbController::monitorProcess, this);

    std::cout << "[PDB] Process started with PID: " << pid_ << std::endl;
    return true;
}

void PdbController::stop() {
    if (!running_) {
        return;
    }

    std::cout << "[PDB] Stopping process (PID: " << pid_ << ")" << std::endl;

    // Stop output thread
    stopOutputThread_ = true;
    stopMonitorThread_ = true;

#ifdef _WIN32
    // Windows: TerminateProcess
    if (pid_ != -1) {
        // TODO: Windows implementation
    }
#else
    // Unix: Send SIGTERM first, then SIGKILL if needed
    if (pid_ != -1) {
        kill(pid_, SIGTERM);

        // Wait up to 5 seconds for graceful shutdown
        int timeout = 50; // 5 seconds (50 * 100ms)
        while (timeout-- > 0 && running_) {
            usleep(100000); // 100ms
            int status;
            if (waitpid(pid_, &status, WNOHANG) == pid_) {
                // Process has exited
                break;
            }
        }

        // Force kill if still running
        if (running_) {
            std::cout << "[PDB] Force killing process" << std::endl;
            kill(pid_, SIGKILL);
        }
    }
#endif

    // Wait for output thread
    if (outputThread_.joinable()) {
        outputThread_.join();
    }

    // Wait for monitor thread
    if (monitorThread_.joinable()) {
        monitorThread_.join();
    }

    closePipes();

    running_ = false;
    atPrompt_ = false;
    pid_ = -1;

    std::cout << "[PDB] Process stopped" << std::endl;
}

bool PdbController::sendCommand(const std::string& command) {
    if (!running_ || stdinFd_ < 0) {
        std::cerr << "[PDB] Cannot send command: not running" << std::endl;
        return false;
    }

    if (!atPrompt_) {
        std::cerr << "[PDB] Cannot send command: not at prompt" << std::endl;
        return false;
    }

    std::string cmd = command + "\n";
    ssize_t written = write(stdinFd_, cmd.c_str(), cmd.length());

    if (written < 0) {
        std::cerr << "[PDB] Failed to write command: " << strerror(errno) << std::endl;
        return false;
    }

    std::cout << "[PDB] Sent command: " << command << std::endl;
    atPrompt_ = false;  // No longer at prompt after sending command

    return true;
}

std::string PdbController::getOutput() {
    std::lock_guard<std::mutex> lock(outputMutex_);
    return outputBuffer_;
}

void PdbController::clearOutput() {
    std::lock_guard<std::mutex> lock(outputMutex_);
    outputBuffer_.clear();
}

void PdbController::closePipes() {
    if (stdinFd_ >= 0) {
        close(stdinFd_);
        stdinFd_ = -1;
    }
    if (stdoutFd_ >= 0) {
        close(stdoutFd_);
        stdoutFd_ = -1;
    }
    if (stderrFd_ >= 0) {
        close(stderrFd_);
        stderrFd_ = -1;
    }
}

void PdbController::readOutput() {
    char buffer[4096];
    fd_set readfds;

    std::cout << "[PDB] Output reader thread started" << std::endl;

    while (!stopOutputThread_ && running_) {
        FD_ZERO(&readfds);
        int maxFd = 0;

        if (stdoutFd_ >= 0) {
            FD_SET(stdoutFd_, &readfds);
            maxFd = std::max(maxFd, stdoutFd_);
        }

        if (stderrFd_ >= 0) {
            FD_SET(stderrFd_, &readfds);
            maxFd = std::max(maxFd, stderrFd_);
        }

        if (maxFd == 0) {
            // No valid file descriptors
            break;
        }

        // Wait for data with 100ms timeout
        struct timeval timeout;
        timeout.tv_sec = 0;
        timeout.tv_usec = 100000; // 100ms

        int ret = select(maxFd + 1, &readfds, nullptr, nullptr, &timeout);

        if (ret < 0) {
            if (errno == EINTR) {
                continue; // Interrupted by signal
            }
            std::cerr << "[PDB] select() error: " << strerror(errno) << std::endl;
            break;
        }

        if (ret == 0) {
            continue; // Timeout
        }

        // Read stdout
        if (stdoutFd_ >= 0 && FD_ISSET(stdoutFd_, &readfds)) {
            ssize_t n = read(stdoutFd_, buffer, sizeof(buffer) - 1);
            if (n > 0) {
                buffer[n] = '\0';
                {
                    std::lock_guard<std::mutex> lock(outputMutex_);
                    outputBuffer_.append(buffer, n);
                }

                // Call output callback if set
                if (outputCallback_) {
                    outputCallback_(std::string(buffer, n));
                }

                // Check if we're at prompt
                checkPromptState();
            } else if (n == 0) {
                // EOF - process closed stdout
                std::cout << "[PDB] EOF on stdout" << std::endl;
                break;
            } else if (n < 0 && errno != EAGAIN) {
                std::cerr << "[PDB] read() error on stdout: " << strerror(errno) << std::endl;
                break;
            }
        }

        // Read stderr
        if (stderrFd_ >= 0 && FD_ISSET(stderrFd_, &readfds)) {
            ssize_t n = read(stderrFd_, buffer, sizeof(buffer) - 1);
            if (n > 0) {
                buffer[n] = '\0';
                std::cerr << "[PDB stderr] " << buffer;
                {
                    std::lock_guard<std::mutex> lock(outputMutex_);
                    outputBuffer_.append(buffer, n);
                }

                // Call output callback if set
                if (outputCallback_) {
                    outputCallback_(std::string(buffer, n));
                }
            } else if (n == 0) {
                // EOF
                break;
            } else if (n < 0 && errno != EAGAIN) {
                std::cerr << "[PDB] read() error on stderr: " << strerror(errno) << std::endl;
                break;
            }
        }
    }

    std::cout << "[PDB] Output reader thread stopped" << std::endl;
}

void PdbController::monitorProcess() {
    std::cout << "[PDB] Process monitor thread started" << std::endl;

    while (!stopMonitorThread_ && running_) {
        if (pid_ < 0) {
            break;
        }

        // Check if process has exited
        int status;
        pid_t result = waitpid(pid_, &status, WNOHANG);

        if (result < 0) {
            // Error calling waitpid
            if (errno != ECHILD) {
                std::cerr << "[PDB] waitpid error: " << strerror(errno) << std::endl;
            }
            break;
        } else if (result == pid_) {
            // Process has exited
            std::cout << "[PDB] Process exited (PID: " << pid_ << ")" << std::endl;

            ProcessExitStatus exitStatus;
            if (WIFEXITED(status)) {
                exitStatus.exitCode = WEXITSTATUS(status);
                exitStatus.signaled = false;
                exitStatus.signal = 0;
                std::cout << "[PDB] Process exited normally with code: " << exitStatus.exitCode << std::endl;
            } else if (WIFSIGNALED(status)) {
                exitStatus.exitCode = 128 + WTERMSIG(status);
                exitStatus.signaled = true;
                exitStatus.signal = WTERMSIG(status);
                std::cout << "[PDB] Process terminated by signal: " << exitStatus.signal << std::endl;
            } else {
                exitStatus.exitCode = -1;
                exitStatus.signaled = false;
                exitStatus.signal = 0;
            }

            // Mark as not running
            running_ = false;
            atPrompt_ = false;

            // Call exit callback if set
            if (exitCallback_) {
                exitCallback_(exitStatus);
            }

            break;
        }

        // Sleep for 100ms before checking again
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    std::cout << "[PDB] Process monitor thread stopped" << std::endl;
}

void PdbController::checkPromptState() {
    std::lock_guard<std::mutex> lock(outputMutex_);

    // Check if output ends with PDB prompt
    // The prompt is "(Pdb)" or "> /path/to/file.py(X)<module>>()" etc.
    bool wasAtPrompt = atPrompt_;

    // Simple check: output ends with "(Pdb)"
    if (outputBuffer_.size() >= 6) {
        size_t len = outputBuffer_.size();
        const char* end = outputBuffer_.data() + len - 6;
        if (strncmp(end, "(Pdb)", 5) == 0 &&
            (end[5] == '\n' || end[5] == ' ' || end[5] == '\0')) {
            atPrompt_ = true;
        }
    }

    if (atPrompt_ && !wasAtPrompt) {
        std::cout << "[PDB] Now at prompt" << std::endl;
    }
}

bool PdbController::startProcessUnix(
    const std::string& pythonPath,
    const std::string& scriptPath,
    const std::vector<std::string>& args,
    const std::string& workingDirectory)
{
    int stdinPipe[2];
    int stdoutPipe[2];
    int stderrPipe[2];

    // Create pipes
    if (pipe(stdinPipe) < 0 || pipe(stdoutPipe) < 0 || pipe(stderrPipe) < 0) {
        std::cerr << "[PDB] Failed to create pipes: " << strerror(errno) << std::endl;
        return false;
    }

    pid_t childPid = fork();

    if (childPid < 0) {
        std::cerr << "[PDB] Failed to fork: " << strerror(errno) << std::endl;
        close(stdinPipe[0]);
        close(stdinPipe[1]);
        close(stdoutPipe[0]);
        close(stdoutPipe[1]);
        close(stderrPipe[0]);
        close(stderrPipe[1]);
        return false;
    }

    if (childPid == 0) {
        // Child process

        // Set working directory if specified
        if (!workingDirectory.empty()) {
            if (chdir(workingDirectory.c_str()) < 0) {
                std::cerr << "[PDB] Failed to chdir to " << workingDirectory << ": " << strerror(errno) << std::endl;
                _exit(1);
            }
        }

        // Close unused pipe ends
        close(stdinPipe[1]);   // Close write end of stdin
        close(stdoutPipe[0]);  // Close read end of stdout
        close(stderrPipe[0]);  // Close read end of stderr

        // Duplicate pipe ends to stdin/stdout/stderr
        if (dup2(stdinPipe[0], STDIN_FILENO) < 0 ||
            dup2(stdoutPipe[1], STDOUT_FILENO) < 0 ||
            dup2(stderrPipe[1], STDERR_FILENO) < 0) {
            _exit(1);
        }

        // Close original pipe ends
        close(stdinPipe[0]);
        close(stdoutPipe[1]);
        close(stderrPipe[1]);

        // Build argv array
        std::vector<char*> argv;
        argv.push_back(const_cast<char*>(pythonPath.c_str()));
        argv.push_back(const_cast<char*>("-m"));
        argv.push_back(const_cast<char*>("pdb"));
        argv.push_back(const_cast<char*>(scriptPath.c_str()));

        // Add additional arguments
        for (const auto& arg : args) {
            argv.push_back(const_cast<char*>(arg.c_str()));
        }

        argv.push_back(nullptr);

        // Execute Python
        execvp(pythonPath.c_str(), argv.data());

        // If execvp returns, it failed
        std::cerr << "[PDB] Failed to exec " << pythonPath << ": " << strerror(errno) << std::endl;
        _exit(1);
    }

    // Parent process
    pid_ = childPid;

    // Close unused pipe ends
    close(stdinPipe[0]);   // Close read end of stdin
    close(stdoutPipe[1]);  // Close write end of stdout
    close(stderrPipe[1]);  // Close write end of stderr

    // Set non-blocking mode for pipes
    fcntl(stdoutPipe[0], F_SETFL, O_NONBLOCK);
    fcntl(stderrPipe[0], F_SETFL, O_NONBLOCK);

    stdinFd_ = stdinPipe[1];
    stdoutFd_ = stdoutPipe[0];
    stderrFd_ = stderrPipe[0];

    return true;
}

bool PdbController::startProcessWindows(
    const std::string& pythonPath,
    const std::string& scriptPath,
    const std::vector<std::string>& args,
    const std::string& workingDirectory)
{
#ifdef _WIN32
    // TODO: Implement Windows version using CreateProcess
    std::cerr << "[PDB] Windows implementation not yet available" << std::endl;
    return false;
#else
    // Should not be called on non-Windows platforms
    std::cerr << "[PDB] startProcessWindows called on non-Windows platform" << std::endl;
    return false;
#endif
}

} // namespace pdb
} // namespace dap
