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
    fprintf(stderr, "Syntaktická chyba na riadku %d!\n", current_token.line_number);
    // Free pamate
    lexer_free();
    if (global_symtable != NULL) {
        htab_free(global_symtable);
    }
    exit(2); // Return 2
}

// Nacitanie dalsieho tokenu a check, ci je valid
static void next_token(void) {
    current_token = get_next_token();
    if (current_token.type == TOKEN_ERROR_LEXICAL) {
        fprintf(stderr, "Lexikálna chyba na riadku %d!\n", current_token.line_number);
        lexer_free();
        if (global_symtable != NULL) {
            htab_free(global_symtable);
        }
        exit(1); // Return 1
    }
}

// Check typu tokenu
static void expect(token_type_t expected_type) {
    if (current_token.type != expected_type) {
        syntax_error();
    }
    next_token();
}

static void parse_program(void);
static void parse_func_def(void);
static void parse_params(void);
static data_type_t parse_type(void);
static void parse_statement_list(void);
static void parse_statement(void);
static void parse_expr_wrapper(void);

bool parse(void) {
    lexer_init();
    global_symtable = htab_init(101); // Init hashtablu
    if (global_symtable == NULL) {
        exit(99);
    }

    next_token(); // Vypytam prvy token
    parse_program();

    // Check pre End Of File
    if (current_token.type != TOKEN_EOF) {
        syntax_error();
    }

    htab_free(global_symtable); // Cistenie
    lexer_free();
    return true;
}

// <program> -> <prolog> <def_list>
static void parse_program(void) {
    // Ak je treba import
    while (current_token.type == TOKEN_IMPORT) {
        next_token();
        expect(TOKEN_LITERAL_STRING);
    }

    // Parse pre funkcie
    while (current_token.type == TOKEN_DEF) {
        parse_func_def();
    }
}

// <func_def> -> def ID ( <params> ) : <type> <statement_list> end
static void parse_func_def(void) {
    expect(TOKEN_DEF);

    if (current_token.type != TOKEN_IDENTIFIER) {
        syntax_error();
    }
    // Pridam funkciu do hashtable
    htab_item_t *func_item = htab_lookup_add(global_symtable, current_token.value.v_string);
    func_item->is_function = true;
    next_token();

    //Pozriem parametre a zatvorky
    expect(TOKEN_LEFT_PAREN);
    parse_params();
    expect(TOKEN_RIGHT_PAREN);

    // Check pre navratovy typ
    if (current_token.type == TOKEN_COLON) {
        next_token();
        func_item->data_type = parse_type();
    } else {
        func_item->data_type = TYPE_UNIT;
    }

    // End token pre telo funkcie
    parse_statement_list();
    expect(TOKEN_END);
}

// <params> -> ID : <type> , <params> | epsilon
static void parse_params(void) {
    if (current_token.type == TOKEN_RIGHT_PAREN) {
        return; // Bez parametrov
    }

    expect(TOKEN_IDENTIFIER);
    expect(TOKEN_COLON);
    parse_type();

    while (current_token.type == TOKEN_COMMA) {
        next_token();
        expect(TOKEN_IDENTIFIER);
        expect(TOKEN_COLON);
        parse_type();
    }
}

// <type> -> Int | Double | String | Unit
static data_type_t parse_type(void) {
    data_type_t type;
    switch (current_token.type) {
        case TOKEN_INT:    type = TYPE_INT; break;
        case TOKEN_DOUBLE: type = TYPE_DOUBLE; break;
        case TOKEN_STRING: type = TYPE_STR; break;
        case TOKEN_UNIT:   type = TYPE_UNIT; break;
        default:           syntax_error();
    }
    next_token();
    return type;
}

// Spracovava statementy, kym sa nenarazi na ukoncovaci blok (end, else, EOF)
static void parse_statement_list(void) {
    while (current_token.type != TOKEN_END && 
           current_token.type != TOKEN_ELSE && 
           current_token.type != TOKEN_EOF) {
        parse_statement();
    }
}

// Jednotlive prikazy
static void parse_statement(void) {
    switch (current_token.type) {
        // Premenna: var x : Int = <expr> alebo val x = <expr>
        case TOKEN_VAR:
        case TOKEN_VAL: {
            bool is_mut = (current_token.type == TOKEN_VAR);
            next_token();

            if (current_token.type != TOKEN_IDENTIFIER) {
                syntax_error();
            }
            htab_item_t *var_item = htab_lookup_add(global_symtable, current_token.value.v_string);
            var_item->is_mutable = is_mut;
            var_item->is_function = false;
            next_token();

            // Voliteľná typová anotácia (: Int)
            if (current_token.type == TOKEN_COLON) {
                next_token();
                var_item->data_type = parse_type();
            }

            // Inicializácia hodnotou (= <výraz>)
            if (current_token.type == TOKEN_ASSIGN) {
                next_token();
                parse_expr_wrapper();
            }
            break;
        }

        // Podmienka: if <expr> then <stmts> else <stmts> end
        case TOKEN_IF:
            next_token();
            parse_expr_wrapper(); // Podmienka je výraz
            expect(TOKEN_THEN);
            parse_statement_list();
            if (current_token.type == TOKEN_ELSE) {
                next_token();
                parse_statement_list();
            }
            expect(TOKEN_END);
            break;

        // Cyklus: while <expr> do <stmts> end
        case TOKEN_WHILE:
            next_token();
            parse_expr_wrapper(); // Podmienka cyklu je výraz
            expect(TOKEN_DO);
            parse_statement_list();
            expect(TOKEN_END);
            break;

        // return <expr>
        case TOKEN_RETURN:
            next_token();
            // Ak hneď za return nenasleduje end/else, nasleduje návratový výraz
            if (current_token.type != TOKEN_END && current_token.type != TOKEN_ELSE) {
                parse_expr_wrapper();
            }
            break;

        // 5. Identifikator na zaciatku riadku -> bud priradenie (x = ...), alebo volanie funkcie (foo(...))
        case TOKEN_IDENTIFIER: {
            next_token();
            if (current_token.type == TOKEN_ASSIGN) {
                // Priradenie: x = <expr>
                next_token();
                parse_expr_wrapper();
            } else if (current_token.type == TOKEN_LEFT_PAREN) {
                // Volanie funkcie: foo(arg1, arg2)
                next_token();
                if (current_token.type != TOKEN_RIGHT_PAREN) {
                    parse_expr_wrapper(); // Prvý argument je vyraz
                    while (current_token.type == TOKEN_COMMA) {
                        next_token();
                        parse_expr_wrapper(); // dalšie argumenty
                    }
                }
                expect(TOKEN_RIGHT_PAREN);
            } else {
                syntax_error();
            }
            break;
        }

        default:
            syntax_error();
            break;
    }
}

// Mostík medzi parser.c a precedence.c
static void parse_expr_wrapper(void) {
    // TODO dorobit, zatial len makeshift AI funkcia

    // Tu zavoláš funkciu, ktorú kolega pripraví v precedence.h
    // Napr.: parse_expression(&current_token);
    // Dôležité: Dajte si pozor, kto načíta prvý token po výraze (či ho prečíta už precedence.c pri hľadaní konca výrazu, alebo ho nechá v current_token).
}