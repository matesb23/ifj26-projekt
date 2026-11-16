/*
 * Projekt: Překladač jazyka IFJ26
 * Soubor:  generator.c
 * Popis:   Generátor kódu IFJcode26. Procházíme AST do hloubky (DFS):
 *          u výrazu nejdřív levý a pravý podstrom, pak teprve operátor,
 *          takže výsledek každého podvýrazu skončí na datovém zásobníku.
 * Autoři:  xbalcam00, Matěj Balcar
 *
 * Domluvené konvence:
 *  - hodnota výrazu je vždy na vrcholu datového zásobníku (PUSHS/ADDS/...)
 *  - volání funkce: volající dá argumenty na zásobník zleva doprava a CALL,
 *    funkce si je přendá do parametrů a výsledek nechá na zásobníku
 *  - lokální proměnné jsou v LF
 */
#include "generator.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* počítadlo pro unikátní návěští (if/else, cykly, ...) */
static int label_count = 0;

static void gen_expr(ast_expr_t *e);
static void gen_statements(ast_stmt_t *s);

/* Volání vestavěné funkce print - hodnotu vypíšeme přes pomocnou proměnnou */
static void gen_print(ast_expr_t *arg) {
    gen_expr(arg);
    printf("POPS GF@tmp1\n");
    printf("WRITE GF@tmp1\n");
}

/* Volání funkce: argumenty na zásobník zleva doprava, pak CALL */
static void gen_call(ast_expr_t *e) {
    for (size_t i = 0; i < e->as.call.argc; i++) {
        gen_expr(e->as.call.args[i]);
    }
    printf("CALL $fn_%s\n", e->as.call.name);
    /* TODO: ostatní vestavěné funkce (readInt, strLength, ...) */
}

/* Vygeneruje výraz tak, aby jeho hodnota zůstala na vrcholu zásobníku */
static void gen_expr(ast_expr_t *e) {
    switch (e->kind) {
    case EXPR_INT:
        printf("PUSHS int@%lld\n", e->as.int_val);
        break;

    case EXPR_VAR:
        /* TODO: unikátní jména - zatím předpokládáme, že se jména neopakují */
        printf("PUSHS LF@%s\n", e->as.var_name);
        break;

    case EXPR_BINARY:
        /* nejdřív oba podstromy (DFS zleva), pak instrukce operátoru */
        gen_expr(e->as.binary.lhs);
        gen_expr(e->as.binary.rhs);
        switch (e->as.binary.op) {
        case OP_ADD: printf("ADDS\n"); break;
        case OP_SUB: printf("SUBS\n"); break;
        case OP_MUL: printf("MULS\n"); break;
        case OP_DIV: printf("IDIVS\n"); break; /* TODO: DIVS pro Double */
        case OP_LT:  printf("LTS\n"); break;
        case OP_GT:  printf("GTS\n"); break;
        case OP_EQ:  printf("EQS\n"); break;
        }
        break;

    case EXPR_CALL:
        gen_call(e);
        break;
    }
}

/* Jeden příkaz */
static void gen_statement(ast_stmt_t *s) {
    switch (s->kind) {
    case STMT_VARDEF:
        /* TODO: DEFVAR uvnitř while by při druhé iteraci spadl (chyba 52),
         * až budeme mít cykly, musí se DEFVARy přesunout na začátek funkce */
        printf("DEFVAR LF@%s\n", s->as.vardef.var.name);
        gen_expr(s->as.vardef.init);
        printf("POPS LF@%s\n", s->as.vardef.var.name);
        break;

    case STMT_EXPR:
        /* print zatím umíme jen jako samostatný příkaz */
        if (s->as.expr->kind == EXPR_CALL &&
            strcmp(s->as.expr->as.call.name, "print") == 0) {
            gen_print(s->as.expr->as.call.args[0]);
        } else {
            gen_expr(s->as.expr);
            printf("POPS GF@tmp1\n"); /* hodnotu zahodíme */
        }
        break;

    case STMT_IF: {
        /* vidím uzel IF -> podívám se na podmínku (levý potomek),
         * z té udělám skok, pak návěští pro then a else větev */
        int label = label_count++;
        gen_expr(s->as.branch.cond);
        printf("PUSHS bool@false\n");
        printf("JUMPIFEQS $else_%d\n", label); /* podmínka neplatí -> else */
        gen_statements(s->as.branch.then_body);
        printf("JUMP $endif_%d\n", label);
        printf("LABEL $else_%d\n", label);
        if (s->as.branch.else_body != NULL) {
            gen_statements(s->as.branch.else_body);
        }
        printf("LABEL $endif_%d\n", label);
        break;
    }
    }
}

/* Blok příkazů = spojový seznam */
static void gen_statements(ast_stmt_t *s) {
    while (s != NULL) {
        gen_statement(s);
        s = s->next;
    }
}

/* Jedna funkce: návěští, rámec, parametry ze zásobníku, tělo */
static void gen_function(ast_func_t *f) {
    printf("\n# funkce %s\n", f->name);
    printf("LABEL $fn_%s\n", f->name);
    printf("CREATEFRAME\n");
    printf("PUSHFRAME\n");

    /* parametry popujeme v opačném pořadí - poslední argument je na vrcholu */
    for (size_t i = 0; i < f->param_count; i++) {
        printf("DEFVAR LF@%s\n", f->params[i].name);
    }
    for (size_t i = f->param_count; i > 0; i--) {
        printf("POPS LF@%s\n", f->params[i - 1].name);
    }

    /* tělo; poslední příkaz-výraz je návratová hodnota funkce */
    ast_stmt_t *s = f->body;
    while (s != NULL) {
        if (s->next == NULL && s->kind == STMT_EXPR && f->ret_type != AT_UNIT) {
            gen_expr(s->as.expr); /* výsledek necháme na zásobníku */
        } else {
            gen_statement(s);
        }
        s = s->next;
    }
    if (f->ret_type == AT_UNIT) {
        printf("PUSHS nil@nil\n"); /* Unit funkce vrací nil */
    }
    /* TODO: příkaz return (skok sem na konec funkce) */

    printf("POPFRAME\n");
    printf("RETURN\n");
}

void codegen_program(ast_program_t *program) {
    printf(".IFJcode26\n");
    printf("DEFVAR GF@tmp1\n"); /* pomocná proměnná např. pro WRITE */

    /* najdeme funkci s @main a program začne jejím zavoláním */
    ast_func_t *main_func = NULL;
    for (ast_func_t *f = program->funcs; f != NULL; f = f->next) {
        if (f->is_main) {
            main_func = f;
        }
    }
    if (main_func == NULL) {
        /* tohle by měla odchytit už sémantika */
        fprintf(stderr, "Chyba: program nemá funkci s @main\n");
        exit(99);
    }
    printf("CALL $fn_%s\n", main_func->name);
    printf("EXIT int@0\n");

    for (ast_func_t *f = program->funcs; f != NULL; f = f->next) {
        gen_function(f);
    }
}
