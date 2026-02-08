#!/usr/bin/env python3
"""
End-to-end integration tests for the Python DAP Server.

Tests complete debugging scenarios:
1. Basic session lifecycle
2. Breakpoints
3. Stepping
4. Variable inspection
5. Stack traces
6. Error handling
7. Program completion
"""

import subprocess
import sys
import os

def run_test(test_file):
    """Run a single test file and return success status."""
    print(f"\n{'=' * 70}")
    print(f"Running: {test_file}")
    print('=' * 70)

    result = subprocess.run(
        [sys.executable, test_file],
        capture_output=False,
        text=True
    )

    return result.returncode == 0

def main():
    """Run all integration tests."""
    # Change to project root (2 levels up from tests/integration)
    project_root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    if os.path.basename(project_root) == 'cpp_dap_server':
        # We're in cpp_dap_server, go up one more level
        project_root = os.path.dirname(project_root)
    os.chdir(project_root)

    tests = [
        'test_dap_handshake.py',        # Basic DAP protocol handshake
        'test_breakpoints.py',          # Breakpoint setting/removal
        'test_execution_control.py',    # Stepping and continue
        'test_stack_variables.py',      # Stack traces and variables
    ]

    results = {}

    for test in tests:
        if os.path.exists(test):
            results[test] = run_test(test)
        else:
            print(f"✗ Test file not found: {test}")
            results[test] = False

    # Print summary
    print(f"\n{'=' * 70}")
    print("Integration Test Summary")
    print('=' * 70)

    passed = sum(1 for v in results.values() if v)
    total = len(results)

    for test, success in results.items():
        status = "✓ PASS" if success else "✗ FAIL"
        print(f"  {status}: {test}")

    print('=' * 70)
    print(f"Total: {passed}/{total} tests passed")
    print('=' * 70)

    return 0 if passed == total else 1

if __name__ == '__main__':
    sys.exit(main())
