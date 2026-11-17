/* TESTY GENEROVANE CLAUDE AI
 * Projekt: Překladač jazyka IFJ26
 * Soubor:  test_literals.c
 * Popis:   Ruční test literálů Double, String a Unit. Strom odpovídá programu:
 *
 *   @main
 *   def main(): Unit =
 *       print("Hello, svete # \\ ok\n")   // mezera, #, \ a nový řádek se escapují
 *       print(2.5)                         // WRITE float -> %a -> 0x1.4p+1
 *       print(toStr(2.5))                  // FLOAT2STR -> 2.50
 *       print(())                          // Unit -> ()
 *       print("")                          // prázdný řetězec -> nic
 *       val s = "a b"
 *       print(strLength(s))                // 3
 *       val u = ()
 *       print(toStr(u))                    // ()
 *       print(subStr("ahoj svete", 5, 10)) // svete
 *       print("\n")
 *
 * Očekávaný výstup interpretu:
 *   Hello, svete # \ ok
 *   0x1.4p+12.50()3()svete
 */
#include "ast.h"
#include "generator.h"

/* příkaz print(arg) */
static ast_stmt_t *print_stmt(ast_expr_t *arg) {
    ast_expr_t *call = ast_expr_call("print");
    ast_call_add_arg(call, arg);
    ast_stmt_t *s = ast_stmt_new(STMT_EXPR);
    s->as.expr = call;
    return s;
}

/* volání vestavěné funkce s jedním argumentem, výsledek daného typu */
static ast_expr_t *call1(const char *name, ast_expr_t *arg, ast_type_t result) {
    ast_expr_t *call = ast_expr_call(name);
    ast_call_add_arg(call, arg);
    call->type = result;
    return call;
}

/* val name = init */
static ast_stmt_t *val_stmt(char *name, ast_type_t type, ast_expr_t *init) {
    ast_stmt_t *s = ast_stmt_new(STMT_VARDEF);
    s->as.vardef.var.name = name;
    s->as.vardef.var.type = type;
    s->as.vardef.init = init;
    return s;
}

/* proměnná s typem (typ by jinak doplnila sémantika) */
static ast_expr_t *var(const char *name, ast_type_t type) {
    ast_expr_t *e = ast_expr_var(name);
    e->type = type;
    return e;
}

int main(void) {
    ast_program_t program = {0};
    ast_func_t *mainf = ast_func_new("main", AT_UNIT);
    mainf->is_main = true;

    ast_expr_t *sub = ast_expr_call("subStr");
    ast_call_add_arg(sub, ast_expr_string("ahoj svete"));
    ast_call_add_arg(sub, ast_expr_int(5));
    ast_call_add_arg(sub, ast_expr_int(10));
    sub->type = AT_STRING;

    ast_stmt_t *stmts[] = {
        print_stmt(ast_expr_string("Hello, svete # \\ ok\n")),
        print_stmt(ast_expr_double(2.5)),
        print_stmt(call1("toStr", ast_expr_double(2.5), AT_STRING)),
        print_stmt(ast_expr_unit()),
        print_stmt(ast_expr_string("")),
        val_stmt("s", AT_STRING, ast_expr_string("a b")),
        print_stmt(call1("strLength", var("s", AT_STRING), AT_INT)),
        val_stmt("u", AT_UNIT, ast_expr_unit()),
        print_stmt(call1("toStr", var("u", AT_UNIT), AT_STRING)),
        print_stmt(sub),
        print_stmt(ast_expr_string("\n")),
    };
    size_t count = sizeof(stmts) / sizeof(stmts[0]);

    /* spojíme příkazy do seznamu přes next */
    for (size_t i = 0; i + 1 < count; i++) {
        stmts[i]->next = stmts[i + 1];
    }
    mainf->body = stmts[0];
    program.funcs = mainf;

    codegen_program(&program);
    return 0;
}
