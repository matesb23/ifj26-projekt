/*
 * Projekt: Překladač jazyka IFJ26
 * Soubor:  generator.c
 * Popis:   Generator kódu IFJcode26. Pruchod AST do hloubky (DFS):
 *          u vyrazu nejdrvv levy a pravy podstrom, pak operator,
 *          takze vysledek kazdeho podvyrazu skonci na datovém zzsobniku.
 * Autoři:  xbalcam00, Matěj Balcar
 *
 * Domluvene konvence:
 *  - hodnota vyrazu je vzdy na vrcholu datoveho zasobniku
 *  - zasobnik: vyraz nechá na zasobniku presne jednu hodnotu navic,
 *    prikaz nechá zasobnik beze zmeny (kolik push, tolik pop)
 *  - volani funkce: volajici pushne argumenty zleva doprava a da CALL,
 *    funkce si je popne do parametru a vysledek necha na zasobniku
 *  - lokalni promenne jsou v LF, pomocne tmp1-tmp5 v GF
 *  - navesti: kazde musi byt unikatni, proto ma cislo z label_count
 *  - vyhodnoceni: vyraz se vyhodnoti vzdy, i kdyz se jeho hodnota
 *    zahodi, protoze muze mit vedlejsi ucinky
 */
#include "generator.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// pocitadlo pro navesti - cykly atd
static int label_count = 0;

// funkce, kterou prave generujeme - potrebuje ji return, aby vedel, kam skocit
static ast_func_t *current_func = NULL;

static void gen_expr(ast_expr_t *e);
static void gen_statements(ast_stmt_t *s);


// vypise retezec jako konstantu IFJcode26 (string@...)
// mezery, konce radku a jine znaky s kodem 0-32, dale # (35) a \ (92)
// by rozbily radek s instrukci, takze se podle specifikace (7.3)
// zapisuji jako \ + trimistny desitkovy kod, napr. mezera -> \032
static void print_string_const(const char *s) {
    printf("string@");
    // provedeme pretypovani na unsigned char, znaky s ascii vyssi nez 127 potrebujeme ponechat kladne
    for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; p++) {
        if (*p <= 32 || *p == 35 || *p == 92) {
            printf("\\%03d", *p);
        } else {
            putchar(*p);
        }
    }
}


// volani vestavene funkce print, hodnotu vypiseme pres promennou
static void gen_print(ast_expr_t *arg) {
    // musime zkusit generovat i pripadny prikaz co se muze "schovavat" uvnitr Unit - proto gen_expr
    // napr def pozdrav(): Unit = print("ahoj")
    // print(pozdrav()) -> musi vypsat "ahoj()"
    gen_expr(arg);
    printf("POPS GF@tmp1\n"); 
    if (arg->type == AT_UNIT) {
        // print ma vypsat (), write by hodnotu nil vypsal jako nil
        printf("WRITE string@()\n");
    } else {
        printf("WRITE GF@tmp1\n");
    }
}

// read pri chybe nebo eof vraci nil
// vestavene funkce ale musi vratit vychozi hodnotu (0, 0.0, "")
// mohli bychom pak mit int = nil -> problem
static void gen_read(const char *type, const char *default_value) {
    int label = label_count++;
    printf("READ GF@tmp1 %s\n", type);
    printf("JUMPIFNEQ $read_ok_%d GF@tmp1 nil@nil\n", label);
    printf("MOVE GF@tmp1 %s\n", default_value);
    printf("LABEL $read_ok_%d\n", label);
    printf("PUSHS GF@tmp1\n");   // vysledek na zasobnik
}

// vestavene funkce generuje primo, uzivatelske pres call
static void gen_call(ast_expr_t *e) {
    const char *name = e->as.call.name;

    if (strcmp(name, "readInt") == 0) {
        gen_read("int", "int@0");
        return;
    }
    if (strcmp(name, "readDouble") == 0) {
        gen_read("float", "float@0x0p+0");
        return;
    }
    if (strcmp(name, "readLine") == 0) {
        gen_read("string", "string@");
        return;
    }
 if (strcmp(name, "strLength") == 0) {
        gen_expr(e->as.call.args[0]);
        printf("POPS GF@tmp1\n");
        printf("STRLEN GF@tmp2 GF@tmp1\n");
        printf("PUSHS GF@tmp2\n");
        return;
    }
    if (strcmp(name, "chr") == 0) {
        gen_expr(e->as.call.args[0]);
        printf("INT2CHARS\n");       // mimo 0-127 skonci interpret chybou sam
        return;
    }
    if (strcmp(name, "toInt") == 0) {
        gen_expr(e->as.call.args[0]);
        printf("FLOAT2INTS\n");
        return;
    }
    if (strcmp(name, "toStr") == 0) {
        ast_expr_t *arg = e->as.call.args[0];
        gen_expr(arg);
        if (arg->type == AT_INT) {
            printf("INT2STRS\n");
        } else if (arg->type == AT_DOUBLE) {
            printf("FLOAT2STRS\n");
        } else if (arg->type == AT_UNIT) {
            printf("POPS GF@tmp1\n");
            printf("PUSHS string@()\n");
        }
        // string uz je retezec, nic jineho se nedela
        return;
    }
    if (strcmp(name, "ord") == 0) {
        int label = label_count++;
        gen_expr(e->as.call.args[0]);
        gen_expr(e->as.call.args[1]);
        printf("POPS GF@tmp2\n");                    // index 
        printf("POPS GF@tmp1\n");                    // řetězec 
        printf("STRLEN GF@tmp3 GF@tmp1\n");
        printf("LT GF@tmp4 GF@tmp2 int@0\n");        // index < 0 ? 
        printf("JUMPIFEQ $ord_bad_%d GF@tmp4 bool@true\n", label);
        printf("LT GF@tmp4 GF@tmp2 GF@tmp3\n");      // index < délka ? 
        printf("JUMPIFEQ $ord_bad_%d GF@tmp4 bool@false\n", label);
        printf("STRI2INT GF@tmp5 GF@tmp1 GF@tmp2\n");
        printf("JUMP $ord_end_%d\n", label);
        printf("LABEL $ord_bad_%d\n", label);
        printf("MOVE GF@tmp5 int@-1\n");
        printf("LABEL $ord_end_%d\n", label);
        printf("PUSHS GF@tmp5\n");
        return;
    }
    if (strcmp(name, "subStr") == 0) {
        int label = label_count++;
        gen_expr(e->as.call.args[0]);
        gen_expr(e->as.call.args[1]);
        gen_expr(e->as.call.args[2]);
        printf("POPS GF@tmp3\n");                    // end 
        printf("POPS GF@tmp2\n");                    // start 
        printf("POPS GF@tmp1\n");                    // řetězec 
        printf("STRLEN GF@tmp4 GF@tmp1\n");
        // kontroly mezi ze specifikace -> chyba 40 
        printf("LT GF@tmp5 GF@tmp2 int@0\n");
        printf("JUMPIFEQ $err40 GF@tmp5 bool@true\n");    // start < 0 
        printf("LT GF@tmp5 GF@tmp3 int@0\n");
        printf("JUMPIFEQ $err40 GF@tmp5 bool@true\n");    // end < 0 
        printf("GT GF@tmp5 GF@tmp2 GF@tmp3\n");
        printf("JUMPIFEQ $err40 GF@tmp5 bool@true\n");    // start > end 
        printf("LT GF@tmp5 GF@tmp2 GF@tmp4\n");
        printf("JUMPIFEQ $err40 GF@tmp5 bool@false\n");   // start >= délka 
        printf("GT GF@tmp5 GF@tmp3 GF@tmp4\n");
        printf("JUMPIFEQ $err40 GF@tmp5 bool@true\n");    // end > délka 
        // poskladani retezce znak po znaku
        printf("MOVE GF@tmp4 string@\n");                 // vysledek 
        printf("LABEL $substr_loop_%d\n", label);
        printf("JUMPIFEQ $substr_end_%d GF@tmp2 GF@tmp3\n", label);
        printf("GETCHAR GF@tmp5 GF@tmp1 GF@tmp2\n");
        printf("CONCAT GF@tmp4 GF@tmp4 GF@tmp5\n");
        printf("ADD GF@tmp2 GF@tmp2 int@1\n");
        printf("JUMP $substr_loop_%d\n", label);
        printf("LABEL $substr_end_%d\n", label);
        printf("PUSHS GF@tmp4\n");
        return;
    }
    for (size_t i = 0; i < e->as.call.argc; i++) {
        gen_expr(e->as.call.args[i]);
    }
    printf("CALL $fn_%s\n", name);
}


// generuje vyraz a jeho hodnota zustava na vrcholu zasobniku
static void gen_expr(ast_expr_t *e) {
    switch (e->kind) {
    case EXPR_INT:
        printf("PUSHS int@%lld\n", e->as.int_val);
        break;

    case EXPR_VAR:
        // TODO: unikatni jmena, zatim neresime jestli se opakuji 
        printf("PUSHS LF@%s\n", e->as.var_name);
        break;

    case EXPR_DOUBLE:
        // specifikace (7.3): float konstanty zapisovat přes %a 
        printf("PUSHS float@%a\n", e->as.double_val);
        break;

    case EXPR_STRING:
        // retezec nejde vypsat primo pres %s - mezera, novy radek, # a \
        // by rozbily radek s instrukci, proto ho vypise print_string_const
        // znak po znaku a tyhle znaky prevede na \xyz
        printf("PUSHS ");
        print_string_const(e->as.str_val);
        printf("\n");
        break;

    case EXPR_UNIT:
        // hodnota () typu Unit je v IFJcode26 nil 
        printf("PUSHS nil@nil\n");
        break;

    case EXPR_BINARY:
        // prvne oba podstromy zleva (DFS), pak instrukce operatoru
        gen_expr(e->as.binary.lhs);
        gen_expr(e->as.binary.rhs);
        switch (e->as.binary.op) {
            case OP_ADD: printf("ADDS\n"); break;
            case OP_SUB: printf("SUBS\n"); break;
            case OP_MUL: printf("MULS\n"); break;
            case OP_DIV: printf("IDIVS\n"); break; // TODO: podle typu operandu IDIVS/DIVS, int operand prevest INT2FLOATS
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

// generujeme jeden prikaz
static void gen_statement(ast_stmt_t *s) {
    switch (s->kind) {
    case STMT_VARDEF:
        // TODO: DEFVAR uvnitr while by ve druhi iteraci spadl (chyba 52 redefinice), DEFVARY musi byt na zacatku funkce az budeme mit cykly
        // spadne s chybou protoze nedokaze inicializovat novou promennou s jmenem uz existujici promenne
        printf("DEFVAR LF@%s\n", s->as.vardef.var.name);
        gen_expr(s->as.vardef.init);
        // musime vzdy nechat zasobnik jako predtim a ulozit hodnotu do promenne
        printf("POPS LF@%s\n", s->as.vardef.var.name);
        break;

    case STMT_EXPR:
        // print je vestavena funkce bez vlastniho navesti a nic nevraci na zasobnik,
        // proto ji nejde vygenerovat jako ostatni volani (CALL + POPS) a ma vlastni vetev
        if (s->as.expr->kind == EXPR_CALL &&
            strcmp(s->as.expr->as.call.name, "print") == 0) {
            gen_print(s->as.expr->as.call.args[0]);
        } else {
            gen_expr(s->as.expr);
            // vyraz musime ze zasobniku odstranit, aby nenarusil dalsi prikazy
            printf("POPS GF@tmp1\n"); 
        }
        break;

    case STMT_IF: {
        // vidim if uzel - podminka v levem potomkovi
        int label = label_count++;
        gen_expr(s->as.branch.cond);
        printf("PUSHS bool@false\n"); // operand pro jumpifeqs 
        printf("JUMPIFEQS $else_%d\n", label); // podmínka neplati -> else 
        gen_statements(s->as.branch.then_body); // podminka if plati, konam prikazy
        printf("JUMP $endif_%d\n", label); // preskocim za else vetev
        // else vetev
        printf("LABEL $else_%d\n", label);
        if (s->as.branch.else_body != NULL) {
            gen_statements(s->as.branch.else_body);
        }
        printf("LABEL $endif_%d\n", label);
        break;
    }
    case STMT_RETURN:
        if (current_func->ret_type == AT_UNIT) {
            // Unit funkce: vyraz se vyhodnoti (muze mit vedlejsi efekt)
            if (s->as.expr != NULL) {
                gen_expr(s->as.expr);
                printf("POPS GF@tmp1\n");
            }
            // na zasobnik musime vratit nil, kazde volani musi nechavat jednu hodnotu na zasobniku
            printf("PUSHS nil@nil\n");
        } else {
            // navratova hodnota zustane na zasobniku pro volajiciho
            gen_expr(s->as.expr);
        }
        // skok na konec funkce, kde se uklidi ramec
        printf("JUMP $fn_return_%s\n", current_func->name);
        break;

    case STMT_ASSIGN:
    case STMT_WHILE:
        // TODO: dalsi krok (prirazeni a cyklus)
        break;
    }
}

/* Blok příkazů = spojový seznam */
static void gen_statements(ast_stmt_t *s) {
    while (s != NULL) {
        gen_statement(s);
        s = s->next;
    }
}

// generovani jedne funkce, navesti, telo
static void gen_function(ast_func_t *f) {
    current_func = f; // at return vi, ze se vraci z teto funkce
    printf("\n# funkce %s\n", f->name);
    printf("LABEL $fn_%s\n", f->name);

    // vytvori novy ramec TF, jinak nemame co pushnout
    printf("CREATEFRAME\n");
    // vlozi ramec na vrchol zasobniku, TF bude prazdny
    printf("PUSHFRAME\n");

    // nejdriv vytvorime promenne pro vsechny parametry
    for (size_t i = 0; i < f->param_count; i++) {
        printf("DEFVAR LF@%s\n", f->params[i].name);
    }
    // volajici pushnul argumenty zleva doprava, zasobnik je LIFO,
    // takze navrchu je posledni argument -> popujeme od posledniho parametru
    for (size_t i = f->param_count; i > 0; i--) {
        printf("POPS LF@%s\n", f->params[i - 1].name);
    }

    // telo, posledni prikaz je navratova hodnota funkce pokud je to vyraz
    ast_stmt_t *s = f->body;
    while (s != NULL) {
        if (s->next == NULL && s->kind == STMT_EXPR && f->ret_type != AT_UNIT) {
            gen_expr(s->as.expr); // navratova hodnota funkce se nechava na zasobniku
        } else {
            gen_statement(s);
        }
        s = s->next;
    }
    if (f->ret_type == AT_UNIT) {
        printf("PUSHS nil@nil\n"); // musi vratit nil protoze volajici vzdy ceka jednu hodnotu a udela POPS
    }


    // sem skace kazdy return; musi byt az za PUSHS nil@nil,
    // aby return v Unit funkci nevratil dve hodnoty
    printf("LABEL $fn_return_%s\n", f->name);


    printf("POPFRAME\n");
    printf("RETURN\n");
}

void codegen_program(ast_program_t *program) {
    printf(".IFJcode26\n");
    // pomocne promenne pro vestavene funkce
    // jsou v global frame, aby je videly vsechny funkce
    for (int i = 1; i <= 5; i++) {
        printf("DEFVAR GF@tmp%d\n", i);
    }

    // najdeme funkci main, kterou program zacina
    ast_func_t *main_func = NULL;
    for (ast_func_t *f = program->funcs; f != NULL; f = f->next) {
        if (f->is_main) {
            main_func = f;
        }
    }
    if (main_func == NULL) {
        // toto by se nemelo stat, mela by to odchytit semantika
        fprintf(stderr, "Chyba: program nemá funkci s @main\n");
        exit(99);
    }

    // zavolame main, po navratu z ni program skonci s kodem 0
    // bez EXIT by interpret pokracoval dal na dalsi instrukce (err40, funkce)
    printf("CALL $fn_%s\n", main_func->name);
    printf("EXIT int@0\n");

    // sem skace subStr pri spatnych mezich (chyba 40)
    // da se sem dostat jen skokem, protoze nad tim je EXIT
    printf("LABEL $err40\n");
    printf("EXIT int@40\n");

    // generujeme vsechny funkce v poradim jak jsou v AST
    // az za exit protoze jinak by se provedla prvni funkce bez jejiho volani
    for (ast_func_t *f = program->funcs; f != NULL; f = f->next) {
        gen_function(f);
    }
}
