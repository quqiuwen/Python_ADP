#pragma once

#include <string>
#include <vector>
#include <regex>
#include <tuple>

namespace dap {
namespace pdb {

/**
 * @brief Stack frame information parsed from PDB
 */
struct PdbStackFrame {
    int frameNumber;      ///< Frame number (0 is current)
    std::string filename; ///< Source file path
    int line;             ///< Line number
    std::string function; ///< Function name
    std::string fullText; ///< Full text of the frame line

    PdbStackFrame() : frameNumber(-1), line(-1) {}
};

/**
 * @brief Variable information parsed from PDB
 */
struct PdbVariable {
    std::string name;      ///< Variable name
    std::string value;     ///< Variable value
    std::string type;      ///< Type (if available)
    std::string fullText;  ///< Full text of the variable output

    PdbVariable() = default;
};

/**
 * @brief Breakpoint information parsed from PDB
 */
struct PdbBreakpoint {
    int breakpointNumber;  ///< PDB's breakpoint number
    std::string filename;  ///< File where breakpoint is set
    int line;             ///< Line number
    bool enabled;         ///< Whether breakpoint is enabled
    int hitCount;         ///< Number of times breakpoint was hit
    std::string condition; ///< Condition (if conditional)

    PdbBreakpoint() : breakpointNumber(-1), line(-1), enabled(false), hitCount(0) {}
};

/**
 * @brief PDB Output Parser
 *
 * Parses text output from Python's PDB debugger and extracts
 * structured information like stack traces, variables, breakpoints, etc.
 *
 * Handles various PDB output formats across Python versions.
 */
class PdbParser {
public:
    PdbParser();
    ~PdbParser() = default;

    /**
     * @brief Check if PDB is at prompt (waiting for command)
     *
     * Detects various PDB prompt formats:
     * - "(Pdb)"
     * - "(Pdb) "
     * - "> /path/to/file.py(X)<module>>()"
     *
     * @param output Output text from PDB
     * @return true PDB prompt detected
     * @return false Not at prompt
     */
    bool isAtPrompt(const std::string& output) const;

    /**
     * @brief Parse stack trace from 'where' or 'w' command output
     *
     * Example input:
     *   /path/to/file.py(10)test_function()
     * -> test_function()
     *   /path/to/other.py(5)main()
     * -> main()
     *
     * @param output Output from 'where' command
     * @return std::vector<PdbStackFrame> Stack frames (index 0 is current frame)
     */
    std::vector<PdbStackFrame> parseStackTrace(const std::string& output) const;

    /**
     * @brief Parse variable from 'p' or 'pp' command output
     *
     * Example input: "my_var = 42"
     *
     * @param output Output from 'p' command
     * @return PdbVariable Variable information
     */
    PdbVariable parseVariable(const std::string& output) const;

    /**
     * @brief Parse list of variables from 'locals' or 'args' command
     *
     * @param output Output from 'locals' command
     * @return std::vector<PdbVariable> List of variables
     */
    std::vector<PdbVariable> parseVariableList(const std::string& output) const;

    /**
     * @brief Parse breakpoint confirmation from 'break' command
     *
     * Example input: "Breakpoint 1 at /path/to/file.py:10"
     *
     * @param output Output from 'break' command
     * @return int Breakpoint number, or -1 if failed
     */
    int parseBreakpointConfirmation(const std::string& output) const;

    /**
     * @brief Parse list of breakpoints from 'break' command (no args)
     *
     * Example input:
     *   Num Type           Disp Enb   Where
     *   1   breakpoint     keep yes   at /path/to/file.py:10
     *
     * @param output Output from 'break' command
     * @return std::vector<PdbBreakpoint> List of breakpoints
     */
    std::vector<PdbBreakpoint> parseBreakpointList(const std::string& output) const;

    /**
     * @brief Extract program output (excluding PDB prompts and commands)
     *
     * Removes:
     * - PDB prompts
     * - Echoed commands
     * - PDB internal messages
     *
     * @param output Raw output from PDB
     * @return std::string Clean program output
     */
    std::string extractProgramOutput(const std::string& output) const;

    /**
     * @brief Check if output indicates program completion
     *
     * Detects "The program finished" or similar messages.
     *
     * @param output Output text from PDB
     * @return true Program has completed
     * @return false Program still running
     */
    bool isProgramComplete(const std::string& output) const;

    /**
     * @brief Check if output indicates an exception
     *
     * @param output Output text from PDB
     * @return true Exception occurred
     * @return false No exception
     */
    bool hasException(const std::string& output) const;

    /**
     * @brief Parse exception information
     *
     * @param output Output text from PDB
     * @return std::tuple<std::string, std::string, int> (exceptionType, message, line) or ("", "", -1)
     */
    std::tuple<std::string, std::string, int> parseException(const std::string& output) const;

    /**
     * @brief Get current position from PDB output
     *
     * Parses lines like "> /path/to/file.py(10)<module>>()"
     *
     * @param output Output text from PDB
     * @return std::tuple<std::string, int> (filename, line) or ("", -1)
     */
    std::tuple<std::string, int> getCurrentPosition(const std::string& output) const;

private:
    // Regex patterns for parsing PDB output
    std::regex promptRegex_;                    // Matches PDB prompts
    std::regex stackFrameRegex_;                // Matches stack frame lines
    std::regex breakpointSetRegex_;             // Matches "Breakpoint N at file:line"
    std::regex breakpointListHeaderRegex_;      // Matches breakpoint list header
    std::regex breakpointListItemRegex_;        // Matches breakpoint list items
    std::regex positionRegex_;                  // Matches "> file.py(line)function()"
    std::regex variableRegex_;                  // Matches "var = value"
    std::regex exceptionRegex_;                  // Matches exception traceback
    std::regex programCompleteRegex_;           // Matches program completion message

    /**
     * @brief Trim whitespace from string
     */
    std::string trim(const std::string& str) const;
};

} // namespace pdb
} // namespace dap
