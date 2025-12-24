#ifndef EXPRESSION_H
#define EXPRESSION_H

#include <stdbool.h>

// Represents the type of a value in the interpreter
typedef enum {
    TYPE_NIL,
    TYPE_NUM,
    TYPE_BOOL,
    TYPE_STR
} ValueType;

// Forward declaration
struct Value;

// A reference-counted string structure
typedef struct {
    int ref_count;
    char c_str[]; // Flexible array member
} StringValue;

// Represents a value, which can be a number, boolean, or string
typedef struct Value {
    ValueType type;
    union {
        double num;
        bool boolean;
        StringValue* str;
    } as;
} Value;

// Evaluates a mathematical expression string and returns the result as a Value.
Value evaluate_expression(const char* expression);

// Decrements the ref count of a value and frees it if the count is zero.
void free_value(Value value);

// Increments the ref count of a string value, or does nothing for other types.
Value copy_value(Value value);

#endif // EXPRESSION_H

