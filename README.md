# Python DAP Debugger

A VSCode extension for debugging Python code using the Debug Adapter Protocol (DAP) with a C++ server.

## Features

- **Full DAP Implementation**: Complete Debug Adapter Protocol support
- **Breakpoints**: Set, modify, and clear breakpoints with visual feedback
- **Stepping**: Step over, step into, and step out of functions
- **Variable Inspection**: View and inspect local, argument, and global variables
- **Call Stack**: Navigate the call stack to understand execution flow
- **Expression Evaluation**: Watch and evaluate Python expressions
- **Cross-Platform**: Works on macOS, Linux, and Windows
- **Python PDB Integration**: Uses Python's built-in PDB debugger
- **Error Handling**: Detects program crashes and reports errors

## Architecture

```
VSCode Extension (TypeScript)
    ↓ TCP Socket
C++ DAP Server
    ↓ stdin/stdout
Python PDB (python -m pdb)
    ↓
User's Python Script
```

## Installation

### Prerequisites

1. **Python 3.8+** installed on your system
2. **VSCode** with Python extension
3. **CMake** (for building the C++ server)

### Build from Source

```bash
# Clone the repository
git clone <repository-url>
cd python_debug_extension

# Build the C++ DAP server
cd build_scripts
./build.sh          # macOS/Linux
# or
build.bat           # Windows

# The server binary will be copied to vscode_extension/resources/
```

### Install the Extension in VSCode

#### Development Mode
1. Open the `vscode_extension` directory in VSCode
2. Press F5 to launch the extension in a new Extension Development Host
3. Open a Python file and start debugging

#### Production Build
1. Build the C++ server: `./build_scripts/build.sh`
2. Package the extension using `vsce`:
   ```bash
   cd vscode_extension
   npm install -g @vscode/vsce
   vsce package
   ```
3. Install the resulting `.vsix` file in VSCode

## Usage

### Basic Debugging

1. Open your Python project in VSCode
2. Open a Python file you want to debug
3. Click the margin (or press F9) to set breakpoints
4. Press F5 or click "Run > Start Debugging"
5. Select "Python Debug: Current File" as the debugger

### Debug Configuration

Create or edit `.vscode/launch.json`:

```json
{
    "version": "0.2.0",
    "configurations": [
        {
            "name": "Python Debug: Current File",
            "type": "python-cpp-dap",
            "request": "launch",
            "program": "${file}",
            "pythonPath": "python3",
            "cwd": "${workspaceFolder}",
            "stopOnEntry": false
        },
        {
            "name": "Python Debug: Specific File",
            "type": "python-cpp-dap",
            "request": "launch",
            "program": "${workspaceFolder}/main.py",
            "pythonPath": "python3",
            "args": ["--verbose"],
            "stopOnEntry": true
        }
    ]
}
```

### Configuration Options

| Option | Type | Description | Default |
|--------|------|-------------|---------|
| `program` | string | Path to Python script to debug | Required |
| `pythonPath` | string | Path to Python executable | `"python3"` |
| `cwd` | string | Working directory for the program | `"${workspaceFolder}"` |
| `args` | array | Command line arguments to pass to program | `[]` |
| `stopOnEntry` | boolean | Stop at first line of program | `false` |

## Debugging Features

### Breakpoints

- **Set Breakpoint**: Click in the left margin or press F9
- **Clear Breakpoint**: Click the breakpoint icon or press F9 again
- **Conditional Breakpoints**: Right-click -> "Add Conditional Breakpoint"
- **Logpoints**: Right-click -> "Add Logpoint" (output without stopping)

### Stepping

- **Continue** (F5): Resume execution until next breakpoint
- **Step Over** (F10): Execute current line, don't enter functions
- **Step Into** (F11): Execute current line, enter functions
- **Step Out** (Shift+F11): Exit current function

### Variables

- **Local Variables**: Automatically shown in Variables view
- **Arguments**: Function parameters shown separately
- **Globals**: Access global variables (may be large)
- **Watch**: Add expressions to watch panel
- **Variable Children**: Expand complex types (lists, dicts, objects)

### Call Stack

- Click on stack frames to view variables in that scope
- See the complete execution path
- Navigate between different stack levels

## Limitations

- **Single-threaded debugging**: Only supports single-threaded Python programs
- **Python 3.8+**: Requires Python 3.8 or later
- **No Remote Debugging**: Local debugging only
- **No Multiprocessing**: Does not support debugging forked/multiprocess programs

## Troubleshooting

### "Failed to start Python debugger"

- Verify `pythonPath` is correct
- Check that Python is installed: `python3 --version`
- Ensure the script exists and is readable
- Check the Debug Console for error messages

### Breakpoints not hitting

- Verify the script is actually executing that line
- Check for conditional breakpoint conditions
- Look for syntax errors in the script
- Ensure the program hasn't already completed

### Variables not showing

- Program must be stopped at a breakpoint
- Check the "Variables" panel in VSCode
- Try refreshing the variables view
- Verify you're in the correct stack frame

### Server crashes or hangs

- Check the Debug Console for error messages
- Try reducing the complexity of your program
- Report issues with reproduction steps

## Development

### Project Structure

```
python_debug_extension/
├── vscode_extension/       # VSCode Extension (TypeScript)
├── cpp_dap_server/         # C++ DAP Server
│   ├── src/
│   │   ├── dap/           # DAP protocol implementation
│   │   ├── pdb/           # PDB controller and parser
│   │   ├── session/       # Debug session management
│   │   └── communication/ # TCP server
│   └── tests/
│       ├── unit/          # Unit tests
│       └── integration/   # Integration tests
├── build_scripts/         # Build scripts
└── test_scripts/          # Test Python scripts
```

### C++ Server

- Located in `cpp_dap_server/`
- Built with CMake
- Uses nlohmann/json for JSON handling
- Cross-platform (Windows, macOS, Linux)

### Running Tests

```bash
# Unit tests
cd cpp_dap_server/tests/unit
./test_pdb_parser

# Integration tests
python3 cpp_dap_server/tests/integration/test_e2e.py

# Individual Python tests
python3 test_dap_handshake.py
python3 test_breakpoints.py
python3 test_execution_control.py
python3 test_stack_variables.py
```

## Contributing

Contributions are welcome! Please:

1. Fork the repository
2. Create a feature branch
3. Make your changes
4. Add tests for new functionality
5. Ensure all tests pass
6. Submit a pull request

## Implementation Status

### Completed Features (Phase 1-8)

- [x] **Phase 1: Foundation** - Build system, TCP server, basic structure
- [x] **Phase 2: DAP Protocol** - Initialize, launch, attach handlers
- [x] **Phase 3: PDB Integration** - Process spawning, output parsing
- [x] **Phase 4: Breakpoints** - Set, clear, and manage breakpoints
- [x] **Phase 5: Execution Control** - Continue, step over/into/out, pause
- [x] **Phase 6: Stack & Variables** - Stack traces, scopes, variables, evaluate
- [x] **Phase 7: Error Handling** - Crash detection, error messages, output events
- [x] **Phase 8: Testing & Documentation** - Unit tests, integration tests, documentation

## License

MIT License - see [LICENSE](LICENSE) for details.

## Changelog

### Version 0.1.0 (Current)

- Initial release
- Complete DAP protocol implementation
- Breakpoint management
- Stepping (over, into, out)
- Variable inspection with complex type support
- Call stack navigation
- Expression evaluation
- Error handling and crash detection
- Program output capture
- Comprehensive test coverage
