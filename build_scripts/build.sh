#!/bin/bash

# Build script for Unix-like systems (macOS and Linux)

set -e

# Script directory
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="${PROJECT_ROOT}/cpp_dap_server/build"
INSTALL_DIR="${PROJECT_ROOT}/cpp_dap_server/install"

# Parse command line arguments
BUILD_TYPE="Release"
CLEAN_BUILD=false
RUN_TESTS=false

while [[ $# -gt 0 ]]; do
    case $1 in
        --debug)
            BUILD_TYPE="Debug"
            shift
            ;;
        --clean)
            CLEAN_BUILD=true
            shift
            ;;
        --test)
            RUN_TESTS=true
            shift
            ;;
        --help)
            echo "Usage: $0 [OPTIONS]"
            echo "Options:"
            echo "  --debug    Build in Debug mode (default: Release)"
            echo "  --clean    Clean build directory before building"
            echo "  --test     Run tests after building"
            echo "  --help     Show this help message"
            exit 0
            ;;
        *)
            echo "Unknown option: $1"
            echo "Use --help for usage information"
            exit 1
            ;;
    esac
done

echo "================================"
echo "Python DAP Server Build Script"
echo "================================"
echo "Build Type: ${BUILD_TYPE}"
echo "Platform: $(uname -s)"
echo ""

# Clean build directory if requested
if [ "$CLEAN_BUILD" = true ]; then
    echo "Cleaning build directory..."
    rm -rf "${BUILD_DIR}"
fi

# Create build directory
mkdir -p "${BUILD_DIR}"
cd "${BUILD_DIR}"

# Configure with CMake
echo "Configuring with CMake..."
cmake -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" \
      -DCMAKE_INSTALL_PREFIX="${INSTALL_DIR}" \
      ..

# Build
echo "Building..."
cmake --build . --config "${BUILD_TYPE}" -- -j$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)

# Install
echo "Installing..."
cmake --install . --config "${BUILD_TYPE}"

# Run tests if requested
if [ "$RUN_TESTS" = true ]; then
    echo "Running tests..."
    ctest --output-on-failure --config "${BUILD_TYPE}"
fi

echo ""
echo "================================"
echo "Build completed successfully!"
echo "================================"
echo "Executable: ${INSTALL_DIR}/bin/python-dap-server"
echo ""

# Copy the binary to VSCode extension resources directory for packaging
VSCode_RESOURCES="${PROJECT_ROOT}/vscode_extension/resources"
mkdir -p "${VSCode_RESOURCES}"
cp "${INSTALL_DIR}/bin/python-dap-server" "${VSCode_RESOURCES}/"
echo "Copied to: ${VSCode_RESOURCES}/python-dap-server"
