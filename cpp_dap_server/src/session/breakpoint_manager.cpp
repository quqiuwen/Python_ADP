#include "session/breakpoint_manager.h"
#include <iostream>
#include <algorithm>

#ifdef _WIN32
    #include <windows.h>
    #include <Shlwapi.h>
    #pragma comment(lib, "shlwapi.lib")
#else
    #include <unistd.h>
    #include <limits.h>
#endif

namespace dap {
namespace session {

BreakpointManager::BreakpointManager()
    : nextId_(1)
{
}

std::string BreakpointManager::normalizePath(const std::string& path) const {
    if (path.empty()) {
        return path;
    }

    // TODO: More sophisticated path normalization
    // For now, just handle basic cases

    std::string normalized = path;

    // Convert backslashes to forward slashes
    std::replace(normalized.begin(), normalized.end(), '\\', '/');

    // Remove redundant './' or '.'
    size_t pos;
    while ((pos = normalized.find("/./")) != std::string::npos) {
        normalized.replace(pos, 3, "/");
    }

    // Remove leading './'
    if (normalized.size() >= 2 && normalized[0] == '.' && normalized[1] == '/') {
        normalized = normalized.substr(2);
    }

    // Get absolute path if relative
#ifdef _WIN32
    char absPath[MAX_PATH];
    if (GetFullPathNameA(path.c_str(), MAX_PATH, absPath, nullptr) != 0) {
        normalized = absPath;
        std::replace(normalized.begin(), normalized.end(), '\\', '/');
    }
#else
    char absPath[PATH_MAX];
    if (realpath(path.c_str(), absPath) != nullptr) {
        normalized = absPath;
    }
#endif

    return normalized;
}

int BreakpointManager::generateId() {
    return nextId_++;
}

std::string BreakpointManager::stateToString(BreakpointState state) {
    switch (state) {
        case BreakpointState::Pending: return "Pending";
        case BreakpointState::Setting: return "Setting";
        case BreakpointState::Confirmed: return "Confirmed";
        case BreakpointState::Failed: return "Failed";
        case BreakpointState::Removed: return "Removed";
        default: return "Unknown";
    }
}

std::vector<BreakpointInfo> BreakpointManager::setBreakpoints(
    const std::string& sourcePath,
    const std::vector<int>& lines)
{
    std::lock_guard<std::mutex> lock(mutex_);

    std::string normalizedPath = normalizePath(sourcePath);
    std::vector<BreakpointInfo> results;

    std::cout << "[BREAKPOINTS] Setting " << lines.size() << " breakpoints in " << normalizedPath << std::endl;

    // Clear existing breakpoints for this file
    clearBreakpoints(normalizedPath);

    // Set new breakpoints
    for (int line : lines) {
        BreakpointInfo info;
        info.id = generateId();
        info.sourcePath = normalizedPath;
        info.line = line;
        info.state = BreakpointState::Pending;

        // Send break command to PDB
        if (setBreakpointCallback_) {
            int pdbNumber = -1;
            bool success = setBreakpointCallback_(normalizedPath, line, pdbNumber);

            if (success && pdbNumber >= 0) {
                info.pdbNumber = pdbNumber;
                info.state = BreakpointState::Confirmed;

                // Update PDB to DAP mapping
                pdbToDapMap_[pdbNumber] = info.id;

                std::cout << "[BREAKPOINTS] Set breakpoint " << info.id
                         << " -> PDB breakpoint " << pdbNumber
                         << " at " << normalizedPath << ":" << line << std::endl;
            } else {
                info.state = BreakpointState::Failed;
                info.errorMessage = "Failed to set breakpoint in PDB";

                std::cerr << "[BREAKPOINTS] Failed to set breakpoint at "
                         << normalizedPath << ":" << line << std::endl;
            }
        } else {
            // No callback set - mark as pending
            std::cout << "[BREAKPOINTS] No callback set, breakpoint " << info.id << " pending" << std::endl;
        }

        breakpoints_[info.id] = info;
        results.push_back(info);
    }

    return results;
}

void BreakpointManager::updateBreakpointState(
    int dapId,
    int pdbNumber,
    bool success,
    const std::string& errorMessage)
{
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = breakpoints_.find(dapId);
    if (it == breakpoints_.end()) {
        std::cerr << "[BREAKPOINTS] Unknown DAP ID: " << dapId << std::endl;
        return;
    }

    BreakpointInfo& info = it->second;

    if (success && pdbNumber >= 0) {
        info.pdbNumber = pdbNumber;
        info.state = BreakpointState::Confirmed;
        pdbToDapMap_[pdbNumber] = dapId;

        std::cout << "[BREAKPOINTS] Breakpoint " << dapId
                 << " confirmed -> PDB breakpoint " << pdbNumber << std::endl;
    } else {
        info.state = BreakpointState::Failed;
        info.errorMessage = errorMessage;

        std::cerr << "[BREAKPOINTS] Breakpoint " << dapId << " failed: " << errorMessage << std::endl;
    }
}

void BreakpointManager::clearBreakpoints(const std::string& sourcePath) {
    std::string normalizedPath = normalizePath(sourcePath);

    // Find and remove all breakpoints for this file
    std::vector<int> toRemove;
    for (const auto& pair : breakpoints_) {
        if (pair.second.sourcePath == normalizedPath &&
            pair.second.state != BreakpointState::Removed) {
            toRemove.push_back(pair.first);

            // Remove from PDB mapping
            if (pair.second.pdbNumber >= 0) {
                pdbToDapMap_.erase(pair.second.pdbNumber);
            }
        }
    }

    // Mark as removed
    for (int id : toRemove) {
        breakpoints_[id].state = BreakpointState::Removed;
        std::cout << "[BREAKPOINTS] Removed breakpoint " << id << std::endl;
    }
}

void BreakpointManager::clearAll() {
    std::lock_guard<std::mutex> lock(mutex_);

    for (auto& pair : breakpoints_) {
        pair.second.state = BreakpointState::Removed;
    }

    pdbToDapMap_.clear();

    std::cout << "[BREAKPOINTS] Cleared all breakpoints" << std::endl;
}

const BreakpointInfo* BreakpointManager::getBreakpoint(int dapId) const {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = breakpoints_.find(dapId);
    if (it != breakpoints_.end()) {
        return &it->second;
    }
    return nullptr;
}

std::vector<int> BreakpointManager::getBreakpointsForFile(const std::string& sourcePath) const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::string normalizedPath = normalizePath(sourcePath);
    std::vector<int> result;

    for (const auto& pair : breakpoints_) {
        if (pair.second.sourcePath == normalizedPath &&
            pair.second.state != BreakpointState::Removed) {
            result.push_back(pair.first);
        }
    }

    return result;
}

std::vector<BreakpointInfo> BreakpointManager::getAllBreakpoints() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<BreakpointInfo> result;
    for (const auto& pair : breakpoints_) {
        if (pair.second.state != BreakpointState::Removed) {
            result.push_back(pair.second);
        }
    }

    return result;
}

bool BreakpointManager::hasBreakpoint(const std::string& sourcePath, int line) const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::string normalizedPath = normalizePath(sourcePath);

    for (const auto& pair : breakpoints_) {
        if (pair.second.sourcePath == normalizedPath &&
            pair.second.line == line &&
            pair.second.state != BreakpointState::Removed) {
            return true;
        }
    }

    return false;
}

int BreakpointManager::getPdbNumber(int dapId) const {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = breakpoints_.find(dapId);
    if (it != breakpoints_.end()) {
        return it->second.pdbNumber;
    }
    return -1;
}

int BreakpointManager::findDapIdByPdbNumber(int pdbNumber) const {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = pdbToDapMap_.find(pdbNumber);
    if (it != pdbToDapMap_.end()) {
        return it->second;
    }
    return -1;
}

} // namespace session
} // namespace dap
