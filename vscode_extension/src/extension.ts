import * as vscode from 'vscode';
import { PythonDebugAdapterDescriptorFactory } from './debugAdapter/descriptor';

/**
 * Activate the extension
 */
export function activate(context: vscode.ExtensionContext) {
    console.log('Python Debug Extension (C++ DAP) is now active!');

    // Register the debug adapter descriptor factory
    const factory = new PythonDebugAdapterDescriptorFactory(context);
    context.subscriptions.push(
        vscode.debug.registerDebugAdapterDescriptorFactory('python-cpp-dap', factory)
    );

    console.log('Debug adapter descriptor factory registered for "python-cpp-dap"');
}

/**
 * Deactivate the extension
 */
export function deactivate() {
    console.log('Python Debug Extension (C++ DAP) is deactivating...');
    return undefined;
}
