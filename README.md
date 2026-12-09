# CodeAurapp Compiler Project

CodeAurapp is a learning project for trying out small programs in **Java, C,
and C++**. It includes a web app where you can write code, run it, and view
compiler details and program output.

The compilers in this project support a limited set of each language's
features. They are designed for learning, not as replacements for the
standard Java, C, or C++ compilers.

## Table of contents

- [Project architecture](#project-architecture)
- [Java backend](#java-backend)
- [C backend](#c-backend)
- [C++ backend](#c-compiler-backend)
- [Run the web app locally](#run-the-web-app-locally)
- [Build and test](#build-and-test)
- [API used by the web app](#api-used-by-the-web-app)
- [Deploy](#deploy)
- [Troubleshooting](#troubleshooting)

## Project architecture

The project has four main parts: the web app, the Java API, and the C and C++
compiler backends. The API is the connection point between the browser and the
compilers.

### How a request moves through the project

```text
1. User writes code and optional input in the web app
                         │
                         ▼
2. Web app sends language, source, and input to POST /api/compile
                         │
                         ▼
3. Java API chooses the matching compiler
       ┌─────────────────┼─────────────────┐
       ▼                 ▼                 ▼
  Java compiler      C compiler       C++ compiler
  runs in Java       runs as a tool   runs as a tool
       └─────────────────┼─────────────────┘
                         ▼
4. API returns compiler results and program output as JSON
                         │
                         ▼
5. Web app displays the results, errors, and output
```

The browser sends a JSON request with `language`, `source`, and optional
`input`. The Java API compiles Java itself. For C and C++, it starts the
corresponding backend and passes the source and input to it.

### What happens inside a compiler

The backends use similar steps, but they do not have identical features:

| Step | What it does | Used by |
|---|---|---|
| Preprocessing | Handles supported C directives such as simple macros and local includes. | C |
| Lexing | Splits source into tokens such as names, numbers, and operators. | Java, C, C++ |
| Parsing | Checks the code's structure and builds a program tree (AST). | Java, C, C++ |
| Semantic checks | Checks supported rules such as variable declarations, types, and scope. | Java, C, C++ |
| TAC generation | Turns the program tree into simple, step-by-step instructions. | Java, C, C++ |
| Optimization | Simplifies selected instructions. | Java, C, C++ |
| Output or execution | Generates JVM bytecode, prints demonstration assembly, or runs supported code. | Depends on backend |

### What each folder contains

```text
.
├── Dockerfile
│   Builds the API container and installs C/C++ build tools.
├── render.yaml
│   Describes the Render web service.
├── README.md
└── compiler-construction/
    ├── frontend/
    │   ├── src/App.jsx
    │   │   Main workbench: language choice, files, source, input, and results.
    │   ├── src/main.jsx
    │   │   Starts the React application.
    │   ├── src/styles/App.css
    │   │   Workbench layout and visual styles.
    │   ├── index.html
    │   └── package.json
    │       React and Vite dependencies and scripts.
    ├── backend/
    │   ├── java/
    │   │   ├── src/Main.java
    │   │   │   HTTP routes and Java/C/C++ request routing.
    │   │   ├── src/lexer/
    │   │   │   Java token definitions and JFlex lexer specification.
    │   │   ├── src/parser/
    │   │   │   Java CUP grammar and parser support.
    │   │   ├── src/ast/
    │   │   │   Program tree nodes and printing.
    │   │   ├── src/semantic/
    │   │   │   Java semantic checks.
    │   │   ├── src/symboltable/
    │   │   │   Variable and scope tracking.
    │   │   ├── src/intermediate/
    │   │   │   TAC generation and optimization.
    │   │   ├── src/codegen/
    │   │   │   JVM bytecode generation.
    │   │   ├── src/runtime/
    │   │   │   Runs supported Java programs.
    │   │   └── pom.xml
    │   ├── c/
    │   │   ├── src/main.c
    │   │   │   Runs the C compiler phases and optional native execution.
    │   │   ├── src/preprocessor.c
    │   │   ├── src/lexer.c
    │   │   ├── src/parser.c
    │   │   ├── src/ast.c
    │   │   ├── src/semantic.c
    │   │   ├── src/optimizer.c
    │   │   ├── src/tac.c
    │   │   ├── src/diagnostics.c
    │   │   ├── tests/
    │   │   └── Makefile
    │   └── cpp/
    │       ├── main.cpp
    │       │   Reads source and input and prints the compiler's JSON result.
    │       ├── src/compiler/
    │       │   Coordinates the compiler phases and creates the result.
    │       ├── src/lexer/
    │       ├── src/parser/
    │       ├── src/ast/
    │       ├── src/semantic/
    │       ├── src/symboltable/
    │       ├── src/intermediate/
    │       ├── src/optimization/
    │       ├── src/codegen/
    │       ├── src/runtime/
    │       │   Interprets supported C++ programs.
    │       ├── tests/
    │       └── CMakeLists.txt
    ├── docs/
    │   Project documentation folders.
    └── examples/
        Example program folders.
```

### Output and execution by language

- **Java:** The backend creates JVM bytecode and also uses its interpreter to
  return program output.
- **C:** The compiler prints demonstration assembly. With `--run`, it asks the
  system C compiler to build and run the supported source.
- **C++:** The compiler prints demonstration pseudo-assembly and runs the
  supported program with its AST interpreter. It does not execute the
  pseudo-assembly.

The backends can return different JSON fields because they are separate
implementations.

## Java backend

**Folder:** [`compiler-construction/backend/java`](compiler-construction/backend/java)

The Java backend has two jobs: it compiles the supported Java programs and
provides the API used by the web app. It also starts the C and C++ backends
when the web app submits those languages.

The Java compiler uses:

- **JFlex** to generate its tokenizer.
- **Java CUP** to generate its parser.
- **ASM** to generate JVM bytecode.
- An interpreter to run supported programs and collect their output.

It accepts a limited Java-style program with a class and `main` method. The
supported grammar includes selected variables, expressions, arrays,
conditions, loops, `switch`, `System.out.print`/`println`, and `Scanner` input.
See [`JavaParser.cup`](compiler-construction/backend/java/src/parser/JavaParser.cup)
for the exact grammar.

### Build and start the Java service

You need JDK 25 and Maven. Run these commands from the repository root:

```sh
mvn -f compiler-construction/backend/java/pom.xml compile
mvn -f compiler-construction/backend/java/pom.xml compile exec:java -Dexec.mainClass=Main
```

The service listens on port `8080` by default. You can change the port with
the `PORT` environment variable. Leave this command running while using the
web app.

## C backend

**Folder:** [`compiler-construction/backend/c`](compiler-construction/backend/c)

The C backend is a separate C99 command-line compiler. Its stages read the
source, check it, build a program tree, check variable use and types, and
display compiler output.

Supported features include:

- `int`, `float`, `char`, and `bool` variables and functions.
- Arrays, pointers, character literals, and strings.
- Arithmetic and logical expressions.
- `if`/`else`, `while`, `do`/`while`, and `for` loops.
- `break`, `continue`, `return`, and increment/decrement.
- Supported forms of `printf` and `scanf`.
- Basic preprocessor features: object-like `#define`/`#undef`, local quoted
  includes, and selected conditional directives.

This is not a full C compiler. For `%s` input into a fixed-size character
array, use a field width smaller than the array size. For example, use `%15s`
with `char input[16]`.

### Build and run the C compiler

You need Make, a C99 compiler, and a POSIX-compatible environment:

```sh
cd compiler-construction/backend/c
make
./c-compiler path/to/program.c
```

To build and run a supported program:

```sh
./c-compiler --run path/to/program.c
```

The `--run` option uses the system `cc` compiler to build a native program,
then runs it. It does not execute the backend's demonstration assembly output.
The program receives input from the terminal or piped standard input.

Run the C tests with:

```sh
make test
```

More C details are in [`backend/c/README.md`](compiler-construction/backend/c/README.md).

## C++ compiler backend

**Folder:** [`compiler-construction/backend/cpp`](compiler-construction/backend/cpp)

The C++ backend is a separate C++17 compiler. It checks code, creates a
step-by-step representation, and prints demonstration assembly. It then uses
an interpreter to run the supported program and collect its output.

Supported features include:

- `int`, `float`, `bool`, and `string` variables.
- Initializers, assignments, and supported expressions.
- `if`/`else`, `while`, and `for` loops.
- `cout`, `cin`, and `getline`.
- `using namespace std;` and selected `std::` forms.

It does not support all of C++. For example, arbitrary functions, classes,
templates, and the full standard library are not implemented. See
[`Parser.cpp`](compiler-construction/backend/cpp/src/parser/Parser.cpp) for
the syntax it accepts.

The interpreter runs the program tree; it does not run the demonstration
assembly. It accepts input through standard input. To avoid a program running
or printing forever, execution is limited to 1,000,000 steps and 1 MiB of
output.

### Build and run the C++ compiler

You need CMake 3.16 or later and a C++17 compiler. Run from the repository
root:

```sh
cmake -S compiler-construction/backend/cpp \
      -B compiler-construction/backend/cpp/build
cmake --build compiler-construction/backend/cpp/build
```

Run a sample program:

```sh
compiler-construction/backend/cpp/build/cpp_compiler \
  compiler-construction/backend/cpp/tests/sample_valid.cpp
```

Pass the program input through a pipe:

```sh
printf 'Ada 42\n' | \
  compiler-construction/backend/cpp/build/cpp_compiler \
  compiler-construction/backend/cpp/tests/sample_valid.cpp
```

The compiler prints a JSON result. Compile errors are in `errors`; errors
while the program is running are in `runtimeErrors`.

Run the C++ tests with:

```sh
ctest --test-dir compiler-construction/backend/cpp/build --output-on-failure
```

More C++ details are in
[`backend/cpp/README.md`](compiler-construction/backend/cpp/README.md).

## Run the web app locally

Start the Java service and the web app in separate terminals.

### 1. Start the API

From the repository root:

```sh
mvn -f compiler-construction/backend/java/pom.xml compile exec:java -Dexec.mainClass=Main
```

By default, the API is at `http://localhost:8080`.

### 2. Start the web app

In another terminal:

```sh
cd compiler-construction/frontend
npm install
VITE_API_URL=http://localhost:8080/api/compile npm run dev
```

Open the address Vite prints in the terminal. It is usually
`http://localhost:5173`.

The `VITE_API_URL` setting tells the web app to use your local API. You can
save it in `compiler-construction/frontend/.env.local` instead:

```dotenv
VITE_API_URL=http://localhost:8080/api/compile
```

Restart Vite after changing this file. Do not put passwords or other secrets
in `VITE_` variables; values with this prefix are included in the web app.

## Build and test

### Web app

```sh
cd compiler-construction/frontend
npm install
npm run build
```

### Java

```sh
mvn -f compiler-construction/backend/java/pom.xml compile
```

The Java project does not currently have an automated test suite configured.

### C

```sh
make -C compiler-construction/backend/c test
```

### C++

Build first, then run CTest:

```sh
cmake -S compiler-construction/backend/cpp \
      -B compiler-construction/backend/cpp/build
cmake --build compiler-construction/backend/cpp/build
ctest --test-dir compiler-construction/backend/cpp/build --output-on-failure
```

## API used by the web app

The Java service provides two routes:

| Method | Address | Purpose |
|---|---|---|
| `GET` | `/api/health` | Checks whether the service is running. |
| `POST` | `/api/compile` | Compiles and runs a supported program. |

The web app sends a JSON request like this:

```json
{
  "language": "Java",
  "source": "your program source code",
  "input": "optional input for the program"
}
```

Set `language` to `Java`, `C`, or `C++`. The `input` field is optional. Its
format depends on the program—for example, values read with Java `Scanner`,
C `scanf`, or C++ `cin`.

The API response contains `success` and may include tokens, the program tree,
symbols, compiler steps, generated code, errors, and program output. Field
names can differ by language; for example, optimized steps may be named
`optimizedTac` or `optimized_tac`.

## Deploy

### API

The root [`Dockerfile`](Dockerfile) builds the Java service and installs the
tools needed to run the C and C++ backends. [`render.yaml`](render.yaml)
configures a Render service and checks `/api/health`.

The service uses the `PORT` environment variable when deployed.

### Web app

The web app uses this API address by default:

```text
https://codeaurapp.onrender.com/api/compile
```

To use a different API, set `VITE_API_URL` in the frontend hosting settings to
the full address, such as:

```text
https://your-api-host.example/api/compile
```

Rebuild and redeploy the web app after changing the value.

## Troubleshooting

| Problem | What to check |
|---|---|
| Web app cannot reach the API | Check that the Java service is running and `VITE_API_URL` points to `/api/compile`. Restart Vite after changing `.env.local`. |
| C or C++ does not run through the API | Check that the required compiler tools are installed: `cc` and Make for C; CMake and a C++17 compiler for C++. |
| C++ says it has no output | Check that the program uses supported `cout` syntax and that any required input was provided. Look for errors in `runtimeErrors`. |
| Program needs input | Enter all expected values in the web console or provide them through stdin when running a backend directly. |
| Render health check fails | Check the Render logs and confirm that `GET /api/health` responds. |
| Compiler reports syntax errors | The backend may not support that language feature. Try a smaller program using the examples and supported features above. |

