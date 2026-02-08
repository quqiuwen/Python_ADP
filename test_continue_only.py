#!/usr/bin/env python3
"""
Minimal test for continue command to verify terminated event is sent.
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

def test_continue_with_terminated():
    """Test that continue sends terminated event when program completes"""
    print("=" * 70)
    print("Continue with Terminated Event Test")
    print("=" * 70)

    # Get test script path
    test_script = '/tmp/test_slow.py'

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

        # Launch WITHOUT stopOnEntry - program should run immediately
        print("\n" + "-" * 70)
        print("TEST 2: Launch (stopOnEntry=False)")
        print("-" * 70)

        launch_request = {
            "seq": seq,
            "type": "request",
            "command": "launch",
            "arguments": {
                "program": test_script,
                "pythonPath": "python3",
                "stopOnEntry": False
            }
        }

        send_request(sock, launch_request)
        msg = recv(sock, timeout=5)  # Longer timeout for launch
        if msg and msg.get('type') == 'response' and msg.get('success'):
            print("✓ Launch successful")
        else:
            print(f"✗ Launch failed: {msg}")
            all_passed = False
        seq += 1

        # Wait for program to complete and receive terminated event
        print("\n" + "-" * 70)
        print("TEST 3: Wait for Terminated Event")
        print("-" * 70)

        time.sleep(3)  # Wait for program to complete

        # Check for terminated event
        sock.settimeout(2)
        got_terminated = False
        try:
            while True:
                msg = receive_message(sock)
                if msg and msg.get('type') == 'event' and msg.get('event') == 'terminated':
                    print("✓ Terminated event received!")
                    got_terminated = True
                    break
                elif msg:
                    print(f"  Received: {msg.get('event', msg.get('command', 'unknown'))}")
        except socket.timeout:
            pass
        sock.settimeout(None)

        if not got_terminated:
            print("✗ No terminated event received")
            all_passed = False

        # Disconnect
        print("\n" + "-" * 70)
        print("TEST 4: Disconnect")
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
        if all_passed and got_terminated:
            print("✓ ALL TESTS PASSED")
            print("  - Terminated event sent on program completion: ✓")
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
    success = test_continue_with_terminated()
    sys.exit(0 if success else 1)
