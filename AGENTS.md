# Repository Guidelines

## Project Structure & Module Organization
- `basic.c`: Main interpreter loop, line storage, command execution, and signal handling.
- `expression.c` / `expression.h`: Expression parsing and evaluation plus value/string memory management.
- `Makefile`: Build configuration and compiler flags.
- Build output: `basic` (binary) and `*.o` objects in the repo root.

Keep interpreter control flow in `basic.c` and expression logic in `expression.c`; avoid mixing parsing and I/O across these modules.

## Build, Test, and Development Commands
- `make`: Build the interpreter with `gcc` using `-g -Wall -std=gnu99` and link against `readline` and `m`.
- `make clean`: Remove `basic` and object files.
- `./basic`: Run the interactive REPL after building.

Example session:
```
make
./basic
10 PRINT "HELLO"
RUN
```

## Coding Style & Naming Conventions
- Language: C (GNU99). Use 4-space indentation and braces on the same line.
- Naming: `lower_snake_case` for functions/variables; `UPPER_SNAKE_CASE` for macros and constants.
- Keep comments short and focused on non-obvious behavior (e.g., signal handling or memory ownership).

## Testing Guidelines
There are no automated tests in this repository. Validate changes by building with `make` and running manual REPL scenarios (e.g., arithmetic expressions, string operations, line storage, and `RUN` behavior). If you add tests, document how to execute them and keep names descriptive (e.g., `test_expression_eval.c`).

## Commit & Pull Request Guidelines
This checkout does not include Git history, so there is no established commit message convention. If you initialize Git, use concise, imperative subjects.
Examples: `Add string comparison in expression evaluator`, `Fix REPEAT stack overflow`.

For pull requests, include:
- A brief description of behavior changes.
- Reproduction steps or sample BASIC input/output.
- Notes about any new dependencies (e.g., `readline`).
