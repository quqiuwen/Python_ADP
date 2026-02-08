// This file will contain debug configuration schemas and validators
// For now, the schemas are defined in package.json

export interface LaunchConfiguration {
    type: string;
    request: 'launch' | 'attach';
    program: string;
    pythonPath?: string;
    cwd?: string;
    args?: string[];
    stopOnEntry?: boolean;
    showReturnValue?: boolean;
    console?: 'internalConsole' | 'integratedTerminal' | 'externalTerminal';
}

export interface AttachConfiguration {
    type: string;
    request: 'attach';
    port?: number;
    host?: string;
}

export type DebugConfiguration = LaunchConfiguration | AttachConfiguration;
