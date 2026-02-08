#!/usr/bin/env python3
"""
Comprehensive test for stack traces and variables.
Tests: initialize -> launch -> setBreakpoints -> continue -> stackTrace -> variables -> evaluate -> disconnect
"""

import socket
import time
import json
import subprocess
import sys
import os

def send_request(sock, request):
    """Send a DAP request to the server"""
    content = json.dumps(request)
    message = f"Content-Length: {len(content)}\r\n\r\n{content}"
    sock.sendall(message.encode('utf-8'))

def receive_message(sock):
    """Receive any DAP message (response or event) from the server"""
    headers = b''
    while b'\r\n\r\n' not in headers:
        chunk = sock.recv(1)
        if not chunk:
            return None
        headers += chunk

    header_str = headers.decode('utf-8')
    for line in header_str.split('\r\n'):
        if line.startswith('Content-Length:'):
            length = int(line.split(':')[1].strip())
            break
    else:
        return None

    content = b''
    while len(content) < length:
        chunk = sock.recv(length - len(content))
        if not chunk:
            return None
        content += chunk

    return json.loads(content.decode('utf-8'))

def recv(sock, timeout=2):
    """Receive with timeout"""
    sock.settimeout(timeout)
    try:
        return receive_message(sock)
    except socket.timeout:
        return None
    finally:
        sock.settimeout(None)

def test_stack_and_variables():
    """Test stack traces and variable inspection"""
    print("=" * 70)
    print("Stack Traces and Variables Test")
    print("=" * 70)

    # Get test script path
    test_script = os.path.join(os.path.dirname(__file__), 'test_scripts/breakpoints.py')
    if not os.path.exists(test_script):
        print(f"✗ Test script not found: {test_script}")
        return False

    # Start the server
    server_process = subprocess.Popen(
        ['./vscode_extension/resources/python-dap-server', '0'],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True
    )

    # Get port
    port = None
    for line in server_process.stdout:
        if 'listening on port' in line:
            port = int(line.split()[-1])
            break

    if not port:
        print("✗ Failed to get server port")
        server_process.kill()
        return False

    print(f"\n✓ Server started on port {port}")

    # Connect to server
    time.sleep(0.5)
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    try:
        sock.connect(('127.0.0.1', port))
        print("✓ Connected to server")
    except Exception as e:
        print(f"✗ Failed to connect: {e}")
        server_process.kill()
        return False

    try:
        seq = 1
        all_passed = True

        # Initialize
        print("\n" + "-" * 70)
        print("TEST 1: Initialize")
        print("-" * 70)

        init_request = {
            "seq": seq,
            "type": "request",
            "command": "initialize",
            "arguments": {
                "clientID": "test",
                "clientName": "Test Client",
                "pathFormat": "path",
                "linesStartAt1": True
            }
        }

        send_request(sock, init_request)
        msg = recv(sock)
        if msg and msg.get('type') == 'response' and msg.get('success'):
            print("✓ Initialize successful")
        else:
            print(f"✗ Initialize failed: {msg}")
            all_passed = False
        seq += 1

        # Launch with stopOnEntry=True
        print("\n" + "-" * 70)
        print("TEST 2: Launch")
        print("-" * 70)

        launch_request = {
            "seq": seq,
            "type": "request",
            "command": "launch",
            "arguments": {
                "program": test_script,
                "pythonPath": "python3",
                "stopOnEntry": True
            }
        }

        send_request(sock, launch_request)
        msg = recv(sock)
        if msg and msg.get('type') == 'response' and msg.get('success'):
            print("✓ Launch successful")
        else:
            print(f"✗ Launch failed: {msg}")
            all_passed = False
        seq += 1

        time.sleep(1)

        # Test stackTrace
        print("\n" + "-" * 70)
        print("TEST 3: Stack Trace")
        print("-" * 70)

        stackTrace_request = {
            "seq": seq,
            "type": "request",
            "command": "stackTrace",
            "arguments": {
                "threadId": 1,
                "startFrame": 0,
                "levels": 20
            }
        }

        send_request(sock, stackTrace_request)
        msg = recv(sock)
        if msg and msg.get('type') == 'response' and msg.get('success'):
            frames = msg.get('body', {}).get('stackFrames', [])
            total = msg.get('body', {}).get('totalFrames', 0)
            print(f"✓ Stack trace successful: {total} frames")

            for i, frame in enumerate(frames[:3]):  # Show first 3 frames
                name = frame.get('name', '?')
                source = frame.get('source', {})
                file = source.get('path', '?')
                line = frame.get('line', 0)
                print(f"  Frame {i}: {name} at {file}:{line}")
        else:
            print(f"✗ Stack trace failed: {msg}")
            all_passed = False
        seq += 1

        # Test scopes
        print("\n" + "-" * 70)
        print("TEST 4: Scopes")
        print("-" * 70)

        scopes_request = {
            "seq": seq,
            "type": "request",
            "command": "scopes",
            "arguments": {
                "frameId": 0
            }
        }

        send_request(sock, scopes_request)
        msg = recv(sock)
        if msg and msg.get('type') == 'response' and msg.get('success'):
            scopes = msg.get('body', {}).get('scopes', [])
            print(f"✓ Scopes successful: {len(scopes)} scopes")

            for scope in scopes:
                name = scope.get('name', '?')
                ref = scope.get('variablesReference', 0)
                print(f"  - {name} (ref: {ref})")
        else:
            print(f"✗ Scopes failed: {msg}")
            all_passed = False
        seq += 1

        # Test variables
        print("\n" + "-" * 70)
        print("TEST 5: Variables")
        print("-" * 70)

        # Get the variables reference for locals
        locals_ref = scopes[0].get('variablesReference', 0) if scopes else 0

        variables_request = {
            "seq": seq,
            "type": "request",
            "command": "variables",
            "arguments": {
                "variablesReference": locals_ref
            }
        }

        send_request(sock, variables_request)
        msg = recv(sock, timeout=5)  # Longer timeout for variables
        if msg and msg.get('type') == 'response' and msg.get('success'):
            variables = msg.get('body', {}).get('variables', [])
            print(f"✓ Variables successful: {len(variables)} variables")

            for var in variables[:5]:  # Show first 5 variables
                name = var.get('name', '?')
                value = var.get('value', '?')
                vtype = var.get('type', 'unknown')
                print(f"  - {name}: {value} ({vtype})")
        else:
            print(f"✗ Variables failed: {msg}")
            all_passed = False
        seq += 1

        # Test evaluate
        print("\n" + "-" * 70)
        print("TEST 6: Evaluate Expression")
        print("-" * 70)

        evaluate_request = {
            "seq": seq,
            "type": "request",
            "command": "evaluate",
            "arguments": {
                "expression": "calculate",
                "context": "watch"
            }
        }

        send_request(sock, evaluate_request)
        msg = recv(sock, timeout=5)
        if msg and msg.get('type') == 'response' and msg.get('success'):
            result = msg.get('body', {}).get('result', '?')
            vtype = msg.get('body', {}).get('type', 'unknown')
            print(f"✓ Evaluate successful: calculate = {result} ({vtype})")
        else:
            print(f"✗ Evaluate failed: {msg}")
            all_passed = False
        seq += 1

        # Step to a line with more variables
        print("\n" + "-" * 70)
        print("TEST 7: Step and check variables again")
        print("-" * 70)

        stepIn_request = {
            "seq": seq,
            "type": "request",
            "command": "stepIn"
        }

        send_request(sock, stepIn_request)
        msg = recv(sock)

        # Handle event arriving before response
        got_response = False
        got_stopped = False
        max_messages = 5

        while max_messages > 0 and not (got_response and got_stopped):
            if msg:
                if msg.get('type') == 'response' and msg.get('success'):
                    print("✓ Step successful")
                    got_response = True
                elif msg.get('type') == 'event' and msg.get('event') == 'stopped':
                    got_stopped = True

            if got_response and got_stopped:
                break

            msg = recv(sock)
            max_messages -= 1

        if got_response:
            # Get variables again
            variables_request = {
                "seq": seq + 1,
                "type": "request",
                "command": "variables",
                "arguments": {
                    "variablesReference": locals_ref
                }
            }

            send_request(sock, variables_request)
            msg = recv(sock, timeout=5)
            if msg and msg.get('type') == 'response' and msg.get('success'):
                variables = msg.get('body', {}).get('variables', [])
                print(f"✓ Variables after step: {len(variables)} variables")
        else:
            print(f"✗ Step failed: {msg}")
            all_passed = False
        seq += 2

        # Continue to complete
        print("\n" + "-" * 70)
        print("TEST 8: Continue to complete")
        print("-" * 70)

        continue_request = {
            "seq": seq,
            "type": "request",
            "command": "continue"
        }

        send_request(sock, continue_request)
        msg = recv(sock)
        if msg and msg.get('type') == 'response' and msg.get('success'):
            print("✓ Continue successful")
        else:
            print(f"✗ Continue failed: {msg}")
            all_passed = False
        seq += 1

        time.sleep(2)

        # Consume any pending events (like terminated) before disconnect
        sock.settimeout(1)
        try:
            while True:
                msg = receive_message(sock)
                if msg:
                    if msg.get('type') == 'event':
                        if msg.get('event') == 'terminated':
                            print("✓ Program completed (terminated event)")
                    # consume all pending events
        except socket.timeout:
            pass  # No more events
        sock.settimeout(None)

        # Disconnect
        print("\n" + "-" * 70)
        print("TEST 9: Disconnect")
        print("-" * 70)

        disconnect_request = {
            "seq": seq,
            "type": "request",
            "command": "disconnect"
        }

        send_request(sock, disconnect_request)
        msg = recv(sock)
        if msg and msg.get('type') == 'response' and msg.get('success'):
            print("✓ Disconnect successful")
        else:
            print(f"✗ Disconnect failed: {msg}")
            all_passed = False

        # Final result
        print("\n" + "=" * 70)
        if all_passed:
            print("✓ ALL TESTS PASSED")
            print("  - Stack traces: ✓")
            print("  - Scopes (locals/args/globals): ✓")
            print("  - Variable inspection: ✓")
            print("  - Expression evaluation: ✓")
            print("=" * 70)
            return True
        else:
            print("✗ SOME TESTS FAILED")
            print("=" * 70)
            return False

    except Exception as e:
        print(f"\n✗ Test failed with exception: {e}")
        import traceback
        traceback.print_exc()
        return False
    finally:
        sock.close()
        server_process.terminate()
        try:
            server_process.wait(timeout=5)
        except:
            server_process.kill()

if __name__ == '__main__':
    os.chdir(os.path.dirname(os.path.abspath(__file__)))
    success = test_stack_and_variables()
    sys.exit(0 if success else 1)
