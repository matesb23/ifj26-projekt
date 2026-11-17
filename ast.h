/*
 * Projekt: Překladač jazyka IFJ26
 * Soubor:  ast.h
 * Popis:   Abstraktní syntaktický strom - domluvená struktura mezi parserem
 *          a generátorem kódu. Zatím jen základní konstrukce, budeme přidávat.
 * Vygenerovano pomoci AI: "claude: vygeneruj mi AST.h pro jazyk IFJ26, jen základní konstrukce, at muzu zacit testovat bez funckniho parseru"
 */
#ifndef AST_H
#define AST_H

#include <stdbool.h>
#include <stddef.h>

/* Datové typy jazyka */
typedef enum {
    AT_UNIT,
    AT_INT,
    AT_DOUBLE,
    AT_STRING,
} ast_type_t;

/* Operátory ve výrazech */
typedef enum {
    OP_ADD, /* + */
    OP_SUB, /* - */
    OP_MUL, /* * */
    OP_DIV, /* / */
    OP_LT,  /* <  */
    OP_GT,  /* >  */
    OP_EQ,  /* == */
    OP_LE,  /* <= */
    OP_GE,  /* >= */
    OP_NE,  /* != */
    OP_UN_MINUS /* unární minus */
} ast_op_t;

typedef struct ast_expr ast_expr_t;
typedef struct ast_stmt ast_stmt_t;
typedef struct ast_func ast_func_t;

/* Proměnná nebo parametr funkce */
typedef struct {
    char *name;
    ast_type_t type;
    bool is_mutable; /* var = true, val = false */
} ast_var_t;

/* Druhy uzlů výrazu */
typedef enum {
    EXPR_INT,    /* celočíselný literál, např. INT 5 */
    EXPR_VAR,    /* použití proměnné, např. ID x */
    EXPR_BINARY, /* binární operace, např. BINOP * */
    EXPR_CALL,   /* volání funkce, např. CALL add */
    EXPR_DOUBLE,  /* desetinný literál, např. DOUBLE 3.14 */
    EXPR_STRING   /* řetězcový literál, např. STRING "hello" */
} expr_kind_t;

struct ast_expr {
    expr_kind_t kind;
    ast_type_t type; /* typ výrazu, určený sémantikou */
    union {
        long long int_val; /* EXPR_INT */
        char *var_name;    /* EXPR_VAR */
        double double_val; /* EXPR_DOUBLE */
        char *string_val;  /* EXPR_STRING */
        struct {
            ast_op_t op;
            ast_expr_t *lhs; /* levý potomek */
            ast_expr_t *rhs; /* pravý potomek */
        } binary;
        struct {
            char *name;        /* jméno volané funkce */
            ast_expr_t **args; /* argumenty */
            size_t argc;
        } call;
    } as;
};

/* Druhy příkazů */
typedef enum {
    STMT_VARDEF, /* val x = ... / var x = ... */
    STMT_EXPR,   /* samostatný výraz (typicky volání) */
    STMT_IF,     /* if ... else ... */
    STMT_ASSIGN, /* přiřazení, např. x = 5 */
    STMT_WHILE,  /* while ... */
    STMT_RETURN  /* return ... */

} stmt_kind_t;

struct ast_stmt {
    stmt_kind_t kind;
    ast_stmt_t *next; /* další příkaz ve stejném bloku (spojový seznam) */
    union {
        struct {
            ast_var_t var;
            ast_expr_t *init;
        } vardef;
        ast_expr_t *expr;
        struct {
            ast_expr_t *cond;
            ast_stmt_t *then_body;
            ast_stmt_t *else_body; /* NULL, když else není */
        } branch;
    } as;
};

/* Definice funkce */
struct ast_func {
    char *name;
    ast_var_t *params;
    size_t param_count;
    ast_type_t ret_type;
    bool is_main; /* anotace @main */
    ast_stmt_t *body;
    ast_func_t *next; /* další funkce v programu */
};

/* Celý program = seznam funkcí */
typedef struct {
    ast_func_t *funcs;
} ast_program_t;

/* Pomocné konstruktory (ast.c) */
ast_expr_t *ast_expr_int(long long value);
ast_expr_t *ast_expr_var(const char *name);
ast_expr_t *ast_expr_binary(ast_op_t op, ast_expr_t *lhs, ast_expr_t *rhs);
ast_expr_t *ast_expr_call(const char *name);
void ast_call_add_arg(ast_expr_t *call, ast_expr_t *arg);
ast_stmt_t *ast_stmt_new(stmt_kind_t kind);
ast_func_t *ast_func_new(const char *name, ast_type_t ret_type);

#endif /* AST_H */
