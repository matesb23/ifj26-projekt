#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include "parser.h"
#include "scanner.h"
#include "precedence.h"
#include "hashtable.h"

static token_t current_token;
static htab_t *global_symtable = NULL;

_Noreturn void syntax_error(void) {
    fprintf(stderr, "Syntax Error on Line %d!\n", current_token.line_number);
    lexer_free();
    if (global_symtable != NULL) {
        htab_free(global_symtable);
    }
    exit(2); // Return 2
}

static void next_token(void) {
    current_token = get_next_token();
    if (current_token.type == TOKEN_ERROR_LEXICAL) {
        fprintf(stderr, "Lexical Error on Line %d!\n", current_token.line_number);
        lexer_free();
        if (global_symtable != NULL) {
            htab_free(global_symtable);
        }
        exit(1); // Return 1
    }
}

static void expect(token_type_t expected_type) {
    if (current_token.type != expected_type) {
        syntax_error();
    }
    next_token();
}

static void start(void);
static void prolog(void);
static void func_list(void);
static void func_def(void);
static void main_opt(void);
static void newline_opt(void);
static void return_type_opt(void);
static data_type_t type(void);
static void func_body(void);
static void param_list(void);
static void param_list_prime(void);
static void param_tail(void);
static void param_item(void);
static void block(void);
static void statement_list(void);
static void statement_list_prime(void);
static void statement(void);
static void stmt_end(void);
static void simple_stmt(void);
static void var_def(void);
static void type_opt(void);
static void return_stmt(void);
static void expression_opt(void);
static void assign_or_expr(void);
static void if_stmt(void);
static void while_stmt(void);
static void expr_wrapper(void);

bool parse(void) {
    lexer_init();
    global_symtable = htab_init(101);
    if (global_symtable == NULL) {
        exit(99);
    }

    next_token();
    start();

    if (current_token.type != TOKEN_EOF) {
        syntax_error();
    }

    htab_free(global_symtable);
    lexer_free();
    return true;
}

// Start :: Prolog TOKEN_NEWLINE FuncList TOKEN_EOF
static void start(void) {
    prolog();
    expect(TOKEN_NEWLINE);
    func_list();
}

// Prolog :: TOKEN_IMPORT TOKEN_IDENTIFIER TOKEN_DOT? TOKEN_MULTIPLICATION
static void prolog(void) {
    expect(TOKEN_IMPORT);
    expect(TOKEN_IDENTIFIER);
    //expect(TOKEN_DOT);
    expect(TOKEN_MULTIPLICATION);
}

// FuncList :: FuncDef FuncList | eps
static void func_list(void) {
    while (current_token.type == TOKEN_MAIN_ANNOTATION || current_token.type == TOKEN_DEF) {
        func_def();
    }
}

// FuncDef :: MainOpt TOKEN_DEF TOKEN_IDENTIFIER TOKEN_LEFT_PAREN ParamList TOKEN_RIGHT_PAREN ReturnTypeOpt TOKEN_ASSIGN FuncBody
static void func_def(void) {
    main_opt();
    expect(TOKEN_DEF);

    if (current_token.type != TOKEN_IDENTIFIER) {
        syntax_error();
    }
    
    htab_item_t *func_item = htab_lookup_add(global_symtable, current_token.value.v_string);
    func_item->is_function = true;
    next_token();

    expect(TOKEN_LEFT_PAREN);
    param_list();
    expect(TOKEN_RIGHT_PAREN);

    return_type_opt();

    expect(TOKEN_ASSIGN);
    func_body();
}

// MainOpt :: TOKEN_MAIN_ANNOTATION NewlineOpt | eps
static void main_opt(void) {
    if (current_token.type == TOKEN_MAIN_ANNOTATION) {
        next_token();
        newline_opt();
    }
}

// NewlineOpt :: TOKEN_NEWLINE | eps
static void newline_opt(void) {
    if (current_token.type == TOKEN_NEWLINE) {
        next_token();
    }
}

// ReturnTypeOpt :: TOKEN_COLON Type | eps
static void return_type_opt(void) {
    if (current_token.type == TOKEN_COLON) {
        next_token();
        type();
    }
}

// Type :: TOKEN_INT | TOKEN_DOUBLE | TOKEN_STRING | TOKEN_UNIT
static data_type_t type(void) {
    data_type_t t;
    switch (current_token.type) {
        case TOKEN_INT:    t = TYPE_INT; break;
        case TOKEN_DOUBLE: t = TYPE_DOUBLE; break;
        case TOKEN_STRING: t = TYPE_STR; break;
        case TOKEN_UNIT:   t = TYPE_UNIT; break;
        default:           syntax_error();
    }
    next_token();
    return t;
}

// FuncBody :: Expression TOKEN_NEWLINE | Block
static void func_body(void) {
    if (current_token.type == TOKEN_NEWLINE) {
        block();
    } else {
        expr_wrapper();
        expect(TOKEN_NEWLINE);
    }
}

// ParamList :: ParamItem ParamListPrime | eps
static void param_list(void) {
    if (current_token.type == TOKEN_IDENTIFIER) {
        param_item();
        param_list_prime();
    }
}

// ParamListPrime :: TOKEN_COMMA ParamTail | eps
static void param_list_prime(void) {
    if (current_token.type == TOKEN_COMMA) {
        next_token();
        param_tail();
    }
}

// ParamTail :: ParamItem ParamListPrime | eps
static void param_tail(void) {
    if (current_token.type == TOKEN_IDENTIFIER) {
        param_item();
        param_list_prime();
    }
}

// ParamItem :: TOKEN_IDENTIFIER TOKEN_COLON Type
static void param_item(void) {
    expect(TOKEN_IDENTIFIER);
    expect(TOKEN_COLON);
    type();
}

// Block :: TOKEN_NEWLINE TOKEN_INDENT StatementList TOKEN_DEDENT
static void block(void) {
    expect(TOKEN_NEWLINE);
    expect(TOKEN_INDENT);
    statement_list();
    expect(TOKEN_DEDENT);
}

// StatementList :: Statement StatementListPrime
static void statement_list(void) {
    statement();
    statement_list_prime();
}

// StatementListPrime :: Statement StatementListPrime | eps
static void statement_list_prime(void) {
    while (current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF) {
        statement();
    }
}

// Statement :: SimpleStmt StmtEnd | IfStmt | WhileStmt
static void statement(void) {
    switch (current_token.type) {
        case TOKEN_IF:
            if_stmt();
            break;
        case TOKEN_WHILE:
            while_stmt();
            break;
        default:
            simple_stmt();
            stmt_end();
            break;
    }
}

// StmtEnd :: TOKEN_NEWLINE
static void stmt_end(void) {
    if (current_token.type == TOKEN_NEWLINE) {
        next_token();
    } else {
        syntax_error();
    }
}

// SimpleStmt :: VarDef | ReturnStmt | AssignOrExpr
static void simple_stmt(void) {
    if (current_token.type == TOKEN_VAL || current_token.type == TOKEN_VAR) {
        var_def();
    } else if (current_token.type == TOKEN_RETURN) {
        return_stmt();
    } else {
        assign_or_expr();
    }
}

// VarDef :: (TOKEN_VAL | TOKEN_VAR) TOKEN_IDENTIFIER TypeOpt TOKEN_ASSIGN Expression
static void var_def(void) {
    bool is_mut = (current_token.type == TOKEN_VAR);
    next_token();

    if (current_token.type != TOKEN_IDENTIFIER) {
        syntax_error();
    }
    htab_item_t *var_item = htab_lookup_add(global_symtable, current_token.value.v_string);
    var_item->is_mutable = is_mut;
    var_item->is_function = false;
    next_token();

    type_opt();
    expect(TOKEN_ASSIGN);
    expr_wrapper();
}

// TypeOpt :: TOKEN_COLON Type | eps
static void type_opt(void) {
    if (current_token.type == TOKEN_COLON) {
        next_token();
        type();
    }
}

// ReturnStmt :: TOKEN_RETURN ExpressionOpt
static void return_stmt(void) {
    next_token();
    expression_opt();
}

// ExpressionOpt :: Expression | eps
static void expression_opt(void) {
    if (current_token.type != TOKEN_NEWLINE &&
        current_token.type != TOKEN_DEDENT && 
        current_token.type != TOKEN_EOF) {
        expr_wrapper();
    }
}

// AssignOrExpr :: Expression
static void assign_or_expr(void) {
    expr_wrapper();
}

// IfStmt :: TOKEN_IF Expression TOKEN_THEN Block TOKEN_ELSE Block
static void if_stmt(void) {
    next_token();
    expr_wrapper();
    expect(TOKEN_THEN);
    block();
    expect(TOKEN_ELSE);
    block();
}

// WhileStmt :: TOKEN_WHILE Expression TOKEN_DO Block
static void while_stmt(void) {
    next_token();
    expr_wrapper();
    expect(TOKEN_DO);
    block();
}

// Mostík medzi parser.c a precedence.c
static void expr_wrapper(void) {
    // TODO: Zavolať precedenčnú analýzu výrazov
}