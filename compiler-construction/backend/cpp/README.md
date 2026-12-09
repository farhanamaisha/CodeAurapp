# C++ Compiler Backend

This backend implements a mini C++ compiler pipeline for the compiler-construction project.

Included phases:
- Lexical analysis
- Syntax analysis
- AST generation
- Symbol table construction
- Semantic analysis
- Three Address Code (TAC) generation
- TAC optimization
- Pseudo-assembly code generation

This is a teaching compiler for a limited C++ subset, not a general-purpose
C++ compiler. It supports `using namespace std;` and comma-separated scalar
declarations such as `int a, b, sum;`, `+=` assignments, character values,
string indexing and `length()`, and `for` loop updates with increment/decrement
operators, plus `break` and `continue` statements in loops. On successful
compilation, it interprets
the supported AST subset to return `cout` output and consume `cin` input; it
does not execute generated pseudo-assembly or support every C++ language feature.
Execution is bounded by a step limit and a 1 MiB output limit.

## Folder structure
- src/ast: AST node definitions
- src/compiler: orchestrates compilation and JSON output
- src/intermediate: TAC generation
- src/lexer: tokenization and lexing rules
- src/parser: recursive-descent parser
- src/runtime: bounded interpreter for the supported AST subset
- src/semantic: semantic validation
- src/symboltable: scope and symbol management
- tests: valid and invalid sample source programs

## Build
```bash
cd compiler-construction/backend/cpp
cmake -S . -B build
cmake --build build
```

## Run
```bash
./build/cpp_compiler tests/sample_valid.cpp
./build/cpp_compiler tests/sample_invalid.cpp
```

For a source file that reads input, pass runtime input on stdin:
```bash
printf 'Ada 42\n' | ./build/cpp_compiler tests/sample_valid.cpp
```

The compiler prints a JSON result containing:
- success
- tokens
- AST
- symbols
- semantic errors
- TAC instructions
- optimized TAC instructions
- generated pseudo-assembly
- programOutput
- runtimeErrors
