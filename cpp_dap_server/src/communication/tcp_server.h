#pragma once

#include <string>
#include <functional>
#include <memory>
#include <thread>
#include <atomic>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    typedef SOCKET socket_t;
    typedef int socklen_t;
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <fcntl.h>
    typedef int socket_t;
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
#endif

namespace dap {

namespace communication {

/**
 * @brief Message callback function type
 *
 * Called when a complete message is received from the client.
 * Parameters: message content (JSON string)
 */
using MessageCallback = std::function<void(const std::string&)>;

/**
 * @brief Error callback function type
 *
 * Called when an error occurs.
 * Parameters: error message
 */
using ErrorCallback = std::function<void(const std::string&)>;

/**
 * @brief TCP Server for DAP communication
 *
 * Implements a TCP server that accepts connections from VSCode
 * and handles DAP protocol messages over the socket.
 *
 * Cross-platform implementation supporting:
 * - Windows (Winsock)
 * - macOS/Linux (POSIX sockets)
 */
class TcpServer {
public:
    /**
     * @brief Construct a new Tcp Server object
     *
     * @param port Port to listen on (0 for auto-assignment)
     * @param host Host to bind to (default: "127.0.0.1")
     */
    explicit TcpServer(int port = 0, const std::string& host = "127.0.0.1");

    /**
     * @brief Destroy the Tcp Server object
     *
     * Stops the server and cleans up resources.
     */
    ~TcpServer();

    // Non-copyable, non-movable
    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;
    TcpServer(TcpServer&&) = delete;
    TcpServer& operator=(TcpServer&&) = delete;

    /**
     * @brief Start the TCP server
     *
     * Begins listening for incoming connections.
     * Returns true if successful, false otherwise.
     *
     * @return true Server started successfully
     * @return false Failed to start server
     */
    bool start();

    /**
     * @brief Stop the TCP server
     *
     * Stops accepting new connections and closes existing connections.
     */
    void stop();

    /**
     * @brief Send a message to the connected client
     *
     * Formats the message according to DAP protocol:
     * Content-Length: <length>\r\n\r\n<content>
     *
     * @param message JSON message content
     * @return true Message sent successfully
     * @return false Failed to send message
     */
    bool sendMessage(const std::string& message);

    /**
     * @brief Get the actual port the server is listening on
     *
     * Useful when port 0 is specified for auto-assignment.
     *
     * @return int Port number, or -1 if server not started
     */
    int getPort() const { return port_; }

    /**
     * @brief Check if the server is running
     *
     * @return true Server is running
     * @return false Server is not running
     */
    bool isRunning() const { return running_; }

    /**
     * @brief Check if a client is connected
     *
     * @return true Client is connected
     * @return false No client connected
     */
    bool isConnected() const { return clientSocket_ != INVALID_SOCKET; }

    /**
     * @brief Set the message callback
     *
     * Called when a complete DAP message is received.
     *
     * @param callback Function to call with received messages
     */
    void setMessageCallback(MessageCallback callback) {
        messageCallback_ = std::move(callback);
    }

    /**
     * @brief Set the error callback
     *
     * Called when an error occurs.
     *
     * @param callback Function to call with errors
     */
    void setErrorCallback(ErrorCallback callback) {
        errorCallback_ = std::move(callback);
    }

private:
    /**
     * @brief Initialize socket library
     *
     * Windows requires WSAStartup, macOS/Linux don't need initialization.
     */
    bool initializeSocketLib();

    /**
     * @brief Cleanup socket library
     *
     * Windows requires WSACleanup.
     */
    void cleanupSocketLib();

    /**
     * @brief Accept client connections in a separate thread
     */
    void acceptConnections();

    /**
     * @brief Receive messages from the connected client
     */
    void receiveMessages();

    /**
     * @brief Close a socket
     *
     * Cross-platform socket closing.
     *
     * @param sock Socket to close
     */
    void closeSocket(socket_t sock);

    /**
     * @brief Set socket to non-blocking mode
     *
     * @param sock Socket to configure
     * @return true Successfully set to non-blocking
     * @return false Failed to set non-blocking
     */
    bool setNonBlocking(socket_t sock);

private:
    int port_;                              ///< Port number server listens on
    std::string host_;                      ///< Host address to bind to
    socket_t serverSocket_;                 ///< Server listening socket
    socket_t clientSocket_;                 ///< Connected client socket
    std::atomic<bool> running_;             ///< Server running flag
    std::atomic<bool> connected_;           ///< Client connected flag

    std::thread acceptThread_;              ///< Thread accepting connections
    std::thread receiveThread_;             ///< Thread receiving messages

    MessageCallback messageCallback_;       ///< Callback for received messages
    ErrorCallback errorCallback_;           ///< Callback for errors

    std::string receiveBuffer_;             ///< Buffer for received data
    static const size_t BUFFER_SIZE = 8192; ///< Receive buffer size

#ifdef _WIN32
    bool wsInitialized_;                    ///< Winsock initialized flag
#endif
};

} // namespace communication
} // namespace dap
