/*
* Projekt:  Překladač jazyka IFJ26
* Soubor:   scanner.h
* Popis:    Implementace lexikálního analyzátoru (konečný automat)
* Autoři:   xsteinm00 (Martina Steinmetzová)
*/

#ifndef SCANNER_H
#define SCANNER_H

typedef union{
    int v_int;
    double v_double;
    char *v_string;
}token_value_t;

typedef enum{
    //klíčová slova
    TOKEN_DEF, TOKEN_DO, TOKEN_DOUBLE, TOKEN_ELSE, TOKEN_IF, TOKEN_IMPORT, TOKEN_INT, 
    TOKEN_RETURN, TOKEN_STRING, TOKEN_THEN, TOKEN_UNIT, TOKEN_VAL, TOKEN_VAR, TOKEN_WHILE,
    //oprátory
    TOKEN_PLUS, TOKEN_MINUS, TOKEN_ASSIGN, TOKEN_MULTIPLICATION, TOKEN_DIVISION, TOKEN_EQ, 
    TOKEN_LESS_EQ, TOKEN_LESSER, TOKEN_BIG_EQ, TOKEN_BIGGER,TOKEN_NOT_EQ, TOKEN_LEFT_PAREN, 
    TOKEN_RIGHT_PAREN, TOKEN_COLON, TOKEN_COMMA,
    //datové typy
    TOKEN_LITERAL_INT, TOKEN_LITERAL_DOUBLE, TOKEN_LITERAL_STRING, 
    //názvy
    TOKEN_IDENTIFIER,
    //speciální značky
    TOKEN_EOF, TOKEN_MAIN_ANNOTATION, TOKEN_DOT, TOKEN_SEMICOLON, 
    //errory
    TOKEN_ERROR_LEXICAL,
    //odsazení
    TOKEN_NEWLINE, TOKEN_INDENT, TOKEN_DEDENT, 
}token_type_t;

typedef struct token{
    token_type_t type;
    token_value_t value;
    int line_number;
}token_t;

void lexer_init();

void lexer_free();

token_t get_next_token();

#endif