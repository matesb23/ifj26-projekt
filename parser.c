#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include "parser.h"
#include "scanner.h"
#include "precedence.h"
#include "ast.h"

token_t tok;

static token_t lookahead;
static bool has_lookahead = false;
static bool unknown_type = false;
static int unknown_type_line = 0;

void cleanup(void) {
    lexer_free();
}

_Noreturn void syntax_error(void) {
    fprintf(stderr, "Syntax Error on Line %d!\n", tok.line_number);
    cleanup();
    exit(2); // Return 2
}

_Noreturn static void lexical_error(int line) {
    fprintf(stderr, "Lexical Error on Line %d!\n", line);
    cleanup();
    exit(1); // Return 1
}

void next_token(void) {
    if (has_lookahead) {
        tok = lookahead;
        has_lookahead = false;
    } else {
        tok = get_next_token();
    }
    if (tok.type == TOKEN_ERROR_LEXICAL) {
        lexical_error(tok.line_number);
    }
}

token_t peek_token(void) {
    if (!has_lookahead) {
        lookahead = get_next_token();
        has_lookahead = true;
        if (lookahead.type == TOKEN_ERROR_LEXICAL) {
            lexical_error(lookahead.line_number);
        }
    }
    return lookahead;
}

static void expect(token_type_t expected_type) {
    if (tok.type != expected_type) {
        syntax_error();
    }
    next_token();
}

static char *expect_identifier(void) {
    if (tok.type != TOKEN_IDENTIFIER) {
        syntax_error();
    }
    char *name = tok.value.v_string;
    next_token();
    return name;
}

static node_t *start(void);
static void prolog(void);
static node_t *func_list(void);
static node_t *func_def(void);
static bool main_opt(void);
static void newline_opt(void);
static data_type_t return_type_opt(void);
static data_type_t type(void);
static node_t *func_body(void);
static void param_list(node_t *func);
static void param_item(node_t *func);
static node_t *block(void);
static node_t *statement(void);
static void stmt_end(void);
static node_t *simple_stmt(void);
static node_t *var_def(void);
static data_type_t type_opt(void);
static node_t *return_stmt(void);
static node_t *expression_opt(void);
static node_t *assign_or_expr(void);
static node_t *if_stmt(void);
static node_t *while_stmt(void);
static node_t *expr_wrapper(void);

node_t *parse(void) {
    lexer_init();
    next_token();
    node_t *ast_root = start();

    if (tok.type != TOKEN_EOF) {
        syntax_error();
    }

    cleanup();

    if (unknown_type) {
        fprintf(stderr, "Semantic Error on Line %d: unknown data type!\n", unknown_type_line);
        ast_destroy(ast_root);
        exit(3); // Return 3
    }

    return ast_root;
}

// Start :: Prolog FuncList
static node_t *start(void) {
    prolog();
    return func_list();
}

// Prolog :: TOKEN_IMPORT "ifj26" TOKEN_DOT TOKEN_MULTIPLICATION TOKEN_NEWLINE
static void prolog(void) {
    expect(TOKEN_IMPORT);
    if (tok.type != TOKEN_IDENTIFIER || strcmp(tok.value.v_string, "ifj26") != 0) {
        syntax_error();
    }
    free(tok.value.v_string);
    next_token();
    expect(TOKEN_DOT);
    expect(TOKEN_MULTIPLICATION);
    expect(TOKEN_NEWLINE);
}

// FuncList :: FuncDef FuncList | eps
static node_t *func_list(void) {
    node_t *first = NULL;
    node_t *last = NULL;

    while (tok.type == TOKEN_MAIN_ANNOTATION || tok.type == TOKEN_DEF) {
        node_t *fn = func_def();
        if (first == NULL) {
            first = fn;
        } else {
            last->next = fn;
        }
        last = fn;
    }

    return first;
}

// FuncDef :: MainOpt TOKEN_DEF TOKEN_IDENTIFIER TOKEN_LEFT_PAREN ParamList TOKEN_RIGHT_PAREN ReturnTypeOpt TOKEN_ASSIGN FuncBody
static node_t *func_def(void) {
    bool is_main = main_opt();
    expect(TOKEN_DEF);

    char *func_name = expect_identifier();
    node_t *func = ast_create_func(func_name, TYPE_NONE, is_main);
    free(func_name);

    expect(TOKEN_LEFT_PAREN);
    param_list(func);
    expect(TOKEN_RIGHT_PAREN);

    func->data_type = return_type_opt();

    expect(TOKEN_ASSIGN);
    func->right = func_body();

    return func;
}

// MainOpt :: TOKEN_MAIN_ANNOTATION NewlineOpt | eps
static bool main_opt(void) {
    if (tok.type == TOKEN_MAIN_ANNOTATION) {
        next_token();
        newline_opt();
        return true;
    }
    return false;
}

// NewlineOpt :: TOKEN_NEWLINE | eps
static void newline_opt(void) {
    if (tok.type == TOKEN_NEWLINE) {
        next_token();
    }
}

// ReturnTypeOpt :: TOKEN_COLON Type | eps
static data_type_t return_type_opt(void) {
    if (tok.type == TOKEN_COLON) {
        next_token();
        return type();
    }
    return TYPE_NONE;
}

// Type :: TOKEN_INT | TOKEN_DOUBLE | TOKEN_STRING | TOKEN_UNIT | TOKEN_IDENTIFIER (chyba 3)
static data_type_t type(void) {
    data_type_t t = TYPE_NONE;
    switch (tok.type) {
        case TOKEN_INT:    t = TYPE_INT; break;
        case TOKEN_DOUBLE: t = TYPE_DOUBLE; break;
        case TOKEN_STRING: t = TYPE_STR; break;
        case TOKEN_UNIT:   t = TYPE_UNIT; break;
        case TOKEN_IDENTIFIER:
            if (!unknown_type) {
                unknown_type = true;
                unknown_type_line = tok.line_number;
            }
            free(tok.value.v_string);
            break;
        default:           syntax_error();
    }
    next_token();
    return t;
}

// FuncBody :: TOKEN_NEWLINE Block | Expression TOKEN_NEWLINE
static node_t *func_body(void) {
    if (tok.type == TOKEN_NEWLINE) {
        next_token();
        return block();
    } else {
        node_t *seq = ast_create_seq();
        ast_append_stmt(seq, expr_wrapper());
        expect(TOKEN_NEWLINE);
        return seq;
    }
}

// ParamList :: eps | ParamItem (TOKEN_COMMA ParamItem)* [TOKEN_COMMA]
static void param_list(node_t *func) {
    if (tok.type == TOKEN_RIGHT_PAREN) {
        return;
    }
    while (true) {
        param_item(func);
        if (tok.type != TOKEN_COMMA) {
            return;
        }
        next_token();
        if (tok.type == TOKEN_RIGHT_PAREN /* TODO scanner: && tok.newline_before */) {
            return;
        }
    }
}

// ParamItem :: TOKEN_IDENTIFIER TOKEN_COLON Type
static void param_item(node_t *func) {
    char *param_name = expect_identifier();
    expect(TOKEN_COLON);
    ast_append_param(func, ast_create_param(param_name, type()));
    free(param_name);
}

// Block :: TOKEN_INDENT Statement+ TOKEN_DEDENT
static node_t *block(void) {
    expect(TOKEN_INDENT);
    node_t *seq = ast_create_seq();
    do {
        ast_append_stmt(seq, statement());
    } while (tok.type != TOKEN_DEDENT);
    next_token();
    return seq;
}

// Statement :: IfStmt | WhileStmt | SimpleStmt StmtEnd
static node_t *statement(void) {
    node_t *result;
    switch (tok.type) {
        case TOKEN_IF:
            return if_stmt();
        case TOKEN_WHILE:
            return while_stmt();
        default:
            result = simple_stmt();
            stmt_end();
            return result;
    }
}

// StmtEnd :: TOKEN_NEWLINE | TOKEN_SEMICOLON [TOKEN_NEWLINE]
static void stmt_end(void) {
    if (tok.type == TOKEN_SEMICOLON) {
        next_token();
        if (tok.type == TOKEN_NEWLINE) {
            next_token();
        }
    } else if (tok.type == TOKEN_NEWLINE) {
        next_token();
    } else {
        syntax_error();
    }
}

// SimpleStmt :: VarDef | ReturnStmt | AssignOrExpr
static node_t *simple_stmt(void) {
    if (tok.type == TOKEN_VAL || tok.type == TOKEN_VAR) {
        return var_def();
    } else if (tok.type == TOKEN_RETURN) {
        return return_stmt();
    } else {
        return assign_or_expr();
    }
}

// VarDef :: (TOKEN_VAL | TOKEN_VAR) TOKEN_IDENTIFIER TypeOpt TOKEN_ASSIGN Expression
static node_t *var_def(void) {
    bool is_mut = (tok.type == TOKEN_VAR);
    next_token();

    char *var_name = expect_identifier();
    data_type_t var_type = type_opt();
    expect(TOKEN_ASSIGN);
    node_t *init_expr = expr_wrapper();
    node_t *def = is_mut ? ast_create_var_def(var_name, var_type, init_expr)
                         : ast_create_val_def(var_name, var_type, init_expr);
    free(var_name);
    return def;
}

// TypeOpt :: TOKEN_COLON Type | eps
static data_type_t type_opt(void) {
    if (tok.type == TOKEN_COLON) {
        next_token();
        return type();
    }
    return TYPE_NONE;
}

// ReturnStmt :: TOKEN_RETURN ExpressionOpt
static node_t *return_stmt(void) {
    next_token();
    return ast_create_return(expression_opt());
}

// ExpressionOpt :: Expression | eps
static node_t *expression_opt(void) {
    if (tok.type != TOKEN_NEWLINE &&
        tok.type != TOKEN_SEMICOLON &&
        tok.type != TOKEN_DEDENT &&
        tok.type != TOKEN_EOF) {
        return expr_wrapper();
    }
    return NULL;
}

// AssignOrExpr :: TOKEN_IDENTIFIER TOKEN_ASSIGN Expression | Expression
static node_t *assign_or_expr(void) {
    if (tok.type == TOKEN_IDENTIFIER && peek_token().type == TOKEN_ASSIGN) {
        char *var_name = tok.value.v_string;
        next_token();
        next_token();
        node_t *rhs = expr_wrapper();
        node_t *assign = ast_create_assign(var_name, rhs);
        free(var_name);
        return assign;
    }
    return expr_wrapper();
}

// IfStmt :: TOKEN_IF Expression TOKEN_THEN TOKEN_NEWLINE Block TOKEN_ELSE TOKEN_NEWLINE Block
static node_t *if_stmt(void) {
    next_token();
    node_t *cond = expr_wrapper();
    expect(TOKEN_THEN);
    expect(TOKEN_NEWLINE);
    node_t *then_block = block();
    expect(TOKEN_ELSE);
    expect(TOKEN_NEWLINE);
    node_t *else_block = block();
    return ast_create_branch(cond, then_block, else_block);
}

// WhileStmt :: TOKEN_WHILE Expression TOKEN_DO TOKEN_NEWLINE Block
static node_t *while_stmt(void) {
    next_token();
    node_t *cond = expr_wrapper();
    expect(TOKEN_DO);
    expect(TOKEN_NEWLINE);
    node_t *body_block = block();
    return ast_create_while(cond, body_block);
}

// Most medzi parser.c a precedence.c
static node_t *expr_wrapper(void) {
    return parse_expr();
}