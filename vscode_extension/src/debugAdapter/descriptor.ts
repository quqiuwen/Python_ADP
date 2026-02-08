import * as vscode from 'vscode';
import * as path from 'path';
import * as fs from 'fs';
import { spawn, ChildProcess } from 'child_process';

/**
 * Debug Adapter Descriptor Factory
 *
 * Creates and manages the C++ debug adapter server.
 */
export class PythonDebugAdapterDescriptorFactory implements vscode.DebugAdapterDescriptorFactory {

    private serverProcess: ChildProcess | null = null;
    private serverPort: number = 0;
    private context: vscode.ExtensionContext;

    constructor(context: vscode.ExtensionContext) {
        this.context = context;
    }

    /**
     * Create the debug adapter descriptor
     *
     * This method is called when a debug session is starting.
     * We spawn the C++ server and return a socket descriptor.
     */
    async createDebugAdapterDescriptor(
        session: vscode.DebugSession,
        executable: vscode.DebugAdapterExecutable | undefined
    ): Promise<vscode.DebugAdapterDescriptor> {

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
    private getServerPath(): string | null {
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
    private startServer(serverPath: string): Promise<void> {
        return new Promise((resolve, reject) => {
            console.log('Starting C++ DAP server:', serverPath);

            // Spawn the server process
            this.serverProcess = spawn(serverPath, ['0'], {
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
    private stopServer() {
        if (this.serverProcess && !this.serverProcess.killed) {
            console.log('Stopping C++ DAP server...');
            this.serverProcess.kill();
            this.serverProcess = null;
        }
    }
}
