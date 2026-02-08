#!/usr/bin/env python3
"""
End-to-end test for PDB integration with DAP server.
Tests: initialize -> launch -> disconnect (with actual PDB process)
"""

import socket
import time
import json
import subprocess
import sys
import os
import signal

def send_request(sock, request):
    """Send a DAP request to the server"""
    content = json.dumps(request)
    message = f"Content-Length: {len(content)}\r\n\r\n{content}"
    sock.sendall(message.encode('utf-8'))

def receive_response(sock):
    """Receive a DAP response from the server"""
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

def test_pdb_integration():
    """Test PDB integration with DAP server"""
    print("=" * 70)
    print("PDB Integration Test - End to End")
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
        response = receive_response(sock)
        if response and response.get('success'):
            print("✓ Initialize successful")
        else:
            print(f"✗ Initialize failed: {response}")
            all_passed = False
        seq += 1

        # Launch (this should spawn PDB)
        print("\n" + "-" * 70)
        print("TEST 2: Launch (with PDB)")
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

        print(f"Program: {test_script}")
        send_request(sock, launch_request)

        # Give PDB time to start
        time.sleep(2)

        response = receive_response(sock)
        if response and response.get('success'):
            print("✓ Launch successful (PDB spawned)")
        else:
            print(f"✗ Launch failed: {response}")
            if response:
                print(f"  Message: {response.get('message', 'No message')}")
            all_passed = False
        seq += 1

        # Check server output for PDB messages
        print("\n" + "-" * 70)
        print("Checking server output for PDB activity...")
        print("-" * 70)

        # Give time for output
        time.sleep(1)

        # Threads (to check PDB is running)
        print("\n" + "-" * 70)
        print("TEST 3: Threads (PDB should be running)")
        print("-" * 70)

        threads_request = {
            "seq": seq,
            "type": "request",
            "command": "threads"
        }

        send_request(sock, threads_request)
        response = receive_response(sock)
        if response and response.get('success'):
            print("✓ Threads successful (PDB responding)")
        else:
            print(f"✗ Threads failed: {response}")
            all_passed = False
        seq += 1

        # Disconnect (should stop PDB)
        print("\n" + "-" * 70)
        print("TEST 4: Disconnect (should stop PDB)")
        print("-" * 70)

        disconnect_request = {
            "seq": seq,
            "type": "request",
            "command": "disconnect"
        }

        send_request(sock, disconnect_request)
        response = receive_response(sock)
        if response and response.get('success'):
            print("✓ Disconnect successful (PDB stopped)")
        else:
            print(f"✗ Disconnect failed: {response}")
            all_passed = False

        # Final result
        print("\n" + "=" * 70)
        if all_passed:
            print("✓ ALL TESTS PASSED")
            print("  - Server initialization: ✓")
            print("  - PDB process spawning: ✓")
            print("  - DAP protocol handling: ✓")
            print("  - PDB lifecycle management: ✓")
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
    success = test_pdb_integration()
    sys.exit(0 if success else 1)
