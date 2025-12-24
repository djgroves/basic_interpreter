#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <stdbool.h>

#include "expression.h"

extern Value numeric_variables[26];
extern Value string_variables[26];

typedef enum {
    TOKEN_VALUE,
    TOKEN_OPERATOR,
    TOKEN_LPAREN,
    TOKEN_RPAREN,
    TOKEN_VARIABLE_NUM,
    TOKEN_VARIABLE_STR
} TokenType;

typedef struct {
    TokenType type;
    union {
        Value value;
        char op[3];
        char var;
    };
} Token;

// --- Memory Management ---
void free_value(Value value) {
    if (value.type == TYPE_STR && value.as.str != NULL) {
        value.as.str->ref_count--;
        if (value.as.str->ref_count == 0) {
            free(value.as.str);
        }
    }
}

Value copy_value(Value value) {
    if (value.type == TYPE_STR && value.as.str != NULL) {
        value.as.str->ref_count++;
    }
    return value;
}

// --- Helper Functions ---
int get_precedence(const char* op) {
    if (strcmp(op, "=") == 0 || strcmp(op, "<>") == 0) return 0;
    if (strcmp(op, "+") == 0 || strcmp(op, "-") == 0) return 1;
    if (strcmp(op, "*") == 0 || strcmp(op, "/") == 0) return 2;
    if (strcmp(op, "^") == 0) return 3;
    return -1;
}

// --- Tokenizer ---
Token get_next_token(const char** expression) {
    Token token;
    const char* p = *expression;

    while (isspace(*p)) p++;

    if (*p == '\0') {
        token.type = TOKEN_OPERATOR; strcpy(token.op, ""); return token;
    }
    
    if (*p == '"') {
        p++;
        const char* start = p;
        while (*p != '"' && *p != '\0') p++;
        size_t len = p - start;
        if (len > 255) len = 255;
        StringValue* str_val = malloc(sizeof(StringValue) + len + 1);
        str_val->ref_count = 1;
        strncpy(str_val->c_str, start, len);
        str_val->c_str[len] = '\0';
        token.type = TOKEN_VALUE; token.value.type = TYPE_STR; token.value.as.str = str_val;
        if (*p == '"') p++;
        *expression = p;
        return token;
    }

    if (isupper(*p)) {
        if (*(p+1) == '$') {
            token.type = TOKEN_VARIABLE_STR; token.var = *p; *expression = p + 2;
        } else if (!isalpha(*(p+1))) {
            token.type = TOKEN_VARIABLE_NUM; token.var = *p; *expression = p + 1;
        } else {
             token.type = TOKEN_OPERATOR; strcpy(token.op, "?"); *expression = p + 1;
        }
        return token;
    }

    if (isdigit(*p) || *p == '.') {
        char* end;
        token.type = TOKEN_VALUE; token.value.type = TYPE_NUM; token.value.as.num = strtod(p, &end);
        *expression = end;
        return token;
    }
    
    if (p[0] == '<' && p[1] == '>') {
        token.type = TOKEN_OPERATOR; strcpy(token.op, "<>"); *expression = p + 2; return token;
    }
    if (*p == '+' || *p == '-' || *p == '*' || *p == '/' || *p == '^' || *p == '=') {
        token.type = TOKEN_OPERATOR; token.op[0] = *p; token.op[1] = '\0'; *expression = p + 1; return token;
    }
    if (*p == '(') {
        token.type = TOKEN_LPAREN; *expression = p + 1; return token;
    }
    if (*p == ')') {
        token.type = TOKEN_RPAREN; *expression = p + 1; return token;
    }
    
    token.type = TOKEN_OPERATOR; strcpy(token.op, "?"); *expression = p + 1; return token;
}

// --- Shunting-Yard ---
int shunting_yard(const char* expression, Token* output_queue) {
    Token op_stack[100]; int output_count = 0; int op_count = 0;
    Token token;
    while(1) {
        token = get_next_token(&expression);
        if (token.type == TOKEN_OPERATOR && strcmp(token.op, "") == 0) break;

        if (token.type == TOKEN_VALUE || token.type == TOKEN_VARIABLE_NUM || token.type == TOKEN_VARIABLE_STR) {
            output_queue[output_count++] = token;
        } else if (token.type == TOKEN_LPAREN) {
            op_stack[op_count++] = token;
        } else if (token.type == TOKEN_RPAREN) {
            while (op_count > 0 && op_stack[op_count - 1].type != TOKEN_LPAREN) output_queue[output_count++] = op_stack[--op_count];
            if (op_count == 0) return -1;
            op_count--;
        } else if (token.type == TOKEN_OPERATOR) {
            while (op_count > 0 && op_stack[op_count - 1].type == TOKEN_OPERATOR &&
                   ((strcmp(token.op, "^") != 0 && get_precedence(op_stack[op_count - 1].op) >= get_precedence(token.op)) ||
                    (strcmp(token.op, "^") == 0 && get_precedence(op_stack[op_count - 1].op) > get_precedence(token.op)))) {
                output_queue[output_count++] = op_stack[--op_count];
            }
            op_stack[op_count++] = token;
        } else { return -1; }
    }
    while (op_count > 0) {
        if (op_stack[op_count - 1].type == TOKEN_LPAREN) return -1;
        output_queue[output_count++] = op_stack[--op_count];
    }
    return output_count;
}

// --- RPN Evaluator ---
Value evaluate_rpn(Token* rpn_queue, int count) {
    Value value_stack[100]; int value_count = 0;
    Value error_val = { .type = TYPE_NIL };

    for (int i = 0; i < count; i++) {
        Token token = rpn_queue[i];
        if (token.type == TOKEN_VALUE) { value_stack[value_count++] = token.value; }
        else if (token.type == TOKEN_VARIABLE_NUM) { value_stack[value_count++] = copy_value(numeric_variables[token.var - 'A']); }
        else if (token.type == TOKEN_VARIABLE_STR) { value_stack[value_count++] = copy_value(string_variables[token.var - 'A']); }
        else if (token.type == TOKEN_OPERATOR) {
            if (value_count < 2) return error_val;
            Value right = value_stack[--value_count]; Value left = value_stack[--value_count];
            Value result = {.type = TYPE_NIL};

            if (strcmp(token.op, "+") == 0) {
                if (left.type == TYPE_NUM && right.type == TYPE_NUM) {
                    result.type = TYPE_NUM; result.as.num = left.as.num + right.as.num;
                } else if (left.type == TYPE_STR && right.type == TYPE_STR) {
                    size_t len_l = strlen(left.as.str->c_str); size_t len_r = strlen(right.as.str->c_str);
                    size_t total_len = len_l + len_r;
                    if (total_len > 255) total_len = 255;
                    StringValue* new_str = malloc(sizeof(StringValue) + total_len + 1);
                    new_str->ref_count = 1;
                    memcpy(new_str->c_str, left.as.str->c_str, len_l);
                    memcpy(new_str->c_str + len_l, right.as.str->c_str, total_len - len_l);
                    new_str->c_str[total_len] = '\0';
                    result.type = TYPE_STR; result.as.str = new_str;
                } else { fprintf(stderr, "Type Mismatch Error for +.\n"); free_value(left); free_value(right); return error_val; }
            } else if (strcmp(token.op, "=") == 0) {
                result.type = TYPE_BOOL;
                if (left.type == TYPE_NUM && right.type == TYPE_NUM) result.as.boolean = left.as.num == right.as.num;
                else if (left.type == TYPE_STR && right.type == TYPE_STR) result.as.boolean = strcmp(left.as.str->c_str, right.as.str->c_str) == 0;
                else result.as.boolean = false;
            } else if (strcmp(token.op, "<>") == 0) {
                result.type = TYPE_BOOL;
                 if (left.type == TYPE_NUM && right.type == TYPE_NUM) result.as.boolean = left.as.num != right.as.num;
                else if (left.type == TYPE_STR && right.type == TYPE_STR) result.as.boolean = strcmp(left.as.str->c_str, right.as.str->c_str) != 0;
                else result.as.boolean = true;
            } else {
                if (left.type != TYPE_NUM || right.type != TYPE_NUM) {
                    fprintf(stderr, "Type Mismatch Error.\n"); free_value(left); free_value(right); return error_val;
                }
                result.type = TYPE_NUM;
                if (strcmp(token.op, "-") == 0) result.as.num = left.as.num - right.as.num;
                else if (strcmp(token.op, "*") == 0) result.as.num = left.as.num * right.as.num;
                else if (strcmp(token.op, "/") == 0) result.as.num = left.as.num / right.as.num;
                else if (strcmp(token.op, "^") == 0) result.as.num = pow(left.as.num, right.as.num);
                else { free_value(left); free_value(right); return error_val; }
            }
            free_value(left); free_value(right);
            value_stack[value_count++] = result;
        }
    }
    if (value_count != 1) return error_val;
    return value_stack[0];
}

// --- Main Entry Point ---
Value evaluate_expression(const char* expression) {
    Token rpn_queue[200];
    int count = shunting_yard(expression, rpn_queue);
    if (count < 0) {
        fprintf(stderr, "Error: Invalid expression.\n");
        return (Value){ .type = TYPE_NIL };
    }
    Value result = evaluate_rpn(rpn_queue, count);
    return result;
}
