#include "pdb/pdb_parser.h"
#include <iostream>
#include <sstream>
#include <algorithm>
#include <cctype>

namespace dap {
namespace pdb {

PdbParser::PdbParser()
    : promptRegex_(R"(\(Pdb\)|> .*\.py\(\d+\).*\(\)>[\r\n]*)")
    , stackFrameRegex_(R"((.+)\((\d+)\)([^\(]+)\(\))")
    , breakpointSetRegex_(R"(Breakpoint (\d+) at (.+?):?(\d+))")
    , breakpointListHeaderRegex_(R"(Num\s+Type)")
    , breakpointListItemRegex_(R"(\d+\s+breakpoint\s+\w+\s+\w+\s+(yes|no)\s+at\s+(.+?):?(\d+))")
    , positionRegex_(R"(> (.+?)\((\d+)\)([^\(]+)\(\))")
    , variableRegex_(R"((\w+)\s*=\s*(.+))")
    , exceptionRegex_(R"((\w+Error|\w+Exception):?\s*(.+?)[\r\n])")
    , programCompleteRegex_(R"(The program finished|program exited|Program terminated)")
{
}

std::string PdbParser::trim(const std::string& str) const {
    size_t start = str.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        return "";
    }
    size_t end = str.find_last_not_of(" \t\r\n");
    return str.substr(start, end - start + 1);
}

bool PdbParser::isAtPrompt(const std::string& output) const {
    // Check if output ends with "(Pdb)" prompt
    std::string trimmed = trim(output);

    // Simple check: ends with "(Pdb)" followed by whitespace or nothing
    if (trimmed.size() >= 5) {
        size_t pos = trimmed.size() - 5;
        if (trimmed.substr(pos) == "(Pdb)") {
            return true;
        }
        // Also check for "(Pdb) " with trailing space
        if (trimmed.size() >= 6 && trimmed.substr(pos - 1) == "(Pdb) ") {
            return true;
        }
    }

    // Check for position prompt format: "> file.py(line)function()"
    std::smatch match;
    if (std::regex_search(output, match, positionRegex_)) {
        // If we have position info, check if it's followed by "(Pdb)"
        size_t posEnd = match.position() + match.length();
        if (posEnd < output.size()) {
            std::string after = output.substr(posEnd);
            if (after.find("(Pdb)") != std::string::npos) {
                return true;
            }
        }
    }

    return false;
}

std::vector<PdbStackFrame> PdbParser::parseStackTrace(const std::string& output) const {
    std::vector<PdbStackFrame> frames;

    std::istringstream stream(output);
    std::string line;
    int frameNum = 0;

    while (std::getline(stream, line)) {
        line = trim(line);
        if (line.empty()) continue;

        // Skip headers
        if (line.find("-> ") == 0) continue;

        // Match stack frame format: file.py(line)function()
        std::smatch match;
        if (std::regex_search(line, match, stackFrameRegex_)) {
            PdbStackFrame frame;
            frame.fullText = line;
            frame.filename = match[1].str();
            frame.line = std::stoi(match[2].str());
            frame.function = trim(match[3].str());
            frame.frameNumber = frameNum++;

            frames.push_back(frame);
        }
    }

    return frames;
}

PdbVariable PdbParser::parseVariable(const std::string& output) const {
    PdbVariable var;
    var.fullText = trim(output);

    if (var.fullText.empty()) {
        return var;
    }

    // Try to match "var = value" format
    std::smatch match;
    if (std::regex_search(var.fullText, match, variableRegex_)) {
        var.name = match[1].str();
        var.value = match[2].str();
    } else {
        // If no match, use entire output as value
        var.value = var.fullText;
    }

    // Try to infer type from value
    if (!var.value.empty()) {
        if (var.value == "True" || var.value == "False") {
            var.type = "bool";
        } else if (var.value.find("\"") != std::string::npos ||
                   var.value.find("'") != std::string::npos) {
            var.type = "str";
        } else if (var.value.find(".") != std::string::npos) {
            var.type = "float";
        } else {
            // Try to parse as int
            try {
                std::stoi(var.value);
                var.type = "int";
            } catch (...) {
                var.type = "unknown";
            }
        }
    }

    return var;
}

std::vector<PdbVariable> PdbParser::parseVariableList(const std::string& output) const {
    std::vector<PdbVariable> vars;

    std::istringstream stream(output);
    std::string line;

    while (std::getline(stream, line)) {
        line = trim(line);
        if (line.empty() || line.find("-> ") == 0) continue;

        PdbVariable var = parseVariable(line);
        if (!var.name.empty() || !var.value.empty()) {
            vars.push_back(var);
        }
    }

    return vars;
}

int PdbParser::parseBreakpointConfirmation(const std::string& output) const {
    std::smatch match;
    if (std::regex_search(output, match, breakpointSetRegex_)) {
        return std::stoi(match[1].str());
    }
    return -1;
}

std::vector<PdbBreakpoint> PdbParser::parseBreakpointList(const std::string& output) const {
    std::vector<PdbBreakpoint> breakpoints;

    std::istringstream stream(output);
    std::string line;

    // Skip header line
    bool headerFound = false;
    while (std::getline(stream, line)) {
        if (std::regex_search(line, breakpointListHeaderRegex_)) {
            headerFound = true;
            break;
        }
    }

    if (!headerFound) {
        return breakpoints;
    }

    // Parse breakpoint items
    while (std::getline(stream, line)) {
        line = trim(line);
        if (line.empty()) continue;

        std::smatch match;
        if (std::regex_search(line, match, breakpointListItemRegex_)) {
            PdbBreakpoint bp;
            bp.breakpointNumber = std::stoi(match[1].str());
            bp.enabled = (match[2].str() == "yes");
            bp.filename = match[3].str();
            bp.line = std::stoi(match[4].str());

            breakpoints.push_back(bp);
        }
    }

    return breakpoints;
}

std::string PdbParser::extractProgramOutput(const std::string& output) const {
    std::string result;
    std::istringstream stream(output);
    std::string line;

    while (std::getline(stream, line)) {
        std::string trimmed = trim(line);

        // Skip PDB prompts
        if (isAtPrompt(trimmed)) continue;

        // Skip echoed commands (lines ending with just "(Pdb)")
        if (trimmed.find("(Pdb)") != std::string::npos) continue;

        // Skip position indicators
        if (trimmed.find("> ") == 0) continue;

        // Skip PDB internal messages
        if (trimmed.find("Breakpoint") == 0) continue;
        if (trimmed.find("The program finished") == 0) continue;

        // Keep everything else
        if (!trimmed.empty()) {
            result += line + "\n";
        }
    }

    return result;
}

bool PdbParser::isProgramComplete(const std::string& output) const {
    return std::regex_search(output, programCompleteRegex_);
}

bool PdbParser::hasException(const std::string& output) const {
    return std::regex_search(output, exceptionRegex_);
}

std::tuple<std::string, std::string, int> PdbParser::parseException(const std::string& output) const {
    std::smatch match;
    if (std::regex_search(output, match, exceptionRegex_)) {
        std::string exceptionType = match[1].str();

        // Try to find the line number from stack trace
        int line = -1;
        std::istringstream stream(output);
        std::string lineStr;
        while (std::getline(stream, lineStr)) {
            std::smatch lineMatch;
            if (std::regex_search(lineStr, lineMatch, positionRegex_)) {
                line = std::stoi(lineMatch[2].str());
                break;
            }
        }

        return std::make_tuple(exceptionType, match[2].str(), line);
    }

    return std::make_tuple("", "", -1);
}

std::tuple<std::string, int> PdbParser::getCurrentPosition(const std::string& output) const {
    std::smatch match;
    if (std::regex_search(output, match, positionRegex_)) {
        std::string filename = match[1].str();
        int line = std::stoi(match[2].str());
        return std::make_tuple(filename, line);
    }

    return std::make_tuple("", -1);
}

} // namespace pdb
} // namespace dap
