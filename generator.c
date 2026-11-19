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
 *
 * Predpoklady o AST (ast.h), ktere musi zajistit parser a semantika:
 *  - funkce jsou propojene pres ->next, parametry jsou v ->left, telo v ->right
 *  - telo funkce a vetve if/while jsou vzdy N_SEQ (prikazy v ->left pres ->next)
 *  - semantika vyplni data_type u kazdeho vyrazu a u N_VAL_DEF, N_VAR_DEF, N_FUNC
 *  - promenne maji unikatni jmena v ramci funkce (DEFVARy jsou na zacatku funkce)
 *
 * AI: portovani na node_t z ast.h, prirazeni, while, typove operatory, konverze
 *     Int->Double, volani uzivatelskych funkci a DEFVARy na zacatku funkce
 *     doplnil Claude (Anthropic).
 *     Prompt: "tento strom vytvoril kolega, je dobrej? uprav muj generator.c at s tim
 *     funguje pripadne" a "udelej to znovu a nechej moje komentare, nic moc nepridavej
 *     dokud to neni extra nutne"
 */
#include "generator.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// pocitadlo pro navesti - cykly atd
static int label_count = 0;

// funkce, kterou prave generujeme - potrebuje ji return, aby vedel, kam skocit
static node_t *current_func = NULL;

// vsechny funkce programu - pri volani z nich bereme typy parametru
static node_t *all_funcs = NULL;

static void gen_expr(node_t *e);
static void gen_statements(node_t *block);

// jmeno funkce / promenne / volani je v tokenu uzlu
static const char *name_of(node_t *n) {
    return n->token.value.v_string;
}

// je uzel vyraz (a ne prikaz)?
static bool is_expr(node_t *n) {
    switch (n->type) {
    case N_CALL:
    case N_COMPARE:
    case N_BINOP:
    case N_UNOP:
    case N_VARIABLE:
    case N_CONSTANT:
        return true;
    default:
        return false;
    }
}

static node_t *find_func(const char *name) {
    for (node_t *f = all_funcs; f != NULL; f = f->next) {
        if (strcmp(name_of(f), name) == 0) {
            return f;
        }
    }
    return NULL;
}

// vygeneruje vyraz a hned ho prevede na typ target (jedina implicitni konverze je Int -> Double)
static void gen_expr_as(node_t *e, data_type_t target) {
    gen_expr(e);
    if (e->data_type == TYPE_INT && target == TYPE_DOUBLE) {
        printf("INT2FLOATS\n");
    }
}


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
static void gen_print(node_t *arg) {
    // musime zkusit generovat i pripadny prikaz co se muze "schovavat" uvnitr Unit - proto gen_expr
    // napr def pozdrav(): Unit = print("ahoj")
    // print(pozdrav()) -> musi vypsat "ahoj()"
    gen_expr(arg);
    printf("POPS GF@tmp1\n"); 
    if (arg->data_type == TYPE_UNIT) {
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
static void gen_call(node_t *e) {
    const char *name = name_of(e);
    node_t *a0 = e->left;   // prvni argument, dalsi jsou pres ->next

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
        gen_expr(a0);
        printf("POPS GF@tmp1\n");
        printf("STRLEN GF@tmp2 GF@tmp1\n");
        printf("PUSHS GF@tmp2\n");
        return;
    }
    if (strcmp(name, "chr") == 0) {
        gen_expr(a0);
        printf("INT2CHARS\n");       // mimo 0-127 skonci interpret chybou sam
        return;
    }
    if (strcmp(name, "toInt") == 0) {
        gen_expr_as(a0, TYPE_DOUBLE);
        printf("FLOAT2INTS\n");
        return;
    }
    if (strcmp(name, "toStr") == 0) {
        gen_expr(a0);
        if (a0->data_type == TYPE_INT) {
            printf("INT2STRS\n");
        } else if (a0->data_type == TYPE_DOUBLE) {
            printf("FLOAT2STRS\n");
        } else if (a0->data_type == TYPE_UNIT) {
            printf("POPS GF@tmp1\n");
            printf("PUSHS string@()\n");
        }
        // string uz je retezec, nic jineho se nedela
        return;
    }
    if (strcmp(name, "ord") == 0) {
        int label = label_count++;
        gen_expr(a0);
        gen_expr(a0->next);
        printf("POPS GF@tmp2\n");                    // index 
        printf("POPS GF@tmp1\n");                    // retezec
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
        gen_expr(a0);
        gen_expr(a0->next);
        gen_expr(a0->next->next);
        printf("POPS GF@tmp3\n");                    // end 
        printf("POPS GF@tmp2\n");                    // start 
        printf("POPS GF@tmp1\n");                    // retezec 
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
    if (strcmp(name, "print") == 0) {
        gen_print(a0);
        printf("PUSHS nil@nil\n");  // print vraci Unit, hodnotu muze nekdo pouzit (val u = print(1))
        return;
    }
    // uzivatelska funkce, argumenty prevedeme na typy jejich parametru
    node_t *p = find_func(name)->left;
    for (node_t *a = a0; a != NULL; a = a->next, p = p->next) {
        gen_expr_as(a, p->data_type);
    }
    printf("CALL $fn_%s\n", name);
}


// generuje vyraz a jeho hodnota zustava na vrcholu zasobniku
static void gen_expr(node_t *e) {
    switch (e->type) {
    case N_CONSTANT:
        if (e->token.type == TOKEN_LITERAL_INT) {
            printf("PUSHS int@%d\n", e->token.value.v_int);
        } else if (e->token.type == TOKEN_LITERAL_DOUBLE) {
            // specifikace (7.3): float konstanty zapisovat přes %a 
            printf("PUSHS float@%a\n", e->token.value.v_double);
        } else if (e->token.type == TOKEN_LITERAL_STRING) {
            // retezec nejde vypsat primo pres %s - mezera, novy radek, # a '\' by
            // rozbily radek s instrukci, proto ho vypise print_string_const
            // znak po znaku a tyhle znaky prevede na \xyz
            printf("PUSHS ");
            print_string_const(e->token.value.v_string);
            printf("\n");
        } else {
            // hodnota () typu Unit je v IFJcode26 nil 
            printf("PUSHS nil@nil\n");
        }
        break;

    case N_VARIABLE:
        // TODO: unikatni jmena, zatim neresime jestli se opakuji 
        printf("PUSHS LF@%s\n", name_of(e));
        break;

    case N_UNOP:
        gen_expr(e->left);
        if (e->token.type == TOKEN_MINUS) {
            // -x = x * -1, unarni plus nedela nic
            printf(e->left->data_type == TYPE_DOUBLE ? "PUSHS float@-0x1p+0\n" : "PUSHS int@-1\n");
            printf("MULS\n");
        }
        break;

    case N_BINOP: {
        // prvne oba podstromy zleva (DFS), pak instrukce operatoru
        data_type_t t = e->data_type;   // typ obou operandu po konverzi
        gen_expr_as(e->left, t);
        gen_expr_as(e->right, t);
        if (t == TYPE_STR) {
            // CONCAT nema zasobnikovou verzi
            printf("POPS GF@tmp2\n");
            printf("POPS GF@tmp1\n");
            printf("CONCAT GF@tmp1 GF@tmp1 GF@tmp2\n");
            printf("PUSHS GF@tmp1\n");
            break;
        }
        switch (e->token.type) {
            case TOKEN_PLUS:           printf("ADDS\n"); break;
            case TOKEN_MINUS:          printf("SUBS\n"); break;
            case TOKEN_MULTIPLICATION: printf("MULS\n"); break;
            default:                   printf(t == TYPE_INT ? "IDIVS\n" : "DIVS\n"); break;
        }
        break;
    }

    case N_COMPARE: {
        // vysledek je bool, typ operandu bereme z potomku
        data_type_t t = e->left->data_type;
        if (e->right->data_type == TYPE_DOUBLE) {
            t = TYPE_DOUBLE;
        }
        gen_expr_as(e->left, t);
        gen_expr_as(e->right, t);
        switch (e->token.type) {
            case TOKEN_LESSER:  printf("LTS\n"); break;
            case TOKEN_BIGGER:  printf("GTS\n"); break;
            case TOKEN_EQ:      printf("EQS\n"); break;
            case TOKEN_LESS_EQ: printf("GTS\nNOTS\n"); break;
            case TOKEN_BIG_EQ:  printf("LTS\nNOTS\n"); break;
            default:            printf("EQS\nNOTS\n"); break;
        }
        break;
    }

    case N_CALL:
        gen_call(e);
        break;

    default:
        break;
    }
}

// generujeme jeden prikaz
static void gen_statement(node_t *s) {
    switch (s->type) {
    case N_VAL_DEF:
    case N_VAR_DEF:
        // DEFVAR je uz na zacatku funkce (gen_defvars), tady se jen ulozi hodnota
        gen_expr_as(s->right, s->data_type);
        // musime vzdy nechat zasobnik jako predtim a ulozit hodnotu do promenne
        printf("POPS LF@%s\n", name_of(s->left));
        break;

    // prirazeni do promenne
    case N_ASSIGN:
        gen_expr_as(s->right, s->left->data_type); // vysledek pripadne pretypujeme
        printf("POPS LF@%s\n", name_of(s->left)); // ulozime do promenne jmenem s->left
        break;

    case N_BRANCH: {
        // vidim if uzel - podminka v levem potomkovi
        int label = label_count++;
        gen_expr(s->left);
        printf("PUSHS bool@false\n"); // operand pro jumpifeqs 
        printf("JUMPIFEQS $else_%d\n", label); // podmínka neplati -> else 
        gen_statements(s->right); // podminka if plati, konam prikazy
        printf("JUMP $endif_%d\n", label); // preskocim za else vetev
        // else vetev
        printf("LABEL $else_%d\n", label);
        if (s->third != NULL) {
            gen_statements(s->third);
        }
        printf("LABEL $endif_%d\n", label);
        break;
    }

    case N_WHILE: {
        int label = label_count++;
        printf("LABEL $while_%d\n", label); // navesti oznacujici zacatek cyklu
        gen_expr(s->left); // generovani instrukci pro vyhodnoceni podminky cyklu
        printf("PUSHS bool@false\n");
        printf("JUMPIFEQS $endwhile_%d\n", label); // podminka neplati -> konec cyklu
        gen_statements(s->right); // pokud platila podminka konam prikazy v cyklu
        printf("JUMP $while_%d\n", label); // skocime zpatky na vyhodnoceni podminky
        printf("LABEL $endwhile_%d\n", label);
        break;
    }

    case N_RETURN:
        if (current_func->data_type == TYPE_UNIT) {
            // Unit funkce: vyraz se vyhodnoti (muze mit vedlejsi efekt)
            if (s->left != NULL) {
                gen_expr(s->left);
                printf("POPS GF@tmp1\n");
            }
            // na zasobnik musime vratit nil, kazde volani musi nechavat jednu hodnotu na zasobniku
            printf("PUSHS nil@nil\n");
        } else {
            // navratova hodnota zustane na zasobniku pro volajiciho
            gen_expr_as(s->left, current_func->data_type);
        }
        // skok na konec funkce, kde se uklidi ramec
        printf("JUMP $fn_return_%s\n", name_of(current_func));
        break;

    default:
        // print je vestavena funkce bez vlastniho navesti a nic nevraci na zasobnik,
        // proto ji nejde vygenerovat jako ostatni volani (CALL + POPS) a ma vlastni vetev
        if (s->type == N_CALL && strcmp(name_of(s), "print") == 0) {
            gen_print(s->left);
        } else {
            gen_expr(s);
            // vyraz musime ze zasobniku odstranit, aby nenarusil dalsi prikazy
            printf("POPS GF@tmp1\n"); 
        }
        break;
    }
}

// blok prikazu je spojovany seznam, volame kazdy prikaz zvlast
static void gen_statements(node_t *block) {
    for (node_t *s = block->left; s != NULL; s = s->next) {
        gen_statement(s);
    }
}

// DEFVAR vsech promennych bloku i vnorenych bloku, musi byt na zacatku funkce,
// jinak by se v cyklu provedl vickrat (chyba 52 redefinice)
static void gen_defvars(node_t *block) {
    for (node_t *s = block->left; s != NULL; s = s->next) {
        if (s->type == N_VAL_DEF || s->type == N_VAR_DEF) {
            printf("DEFVAR LF@%s\n", name_of(s->left));
        } else if (s->type == N_BRANCH) {
            // pokud narazim na if zanorim se
            gen_defvars(s->right); // then vetev zanoreni
            if (s->third != NULL) {
                gen_defvars(s->third); // else vetev zanoreni
            }
        } else if (s->type == N_WHILE) {
            // pokud narazim na while tak se zanorim taky
            gen_defvars(s->right);
        }
    }
}

// popne parametry od posledniho k prvnimu (seznam je jednosmerny, proto rekurze)
static void pop_params(node_t *p) {
    if (p != NULL) {
        pop_params(p->next);
        printf("POPS LF@%s\n", name_of(p));
    }
}

// generovani jedne funkce, navesti, telo
static void gen_function(node_t *f) {
    current_func = f; // at return vi, ze se vraci z teto funkce
    printf("\n# funkce %s\n", name_of(f));
    printf("LABEL $fn_%s\n", name_of(f));

    // vytvori novy ramec TF, jinak nemame co pushnout
    printf("CREATEFRAME\n");
    // vlozi ramec na vrchol zasobniku, TF bude prazdny
    printf("PUSHFRAME\n");

    // nejdriv vytvorime promenne pro vsechny parametry
    for (node_t *p = f->left; p != NULL; p = p->next) {
        printf("DEFVAR LF@%s\n", name_of(p));
    }
    gen_defvars(f->right);
    // volajici pushnul argumenty zleva doprava, zasobnik je LIFO,
    // takze navrchu je posledni argument -> popujeme od posledniho parametru
    pop_params(f->left);

    // telo, posledni prikaz je navratova hodnota funkce pokud je to vyraz
    node_t *s = f->right->left;
    while (s != NULL) {
        if (s->next == NULL && is_expr(s) && f->data_type != TYPE_UNIT) {
            gen_expr_as(s, f->data_type); // navratova hodnota funkce se nechava na zasobniku
        } else {
            gen_statement(s);
        }
        s = s->next;
    }
    if (f->data_type == TYPE_UNIT) {
        printf("PUSHS nil@nil\n"); // musi vratit nil protoze volajici vzdy ceka jednu hodnotu a udela POPS
    }


    // sem skace kazdy return; musi byt az za PUSHS nil@nil,
    // aby return v Unit funkci nevratil dve hodnoty
    printf("LABEL $fn_return_%s\n", name_of(f));


    printf("POPFRAME\n");
    printf("RETURN\n");
}

void codegen_program(node_t *funcs) {
    all_funcs = funcs;
    printf(".IFJcode26\n");
    // pomocne promenne pro vestavene funkce
    // jsou v global frame, aby je videly vsechny funkce
    for (int i = 1; i <= 5; i++) {
        printf("DEFVAR GF@tmp%d\n", i);
    }

    // najdeme funkci main, kterou program zacina
    node_t *main_func = NULL;
    for (node_t *f = funcs; f != NULL; f = f->next) {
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
    printf("CALL $fn_%s\n", name_of(main_func));
    printf("EXIT int@0\n");

    // sem skace subStr pri spatnych mezich (chyba 40)
    // da se sem dostat jen skokem, protoze nad tim je EXIT
    printf("LABEL $err40\n");
    printf("EXIT int@40\n");

    // generujeme vsechny funkce v poradim jak jsou v AST
    // az za exit protoze jinak by se provedla prvni funkce bez jejiho volani
    for (node_t *f = funcs; f != NULL; f = f->next) {
        gen_function(f);
    }
}
