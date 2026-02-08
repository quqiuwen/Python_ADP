#!/usr/bin/env python3
"""
Simple test script for quick debugging tests.
Perfect for testing breakpoints, stepping, and variable inspection.
"""

def main():
    print("Starting debug session...")

    # Set breakpoint here
    x = 10
    y = 20

    # Set breakpoint here to test stepping
    result = x + y
    print(f"Result: {result}")

    # Test variable inspection
    data = {
        "name": "Test",
        "value": 42,
        "items": [1, 2, 3]
    }

    print(f"Data: {data}")
    print("Debug session complete!")

if __name__ == "__main__":
    main()
