#include "communication/tcp_server.h"
#include <cstring>
#include <iostream>
#include <sstream>

namespace dap {
namespace communication {

TcpServer::TcpServer(int port, const std::string& host)
    : port_(port)
    , host_(host)
    , serverSocket_(INVALID_SOCKET)
    , clientSocket_(INVALID_SOCKET)
    , running_(false)
    , connected_(false)
#ifdef _WIN32
    , wsInitialized_(false)
#endif
{
}

TcpServer::~TcpServer() {
    stop();
    cleanupSocketLib();
}

bool TcpServer::initializeSocketLib() {
#ifdef _WIN32
    // Initialize Winsock on Windows
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        if (errorCallback_) {
            errorCallback_("WSAStartup failed: " + std::to_string(result));
        }
        return false;
    }
    wsInitialized_ = true;
#endif
    return true;
}

void TcpServer::cleanupSocketLib() {
#ifdef _WIN32
    if (wsInitialized_) {
        WSACleanup();
        wsInitialized_ = false;
    }
#endif
}

void TcpServer::closeSocket(socket_t sock) {
    if (sock != INVALID_SOCKET) {
#ifdef _WIN32
        closesocket(sock);
#else
        close(sock);
#endif
    }
}

bool TcpServer::setNonBlocking(socket_t sock) {
#ifdef _WIN32
    u_long mode = 1;
    return ioctlsocket(sock, FIONBIO, &mode) == 0;
#else
    int flags = fcntl(sock, F_GETFL, 0);
    if (flags == -1) return false;
    return fcntl(sock, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}

bool TcpServer::start() {
    if (running_) {
        if (errorCallback_) {
            errorCallback_("Server is already running");
        }
        return false;
    }

    // Initialize socket library
    if (!initializeSocketLib()) {
        return false;
    }

    // Create server socket
    serverSocket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSocket_ == INVALID_SOCKET) {
        if (errorCallback_) {
            errorCallback_("Failed to create socket");
        }
        return false;
    }

    // Set socket options to reuse address
    int opt = 1;
#ifdef _WIN32
    setsockopt(serverSocket_, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
#else
    setsockopt(serverSocket_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

    // Bind to address
    struct sockaddr_in serverAddr;
    std::memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = inet_addr(host_.c_str());
    serverAddr.sin_port = htons(port_);

    if (bind(serverSocket_, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        if (errorCallback_) {
            errorCallback_("Failed to bind socket");
        }
        closeSocket(serverSocket_);
        serverSocket_ = INVALID_SOCKET;
        return false;
    }

    // Get actual port if auto-assigned
    if (port_ == 0) {
        struct sockaddr_in actualAddr;
        socklen_t addrLen = sizeof(actualAddr);
        if (getsockname(serverSocket_, (struct sockaddr*)&actualAddr, &addrLen) == 0) {
            port_ = ntohs(actualAddr.sin_port);
        }
    }

    // Listen for connections
    if (listen(serverSocket_, 1) == SOCKET_ERROR) {
        if (errorCallback_) {
            errorCallback_("Failed to listen on socket");
        }
        closeSocket(serverSocket_);
        serverSocket_ = INVALID_SOCKET;
        return false;
    }

    running_ = true;

    // Start accept thread
    acceptThread_ = std::thread(&TcpServer::acceptConnections, this);

    return true;
}

void TcpServer::stop() {
    if (!running_) {
        return;
    }

    running_ = false;

    // Close client socket
    if (clientSocket_ != INVALID_SOCKET) {
        shutdown(clientSocket_, 2); // SD_BOTH
        closeSocket(clientSocket_);
        clientSocket_ = INVALID_SOCKET;
    }

    // Close server socket
    if (serverSocket_ != INVALID_SOCKET) {
        closeSocket(serverSocket_);
        serverSocket_ = INVALID_SOCKET;
    }

    // Wait for threads to finish
    if (acceptThread_.joinable()) {
        acceptThread_.join();
    }
    if (receiveThread_.joinable()) {
        receiveThread_.join();
    }

    connected_ = false;
}

void TcpServer::acceptConnections() {
    while (running_) {
        struct sockaddr_in clientAddr;
        socklen_t clientAddrLen = sizeof(clientAddr);

        socket_t clientSock = accept(serverSocket_, (struct sockaddr*)&clientAddr, &clientAddrLen);

        if (clientSock == INVALID_SOCKET) {
#ifdef _WIN32
            int err = WSAGetLastError();
            if (err == WSAEWOULDBLOCK) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }
#else
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }
#endif
            if (running_) {
                if (errorCallback_) {
                    errorCallback_("Accept failed");
                }
            }
            break;
        }

        // Only one client at a time
        if (clientSocket_ != INVALID_SOCKET) {
            closeSocket(clientSock);
            continue;
        }

        clientSocket_ = clientSock;
        connected_ = true;

        // Start receive thread for this client
        receiveThread_ = std::thread(&TcpServer::receiveMessages, this);
    }
}

void TcpServer::receiveMessages() {
    char buffer[BUFFER_SIZE];
    receiveBuffer_.clear();

    while (running_ && clientSocket_ != INVALID_SOCKET) {
#ifdef _WIN32
        int bytesRead = recv(clientSocket_, buffer, BUFFER_SIZE - 1, 0);
#else
        ssize_t bytesRead = recv(clientSocket_, buffer, BUFFER_SIZE - 1, 0);
#endif

        if (bytesRead <= 0) {
            if (bytesRead == 0) {
                // Connection closed
                break;
            }
#ifdef _WIN32
            int err = WSAGetLastError();
            if (err == WSAEWOULDBLOCK) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                continue;
            }
#else
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                continue;
            }
#endif
            if (running_ && errorCallback_) {
                errorCallback_("Receive error");
            }
            break;
        }

        buffer[bytesRead] = '\0';
        receiveBuffer_.append(buffer, bytesRead);

        // Process DAP messages: Content-Length: <length>\r\n\r\n<content>
        while (!receiveBuffer_.empty()) {
            // Find Content-Length header
            const std::string headerPrefix = "Content-Length:";
            size_t headerPos = receiveBuffer_.find(headerPrefix);
            if (headerPos == std::string::npos) {
                break; // Not enough data yet
            }

            // Find the length value
            size_t lengthStart = headerPos + headerPrefix.length();
            size_t lengthEnd = receiveBuffer_.find("\r\n\r\n", lengthStart);
            if (lengthEnd == std::string::npos) {
                break; // Not enough data yet
            }

            // Parse length
            std::string lengthStr = receiveBuffer_.substr(lengthStart, lengthEnd - lengthStart);
            // Trim whitespace
            size_t nonSpace = lengthStr.find_first_not_of(" \t");
            if (nonSpace != std::string::npos) {
                lengthStr = lengthStr.substr(nonSpace);
            }
            size_t contentLength = std::stoul(lengthStr);

            // Check if we have the full content
            size_t contentStart = lengthEnd + 4; // Skip \r\n\r\n
            if (receiveBuffer_.length() < contentStart + contentLength) {
                break; // Not enough data yet
            }

            // Extract the message
            std::string message = receiveBuffer_.substr(contentStart, contentLength);
            receiveBuffer_.erase(0, contentStart + contentLength);

            // Call message callback
            if (messageCallback_) {
                messageCallback_(message);
            }
        }
    }

    // Client disconnected
    closeSocket(clientSocket_);
    clientSocket_ = INVALID_SOCKET;
    connected_ = false;
}

bool TcpServer::sendMessage(const std::string& message) {
    if (clientSocket_ == INVALID_SOCKET) {
        return false;
    }

    // Message should already include DAP protocol headers from serializeResponse/serializeEvent
    const std::string& fullMessage = message;

#ifdef _WIN32
    int totalSent = 0;
    while (totalSent < static_cast<int>(fullMessage.length())) {
        int sent = send(clientSocket_, fullMessage.c_str() + totalSent,
                       static_cast<int>(fullMessage.length()) - totalSent, 0);
        if (sent == SOCKET_ERROR) {
            return false;
        }
        totalSent += sent;
    }
#else
    ssize_t totalSent = 0;
    while (totalSent < static_cast<ssize_t>(fullMessage.length())) {
        ssize_t sent = send(clientSocket_, fullMessage.c_str() + totalSent,
                           static_cast<ssize_t>(fullMessage.length()) - totalSent, 0);
        if (sent < 0) {
            return false;
        }
        totalSent += sent;
    }
#endif

    return true;
}

} // namespace communication
} // namespace dap
