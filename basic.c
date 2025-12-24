#include <stdio.h>
#include <stdlib.h> // For strdup, atoi, etc.
#include <string.h> // For strlen, strtok, etc.
#include <ctype.h>
#include <signal.h>
#include <unistd.h> // For write(), STDOUT_FILENO, usleep
#include <strings.h> // For strcasecmp
#include <stdbool.h>

#include <readline/readline.h>
#include <readline/history.h>

#include "expression.h"
#include <math.h>

// --- Globals ---

// Used to interrupt a running program (e.g., via CTRL-C)
volatile sig_atomic_t interrupted = 0;

// Global variable storage
Value numeric_variables[26];
Value string_variables[26];

// Simple storage for the BASIC program lines
#define MAX_LINES 65536
char* program_lines[MAX_LINES] = {NULL};

// Stack for REPEAT...UNTIL loops
#define MAX_LOOP_STACK 50
int repeat_stack[MAX_LOOP_STACK];
int repeat_sp = 0;


// --- Forward Declarations ---
void execute_line(char *line, int *pc);
void run_program();
void print_value(Value value);

// --- Initialization ---
void initialize_variables() {
    for (int i = 0; i < 26; i++) {
        numeric_variables[i].type = TYPE_NIL;
        string_variables[i].type = TYPE_NIL;
    }
}


// --- Signal Handling ---

void sigint_handler(int sig) {
    interrupted = 1;
    // We can't use printf in a signal handler, but this write is safe.
    write(STDOUT_FILENO, "\nInterrupted!\n", 14);
}


// --- Utility Functions ---

void print_value(Value value) {
    switch (value.type) {
        case TYPE_NIL:
            printf("NIL");
            break;
        case TYPE_NUM:
            printf("%g", value.as.num);
            break;
        case TYPE_BOOL:
            printf(value.as.boolean ? "TRUE" : "FALSE");
            break;
        case TYPE_STR:
            printf("%s", value.as.str->c_str);
            break;
    }
}

// Trim leading and trailing whitespace from a string
char *trim(char *str) {
    char *end;
    while (isspace((unsigned char)*str)) str++;
    if (*str == 0) return str;
    end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--;
    end[1] = '\0';
    return str;
}


// --- Main Interpreter Logic ---

// Processes a single line of input from the user
void process_line(char *line) {
    char *trimmed_line = trim(line);
    if (strlen(trimmed_line) == 0) {
        return;
    }

    // Check if it's a command or a program line
    char *ptr = trimmed_line;
    while (isdigit(*ptr)) {
        ptr++;
    }
    // If the line starts with a number, it's a program line to be stored
    if (ptr > trimmed_line && (*ptr == ' ' || *ptr == '\0')) {
        int line_num = atoi(trimmed_line);
        if (line_num >= 0 && line_num < MAX_LINES) {
            // If the rest of the line is empty, delete the line
            char* statement = trim(ptr);
            if (strlen(statement) == 0) {
                 if(program_lines[line_num]) {
                    free(program_lines[line_num]);
                    program_lines[line_num] = NULL;
                    printf("Line %d deleted.\n", line_num);
                 }
            } else {
                if (program_lines[line_num] != NULL) {
                    free(program_lines[line_num]);
                }
                program_lines[line_num] = strdup(trimmed_line); // Store the entire line
            }
        } else {
            fprintf(stderr, "Error: Line number out of range (0-%u).\n", MAX_LINES - 1);
        }
    } else {
        // Otherwise, execute it as a direct command
        int dummy_pc = 0; // Not used for direct commands
        execute_line(trimmed_line, &dummy_pc);
    }
}

// Executes a single statement
void execute_single_statement(char *statement, int *pc) {
    if (interrupted) return;

    char *trimmed_statement = trim(statement);
    if (strlen(trimmed_statement) == 0) return;
    
    char *command = trimmed_statement;
    char *first_space = strpbrk(trimmed_statement, " \t");
    char *arg = NULL;
    if (first_space) { *first_space = '\0'; arg = trim(first_space + 1); }
    if (command == NULL || *command == '\0') return;

    if (strcasecmp(command, "LET") == 0 || (arg && arg[0] == '=' && isupper(command[0]))) {
        char *var_name, *expression;
        if (strcasecmp(command, "LET") == 0) {
            char* saveptr;
            var_name = strtok_r(arg, "=", &saveptr);
            expression = strtok_r(NULL, "\n", &saveptr);
        } else {
            var_name = command;
            expression = trim(arg + 1);
        }

        if (var_name && expression) {
            var_name = trim(var_name);
            int len = strlen(var_name);
            if (len > 0 && isupper(var_name[0])) {
                Value result = evaluate_expression(expression);
                if (var_name[len-1] == '$') {
                    if (result.type != TYPE_STR && result.type != TYPE_NIL) {
                        fprintf(stderr, "Type Mismatch Error.\n"); free_value(result);
                    } else {
                        free_value(string_variables[var_name[0] - 'A']);
                        string_variables[var_name[0] - 'A'] = result;
                    }
                } else {
                    if (result.type != TYPE_NUM && result.type != TYPE_NIL) {
                        fprintf(stderr, "Type Mismatch Error.\n"); free_value(result);
                    } else {
                         free_value(numeric_variables[var_name[0] - 'A']);
                         numeric_variables[var_name[0] - 'A'] = result;
                    }
                }
            } else { fprintf(stderr, "Syntax Error in assignment.\n"); }
        } else { fprintf(stderr, "Syntax Error in assignment.\n"); }
        return;
    }
    
    if (strcasecmp(command, "PRINT") == 0) {
        if (arg && *arg != '\0') {
            bool trailing_semicolon = false;
            char* end = arg + strlen(arg) - 1;
            while (end >= arg && isspace((unsigned char)*end)) end--;
            if (end >= arg && *end == ';') { trailing_semicolon = true; *end = '\0'; }
            char* saveptr;
            char* expression = strtok_r(arg, ";", &saveptr);
            while (expression != NULL) {
                Value result = evaluate_expression(expression);
                print_value(result);
                free_value(result);
                expression = strtok_r(NULL, ";", &saveptr);
            }
            if (!trailing_semicolon) printf("\n");
        } else { printf("\n"); }
    } else if (strcasecmp(command, "INPUT") == 0) {
        if (arg && strlen(arg) > 0 && isupper(arg[0])) {
             int len = strlen(arg);
             bool is_string_var = (arg[len-1] == '$');
             char* input_line = readline("");
             if (input_line) {
                Value result = evaluate_expression(input_line);
                if (is_string_var) {
                     if (result.type != TYPE_STR) { fprintf(stderr, "Type Mismatch.\n"); free_value(result); }
                     else {
                        free_value(string_variables[arg[0] - 'A']);
                        string_variables[arg[0] - 'A'] = result;
                     }
                } else {
                     if (result.type != TYPE_NUM) { fprintf(stderr, "Type Mismatch.\n"); free_value(result); }
                     else {
                        free_value(numeric_variables[arg[0] - 'A']);
                        numeric_variables[arg[0] - 'A'] = result;
                     }
                }
                free(input_line);
             }
        } else { fprintf(stderr, "Syntax Error: INPUT requires a variable.\n"); }
    } else if (strcasecmp(command, "RUN") == 0) { run_program();
    } else if (strcasecmp(command, "REPEAT") == 0) {
        if (repeat_sp >= MAX_LOOP_STACK) { fprintf(stderr, "Error: Loop stack overflow.\n"); interrupted = 1; }
        else { repeat_stack[repeat_sp++] = *pc; }
    } else if (strcasecmp(command, "UNTIL") == 0) {
        if (repeat_sp == 0) { fprintf(stderr, "Error: UNTIL without REPEAT.\n"); interrupted = 1; }
        else {
            Value result = evaluate_expression(arg);
            bool should_loop = false;
            if (result.type == TYPE_BOOL) should_loop = !result.as.boolean;
            else if (result.type == TYPE_NUM) should_loop = (result.as.num == 0);
            else { fprintf(stderr, "Type Mismatch Error: UNTIL.\n"); interrupted = 1; }
            free_value(result);
            if (should_loop) *pc = repeat_stack[repeat_sp - 1];
            else repeat_sp--;
        }
    } else if (strcasecmp(command, "LIST") == 0) {
        for (int i = 0; i < MAX_LINES; i++) if (program_lines[i]) printf("%s\n", program_lines[i]);
    } else if (strcasecmp(command, "DELETE") == 0) {
        if (arg) {
            char* saveptr;
            char* start_str = strtok_r(arg, ",", &saveptr);
            char* end_str = strtok_r(NULL, ",", &saveptr);
            if (start_str && end_str) {
                int start_line = atoi(start_str);
                int end_line = atoi(end_str);
                if (start_line >= 0 && end_line < MAX_LINES && start_line <= end_line) {
                    for (int i = start_line; i <= end_line; i++) {
                        if (program_lines[i] != NULL) { free(program_lines[i]); program_lines[i] = NULL; }
                    }
                } else { fprintf(stderr, "Error: Invalid line range (0-%u) for DELETE.\n", MAX_LINES - 1); }
            } else { fprintf(stderr, "Syntax Error: DELETE requires start,end line numbers.\n"); }
        } else { fprintf(stderr, "Syntax Error: DELETE requires arguments.\n"); }
    } else if (strcasecmp(command, "RENUMBER") == 0) {
        int start = 10, step = 10;
        if (arg) {
             char* saveptr;
            char* start_str = strtok_r(arg, ",", &saveptr);
            char* step_str = strtok_r(NULL, ",", &saveptr);
            if (start_str) start = atoi(start_str);
            if (step_str) step = atoi(step_str);
        }
        
        char* statements_in_order[MAX_LINES]; int stmt_count = 0;
        for (int i = 0; i < MAX_LINES; i++) {
            if (program_lines[i] != NULL) {
                char* old_line = program_lines[i]; char* stmt_part = old_line;
                while(isdigit(*stmt_part)) stmt_part++;
                statements_in_order[stmt_count++] = strdup(trim(stmt_part));
            }
        }
        if (start + (long)(stmt_count - 1) * step >= MAX_LINES) {
            fprintf(stderr, "Error: RENUMBER would exceed max line number (%u).\n", MAX_LINES - 1);
            for (int i = 0; i < stmt_count; i++) free(statements_in_order[i]);
            return;
        }
        for (int i = 0; i < MAX_LINES; i++) { if (program_lines[i] != NULL) { free(program_lines[i]); program_lines[i] = NULL; } }
        int current_line = start;
        for (int i = 0; i < stmt_count; i++) {
            char new_line_str[2048];
            snprintf(new_line_str, sizeof(new_line_str), "%d %s", current_line, statements_in_order[i]);
            program_lines[current_line] = strdup(new_line_str);
            current_line += step;
            free(statements_in_order[i]);
        }
        printf("Program renumbered.\n");
    } else {
        fprintf(stderr, "Error: Unknown command '%s'.\n", command);
    }
}

// Executes a full line, potentially containing multiple statements separated by ':'
void execute_line(char *line, int *pc) {
    if (interrupted) return;

    char *actual_source_line_content = line;
    
    if (isdigit(line[0])) {
        char *ptr = line;
        while (isdigit(*ptr)) {
            ptr++;
        }
        actual_source_line_content = trim(ptr);
    }

    // Find 'REM' and truncate the line there. strcasestr is a GNU extension.
    char* rem_ptr = strcasestr(actual_source_line_content, "REM");
    if (rem_ptr) {
        // Ensure it's a whole word, not part of "PREMIUM" etc.
        // A simple check: preceded by start-of-string or non-alphanumeric.
        if (rem_ptr == actual_source_line_content || !isalnum((unsigned char)rem_ptr[-1])) {
            *rem_ptr = '\0';
        }
    }

    char *saveptr1;
    char *sub_statement_token = strtok_r(actual_source_line_content, ":", &saveptr1);
    while (sub_statement_token != NULL) {
        execute_single_statement(sub_statement_token, pc);
        if (interrupted) return;
        sub_statement_token = strtok_r(NULL, ":", &saveptr1);
    }
}

// Executes the stored program
void run_program() {
    interrupted = 0;
    repeat_sp = 0; // Clear loop stack
    printf("-- Running --\n");

    int pc = 0;
    while (pc < MAX_LINES && !interrupted) {
        if (program_lines[pc] != NULL) {
            char *line_copy = strdup(program_lines[pc]);
            execute_line(line_copy, &pc);
            free(line_copy);
        }
        pc++;
    }

    if (interrupted) {
        printf("Program interrupted by user.\n");
    }
    printf("-- Done --\n");
}


// --- Main Function ---

int main() {
    // Install the CTRL-C handler
    signal(SIGINT, sigint_handler);
    initialize_variables();

    char *line;
    printf("BBC BASIC Interpreter (subset). Use QUIT to exit.\n");

    while (1) {
        interrupted = 0; // Ensure not interrupted at the prompt
        line = readline("> ");
        if (!line) { // NULL on CTRL-D
            printf("\nQUIT\n");
            break;
        }

        // Make a copy because we might modify it
        char* line_copy = strdup(line);
        free(line); // free original readline buffer

        if (strlen(line_copy) > 0) {
            add_history(line_copy);
        }

        char* trimmed_line = trim(line_copy);
        if (strcasecmp(trimmed_line, "QUIT") == 0) {
            free(line_copy);
            break;
        }

        process_line(trimmed_line);
        free(line_copy);
    }
    
    // Cleanup stored program lines and variables
    for(int i = 0; i < MAX_LINES; i++) {
        if(program_lines[i] != NULL) {
            free(program_lines[i]);
        }
    }
    for(int i = 0; i < 26; i++) {
        free_value(numeric_variables[i]);
        free_value(string_variables[i]);
    }

    return 0;
}

