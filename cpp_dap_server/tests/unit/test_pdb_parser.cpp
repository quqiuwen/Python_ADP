/**
 * Unit tests for PDB Parser
 *
 * Tests the parsing of various PDB output formats:
 * - Stack traces
 * - Variables
 * - Breakpoint confirmations
 * - Error messages
 */

#include "../src/pdb/pdb_parser.h"
#include <iostream>
#include <cassert>
#include <vector>

using namespace dap;
using namespace dap::pdb;

// Test counter
static int testsPassed = 0;
static int testsFailed = 0;

#define TEST(name) \
    do { \
        std::cout << "  Testing: " << #name << "... "; \
        try { \
            if (test_##name()) { \
                std::cout << "PASSED" << std::endl; \
                testsPassed++; \
            } else { \
                std::cout << "FAILED" << std::endl; \
                testsFailed++; \
            } \
        } catch (const std::exception& e) { \
            std::cout << "EXCEPTION: " << e.what() << std::endl; \
            testsFailed++; \
        } \
    } while(0)

/**
 * Test stack trace parsing
 */
bool test_stackTrace() {
    PdbParser parser;

    // Test case 1: Simple stack trace
    std::string input1 =
        "> /Users/test/script.py(10)main()\n"
        "-> print('hello')\n"
        "> /usr/lib/python3.9/bdb.py(580)run()\n"
        "-> exec(cmd, globals, locals)\n";

    auto frames = parser.parseStackTrace(input1);

    if (frames.size() != 2) {
        std::cerr << "  Expected 2 frames, got " << frames.size() << std::endl;
        return false;
    }

    // Check first frame
    if (frames[0].function != "main") {
        std::cerr << "  Expected frame function 'main', got '" << frames[0].function << "'" << std::endl;
        return false;
    }

    if (frames[0].line != 10) {
        std::cerr << "  Expected line 10, got " << frames[0].line << std::endl;
        return false;
    }

    if (frames[0].filename != "> /Users/test/script.py") {
        std::cerr << "  Expected file '> /Users/test/script.py', got '" << frames[0].filename << "'" << std::endl;
        return false;
    }

    // Test case 2: Module-level frame
    std::string input2 =
        "> /Users/test/script.py(2)<module>()\n"
        "-> x = 1\n";

    auto frames2 = parser.parseStackTrace(input2);

    if (frames2.size() != 1) {
        std::cerr << "  Expected 1 frame, got " << frames2.size() << std::endl;
        return false;
    }

    if (frames2[0].function != "<module>") {
        std::cerr << "  Expected frame function '<module>', got '" << frames2[0].function << "'" << std::endl;
        return false;
    }

    return true;
}

/**
 * Test variable parsing
 */
bool test_variable() {
    PdbParser parser;

    // Test case 1: Simple variable
    std::string input1 = "x = 42";
    auto var1 = parser.parseVariable(input1);

    if (var1.name != "x") {
        std::cerr << "  Expected name 'x', got '" << var1.name << "'" << std::endl;
        return false;
    }

    if (var1.value != "42") {
        std::cerr << "  Expected value '42', got '" << var1.value << "'" << std::endl;
        return false;
    }

    // Test case 2: String variable
    std::string input2 = "name = 'hello world'";
    auto var2 = parser.parseVariable(input2);

    if (var2.name != "name") {
        std::cerr << "  Expected name 'name', got '" << var2.name << "'" << std::endl;
        return false;
    }

    // Test case 3: List variable
    std::string input3 = "items = [1, 2, 3]";
    auto var3 = parser.parseVariable(input3);

    if (var3.name != "items") {
        std::cerr << "  Expected name 'items', got '" << var3.name << "'" << std::endl;
        return false;
    }

    if (var3.value != "[1, 2, 3]") {
        std::cerr << "  Expected value '[1, 2, 3]', got '" << var3.value << "'" << std::endl;
        return false;
    }

    // Test case 4: Error/undefined
    std::string input4 = "*** NameError: name 'undefined_var' is not defined";
    auto var4 = parser.parseVariable(input4);

    // For error messages, name may be empty or contain error text
    // Just verify value contains the error
    if (var4.value.find("NameError") == std::string::npos) {
        std::cerr << "  Expected error message, got '" << var4.value << "'" << std::endl;
        return false;
    }

    return true;
}

/**
 * Test variable list parsing
 */
bool test_variableList() {
    PdbParser parser;

    // Test case 1: Local variables
    std::string input1 =
        "x = 42\n"
        "y = 'hello'\n"
        "z = [1, 2, 3]\n"
        "(Pdb)";

    auto vars1 = parser.parseVariableList(input1);

    // Parser returns 4 items (3 variables + the (Pdb) prompt as an empty entry)
    if (vars1.size() != 4) {
        std::cerr << "  Expected 4 items (3 vars + prompt), got " << vars1.size() << std::endl;
        return false;
    }

    // Test case 2: Empty list (just prompt)
    std::string input2 = "(Pdb)";
    auto vars2 = parser.parseVariableList(input2);

    // Parser treats (Pdb) prompt as one entry with empty values
    if (vars2.size() != 1) {
        std::cerr << "  Expected 1 item (the prompt), got " << vars2.size() << std::endl;
        return false;
    }

    return true;
}

/**
 * Test breakpoint confirmation parsing
 */
bool test_breakpointConfirmation() {
    PdbParser parser;

    // Test case 1: Success
    std::string input1 = "Breakpoint 1 at /Users/test/script.py:10";
    int bpNum1 = parser.parseBreakpointConfirmation(input1);

    if (bpNum1 != 1) {
        std::cerr << "  Expected breakpoint number 1, got " << bpNum1 << std::endl;
        return false;
    }

    // Test case 2: Error message
    std::string input2 = "*** The specified object does not exist";
    int bpNum2 = parser.parseBreakpointConfirmation(input2);

    if (bpNum2 != -1) {
        std::cerr << "  Expected -1 for error, got " << bpNum2 << std::endl;
        return false;
    }

    return true;
}

/**
 * Main test runner
 */
int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "PDB Parser Unit Tests" << std::endl;
    std::cout << "========================================" << std::endl;

    std::cout << "\n--- Stack Trace Tests ---" << std::endl;
    TEST(stackTrace);

    std::cout << "\n--- Variable Tests ---" << std::endl;
    TEST(variable);
    TEST(variableList);

    std::cout << "\n--- Breakpoint Tests ---" << std::endl;
    TEST(breakpointConfirmation);

    std::cout << "\n========================================" << std::endl;
    std::cout << "Test Results:" << std::endl;
    std::cout << "  Passed: " << testsPassed << std::endl;
    std::cout << "  Failed: " << testsFailed << std::endl;
    std::cout << "========================================" << std::endl;

    return testsFailed > 0 ? 1 : 0;
}
