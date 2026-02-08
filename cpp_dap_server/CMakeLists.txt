cmake_minimum_required(VERSION 3.15)
project(PythonDapServer VERSION 0.0.1 LANGUAGES CXX)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Output directories
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# Platform detection and settings
include(CMake/GNUInstallDirs.cmake OPTIONAL)

# Platform-specific settings
if(WIN32)
    add_definitions(-DWIN32_LEAN_AND_MEAN -DNOMINMAX)
    # Link against ws2_32 for Windows sockets
    set(PLATFORM_LIBS ws2_32)
elseif(APPLE)
    # macOS specific settings
    set(PLATFORM_LIBS "")
else()
    # Linux/Unix specific settings
    set(PLATFORM_LIBS pthread)
endif()

# nlohmann/json library - header only
# Use FetchContent to download if not available
include(FetchContent)

FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.2
    GIT_SHALLOW TRUE
)

# Make json available as an INTERFACE library
FetchContent_MakeAvailable(json)

# Source files
set(DAP_SERVER_SRC
    src/main.cpp
    src/dap/protocol.cpp
    src/dap/message_handler.cpp
    src/dap/logger.cpp
    src/communication/tcp_server.cpp
    src/pdb/pdb_controller.cpp
 src/pdb/pdb_parser.cpp
    src/session/debug_session.cpp
    src/session/breakpoint_manager.cpp
)

# Header files
set(DAP_SERVER_HEADERS
    src/dap/protocol.h
    src/dap/message_handler.h
    src/dap/messages.h
    src/dap/logger.h
    src/communication/tcp_server.h
    src/pdb/pdb_controller.h
    src/pdb/pdb_parser.h
    src/session/debug_session.h
    src/session/breakpoint_manager.h
    src/session/stack_trace.h
    src/session/variable_store.h
)

# Create the executable
add_executable(python-dap-server ${DAP_SERVER_SRC} ${DAP_SERVER_HEADERS})

# Include directories
target_include_directories(python-dap-server
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${nlohmann_json_SOURCE_DIR}/single_include
)

# Link libraries
target_link_libraries(python-dap-server
    PRIVATE
        nlohmann_json::nlohmann_json
        ${PLATFORM_LIBS}
)

# Compiler warnings
if(MSVC)
    target_compile_options(python-dap-server PRIVATE /W4)
else()
    target_compile_options(python-dap-server PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Tests (optional)
option(BUILD_TESTS "Build test programs" OFF)
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Installation
install(TARGETS python-dap-server
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Print configuration summary
message(STATUS "")
message(STATUS "Python DAP Server Configuration:")
message(STATUS "  Version: ${PROJECT_VERSION}")
message(STATUS "  C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "  Build Type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  Platform: ${CMAKE_SYSTEM_NAME}")
message(STATUS "  Install Prefix: ${CMAKE_INSTALL_PREFIX}")
message(STATUS "  Runtime Output: ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
message(STATUS "")
