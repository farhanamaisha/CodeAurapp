#!/bin/sh
set -eu

compiler=${1:-./c-compiler}
tests_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
tmp_dir=$(mktemp -d)
trap 'rm -rf "$tmp_dir"' EXIT HUP INT TERM

pass_count=0

assert_contains() {
    assert_file=$1
    assert_value=$2
    if ! grep -Fq "$assert_value" "$assert_file"; then
        printf 'Expected "%s" in %s\n' "$assert_value" "$assert_file" >&2
        exit 1
    fi
}

run_valid_test() {
    output="$tmp_dir/valid.out"
    "$compiler" "$tests_dir/valid_program.c" >"$output" 2>"$tmp_dir/valid.err"
    assert_contains "$output" "=== 1. LEXICAL ANALYSIS: TOKENS ==="
    assert_contains "$output" "=== 2. SYNTAX ANALYSIS: AST ==="
    assert_contains "$output" "=== 3. SEMANTIC ANALYSIS: SYMBOLS ==="
    assert_contains "$output" "=== 4. INTERMEDIATE CODE GENERATION: TAC ==="
    assert_contains "$output" "=== 5. CODE OPTIMIZATION: OPTIMIZED TAC ==="
    assert_contains "$output" "=== 6. TARGET CODE GENERATION: ASSEMBLY CODE ==="
    assert_contains "$output" "Assembly Code:"
    assert_contains "$output" "main:"
    assert_contains "$output" "scanf"
    assert_contains "$output" "sum"
    assert_contains "$output" "return 0"
    assert_contains "$output" "print \"%d\\n\""
    pass_count=$((pass_count + 1))
}

run_language_features_test() {
    output="$tmp_dir/language_features.out"
    "$compiler" "$tests_dir/language_features.c" >"$output" \
        2>"$tmp_dir/language_features.err"
    assert_contains "$output" "CHAR	char"
    assert_contains "$output" "CHAR_LITERAL	'A'"
    assert_contains "$output" "COMPOUND_ASSIGN"
    assert_contains "$output" "t1 = value + other"
    assert_contains "$output" "t3 = value * t2"
    assert_contains "$output" "t4 = value + 1"
    assert_contains "$output" "t5 = value - 1"
    pass_count=$((pass_count + 1))
}

run_arrays_pointers_test() {
    output="$tmp_dir/arrays_pointers.out"
    "$compiler" "$tests_dir/arrays_pointers.c" >"$output" \
        2>"$tmp_dir/arrays_pointers.err"
    assert_contains "$output" "[	["
    assert_contains "$output" "]	]"
    assert_contains "$output" "&	&"
    assert_contains "$output" "array values, 3"
    assert_contains "$output" "values[0]"
    assert_contains "$output" "*pointer = 4"
    assert_contains "$output" "param values"
    pass_count=$((pass_count + 1))
}

run_array_initializer_test() {
    output="$tmp_dir/array_initializer.out"
    "$compiler" --run "$tests_dir/array_initializer.c" >"$output" \
        2>"$tmp_dir/array_initializer.err"
    assert_contains "$output" "INITIALIZER_LIST"
    assert_contains "$output" "a[0] = 10"
    assert_contains "$output" "a[4] = 15"
    assert_contains "$output" "MOV a[3], #40"
    assert_contains "$output" "Largest number = 40"
    assert_contains "$output" "Status: compiled and executed successfully"
    pass_count=$((pass_count + 1))
}

run_preprocessor_test() {
    output="$tmp_dir/preprocessor.out"
    "$compiler" "$tests_dir/preprocessor.c" >"$output" \
        2>"$tmp_dir/preprocessor.err"
    assert_contains "$output" "INT_LITERAL	1"
    assert_contains "$output" "INT_LITERAL	3"
    assert_contains "$output" "COMPOUND_ASSIGN"
    assert_contains "$output" "++	++"
    if grep -Fq "INT_LITERAL	99" "$output"; then
        printf 'Inactive preprocessor branch was compiled\n' >&2
        exit 1
    fi
    pass_count=$((pass_count + 1))
}

run_execution_test() {
    output="$tmp_dir/run.out"
    printf '2 3\n' | "$compiler" --run "$tests_dir/valid_program.c" >"$output" \
        2>"$tmp_dir/run.err"
    if ! grep -Fxq "5" "$output"; then
        printf 'Expected executed program output of 5\n' >&2
        exit 1
    fi
    assert_contains "$output" "=== 6. TARGET CODE GENERATION: ASSEMBLY CODE ==="
    assert_contains "$output" "Assembly Code:"
    assert_contains "$output" "Status: compiled and executed successfully"
    pass_count=$((pass_count + 1))
}

run_input_test() {
    output="$tmp_dir/input.out"
    printf '42\n' | "$compiler" --run "$tests_dir/input.c" >"$output" \
        2>"$tmp_dir/input.err"
    if ! grep -Fxq "42" "$output"; then
        printf 'Expected scanf program output of 42\n' >&2
        exit 1
    fi
    assert_contains "$output" "input \"%d\", value"
    pass_count=$((pass_count + 1))
}

run_strings_test() {
    output="$tmp_dir/strings.out"
    printf 'Mira\n' | "$compiler" --run "$tests_dir/strings.c" >"$output" \
        2>"$tmp_dir/strings.err"
    assert_contains "$output" "STRING_LITERAL"
    assert_contains "$output" "ARRAY name, 16"
    assert_contains "$output" 'STRING inferred, "Zed"'
    assert_contains "$output" 'print "%s %s\n", greeting, name'
    assert_contains "$output" 'input "%s", input'
    for expected in "Hello Ada" "Zed Welcome" 'say "hi"' "Eda" "Mira"; do
        if ! grep -Fxq "$expected" "$output"; then
            printf 'Expected string output "%s"\n' "$expected" >&2
            exit 1
        fi
    done
    assert_contains "$output" "Status: compiled and executed successfully"
    pass_count=$((pass_count + 1))
}

run_do_while_test() {
    output="$tmp_dir/do_while.out"
    "$compiler" --run "$tests_dir/do_while.c" >"$output" \
        2>"$tmp_dir/do_while.err"
    assert_contains "$output" "DO	do"
    assert_contains "$output" "DO_WHILE"
    assert_contains "$output" "ifFalse count < 3 goto END_DO1"
    assert_contains "$output" "ifFalse once < 5 goto END_DO2"
    assert_contains "$output" "CMP count < 3, #0"
    assert_contains "$output" "B DO1"
    if ! grep -Fxq "3" "$output" || ! grep -Fxq "6" "$output"; then
        printf 'Expected do-while execution outputs of 3 and 6\n' >&2
        exit 1
    fi
    assert_contains "$output" "Status: compiled and executed successfully"
    pass_count=$((pass_count + 1))
}

run_break_continue_test() {
    output="$tmp_dir/break_continue.out"
    "$compiler" --run "$tests_dir/break_continue.c" >"$output" \
        2>"$tmp_dir/break_continue.err"
    assert_contains "$output" "BREAK	break"
    assert_contains "$output" "CONTINUE	continue"
    assert_contains "$output" "B END_WHILE"
    assert_contains "$output" "B WHILE"
    assert_contains "$output" "B END_DO"
    assert_contains "$output" "B COND_DO"
    assert_contains "$output" "B END_FOR"
    assert_contains "$output" "B UPDATE_FOR"
    assert_contains "$output" "BEQ IF_FALSE"
    assert_contains "$output" "IF_END"
    if ! grep -Fxq "37" "$output" ||
       ! grep -Fxq "5" "$output" ||
       ! grep -Fxq "3" "$output"; then
        printf 'Unexpected break/continue execution output\n' >&2
        exit 1
    fi
    assert_contains "$output" "Status: compiled and executed successfully"
    pass_count=$((pass_count + 1))
}

run_even_odd_test() {
    output="$tmp_dir/even_odd.out"
    "$compiler" "$tests_dir/even_odd.c" >"$output" \
        2>"$tmp_dir/even_odd.err"
    assert_contains "$output" "num = 7"
    assert_contains "$output" "t1 = num % 2"
    assert_contains "$output" "if t1 == 0 goto L1"
    assert_contains "$output" "MOV R1"
    assert_contains "$output" "MOV R2"
    assert_contains "$output" "MOD R3, R1, R2"
    assert_contains "$output" "CMP R3, #0"
    assert_contains "$output" "BEQ EVEN"
    assert_contains "$output" "ODD:"
    assert_contains "$output" "CALL printf"
    pass_count=$((pass_count + 1))
}

run_optimization_test() {
    output="$tmp_dir/optimization.out"
    "$compiler" "$tests_dir/optimization.c" >"$output" \
        2>"$tmp_dir/optimization.err"
    assert_contains "$output" "value = 5"
    assert_contains "$output" "copy = value"
    optimized_output="$tmp_dir/optimization.phase5"
    sed -n '/=== 5\. CODE OPTIMIZATION/,/=== 6\./p' "$output" \
        >"$optimized_output"
    if grep -Fq "copy = copy" "$optimized_output"; then
        printf 'Copy-propagated redundant assignment remains\n' >&2
        exit 1
    fi
    pass_count=$((pass_count + 1))
}

run_invalid_test() {
    name=$1
    expected_message=$2
    output="$tmp_dir/$name.out"
    error="$tmp_dir/$name.err"
    if "$compiler" "$tests_dir/$name.c" >"$output" 2>"$error"; then
        printf '%s unexpectedly succeeded\n' "$name" >&2
        exit 1
    fi
    assert_contains "$output" "=== DIAGNOSTICS ==="
    assert_contains "$error" "$expected_message"
    pass_count=$((pass_count + 1))
}

run_valid_test
run_language_features_test
run_arrays_pointers_test
run_array_initializer_test
run_preprocessor_test
run_execution_test
run_input_test
run_strings_test
run_do_while_test
run_break_continue_test
run_even_odd_test
run_optimization_test
run_invalid_test invalid_semantic "cannot initialize int variable with bool value"
run_invalid_test invalid_lexical "unexpected character '@'"
run_invalid_test invalid_syntax "expected variable name"
run_invalid_test invalid_scope "undeclared variable 'hidden'"
run_invalid_test invalid_function "function 'get_value' expects 0 argument(s), got 1"
run_invalid_test invalid_char "character literal must contain one character"
run_invalid_test invalid_pointer "incompatible assignment to indexed or dereferenced value"
run_invalid_test invalid_break "'break' statement not within a loop"
run_invalid_test invalid_continue "'continue' statement not within a loop"
run_invalid_test invalid_string_size "string initializer needs 5 char array elements, got 3"
run_invalid_test invalid_scanf_string "scanf %s field width must be smaller than the char array size"

printf 'C backend tests passed: %d\n' "$pass_count"
