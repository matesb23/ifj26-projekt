/*
 * Projekt: Překladač jazyka IFJ26
 * Soubor:  ast.c
 * Popis:   Konstruktory uzlů AST.
 * Vygenerovano pomoci AI: "claude: vygeneruj mi AST.h pro jazyk IFJ26, jen základní konstrukce, at muzu zacit testovat bez funckniho parseru"
 */
#include "ast.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Alokace s kontrolou - při selhání interní chyba 99 */
static void *xmalloc(size_t size) {
    void *p = calloc(1, size);
    if (p == NULL) {
        fprintf(stderr, "Chyba: nedostatek paměti\n");
        exit(99);
    }
    return p;
}

static char *xstrdup(const char *s) {
    char *copy = xmalloc(strlen(s) + 1);
    strcpy(copy, s);
    return copy;
}

ast_expr_t *ast_expr_int(long long value) {
    ast_expr_t *e = xmalloc(sizeof(ast_expr_t));
    e->kind = EXPR_INT;
    e->as.int_val = value;
    return e;
}

ast_expr_t *ast_expr_var(const char *name) {
    ast_expr_t *e = xmalloc(sizeof(ast_expr_t));
    e->kind = EXPR_VAR;
    e->as.var_name = xstrdup(name);
    return e;
}

ast_expr_t *ast_expr_binary(ast_op_t op, ast_expr_t *lhs, ast_expr_t *rhs) {
    ast_expr_t *e = xmalloc(sizeof(ast_expr_t));
    e->kind = EXPR_BINARY;
    e->as.binary.op = op;
    e->as.binary.lhs = lhs;
    e->as.binary.rhs = rhs;
    return e;
}

ast_expr_t *ast_expr_call(const char *name) {
    ast_expr_t *e = xmalloc(sizeof(ast_expr_t));
    e->kind = EXPR_CALL;
    e->as.call.name = xstrdup(name);
    return e;
}

void ast_call_add_arg(ast_expr_t *call, ast_expr_t *arg) {
    size_t n = call->as.call.argc;
    ast_expr_t **new_args = realloc(call->as.call.args, (n + 1) * sizeof(ast_expr_t *));
    if (new_args == NULL) {
        fprintf(stderr, "Chyba: nedostatek paměti\n");
        exit(99);
    }
    new_args[n] = arg;
    call->as.call.args = new_args;
    call->as.call.argc = n + 1;
}

ast_stmt_t *ast_stmt_new(stmt_kind_t kind) {
    ast_stmt_t *s = xmalloc(sizeof(ast_stmt_t));
    s->kind = kind;
    return s;
}

ast_func_t *ast_func_new(const char *name, ast_type_t ret_type) {
    ast_func_t *f = xmalloc(sizeof(ast_func_t));
    f->name = xstrdup(name);
    f->ret_type = ret_type;
    return f;
}

/* TODO: uvolňování stromu (ast_free) */
