#!/usr/bin/env python3
"""
Test script for breakpoint debugging.
Has clear breakpoints at specific lines for testing.
"""

def calculate(x, y):
    """Calculate sum"""
    result = x + y  # Breakpoint line 1
    return result

def multiply(x, y):
    """Calculate product"""
    result = x * y  # Breakpoint line 2
    return result

def main():
    a = 5
    b = 3

    # Test calculate
    sum_result = calculate(a, b)
    print(f"Sum: {sum_result}")

    # Test multiply
    product_result = multiply(a, b)
    print(f"Product: {product_result}")

    # Final calculation
    final = sum_result + product_result  # Breakpoint line 3
    print(f"Final: {final}")

if __name__ == "__main__":
    main()
