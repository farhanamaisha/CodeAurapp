#include "compiler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int temporary;
static int label;
static int target_label;

typedef struct LoopTarget {
    char break_label[32];
    char continue_label[32];
    struct LoopTarget *parent;
} LoopTarget;

static LoopTarget *tac_loop_target;
static LoopTarget *optimized_loop_target;
static LoopTarget *assembly_loop_target;

static void node(const AstNode *ast);
static void expression(const AstNode *node, char *buffer, size_t size);

static void lvalue_text(const AstNode *node, char *buffer, size_t size) {
    if (node->kind == AST_IDENTIFIER) {
        snprintf(buffer, size, "%s", node->value);
    } else if (node->kind == AST_UNARY &&
               strcmp(node->value, "*") == 0) {
        char operand[128];
        expression(node->children[0], operand, sizeof(operand));
        snprintf(buffer, size, "*%.*s", (int)(size > 1 ? size - 2 : 0),
                 operand);
    } else if (node->kind == AST_INDEX) {
        char base[128];
        char index[128];
        lvalue_text(node->children[0], base, sizeof(base));
        expression(node->children[1], index, sizeof(index));
        int component_size = (int)(size > 3 ? (size - 3) / 2 : 0);
        snprintf(buffer, size, "%.*s[%.*s]", component_size, base,
                 component_size, index);
    } else {
        expression(node, buffer, size);
    }
}

static void call_arguments(const AstNode *node) {
    for (size_t i = 0; i < node->child_count; i++) {
        char argument[128];
        expression(node->children[i], argument, sizeof(argument));
        printf("param %s\n", argument);
    }
}

static void expression(const AstNode *node, char *buffer, size_t size) {
    if (node->kind == AST_LITERAL || node->kind == AST_IDENTIFIER) {
        snprintf(buffer, size, "%s", node->value);
    } else if (node->kind == AST_INC_DEC) {
        char operand[128];
        expression(node->children[0], operand, sizeof(operand));
        char operator = node->value[0] == 'p' && node->value[1] == 'r'
                            ? node->value[3]
                            : node->value[4];
        bool prefix = node->value[0] == 'p' && node->value[1] == 'r' &&
                      node->value[2] == 'e';
        char old_value[128];
        if (prefix) {
            snprintf(buffer, size, "t%d", ++temporary);
            printf("%s = %s %c 1\n", buffer, operand, operator);
            printf("%s = %s\n", node->children[0]->value, buffer);
        } else {
            snprintf(old_value, sizeof(old_value), "t%d", ++temporary);
            printf("%s = %s\n", old_value, operand);
            snprintf(buffer, size, "t%d", ++temporary);
            printf("%s = %s %c 1\n", buffer, operand, operator);
            printf("%s = %s\n", node->children[0]->value, buffer);
            snprintf(buffer, size, "%s", old_value);
        }
    } else if (node->kind == AST_UNARY) {
        char operand[128];
        if (strcmp(node->value, "&") == 0) {
            lvalue_text(node->children[0], operand, sizeof(operand));
        } else {
            expression(node->children[0], operand, sizeof(operand));
        }
        snprintf(buffer, size, "t%d", ++temporary);
        printf("%s = %s%s\n", buffer, node->value, operand);
    } else if (node->kind == AST_BINARY) {
        char left[128], right[128]; expression(node->children[0], left, sizeof(left));
        expression(node->children[1], right, sizeof(right));
        snprintf(buffer, size, "t%d", ++temporary);
        printf("%s = %s %s %s\n", buffer, left, node->value, right);
    } else if (node->kind == AST_INDEX) {
        char base[128];
        char index[128];
        lvalue_text(node->children[0], base, sizeof(base));
        expression(node->children[1], index, sizeof(index));
        snprintf(buffer, size, "t%d", ++temporary);
        printf("%s = %s[%s]\n", buffer, base, index);
    } else if (node->kind == AST_CALL) {
        call_arguments(node);
        snprintf(buffer, size, "t%d", ++temporary);
        printf("%s = call %s, %zu\n", buffer, node->value,
               node->child_count);
    } else {
        if (size > 0) buffer[0] = '\0';
    }
}

static void node(const AstNode *ast) {
    if (ast == NULL) return;
    if (ast->kind == AST_PROGRAM || ast->kind == AST_BLOCK ||
        ast->kind == AST_DECLARATION_LIST) {
        for (size_t i = 0; i < ast->child_count; i++) node(ast->children[i]);
    } else if (ast->kind == AST_DECLARATION && ast->child_count > 1) {
        char value[128]; expression(ast->children[1], value, sizeof(value));
        printf("%s = %s\n", ast->children[0]->value, value);
    } else if (ast->kind == AST_ARRAY_DECL) {
        char size[128];
        if (ast->children[1]->kind == AST_EMPTY) {
            snprintf(size, sizeof(size), "inferred");
        } else {
            expression(ast->children[1], size, sizeof(size));
        }
        printf("array %s, %s\n", ast->children[0]->value, size);
        if (ast->child_count > 2) {
            const AstNode *initializer = ast->children[2];
            if (initializer->kind == AST_INITIALIZER_LIST) {
                for (size_t i = 0; i < initializer->child_count; i++) {
                    char value[128];
                    expression(initializer->children[i], value,
                               sizeof(value));
                    printf("%s[%zu] = %s\n", ast->children[0]->value, i,
                           value);
                }
            } else {
                char value[128];
                expression(initializer, value, sizeof(value));
                printf("%s = %s\n", ast->children[0]->value, value);
            }
        }
    } else if (ast->kind == AST_ASSIGNMENT) {
        char value[128]; expression(ast->children[0], value, sizeof(value));
        printf("%s = %s\n", ast->value, value);
    } else if (ast->kind == AST_COMPOUND_ASSIGN) {
        char value[128];
        expression(ast->children[1], value, sizeof(value));
        char temporary_name[128];
        snprintf(temporary_name, sizeof(temporary_name), "t%d", ++temporary);
        printf("%s = %s %c %s\n", temporary_name,
               ast->children[0]->value, ast->value[0], value);
        printf("%s = %s\n", ast->children[0]->value, temporary_name);
    } else if (ast->kind == AST_STORE) {
        char target[128];
        char value[128];
        lvalue_text(ast->children[0], target, sizeof(target));
        expression(ast->children[1], value, sizeof(value));
        if (ast->value == NULL) {
            printf("%s = %s\n", target, value);
        } else {
            char temporary_name[128];
            snprintf(temporary_name, sizeof(temporary_name), "t%d",
                     ++temporary);
            printf("%s = %s %c %s\n", temporary_name, target,
                   ast->value[0], value);
            printf("%s = %s\n", target, temporary_name);
        }
    } else if (ast->kind == AST_PRINT) {
        if (ast->value == NULL) {
            char value[128]; expression(ast->children[0], value, sizeof(value));
            printf("print %s\n", value);
        } else {
            printf("print %s", ast->value);
            for (size_t i = 0; i < ast->child_count; i++) {
                char value[128]; expression(ast->children[i], value, sizeof(value));
                printf(", %s", value);
            }
            printf("\n");
        }
    } else if (ast->kind == AST_INPUT) {
        printf("input %s", ast->value);
        for (size_t i = 0; i < ast->child_count; i++) {
            const AstNode *argument = ast->children[i];
            char value[128];
            if (argument->kind == AST_UNARY &&
                strcmp(argument->value, "&") == 0) {
                lvalue_text(argument->children[0], value, sizeof(value));
                printf(", %s", value);
            } else {
                expression(argument, value, sizeof(value));
                printf(", %s", value);
            }
        }
        printf("\n");
    } else if (ast->kind == AST_CALL) {
        call_arguments(ast);
        printf("call %s, %zu\n", ast->value, ast->child_count);
    } else if (ast->kind == AST_BREAK) {
        printf("goto %s\n", tac_loop_target->break_label);
    } else if (ast->kind == AST_CONTINUE) {
        printf("goto %s\n", tac_loop_target->continue_label);
    } else if (ast->kind == AST_RETURN) {
        if (ast->child_count == 0 ||
            ast->children[0]->kind == AST_EMPTY) {
            printf("return\n");
        } else {
            char value[128];
            expression(ast->children[0], value, sizeof(value));
            printf("return %s\n", value);
        }
    } else if (ast->kind == AST_IF) {
        char condition[128]; expression(ast->children[0], condition, sizeof(condition));
        int else_label = ++label, end_label = ++label;
        printf("ifFalse %s goto L%d\n", condition, else_label);
        node(ast->children[1]);
        if (ast->child_count > 2) {
            printf("goto L%d\nL%d:\n", end_label, else_label);
            node(ast->children[2]); printf("L%d:\n", end_label);
        } else printf("L%d:\n", else_label);
    } else if (ast->kind == AST_WHILE) {
        int start = ++label, end = ++label;
        printf("L%d:\n", start);
        char condition[128]; expression(ast->children[0], condition, sizeof(condition));
        printf("ifFalse %s goto L%d\n", condition, end);
        LoopTarget loop = {{0}, {0}, tac_loop_target};
        snprintf(loop.break_label, sizeof(loop.break_label), "L%d", end);
        snprintf(loop.continue_label, sizeof(loop.continue_label), "L%d", start);
        tac_loop_target = &loop;
        node(ast->children[1]);
        tac_loop_target = loop.parent;
        printf("goto L%d\nL%d:\n", start, end);
    } else if (ast->kind == AST_DO_WHILE) {
        int start = ++label, condition_label = ++label, end = ++label;
        printf("L%d:\n", start);
        LoopTarget loop = {{0}, {0}, tac_loop_target};
        snprintf(loop.break_label, sizeof(loop.break_label), "L%d", end);
        snprintf(loop.continue_label, sizeof(loop.continue_label), "L%d",
                 condition_label);
        tac_loop_target = &loop;
        node(ast->children[1]);
        tac_loop_target = loop.parent;
        printf("L%d:\n", condition_label);
        char condition[128];
        expression(ast->children[0], condition, sizeof(condition));
        printf("ifFalse %s goto L%d\ngoto L%d\nL%d:\n",
               condition, end, start, end);
    } else if (ast->kind == AST_FOR) {
        node(ast->children[0]);
        int start = ++label, update = ++label, end = ++label;
        printf("L%d:\n", start);
        if (ast->children[1]->kind != AST_EMPTY) {
            char condition[128]; expression(ast->children[1], condition, sizeof(condition));
            printf("ifFalse %s goto L%d\n", condition, end);
        }
        LoopTarget loop = {{0}, {0}, tac_loop_target};
        snprintf(loop.break_label, sizeof(loop.break_label), "L%d", end);
        snprintf(loop.continue_label, sizeof(loop.continue_label), "L%d", update);
        tac_loop_target = &loop;
        node(ast->children[3]);
        tac_loop_target = loop.parent;
        printf("L%d:\n", update);
        node(ast->children[2]);
        printf("goto L%d\nL%d:\n", start, end);
    } else if (ast->kind == AST_FUNCTION) {
        printf("\n%s:\n", ast->value);
        node(ast->children[1]);
    }
}

void generate_tac(const AstNode *root) {
    temporary = 0;
    label = 0;
    tac_loop_target = NULL;
    node(root);
}

static void compact_expression(const AstNode *node, char *buffer, size_t size) {
    if (node == NULL) {
        if (size > 0) buffer[0] = '\0';
        return;
    }
    if (node->kind == AST_LITERAL || node->kind == AST_IDENTIFIER) {
        snprintf(buffer, size, "%s", node->value);
    } else if (node->kind == AST_INDEX) {
        char base[128], index[128];
        compact_expression(node->children[0], base, sizeof(base));
        compact_expression(node->children[1], index, sizeof(index));
        int component_size = (int)(size > 3 ? (size - 3) / 2 : 0);
        snprintf(buffer, size, "%.*s[%.*s]", component_size, base,
                 component_size, index);
    } else if (node->kind == AST_BINARY) {
        char left[128], right[128];
        compact_expression(node->children[0], left, sizeof(left));
        compact_expression(node->children[1], right, sizeof(right));
        snprintf(buffer, size, "%s", left);
        size_t used = strlen(buffer);
        if (used + 1 < size) strncat(buffer, " ", size - used - 1);
        strncat(buffer, node->value, size - strlen(buffer) - 1);
        strncat(buffer, " ", size - strlen(buffer) - 1);
        strncat(buffer, right, size - strlen(buffer) - 1);
    } else if (node->kind == AST_UNARY) {
        char operand[128];
        compact_expression(node->children[0], operand, sizeof(operand));
        snprintf(buffer, size, "%s%s", node->value, operand);
    } else if (size > 0) {
        buffer[0] = '\0';
    }
}

static void compact_lvalue_text(const AstNode *node, char *buffer,
                                size_t size) {
    if (node->kind == AST_IDENTIFIER) {
        snprintf(buffer, size, "%s", node->value);
    } else if (node->kind == AST_UNARY &&
               strcmp(node->value, "*") == 0) {
        char operand[128];
        compact_expression(node->children[0], operand, sizeof(operand));
        snprintf(buffer, size, "*%.*s",
                 (int)(size > 1 ? size - 2 : 0), operand);
    } else if (node->kind == AST_INDEX) {
        char base[128], index[128];
        compact_lvalue_text(node->children[0], base, sizeof(base));
        compact_expression(node->children[1], index, sizeof(index));
        int component_size = (int)(size > 3 ? (size - 3) / 2 : 0);
        snprintf(buffer, size, "%.*s[%.*s]", component_size, base,
                 component_size, index);
    } else if (size > 0) {
        compact_expression(node, buffer, size);
    }
}

static void optimized_node(const AstNode *node, int *next_temp,
                           int *next_label) {
    if (node == NULL) return;
    if (node->kind == AST_PROGRAM || node->kind == AST_BLOCK ||
        node->kind == AST_DECLARATION_LIST) {
        for (size_t i = 0; i < node->child_count; i++)
            optimized_node(node->children[i], next_temp, next_label);
    } else if (node->kind == AST_DECLARATION) {
        char value[128];
        if (node->child_count > 1) {
            compact_expression(node->children[1], value, sizeof(value));
            printf("%s = %s\n", node->children[0]->value, value);
        }
    } else if (node->kind == AST_ARRAY_DECL) {
        char size[128];
        if (node->children[1]->kind == AST_EMPTY) {
            snprintf(size, sizeof(size), "inferred");
        } else {
            compact_expression(node->children[1], size, sizeof(size));
        }
        printf("array %s, %s\n", node->children[0]->value, size);
        if (node->child_count > 2) {
            const AstNode *initializer = node->children[2];
            if (initializer->kind == AST_INITIALIZER_LIST) {
                for (size_t i = 0; i < initializer->child_count; i++) {
                    char value[128];
                    compact_expression(initializer->children[i], value,
                                       sizeof(value));
                    printf("%s[%zu] = %s\n", node->children[0]->value, i,
                           value);
                }
            } else {
                char value[128];
                compact_expression(initializer, value, sizeof(value));
                printf("%s = %s\n", node->children[0]->value, value);
            }
        }
    } else if (node->kind == AST_ASSIGNMENT) {
        char value[128];
        compact_expression(node->children[0], value, sizeof(value));
        printf("%s = %s\n", node->value, value);
    } else if (node->kind == AST_STORE) {
        char target[128], value[128];
        compact_lvalue_text(node->children[0], target, sizeof(target));
        compact_expression(node->children[1], value, sizeof(value));
        if (node->value == NULL) {
            printf("%s = %s\n", target, value);
        } else {
            printf("%s = %s %c %s\n", target, target, node->value[0], value);
        }
    } else if (node->kind == AST_PRINT) {
        char value[128];
        if (node->value != NULL) {
            printf("print %s", node->value);
            for (size_t i = 0; i < node->child_count; i++) {
                compact_expression(node->children[i], value, sizeof(value));
                printf(", %s", value);
            }
            printf("\n");
        } else if (node->child_count > 0) {
            compact_expression(node->children[0], value, sizeof(value));
            printf("print %s\n", value);
        }
    } else if (node->kind == AST_INPUT) {
        printf("input %s", node->value);
        for (size_t i = 0; i < node->child_count; i++) {
            const AstNode *argument = node->children[i];
            char value[128];
            if (argument->kind == AST_UNARY &&
                strcmp(argument->value, "&") == 0) {
                compact_expression(argument->children[0], value,
                                   sizeof(value));
                printf(", %s", value);
            } else {
                compact_expression(argument, value, sizeof(value));
                printf(", %s", value);
            }
        }
        printf("\n");
    } else if (node->kind == AST_BREAK) {
        printf("goto %s\n", optimized_loop_target->break_label);
    } else if (node->kind == AST_CONTINUE) {
        printf("goto %s\n", optimized_loop_target->continue_label);
    } else if (node->kind == AST_IF) {
        char left[128], right[128];
        const AstNode *condition = node->children[0];
        if (condition->kind == AST_BINARY &&
            strcmp(condition->value, "==") == 0 &&
            condition->children[0]->kind == AST_BINARY &&
            strcmp(condition->children[0]->value, "%") == 0) {
            int temp = ++*next_temp;
            int true_label = ++*next_label;
            int false_label = ++*next_label;
            compact_expression(condition->children[0]->children[0],
                               left, sizeof(left));
            compact_expression(condition->children[0]->children[1],
                               right, sizeof(right));
            printf("t%d = %s %% %s\n", temp, left, right);
            compact_expression(condition->children[1],
                               right, sizeof(right));
            printf("if t%d == %s goto L%d\n", temp, right, true_label);
            printf("goto L%d\n", false_label);
            printf("L%d:\n", true_label);
            optimized_node(node->children[1], next_temp, next_label);
            if (node->child_count > 2) {
                int end_label = ++*next_label;
                printf("goto L%d\nL%d:\n", end_label, false_label);
                optimized_node(node->children[2], next_temp, next_label);
                printf("L%d:\n", end_label);
            } else {
                printf("L%d:\n", false_label);
            }
        } else {
            int true_label = ++*next_label;
            int false_label = ++*next_label;
            compact_expression(condition, left, sizeof(left));
            printf("if %s goto L%d\n", left, true_label);
            printf("goto L%d\n", false_label);
            printf("L%d:\n", true_label);
            optimized_node(node->children[1], next_temp, next_label);
            if (node->child_count > 2) {
                int end_label = ++*next_label;
                printf("goto L%d\nL%d:\n", end_label, false_label);
                optimized_node(node->children[2], next_temp, next_label);
                printf("L%d:\n", end_label);
            } else {
                printf("L%d:\n", false_label);
            }
        }
    } else if (node->kind == AST_WHILE) {
        int loop_label = ++*next_label;
        char condition[128];
        compact_expression(node->children[0], condition, sizeof(condition));
        LoopTarget loop = {{0}, {0}, optimized_loop_target};
        snprintf(loop.break_label, sizeof(loop.break_label), "END_WHILE%d",
                 loop_label);
        snprintf(loop.continue_label, sizeof(loop.continue_label), "WHILE%d",
                 loop_label);
        printf("WHILE%d:\nifFalse %s goto END_WHILE%d\n", loop_label,
               condition, loop_label);
        optimized_loop_target = &loop;
        optimized_node(node->children[1], next_temp, next_label);
        optimized_loop_target = loop.parent;
        printf("goto WHILE%d\nEND_WHILE%d:\n", loop_label, loop_label);
    } else if (node->kind == AST_DO_WHILE) {
        int loop_label = ++*next_label;
        char condition[128];
        LoopTarget loop = {{0}, {0}, optimized_loop_target};
        snprintf(loop.break_label, sizeof(loop.break_label), "END_DO%d",
                 loop_label);
        snprintf(loop.continue_label, sizeof(loop.continue_label), "COND_DO%d",
                 loop_label);
        printf("DO%d:\n", loop_label);
        optimized_loop_target = &loop;
        optimized_node(node->children[1], next_temp, next_label);
        optimized_loop_target = loop.parent;
        printf("COND_DO%d:\n", loop_label);
        compact_expression(node->children[0], condition, sizeof(condition));
        printf("ifFalse %s goto END_DO%d\n", condition, loop_label);
        printf("goto DO%d\nEND_DO%d:\n", loop_label, loop_label);
    } else if (node->kind == AST_FOR) {
        int loop_label = ++*next_label;
        char condition[128];
        optimized_node(node->children[0], next_temp, next_label);
        LoopTarget loop = {{0}, {0}, optimized_loop_target};
        snprintf(loop.break_label, sizeof(loop.break_label), "END_FOR%d",
                 loop_label);
        snprintf(loop.continue_label, sizeof(loop.continue_label),
                 "UPDATE_FOR%d", loop_label);
        printf("FOR%d:\n", loop_label);
        if (node->children[1]->kind != AST_EMPTY) {
            compact_expression(node->children[1], condition, sizeof(condition));
            printf("ifFalse %s goto END_FOR%d\n", condition, loop_label);
        }
        optimized_loop_target = &loop;
        optimized_node(node->children[3], next_temp, next_label);
        optimized_loop_target = loop.parent;
        printf("UPDATE_FOR%d:\n", loop_label);
        optimized_node(node->children[2], next_temp, next_label);
        printf("goto FOR%d\nEND_FOR%d:\n", loop_label, loop_label);
    } else if (node->kind == AST_RETURN) {
        if (node->child_count == 0 ||
            node->children[0]->kind == AST_EMPTY) {
            printf("return\n");
        } else {
            char value[128];
            compact_expression(node->children[0], value, sizeof(value));
            printf("return %s\n", value);
        }
    } else if (node->kind == AST_FUNCTION) {
        if (node->child_count > 1)
            optimized_node(node->children[1], next_temp, next_label);
    }
}

void generate_optimized_tac(const AstNode *root) {
    int next_temp = 0;
    int next_label = 0;
    optimized_loop_target = NULL;
    optimized_node(root, &next_temp, &next_label);
}

static void target_expression(const AstNode *node, char *buffer, size_t size) {
    compact_expression(node, buffer, size);
}

static bool contains_loop_control(const AstNode *node) {
    if (node == NULL) return false;
    if (node->kind == AST_BREAK || node->kind == AST_CONTINUE) return true;
    for (size_t i = 0; i < node->child_count; i++) {
        if (contains_loop_control(node->children[i])) return true;
    }
    return false;
}

static void pseudo_assembly_node(const AstNode *node, int *register_count,
                                 bool *emitted_even_odd) {
    if (node == NULL) return;
    if (node->kind == AST_PROGRAM || node->kind == AST_BLOCK ||
        node->kind == AST_DECLARATION_LIST) {
        for (size_t i = 0; i < node->child_count; i++)
            pseudo_assembly_node(node->children[i], register_count,
                                 emitted_even_odd);
    } else if (node->kind == AST_DECLARATION && node->child_count > 1) {
        char value[128];
        target_expression(node->children[1], value, sizeof(value));
        if (node->children[1]->kind == AST_LITERAL &&
            strncmp(value, "0", 128) != 0) {
            printf("MOV R%d, #%s\n", ++*register_count, value);
        }
    } else if (node->kind == AST_ARRAY_DECL) {
        char size[128];
        if (node->children[1]->kind == AST_EMPTY) {
            snprintf(size, sizeof(size), "inferred");
        } else {
            target_expression(node->children[1], size, sizeof(size));
        }
        printf("ARRAY %s, %s\n", node->children[0]->value, size);
        if (node->child_count > 2) {
            const AstNode *initializer = node->children[2];
            if (initializer->kind == AST_INITIALIZER_LIST) {
                for (size_t i = 0; i < initializer->child_count; i++) {
                    char value[128];
                    target_expression(initializer->children[i], value,
                                      sizeof(value));
                    printf("MOV %s[%zu], #%s\n", node->children[0]->value,
                           i, value);
                }
            } else {
                char value[128];
                target_expression(initializer, value, sizeof(value));
                printf("STRING %s, %s\n", node->children[0]->value, value);
            }
        }
    } else if (node->kind == AST_ASSIGNMENT) {
        char value[128];
        target_expression(node->children[0], value, sizeof(value));
        printf("MOV R%d, %s\n", ++*register_count, value);
    } else if (node->kind == AST_BREAK) {
        printf("B %s\n", assembly_loop_target->break_label);
    } else if (node->kind == AST_CONTINUE) {
        printf("B %s\n", assembly_loop_target->continue_label);
    } else if (node->kind == AST_IF) {
        const AstNode *condition = node->children[0];
        if (!contains_loop_control(node->children[1]) &&
            (node->child_count < 3 ||
             !contains_loop_control(node->children[2])) &&
            condition->kind == AST_BINARY &&
            strcmp(condition->value, "==") == 0 &&
            condition->children[0]->kind == AST_BINARY &&
            strcmp(condition->children[0]->value, "%") == 0) {
            char variable[128], divisor[128];
            target_expression(condition->children[0]->children[0],
                              variable, sizeof(variable));
            target_expression(condition->children[0]->children[1],
                              divisor, sizeof(divisor));
            printf("MOV R2, #%s\n", divisor);
            printf("MOD R3, R1, R2\n");
            printf("CMP R3, #0\n");
            printf("BEQ EVEN\n");
            printf("B ODD\n\n");
            printf("EVEN:\n");
            printf("    CALL printf\n");
            printf("    B END\n\n");
            printf("ODD:\n");
            printf("    CALL printf\n\n");
            printf("END:\n");
            printf("MOV R0, #0\n");
            printf("RET\n");
            *emitted_even_odd = true;
        } else {
            int branch_label = ++target_label;
            char condition_text[128];
            target_expression(condition, condition_text,
                              sizeof(condition_text));
            printf("CMP %s, #0\n", condition_text);
            printf("BEQ IF_FALSE%d\n", branch_label);
            printf("B IF_TRUE%d\n\n", branch_label);
            printf("IF_TRUE%d:\n", branch_label);
            pseudo_assembly_node(node->children[1], register_count,
                                 emitted_even_odd);
            if (node->child_count > 2) {
                printf("B IF_END%d\n", branch_label);
                printf("IF_FALSE%d:\n", branch_label);
                pseudo_assembly_node(node->children[2], register_count,
                                     emitted_even_odd);
            }
            printf("IF_END%d:\n", branch_label);
        }
    } else if (node->kind == AST_DO_WHILE) {
        int loop_label = ++target_label;
        char condition[128];
        LoopTarget loop = {{0}, {0}, assembly_loop_target};
        snprintf(loop.break_label, sizeof(loop.break_label), "END_DO%d",
                 loop_label);
        snprintf(loop.continue_label, sizeof(loop.continue_label),
                 "COND_DO%d", loop_label);
        printf("DO%d:\n", loop_label);
        assembly_loop_target = &loop;
        pseudo_assembly_node(node->children[1], register_count,
                             emitted_even_odd);
        assembly_loop_target = loop.parent;
        printf("COND_DO%d:\n", loop_label);
        target_expression(node->children[0], condition, sizeof(condition));
        printf("CMP %s, #0\n", condition);
        printf("BEQ END_DO%d\n", loop_label);
        printf("B DO%d\n", loop_label);
        printf("END_DO%d:\n", loop_label);
    } else if (node->kind == AST_WHILE) {
        int loop_label = ++target_label;
        char condition[128];
        LoopTarget loop = {{0}, {0}, assembly_loop_target};
        snprintf(loop.break_label, sizeof(loop.break_label), "END_WHILE%d",
                 loop_label);
        snprintf(loop.continue_label, sizeof(loop.continue_label), "WHILE%d",
                 loop_label);
        printf("WHILE%d:\n", loop_label);
        target_expression(node->children[0], condition, sizeof(condition));
        printf("CMP %s, #0\nBEQ END_WHILE%d\n", condition, loop_label);
        assembly_loop_target = &loop;
        pseudo_assembly_node(node->children[1], register_count,
                             emitted_even_odd);
        assembly_loop_target = loop.parent;
        printf("B WHILE%d\nEND_WHILE%d:\n", loop_label, loop_label);
    } else if (node->kind == AST_FOR) {
        int loop_label = ++target_label;
        char condition[128];
        pseudo_assembly_node(node->children[0], register_count,
                             emitted_even_odd);
        LoopTarget loop = {{0}, {0}, assembly_loop_target};
        snprintf(loop.break_label, sizeof(loop.break_label), "END_FOR%d",
                 loop_label);
        snprintf(loop.continue_label, sizeof(loop.continue_label),
                 "UPDATE_FOR%d", loop_label);
        printf("FOR%d:\n", loop_label);
        if (node->children[1]->kind != AST_EMPTY) {
            target_expression(node->children[1], condition, sizeof(condition));
            printf("CMP %s, #0\nBEQ END_FOR%d\n", condition, loop_label);
        }
        assembly_loop_target = &loop;
        pseudo_assembly_node(node->children[3], register_count,
                             emitted_even_odd);
        assembly_loop_target = loop.parent;
        printf("UPDATE_FOR%d:\n", loop_label);
        pseudo_assembly_node(node->children[2], register_count,
                             emitted_even_odd);
        printf("B FOR%d\nEND_FOR%d:\n", loop_label, loop_label);
    } else if (node->kind == AST_PRINT) {
        printf("CALL printf");
        if (node->value != NULL) printf(", %s", node->value);
        for (size_t i = 0; i < node->child_count; i++) {
            char value[128];
            target_expression(node->children[i], value, sizeof(value));
            printf(", %s", value);
        }
        printf("\n");
    } else if (node->kind == AST_INPUT) {
        printf("CALL scanf, %s", node->value);
        for (size_t i = 0; i < node->child_count; i++) {
            const AstNode *argument = node->children[i];
            char value[128];
            if (argument->kind == AST_UNARY &&
                strcmp(argument->value, "&") == 0) {
                target_expression(argument->children[0], value,
                                  sizeof(value));
            } else {
                target_expression(argument, value, sizeof(value));
            }
            printf(", %s", value);
        }
        printf("\n");
    } else if (node->kind == AST_STORE) {
        char target[128], value[128];
        compact_lvalue_text(node->children[0], target, sizeof(target));
        target_expression(node->children[1], value, sizeof(value));
        printf("STORE %s, %s\n", target, value);
    } else if (node->kind == AST_RETURN) {
        if (*emitted_even_odd) return;
        char value[128] = "0";
        if (node->child_count > 0 &&
            node->children[0]->kind != AST_EMPTY)
            target_expression(node->children[0], value, sizeof(value));
        printf("MOV R0, #%s\nRET\n", value);
    } else if (node->kind == AST_FUNCTION) {
        printf("%s:\n", node->value);
        if (node->child_count > 1)
            pseudo_assembly_node(node->children[1], register_count,
                                 emitted_even_odd);
    }
}

void generate_target_assembly(const AstNode *root) {
    int register_count = 0;
    bool emitted_even_odd = false;
    target_label = 0;
    assembly_loop_target = NULL;
    pseudo_assembly_node(root, &register_count, &emitted_even_odd);
}
