#pragma once

#include <string>
#include <map>
#include <vector>
#include <functional>
#include <memory>
#include <mutex>

namespace dap {
namespace pdb {
    class PdbController;
    class PdbParser;
}

namespace session {

/**
 * @brief Breakpoint state
 */
enum class BreakpointState {
    Pending,        ///< Breakpoint requested, not yet sent to PDB
    Setting,        ///< Breakpoint command sent to PDB, waiting for confirmation
    Confirmed,      ///< PDB has confirmed the breakpoint
    Failed,         ///< Breakpoint could not be set
    Removed         ///< Breakpoint was removed
};

/**
 * @brief Breakpoint information
 */
struct BreakpointInfo {
    int id;                         ///< DAP breakpoint ID (our internal ID)
    int pdbNumber;                  ///< PDB's breakpoint number (-1 if not assigned)
    std::string sourcePath;         ///< Source file path
    int line;                       ///< Line number
    BreakpointState state;          ///< Current state
    std::string errorMessage;       ///< Error message if state is Failed

    BreakpointInfo()
        : id(-1)
        , pdbNumber(-1)
        , line(-1)
        , state(BreakpointState::Pending)
    {}
};

/**
 * @brief Breakpoint Manager
 *
 * Manages breakpoints, mapping between DAP breakpoint IDs
 * and PDB breakpoint numbers.
 *
 * Features:
 * - Breakpoint state tracking
 * - File path normalization
 * - DAP to PDB breakpoint mapping
 * - Verification status tracking
 */
class BreakpointManager {
public:
    /**
     * @brief Callback type for setting breakpoints in PDB
     */
    using SetBreakpointCallback = std::function<bool(const std::string&, int, int&)>;

    BreakpointManager();
    ~BreakpointManager() = default;

    // Non-copyable, non-movable
    BreakpointManager(const BreakpointManager&) = delete;
    BreakpointManager& operator=(const BreakpointManager&) = delete;
    BreakpointManager(BreakpointManager&&) = delete;
    BreakpointManager& operator=(BreakpointManager&&) = delete;

    /**
     * @brief Set the callback for setting breakpoints in PDB
     *
     * @param callback Function that sends break command to PDB and returns PDB breakpoint number
     */
    void setSetBreakpointCallback(SetBreakpointCallback callback) {
        setBreakpointCallback_ = std::move(callback);
    }

    /**
     * @brief Set breakpoints for a file (DAP setBreakpoints request)
     *
     * This replaces all existing breakpoints for the file with the new list.
     *
     * @param sourcePath Source file path
     * @param lines Line numbers to set breakpoints at
     * @return std::vector<BreakpointInfo> Breakpoint information for each line
     */
    std::vector<BreakpointInfo> setBreakpoints(
        const std::string& sourcePath,
        const std::vector<int>& lines
    );

    /**
     * @brief Update breakpoint state from PDB confirmation
     *
     * Called when PDB confirms or fails to set a breakpoint.
     *
     * @param dapId DAP breakpoint ID
     * @param pdbNumber PDB's breakpoint number (-1 if failed)
     * @param success Whether PDB successfully set the breakpoint
     * @param errorMessage Error message if failed
     */
    void updateBreakpointState(int dapId, int pdbNumber, bool success, const std::string& errorMessage = "");

    /**
     * @brief Remove all breakpoints for a file
     *
     * @param sourcePath Source file path
     */
    void clearBreakpoints(const std::string& sourcePath);

    /**
     * @brief Remove all breakpoints
     */
    void clearAll();

    /**
     * @brief Get breakpoint info by DAP ID
     *
     * @param dapId DAP breakpoint ID
     * @return const BreakpointInfo* Breakpoint info, or nullptr if not found
     */
    const BreakpointInfo* getBreakpoint(int dapId) const;

    /**
     * @brief Get all breakpoints for a file
     *
     * @param sourcePath Source file path
     * @return std::vector<int> List of DAP breakpoint IDs
     */
    std::vector<int> getBreakpointsForFile(const std::string& sourcePath) const;

    /**
     * @brief Get all breakpoints
     *
     * @return std::vector<BreakpointInfo> All breakpoints
     */
    std::vector<BreakpointInfo> getAllBreakpoints() const;

    /**
     * @brief Check if a breakpoint exists at the given location
     *
     * @param sourcePath Source file path
     * @param line Line number
     * @return true Breakpoint exists
     * @return false No breakpoint at this location
     */
    bool hasBreakpoint(const std::string& sourcePath, int line) const;

    /**
     * @brief Get PDB breakpoint number for a DAP breakpoint
     *
     * @param dapId DAP breakpoint ID
     * @return int PDB breakpoint number, or -1 if not found/not set
     */
    int getPdbNumber(int dapId) const;

    /**
     * @brief Find DAP breakpoint ID by PDB number
     *
     * @param pdbNumber PDB breakpoint number
     * @return int DAP breakpoint ID, or -1 if not found
     */
    int findDapIdByPdbNumber(int pdbNumber) const;

    /**
     * @brief Get state name as string
     *
     * @param state Breakpoint state
     * @return std::string State name
     */
    static std::string stateToString(BreakpointState state);

private:
    mutable std::mutex mutex_;
    int nextId_;
    std::map<int, BreakpointInfo> breakpoints_;  // dapId -> BreakpointInfo
    std::map<int, int> pdbToDapMap_;             // pdbNumber -> dapId

    SetBreakpointCallback setBreakpointCallback_;

    /**
     * @brief Normalize file path for consistent comparison
     *
     * @param path File path
     * @return std::string Normalized path
     */
    std::string normalizePath(const std::string& path) const;

    /**
     * @brief Generate unique DAP breakpoint ID
     *
     * @return int New breakpoint ID
     */
    int generateId();
};

} // namespace session
} // namespace dap
