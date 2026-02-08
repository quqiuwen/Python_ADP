"use strict";
var __createBinding = (this && this.__createBinding) || (Object.create ? (function(o, m, k, k2) {
    if (k2 === undefined) k2 = k;
    var desc = Object.getOwnPropertyDescriptor(m, k);
    if (!desc || ("get" in desc ? !m.__esModule : desc.writable || desc.configurable)) {
      desc = { enumerable: true, get: function() { return m[k]; } };
    }
    Object.defineProperty(o, k2, desc);
}) : (function(o, m, k, k2) {
    if (k2 === undefined) k2 = k;
    o[k2] = m[k];
}));
var __setModuleDefault = (this && this.__setModuleDefault) || (Object.create ? (function(o, v) {
    Object.defineProperty(o, "default", { enumerable: true, value: v });
}) : function(o, v) {
    o["default"] = v;
});
var __importStar = (this && this.__importStar) || (function () {
    var ownKeys = function(o) {
        ownKeys = Object.getOwnPropertyNames || function (o) {
            var ar = [];
            for (var k in o) if (Object.prototype.hasOwnProperty.call(o, k)) ar[ar.length] = k;
            return ar;
        };
        return ownKeys(o);
    };
    return function (mod) {
        if (mod && mod.__esModule) return mod;
        var result = {};
        if (mod != null) for (var k = ownKeys(mod), i = 0; i < k.length; i++) if (k[i] !== "default") __createBinding(result, mod, k[i]);
        __setModuleDefault(result, mod);
        return result;
    };
})();
Object.defineProperty(exports, "__esModule", { value: true });
exports.PythonDebugAdapterDescriptorFactory = void 0;
const vscode = __importStar(require("vscode"));
const path = __importStar(require("path"));
const fs = __importStar(require("fs"));
const child_process_1 = require("child_process");
/**
 * Debug Adapter Descriptor Factory
 *
 * Creates and manages the C++ debug adapter server.
 */
class PythonDebugAdapterDescriptorFactory {
    constructor(context) {
        this.serverProcess = null;
        this.serverPort = 0;
        this.context = context;
    }
    /**
     * Create the debug adapter descriptor
     *
     * This method is called when a debug session is starting.
     * We spawn the C++ server and return a socket descriptor.
     */
    async createDebugAdapterDescriptor(session, executable) {
        console.log('Creating debug adapter for session:', session.configuration);
        // Get the server executable path
        const serverPath = this.getServerPath();
        if (!serverPath) {
            throw new Error('C++ DAP server executable not found. Please build the server first.');
        }
        // Start the server if not already running
        if (!this.serverProcess || this.serverProcess.killed) {
            await this.startServer(serverPath);
        }
        // Return a socket descriptor pointing to the server
        return new vscode.DebugAdapterServer(this.serverPort);
    }
    /**
     * Dispose of resources
     */
    dispose() {
        this.stopServer();
    }
    /**
     * Get the path to the C++ server executable
     */
    getServerPath() {
        const platform = process.platform;
        const extensionPath = this.context.extensionPath;
        // Try different possible locations for the server executable
        const possiblePaths = [
            // Built with build script (in resources)
            path.join(extensionPath, 'resources', 'python-dap-server'),
            path.join(extensionPath, 'resources', 'python-dap-server.exe'),
            // Development build directory
            path.join(extensionPath, '..', 'cpp_dap_server', 'install', 'bin', 'python-dap-server'),
            path.join(extensionPath, '..', 'cpp_dap_server', 'install', 'bin', 'python-dap-server.exe'),
            path.join(extensionPath, '..', 'cpp_dap_server', 'build', 'bin', 'python-dap-server'),
            path.join(extensionPath, '..', 'cpp_dap_server', 'build', 'bin', 'python-dap-server.exe'),
        ];
        for (const p of possiblePaths) {
            if (fs.existsSync(p)) {
                console.log('Found C++ DAP server at:', p);
                return p;
            }
        }
        console.error('C++ DAP server executable not found. Searched paths:', possiblePaths);
        return null;
    }
    /**
     * Start the C++ debug adapter server
     */
    startServer(serverPath) {
        return new Promise((resolve, reject) => {
            console.log('Starting C++ DAP server:', serverPath);
            // Spawn the server process
            this.serverProcess = (0, child_process_1.spawn)(serverPath, ['0'], {
                stdio: ['ignore', 'pipe', 'pipe'], // stdin=ignore, stdout=pipe, stderr=pipe
            });
            if (!this.serverProcess.pid) {
                reject(new Error('Failed to start server process'));
                return;
            }
            let output = '';
            let errorOutput = '';
            // Read stdout to get the port number
            this.serverProcess.stdout?.on('data', (data) => {
                const text = data.toString();
                output += text;
                // Look for the port in the output
                const portMatch = output.match(/listening on port (\d+)/);
                if (portMatch) {
                    this.serverPort = parseInt(portMatch[1], 10);
                    console.log('C++ DAP server listening on port:', this.serverPort);
                    resolve();
                }
            });
            // Handle stderr
            this.serverProcess.stderr?.on('data', (data) => {
                errorOutput += data.toString();
                console.error('Server stderr:', data.toString());
            });
            // Handle process exit
            this.serverProcess.on('error', (err) => {
                console.error('Server process error:', err);
                reject(err);
            });
            this.serverProcess.on('exit', (code, signal) => {
                console.log(`Server process exited with code ${code} and signal ${signal}`);
                this.serverProcess = null;
            });
            // Timeout if server doesn't start within 5 seconds
            setTimeout(() => {
                if (this.serverPort === 0) {
                    reject(new Error('Server did not report port number within timeout'));
                    this.stopServer();
                }
            }, 5000);
        });
    }
    /**
     * Stop the C++ debug adapter server
     */
    stopServer() {
        if (this.serverProcess && !this.serverProcess.killed) {
            console.log('Stopping C++ DAP server...');
            this.serverProcess.kill();
            this.serverProcess = null;
        }
    }
}
exports.PythonDebugAdapterDescriptorFactory = PythonDebugAdapterDescriptorFactory;
//# sourceMappingURL=descriptor.js.map