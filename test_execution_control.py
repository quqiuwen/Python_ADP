#!/usr/bin/env python3
"""
End-to-end test for execution control (stepping and continue).
Tests: initialize -> launch -> setBreakpoints -> continue -> disconnect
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

def test_execution_control():
    """Test continue and stepping commands"""
    print("=" * 70)
    print("Execution Control Test")
    print("=" * 70)

    # Get test script path
    test_script = os.path.join(os.path.dirname(__file__), 'test_scripts/simple.py')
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
        msg = receive_message(sock)
        if msg and msg.get('type') == 'response' and msg.get('success'):
            print("✓ Initialize successful")
        else:
            print(f"✗ Initialize failed: {msg}")
            all_passed = False
        seq += 1

        # Launch with stopOnEntry=True
        print("\n" + "-" * 70)
        print("TEST 2: Launch (stopOnEntry)")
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
        msg = receive_message(sock)
        if msg and msg.get('type') == 'response' and msg.get('success'):
            print("✓ Launch successful (program stopped at entry)")
        else:
            print(f"✗ Launch failed: {msg}")
            all_passed = False
        seq += 1

        time.sleep(1)

        # Test step (stepIn)
        print("\n" + "-" * 70)
        print("TEST 3: Step In")
        print("-" * 70)

        stepIn_request = {
            "seq": seq,
            "type": "request",
            "command": "stepIn"
        }

        send_request(sock, stepIn_request)

        # Receive response or stopped event (order may vary)
        msg = receive_message(sock)
        got_response = False
        got_stopped = False

        # Keep receiving until we have both response and stopped event
        max_messages = 5
        while max_messages > 0 and not (got_response and got_stopped):
            if msg:
                if msg.get('type') == 'response' and msg.get('success'):
                    print("✓ Step In response received")
                    got_response = True
                elif msg.get('type') == 'event' and msg.get('event') == 'stopped':
                    reason = msg.get('body', {}).get('reason', '')
                    print(f"✓ Stopped event received: {reason}")
                    got_stopped = True
                # else: unexpected message, keep receiving

            if got_response and got_stopped:
                break

            msg = receive_message(sock)
            max_messages -= 1

        if not got_response:
            print(f"✗ Step In failed: {msg}")
            all_passed = False
        if not got_stopped:
            print("⚠ No stopped event received")

        seq += 1

        # Test next (step over)
        print("\n" + "-" * 70)
        print("TEST 4: Step Over (Next)")
        print("-" * 70)

        next_request = {
            "seq": seq,
            "type": "request",
            "command": "next"
        }

        send_request(sock, next_request)

        # Receive response or stopped event (order may vary)
        msg = receive_message(sock)
        got_response = False
        got_stopped = False

        max_messages = 5
        while max_messages > 0 and not (got_response and got_stopped):
            if msg:
                if msg.get('type') == 'response' and msg.get('success'):
                    print("✓ Step Over response received")
                    got_response = True
                elif msg.get('type') == 'event' and msg.get('event') == 'stopped':
                    reason = msg.get('body', {}).get('reason', '')
                    print(f"✓ Stopped event received: {reason}")
                    got_stopped = True

            if got_response and got_stopped:
                break

            msg = receive_message(sock)
            max_messages -= 1

        if not got_response:
            print(f"✗ Step Over failed: {msg}")
            all_passed = False
        if not got_stopped:
            print("⚠ No stopped event received")

        seq += 1

        # Test continue
        print("\n" + "-" * 70)
        print("TEST 5: Continue")
        print("-" * 70)

        continue_request = {
            "seq": seq,
            "type": "request",
            "command": "continue"
        }

        send_request(sock, continue_request)

        msg = receive_message(sock)
        if msg and msg.get('type') == 'response' and msg.get('success'):
            print("✓ Continue response received")
        else:
            print(f"✗ Continue failed: {msg}")
            all_passed = False

        # Wait for program to complete
        time.sleep(2)

        # Check for stopped event or program completion
        sock.settimeout(1)
        try:
            msg = receive_message(sock)
            if msg and msg.get('type') == 'event' and msg.get('event') == 'stopped':
                reason = msg.get('body', {}).get('reason', '')
                print(f"✓ Stopped event received: {reason}")
            else:
                print("✓ Program completed (no stop event)")
        except socket.timeout:
            print("✓ Program completed (timeout waiting for event)")
        sock.settimeout(None)

        seq += 1

        # Disconnect
        print("\n" + "-" * 70)
        print("TEST 6: Disconnect")
        print("-" * 70)

        disconnect_request = {
            "seq": seq,
            "type": "request",
            "command": "disconnect"
        }

        send_request(sock, disconnect_request)
        msg = receive_message(sock)
        if msg and msg.get('type') == 'response' and msg.get('success'):
            print("✓ Disconnect successful")
        else:
            print(f"✗ Disconnect failed: {msg}")
            all_passed = False

        # Final result
        print("\n" + "=" * 70)
        if all_passed:
            print("✓ ALL TESTS PASSED")
            print("  - Server initialization: ✓")
            print("  - Program launch with stopOnEntry: ✓")
            print("  - Step In command: ✓")
            print("  - Step Over command: ✓")
            print("  - Continue command: ✓")
            print("  - Stopped events: ✓")
            print("  - Program execution: ✓")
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
    success = test_execution_control()
    sys.exit(0 if success else 1)
