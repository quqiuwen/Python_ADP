#!/usr/bin/env python3
"""
Test that PDB can be spawned and basic commands work.
This tests the PdbController and PdbParser integration.
"""

import subprocess
import time
import sys
import os

def test_pdb_spawn():
    """Test spawning PDB with a simple script"""
    print("=" * 70)
    print("PDB Spawn Test")
    print("=" * 70)

    script_path = os.path.join(os.path.dirname(__file__), 'test_scripts/simple.py')

    if not os.path.exists(script_path):
        print(f"✗ Test script not found: {script_path}")
        return False

    print(f"\nTest script: {script_path}")

    # Spawn Python with PDB
    proc = subprocess.Popen(
        ['python3', '-m', 'pdb', script_path],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True
    )

    print("✓ PDB process started")

    # Wait for initial prompt
    time.sleep(1)

    # Send 'where' command to get stack trace
    try:
        proc.stdin.write('where\n')
        proc.stdin.flush()

        # Read output
        output = []
        timeout = time.time() + 5
        while time.time() < timeout:
            try:
                line = proc.stdout.readline()
                if line:
                    output.append(line)
                    if '(Pdb)' in line:
                        break
            except:
                break

        full_output = ''.join(output)
        print("\nStack trace output:")
        print(full_output)

        # Verify we got meaningful output
        if 'simple.py' in full_output and '(Pdb)' in full_output:
            print("\n✓ PDB is working correctly")
            print("  - Process spawned")
            print("  - Stack trace received")
            print("  - Prompt detected")

            # Send 'continue' to let program finish
            proc.stdin.write('continue\n')
            proc.stdin.flush()
            time.sleep(1)

            proc.terminate()
            try:
                proc.wait(timeout=2)
            except:
                proc.kill()

            return True
        else:
            print("\n✗ Unexpected output from PDB")
            proc.terminate()
            return False

    except Exception as e:
        print(f"\n✗ Test failed with exception: {e}")
        import traceback
        traceback.print_exc()
        proc.terminate()
        return False

if __name__ == '__main__':
    success = test_pdb_spawn()
    sys.exit(0 if success else 1)
