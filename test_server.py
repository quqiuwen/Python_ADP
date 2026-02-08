#!/usr/bin/env python3
"""
Simple test to verify the C++ DAP server starts and responds to initialize request.
"""

import socket
import time
import json

def send_request(sock, request):
    """Send a DAP request to the server"""
    content = json.dumps(request)
    message = f"Content-Length: {len(content)}\r\n\r\n{content}"
    sock.sendall(message.encode('utf-8'))

def receive_response(sock):
    """Receive a DAP response from the server"""
    # Read headers
    headers = b''
    while b'\r\n\r\n' not in headers:
        chunk = sock.recv(1)
        if not chunk:
            print("No more data while reading headers")
            return None
        headers += chunk

    print(f"[DEBUG] Headers: {headers}")

    # Parse Content-Length
    header_str = headers.decode('utf-8')
    for line in header_str.split('\r\n'):
        if line.startswith('Content-Length:'):
            length = int(line.split(':')[1].strip())
            print(f"[DEBUG] Content length: {length}")
            break
    else:
        print("[DEBUG] No Content-Length found")
        return None

    # Read content
    content = b''
    while len(content) < length:
        chunk = sock.recv(length - len(content))
        if not chunk:
            print(f"[DEBUG] No more data while reading content (got {len(content)}/{length})")
            return None
        content += chunk

    print(f"[DEBUG] Content: {content}")
    return json.loads(content.decode('utf-8'))

def test_server():
    # Start the server
    import subprocess
    server_process = subprocess.Popen(
        ['./vscode_extension/resources/python-dap-server', '0'],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True
    )

    # Wait for server to start and get port
    port = None
    for line in server_process.stdout:
        print(f"[SERVER] {line.strip()}")
        if 'listening on port' in line:
            port = int(line.split()[-1])
            break

    if not port:
        print("Failed to get server port")
        server_process.kill()
        return False

    print(f"Server is listening on port {port}")

    # Connect to server
    time.sleep(0.5)  # Give server time to fully start
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    try:
        sock.connect(('127.0.0.1', port))
        print("Connected to server")

        # Send initialize request
        seq = 1
        init_request = {
            "seq": seq,
            "type": "request",
            "command": "initialize"
        }

        print(f"Sending: {json.dumps(init_request)}")
        send_request(sock, init_request)

        # Receive response
        response = receive_response(sock)
        if response:
            print(f"Received: {json.dumps(response, indent=2)}")

            # Check if successful
            if response.get('success') and response.get('command') == 'initialize':
                print("\n✓ Server test PASSED!")
                print("  - Server started successfully")
                print("  - Accepted connection")
                print("  - Handled initialize request")
                print("  - Returned valid response")

                # Send disconnect to clean up
                disconnect_request = {
                    "seq": seq + 1,
                    "type": "request",
                    "command": "disconnect"
                }
                send_request(sock, disconnect_request)

                time.sleep(0.5)
                sock.close()
                server_process.wait(timeout=5)
                return True

        print("\n✗ Server test FAILED - unexpected response")
        return False

    except Exception as e:
        print(f"\n✗ Server test FAILED with error: {e}")
        import traceback
        traceback.print_exc()
        return False
    finally:
        sock.close()
        server_process.terminate()
        server_process.wait(timeout=5)

if __name__ == '__main__':
    import os
    os.chdir(os.path.dirname(os.path.abspath(__file__)))
    success = test_server()
    exit(0 if success else 1)
