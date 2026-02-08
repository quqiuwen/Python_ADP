#!/usr/bin/env python3
"""
Comprehensive test script for Python DAP Debugger.
This script contains various debugging scenarios to test all debugger features.
"""

import time
import sys


def fibonacci(n):
    """Calculate Fibonacci number recursively"""
    if n <= 1:
        return n
    return fibonacci(n - 1) + fibonacci(n - 2)


def calculate_sum(numbers):
    """Calculate sum of a list of numbers"""
    total = 0
    for num in numbers:
        total += num
    return total


def process_data(data):
    """Process data with multiple operations"""
    # Step 1: Filter even numbers
    evens = [x for x in data if x % 2 == 0]

    # Step 2: Square each number
    squared = [x ** 2 for x in evens]

    # Step 3: Sum them up
    result = sum(squared)

    return result


class Calculator:
    """Simple calculator class"""

    def __init__(self, initial_value=0):
        self.value = initial_value
        self.history = []

    def add(self, operand):
        """Add a value"""
        self.history.append(f"Added {operand}")
        self.value += operand
        return self.value

    def multiply(self, operand):
        """Multiply by a value"""
        self.history.append(f"Multiplied by {operand}")
        self.value *= operand
        return self.value

    def get_value(self):
        """Get current value"""
        return self.value

    def get_history(self):
        """Get operation history"""
        return self.history


def test_basics():
    """Test basic variables and operations"""
    print("=== Testing Basics ===")

    # Basic types
    integer_var = 42
    float_var = 3.14
    string_var = "Hello, World!"
    bool_var = True

    # Collections
    list_var = [1, 2, 3, 4, 5]
    dict_var = {"name": "Test", "value": 123}
    tuple_var = (10, 20, 30)

    print(f"Integer: {integer_var}")
    print(f"Float: {float_var}")
    print(f"String: {string_var}")
    print(f"Boolean: {bool_var}")
    print(f"List: {list_var}")
    print(f"Dict: {dict_var}")
    print(f"Tuple: {tuple_var}")


def test_fibonacci():
    """Test Fibonacci with recursive calls"""
    print("\n=== Testing Fibonacci ===")

    result = fibonacci(10)
    print(f"Fibonacci(10) = {result}")

    return result


def test_list_operations():
    """Test various list operations"""
    print("\n=== Testing List Operations ===")

    numbers = [10, 20, 30, 40, 50]

    # Map operation
    doubled = [x * 2 for x in numbers]
    print(f"Doubled: {doubled}")

    # Filter operation
    evens = [x for x in numbers if x % 2 == 0]
    print(f"Evens: {evens}")

    # Reduce-like operation
    total = calculate_sum(numbers)
    print(f"Sum: {total}")

    return total


def test_class_instance():
    """Test class instance and methods"""
    print("\n=== Testing Class Instance ===")

    calc = Calculator(100)

    # Method calls
    calc.add(50)
    print(f"After add(50): {calc.get_value()}")

    calc.multiply(2)
    print(f"After multiply(2): {calc.get_value()}")

    history = calc.get_history()
    print(f"History: {history}")

    return calc


def test_loops():
    """Test different loop types"""
    print("\n=== Testing Loops ===")

    # For loop
    sum_result = 0
    for i in range(5):
        sum_result += i
    print(f"For loop sum: {sum_result}")

    # While loop
    count = 0
    while count < 3:
        count += 1
    print(f"While loop count: {count}")

    # Nested loops
    matrix = [[1, 2], [3, 4]]
    flat = []
    for row in matrix:
        for item in row:
            flat.append(item)
    print(f"Matrix flatten: {flat}")


def test_exception_handling():
    """Test exception handling"""
    print("\n=== Testing Exception Handling ===")

    try:
        result = 10 / 2
        print(f"Division successful: {result}")
    except ZeroDivisionError as e:
        print(f"Error: {e}")

    try:
        result = 10 / 0
        print(f"This won't print: {result}")
    except ZeroDivisionError as e:
        print(f"Caught expected error: {e}")


def test_string_operations():
    """Test string manipulations"""
    print("\n=== Testing String Operations ===")

    text = "Hello, World!"

    # Basic operations
    upper = text.upper()
    lower = text.lower()
    reversed_text = text[::-1]

    print(f"Original: {text}")
    print(f"Upper: {upper}")
    print(f"Lower: {lower}")
    print(f"Reversed: {reversed_text}")

    # Split and join
    words = text.split(", ")
    joined = "-".join(words)
    print(f"Split: {words}")
    print(f"Joined: {joined}")


def test_data_structures():
    """Test various data structures"""
    print("\n=== Testing Data Structures ===")

    # List comprehension
    squares = [x**2 for x in range(10)]
    print(f"Squares: {squares}")

    # Dictionary comprehension
    square_dict = {x: x**2 for x in range(5)}
    print(f"Square dict: {square_dict}")

    # Set operations
    set1 = {1, 2, 3, 4, 5}
    set2 = {4, 5, 6, 7, 8}
    intersection = set1 & set2
    union = set1 | set2
    print(f"Set1: {set1}")
    print(f"Set2: {set2}")
    print(f"Intersection: {intersection}")
    print(f"Union: {union}")


def test_file_like_output():
    """Test printing output (like file writes)"""
    print("\n=== Testing Output ===")

    messages = [
        "Starting program...",
        "Processing data...",
        "Calculating results...",
        "Done!"
    ]

    for msg in messages:
        print(msg)
        time.sleep(0.1)  # Small delay to see output in debugger

    return messages


def main():
    """Main function to run all tests"""
    print("=" * 60)
    print("Python DAP Debugger - Comprehensive Test Script")
    print("=" * 60)

    # Run all test functions
    test_basics()

    fib_result = test_fibonacci()

    list_sum = test_list_operations()

    calc = test_class_instance()

    test_loops()

    test_exception_handling()

    test_string_operations()

    test_data_structures()

    messages = test_file_like_output()

    # Final summary
    print("\n" + "=" * 60)
    print("Test Summary:")
    print("=" * 60)
    print(f"✓ Fibonacci result: {fib_result}")
    print(f"✓ List sum result: {list_sum}")
    print(f"✓ Calculator final value: {calc.get_value()}")
    print(f"✓ Total messages: {len(messages)}")
    print("=" * 60)
    print("\nAll tests completed successfully!")
    print("Set breakpoints at various functions to test stepping.")


if __name__ == "__main__":
    main()
