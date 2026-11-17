/* TESTY GENEROVANE CLAUDE AI
 * Projekt: Překladač jazyka IFJ26
 * Soubor:  test_codegen.c
 * Popis:   Ruční test generátoru - postavíme strom pro tenhle program:
 *
 *   def add(a: Int, b: Int): Int = a + b
 *
 *   @main
 *   def main(): Unit
 *       val x = add(1, 2) * 3
 *       if x > 5
 *           print(x)
 *       else
 *           print(0)
 *
 * a vypíšeme jeho IFJcode26. Očekávaný výstup po interpretaci: 9
 * (Parser zatím není, strom stavíme ručně.)
 */
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "generator.h"

int main(void) {
    ast_program_t program = {0};

    /* def add(a: Int, b: Int): Int = a + b */
    ast_func_t *add = ast_func_new("add", AT_INT);
    add->param_count = 2;
    add->params = calloc(2, sizeof(ast_var_t));
    add->params[0].name = "a";
    add->params[0].type = AT_INT;
    add->params[1].name = "b";
    add->params[1].type = AT_INT;

    ast_stmt_t *add_body = ast_stmt_new(STMT_EXPR);
    add_body->as.expr = ast_expr_binary(OP_ADD, ast_expr_var("a"), ast_expr_var("b"));
    add->body = add_body;

    /* FUNC main : Unit @main */
    ast_func_t *mainf = ast_func_new("main", AT_UNIT);
    mainf->is_main = true;

    /* VAL x = BINOP * (CALL add (INT 1, INT 2), INT 3) */
    ast_expr_t *call_add = ast_expr_call("add");
    ast_call_add_arg(call_add, ast_expr_int(1));
    ast_call_add_arg(call_add, ast_expr_int(2));

    ast_stmt_t *val_x = ast_stmt_new(STMT_VARDEF);
    val_x->as.vardef.var.name = "x";
    val_x->as.vardef.var.type = AT_INT;
    val_x->as.vardef.var.is_mutable = false;
    val_x->as.vardef.init = ast_expr_binary(OP_MUL, call_add, ast_expr_int(3));

    /* IF (BINOP > (ID x, INT 5)) then print(x) else print(0) */
    ast_expr_t *print_x = ast_expr_call("print");
    ast_expr_t *x_ref = ast_expr_var("x");
    x_ref->type = AT_INT; /* typ by doplnila sémantika; bez něj by print vypsal "()" */
    ast_call_add_arg(print_x, x_ref);
    ast_stmt_t *then_branch = ast_stmt_new(STMT_EXPR);
    then_branch->as.expr = print_x;

    ast_expr_t *print_0 = ast_expr_call("print");
    ast_call_add_arg(print_0, ast_expr_int(0));
    ast_stmt_t *else_branch = ast_stmt_new(STMT_EXPR);
    else_branch->as.expr = print_0;

    ast_stmt_t *if_stmt = ast_stmt_new(STMT_IF);
    if_stmt->as.branch.cond = ast_expr_binary(OP_GT, ast_expr_var("x"), ast_expr_int(5));
    if_stmt->as.branch.then_body = then_branch;
    if_stmt->as.branch.else_body = else_branch;

    /* tělo mainu: val x; if ... */
    val_x->next = if_stmt;
    mainf->body = val_x;

    /* program = [add, main] */
    program.funcs = add;
    add->next = mainf;

    codegen_program(&program);
    return 0;
}
