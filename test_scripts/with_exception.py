#!/usr/bin/env python3
"""Test script with exception for debugging"""

def divide(a, b):
    """Divide two numbers"""
    return a / b

def main():
    x = 10
    y = 0
    try:
        result = divide(x, y)
        print(f"Result: {result}")
    except ZeroDivisionError as e:
        print(f"Caught exception: {e}")

if __name__ == "__main__":
    main()
