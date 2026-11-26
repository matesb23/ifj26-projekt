/*
* Projekt:  Překladač jazyka IFJ26
* Soubor:   scanner.c
* Popis:    Implementace lexikálního analyzátoru (konečný automat)
* Autoři:   xsteinm00 (Martina Steinmetzová)
*/

#include "scanner.h"
#include "dyn_string.h"
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <ctype.h>
#include <string.h>



static dynamic_string_t *token_buffer = NULL;
int line_counter = 1;
static int pending_dedents = 0;
static int indent_stack[100];
static int top = 0;
static bool is_at_line_start = true;
static int paren_depth = 0;

typedef enum{
    STATE_START,
    STATE_IN_ID,        //čte název proměnné nebo klíčové slovo
    STATE_IN_NUMBER,    //čte číslo
    STATE_IN_COMMENT,   //uvnitř komentáře
    STATE_IN_STRING,    //uvnitř řetezcového literálu
    STATE_ZERO,         //je načtená nula
    STATE_STRING_START, //načteno " - začátek řetezcového literálu
    STATE_COMMENT_START,//načteno / - začátek komentáře
    STATE_ASSIGN,       //načteno =
    STATE_LESSER,       //načteno <
    STATE_BIGGER,       //načteno >
    STATE_NOT,          //načteno !
    STATE_EXP_START,    //načteno e,E - začátek exponenciální části
    STATE_NUM_DOT,      //načteno . - začátek desetinné části
    STATE_NUM_UNDER,    //načteno _ v čísle
    STATE_DECIMAL,      //čtení desetinné části
    STATE_DEC_UNDER,    //načteno _ v desetinné části čísla
    STATE_NUM_D,        //na konci čísla se vyskytlo D,d
    STATE_IN_EXP,       //čtení exponenciálního čísla
    STATE_EXP_SIGN,     //znaménko v exponenciálním čísle
    STATE_EXP_UNDER,    //načteno _ v exponenciálním čísle
    STATE_ESC,          //načteno \ - escape sekvence v řetezci
    STATE_EMPTY_OR_MULTI,   //rozhoduje mezi prázdným a víceřádkovým řetezcem
    STATE_IN_MULTI_STRING,  //uvnitř víceřádkovéhi řetezce
    STATE_OUT_MULTI_STRING_1,   //načtena 1. " pro možné ukončení víceřádkového řetězce
    STATE_OUT_MULTI_STRING_2,   //načtena 2. " pro možné ukončení víceřádkového řetězce
    STATE_IN_BLOCK_COMM,        //uvnitř blokového komentáře
    STATE_OUT_BLOCK_COMM,       //načteno * - možné ukončení blokového komentáře
    STATE_START_BLOCK_COMM,     //načteno / v blokovém komentáři - možné vnoření dalšího
    STATE_INDENTATION,          //počítání mezer odsazení na začátku řádku
    STATE_DOT                   //načtena .
}lex_state_t;


//Inicializace lexikálního analyzátoru
void lexer_init() {
    token_buffer = dyn_str_init(); 
    indent_stack[0] = 0;
    top = 0;
    paren_depth = 0;
}

//Uvolnění zdrojů
void lexer_free() {
    dyn_str_free(token_buffer);
}


/**
 *Načte a vrátí následující token ze standardního vstupu
 *Vrátí rozpoznaný token (nebo TOKEN_ERROR_LEXICAL při lexikální chybě)
 */
token_t get_next_token(){
    token_t token;
    int space_count = 0;

    lex_state_t state = STATE_START;
    dyn_str_clear(token_buffer);
    int full_block_com = 0;
    bool comm_had_newline = false;
    bool comm_from_indent = false;

    //Vyřízení zbývajících DEDENTů při uzavření více bloků najednou
    if (pending_dedents > 0){
        pending_dedents--;
        token.type = TOKEN_DEDENT;
        token.line_number = line_counter;
        return token;
    }
    

    while(true){
        int c = fgetc(stdin);

        //Na začátku nového řádku se přepne do kontroly odsazení
        if (is_at_line_start == true){
            state = STATE_INDENTATION;
            is_at_line_start = false;
        }

        switch(state){
            case STATE_START:
                //Identifikátor nebo klíčové slovo
                if(isalpha(c) || c == '_'){
                    state = STATE_IN_ID;
                    dyn_str_add(token_buffer, c);
                    is_at_line_start = false;
                }
                //Číslo
                else if(isdigit(c)){
                    if(c == '0'){
                        state = STATE_ZERO;
                        dyn_str_add(token_buffer, c);
                        is_at_line_start = false;
                    }
                    else{
                        state = STATE_IN_NUMBER;
                        dyn_str_add(token_buffer, c);
                        is_at_line_start = false;
                    }
                }
                //Bílé znaky (LF mimo závorky ukončuje logický řádek)
                else if(isspace(c)){
                    if(c == '\n'){
                        line_counter++;
                        if(paren_depth == 0){
                            token.type = TOKEN_NEWLINE;
                            token.line_number = line_counter;
                            is_at_line_start = true;
                            return token;
                        }
                    }
                }
                //Konec souboru uprostřed řádku -> nejprve vrátí NEWLINE
                else if (c == EOF) {
                    is_at_line_start = true;
                    token.type = TOKEN_NEWLINE;
                    token.line_number = line_counter;
                    return token;
                }
                //Řetězce, komentáře a potenciálně víceznakové operátory
                else if(c == '"'){
                    state = STATE_STRING_START;
                    is_at_line_start = false;
                }
                else if(c == '/'){
                    state = STATE_COMMENT_START;
                    is_at_line_start = false;
                }
                else if(c == '='){
                    state = STATE_ASSIGN;
                    is_at_line_start = false;
                }
                else if(c == '<'){
                    state = STATE_LESSER;
                    is_at_line_start = false;
                }
                else if(c == '>'){
                    state = STATE_BIGGER;
                    is_at_line_start = false;
                }
                else if(c == '!'){
                    state = STATE_NOT;
                    is_at_line_start = false;
                }
                //Jednoznakové operátory a oddělovače
                else if(c == '+'){
                    token.type = TOKEN_PLUS;
                    token.line_number = line_counter;
                    is_at_line_start = false;
                    return token;
                }
                else if(c == '-'){
                    token.type = TOKEN_MINUS;
                    token.line_number = line_counter;
                    is_at_line_start = false;
                    return token;
                }
                else if(c == '*'){
                    token.type = TOKEN_MULTIPLICATION;
                    token.line_number = line_counter;
                    is_at_line_start = false;
                    return token;
                }
                //Závorky zároveň aktualizují hloubku vnoření pro ignorování '\n'
                else if (c == '(') {
                    paren_depth++;
                    token.type = TOKEN_LEFT_PAREN;
                    token.line_number = line_counter;
                    is_at_line_start = false;
                    return token;
                }
                else if (c == ')') {
                    if(paren_depth > 0){
                        paren_depth--;
                    }
                    token.type = TOKEN_RIGHT_PAREN;
                    token.line_number = line_counter;
                    is_at_line_start = false;
                    return token;
                }
                else if (c == ':') {
                    token.type = TOKEN_COLON;
                    token.line_number = line_counter;
                    is_at_line_start = false;
                    return token;
                }
                else if (c == ',') {
                    token.type = TOKEN_COMMA;
                    token.line_number = line_counter;
                    is_at_line_start = false;
                    return token;
                }
                //Anotace @main (nesmí bezprostředně pokračovat znakem identifikátoru)
                else if(c == '@'){
                    int m = fgetc(stdin);
                    int a = fgetc(stdin);
                    int i = fgetc(stdin);
                    int n = fgetc(stdin);
                    

                    if(m == 'm' && a == 'a' && i == 'i' && n == 'n'){
                        int next = fgetc(stdin);

                        if(isalnum(next) || next == '_'){
                            token.type = TOKEN_ERROR_LEXICAL;
                            token.line_number = line_counter;
                            return token;
                        }
                        else{
                            if(next != EOF){
                                ungetc(next, stdin);
                            }
                            token.type = TOKEN_MAIN_ANNOTATION;
                            token.line_number = line_counter;
                            return token;
                        }
                    }
                    else{
                        token.type = TOKEN_ERROR_LEXICAL;
                        token.line_number = line_counter;
                        return token;
                    }
                }
                else if(c == ';'){
                    token.type = TOKEN_SEMICOLON;
                    token.line_number = line_counter;
                    is_at_line_start = false;
                    return token;
                }

                else if(c == '.'){ 
                    state = STATE_DOT;
                }
                //Neznámý znak
                else{
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;
                    return token;
                }
                break;
            
            //Rozlišení desetinného literálu (.5) od samostatné tečky (import ifj26.*)
            case STATE_DOT:
                if(isdigit(c)){
                    dyn_str_add(token_buffer, '.');
                    dyn_str_add(token_buffer, c);
                    state = STATE_DECIMAL;
                }
                else{
                    ungetc(c, stdin);
                    token.type = TOKEN_DOT;
                    token.line_number = line_counter;
                    return token;
                }
                break;

            //Kontrola odsazení na začátku řádku
            case STATE_INDENTATION:
                if(c == ' '){
                    space_count++;
                }
                //Tabulátor v odsazení je zakázán
                else if(c == '\t'){
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;
                    return token;
                }
                //Prázdný řádek nemění úroveň odsazení
                else if(c == '\n'){
                    line_counter++;
                    space_count = 0;
                }
                //EOF na začátku řádku: nejprve uzavře zbývající bloky (DEDENT), pak vrátí EOF
                else if(c == EOF){
                    is_at_line_start = true;
                    if(indent_stack[top] == 0){
                        token.type = TOKEN_EOF;
                        token.line_number = line_counter;
                        return token;
                    }
                    else{
                        pending_dedents = top-1;
                        top = 0;
                        token.type = TOKEN_DEDENT;
                        token.line_number = line_counter;
                        return token;
                    }
                }
                //Řádek obsahující komentář na začátku řádku nemění úroveň odsazení
                else if(c == '/'){
                    int next = fgetc(stdin);
                    if(next == '/'){
                        while(c != '\n' && c != EOF){
                            c = fgetc(stdin);
                        }
                        if(c == '\n'){
                            line_counter++;
                            space_count = 0;
                        }
                    }
                    else if (next == '*'){
                        comm_from_indent = true;
                        full_block_com  = 1;
                        state = STATE_IN_BLOCK_COMM;
                    }
                    else{
                        if(next != EOF){
                            ungetc(next, stdin);
                        }
                        state = STATE_START;
                        token.type = TOKEN_DIVISION;
                        token.line_number = line_counter;
                        return token;
                    }
                }
                //První nemezerný znak řádku -> porovnání odsazení se zásobníkem
                else{
                    ungetc(c, stdin);
                    //Nová úroveň odsazení (INDENT)
                    if(space_count > indent_stack[top]){
                        top++;
                        indent_stack[top] = space_count;
                        state = STATE_START;
                        token.type = TOKEN_INDENT;
                        token.line_number = line_counter;
                        return token;
                    }
                    //Snížení odsazení (jeden nebo více DEDENTů)
                    else if(space_count < indent_stack[top]){
                        int dedent_count = 0;
                        while(indent_stack[top] > space_count){
                            top--;
                            dedent_count++;
                        }
                        if(indent_stack[top] != space_count){
                            token.type = TOKEN_ERROR_LEXICAL;
                            token.line_number = line_counter;
                            return token;
                        }
                        else{
                            pending_dedents = dedent_count-1;
                            state = STATE_START;
                            token.type = TOKEN_DEDENT;
                            token.line_number = line_counter;
                            return token;
                        }
                    }
                    //Stejná úroveň odsazení
                    else{
                        state = STATE_START;
                    }
                }
                break;


            //Identifikátory a klíčová slova
            case STATE_IN_ID:
                if(isalnum(c) || c == '_'){
                    state = STATE_IN_ID;
                    dyn_str_add(token_buffer, c);
                }
                else{
                    ungetc(c, stdin);

                    //Klíčová slova základního jazyka IFJ26
                    if(strcmp(token_buffer->text, "if") == 0){
                        token.type = TOKEN_IF;
                    }
                    else if(strcmp(token_buffer->text, "while") == 0){
                        token.type = TOKEN_WHILE;
                    }
                    else if(strcmp(token_buffer->text, "def") == 0){
                        token.type = TOKEN_DEF;
                    }
                    else if(strcmp(token_buffer->text, "do") == 0){
                        token.type = TOKEN_DO;
                    }
                    else if(strcmp(token_buffer->text, "Double") == 0){
                        token.type = TOKEN_DOUBLE;
                    }
                    else if(strcmp(token_buffer->text, "else") == 0){
                        token.type = TOKEN_ELSE;
                    }
                    else if(strcmp(token_buffer->text, "import") == 0){
                        token.type = TOKEN_IMPORT;
                    }                    
                    else if(strcmp(token_buffer->text, "Int") == 0){
                        token.type = TOKEN_INT;
                    }
                    else if(strcmp(token_buffer->text, "return") == 0){
                        token.type = TOKEN_RETURN;
                    }
                    else if(strcmp(token_buffer->text, "String") == 0){
                        token.type = TOKEN_STRING;
                    }
                    else if(strcmp(token_buffer->text, "then") == 0){
                        token.type = TOKEN_THEN;
                    }
                    else if(strcmp(token_buffer->text, "Unit") == 0){
                        token.type = TOKEN_UNIT;
                    }
                    else if(strcmp(token_buffer->text, "var") == 0){
                        token.type = TOKEN_VAR;
                    }
                    else if(strcmp(token_buffer->text, "val") == 0){
                        token.type = TOKEN_VAL;
                    }
                    else if (strcmp(token_buffer->text, "Boolean") == 0 || 
                            strcmp(token_buffer->text, "case") == 0 || 
                            strcmp(token_buffer->text, "class") == 0 || 
                            strcmp(token_buffer->text, "extension") == 0 || 
                            strcmp(token_buffer->text, "for") == 0 || 
                            strcmp(token_buffer->text, "List") == 0 || 
                            strcmp(token_buffer->text, "match") == 0 || 
                            strcmp(token_buffer->text, "type") == 0) {
                        token.type = TOKEN_ERROR_LEXICAL;
                    }
                    //Běžný identifikátor (název proměnné či funkce)
                    else{
                        token.type = TOKEN_IDENTIFIER;
                        token.value.v_string = malloc(token_buffer->length + 1);
                        strcpy(token.value.v_string, token_buffer->text);
                    }
                    
                    token.line_number = line_counter;
                    return token;
                }
                break;

            //Celočíselná část čísla
            case STATE_IN_NUMBER:
                if(isdigit(c)){
                    state = STATE_IN_NUMBER;
                    dyn_str_add(token_buffer, c);
                }
                else if(c == 'e' || c == 'E'){
                    state = STATE_EXP_START;
                    dyn_str_add(token_buffer, c);
                }
                else if(c == '.'){
                    state = STATE_NUM_DOT;
                    dyn_str_add(token_buffer, c);
                }
                else if(c == '_'){
                    state = STATE_NUM_UNDER;
                }
                else if(c == 'D' || c == 'd') {
                    state = STATE_NUM_D;
                }
                else{
                    ungetc(c, stdin);

                    token.type = TOKEN_LITERAL_INT;
                    token.value.v_int = atoi(token_buffer->text);
                    token.line_number = line_counter;

                    return token;
                }
                break;

            //Oddělovač '_' v celočíselné části (musí následovat číslice)
            case STATE_NUM_UNDER:
                if(isdigit(c)){
                    state = STATE_IN_NUMBER;
                    dyn_str_add(token_buffer, c);
                }
                else if (c == 'D' || c == 'd') {
                    state = STATE_NUM_D;
                }
                else{
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;

                    return token;
                }
                break;

            //Úvodní nula
            case STATE_ZERO:
                if(c == 'e' || c == 'E'){
                    state = STATE_EXP_START;
                    dyn_str_add(token_buffer, c);
                }
                else if(c == '.'){
                    state = STATE_NUM_DOT;
                    dyn_str_add(token_buffer, c);
                }
                //pro případ 09, 05,...
                else if(isdigit(c)){
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;
                    return token;
                }
                else{
                    ungetc(c, stdin);

                    token.type = TOKEN_LITERAL_INT;
                    token.value.v_int = 0;
                    token.line_number = line_counter;

                    return token;
                }
                break;

            //Desetinná tečka za číslem
            case STATE_NUM_DOT:
                if(isdigit(c)){
                    state = STATE_DECIMAL;
                    dyn_str_add(token_buffer, c);
                }
                else{
                    ungetc(c, stdin);
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;

                    return token;
                }
                break;

            //Desetinná část čísla
            case STATE_DECIMAL:
                if(isdigit(c)){
                    state = STATE_DECIMAL;
                    dyn_str_add(token_buffer, c);
                }
                else if(c == '_'){
                    state = STATE_DEC_UNDER;
                }
                else if(c == 'e' || c == 'E'){
                    state = STATE_EXP_START;
                    dyn_str_add(token_buffer, c);
                }
                else if(c == 'D' || c == 'd'){
                    state = STATE_NUM_D;
                }
                else{
                    ungetc(c, stdin);

                    token.type = TOKEN_LITERAL_DOUBLE;
                    token.value.v_double = strtod(token_buffer->text, NULL);
                    token.line_number = line_counter;

                    return token;
                }
                break;

            case STATE_DEC_UNDER:
                if(isdigit(c)){
                    state = STATE_DECIMAL;
                    dyn_str_add(token_buffer, c);
                }
                else{
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;

                    return token;
                }
                break;

            //Nepovinný sufix 'd'/'D' vynucující typ Double
            case STATE_NUM_D:
                ungetc(c, stdin);
                token.type = TOKEN_LITERAL_DOUBLE;
                token.value.v_double = strtod(token_buffer->text, NULL);
                token.line_number = line_counter;

                return token;
                break;    

            //Exponenciální část čísla (e/E -> nepovinné znaménko -> číslice)
            case STATE_EXP_START:
                if(isdigit(c)){
                    state = STATE_IN_EXP;
                    dyn_str_add(token_buffer, c);
                }
                else if(c == '+' || c == '-'){
                    state = STATE_EXP_SIGN;
                    dyn_str_add(token_buffer, c);
                }
                else{
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;

                    return token;
                }
                break;
            
            case STATE_EXP_SIGN:
                if(isdigit(c)){
                    state = STATE_IN_EXP;
                    dyn_str_add(token_buffer, c);
                }
                else{
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;

                    return token;
                }
                break;
                
            case STATE_IN_EXP:
                if(isdigit(c)){
                    state = STATE_IN_EXP;
                    dyn_str_add(token_buffer, c);
                }
                else if(c == '_'){
                    state = STATE_EXP_UNDER;
                }
                else if(c == 'D' || c == 'd'){
                    state = STATE_NUM_D;
                }
                else{
                    ungetc(c, stdin);

                    token.type = TOKEN_LITERAL_DOUBLE;
                    token.value.v_double = strtod(token_buffer->text, NULL);
                    token.line_number = line_counter;

                    return token;
                }
                break;

            case STATE_EXP_UNDER:
                if(isdigit(c)){
                    state = STATE_IN_EXP;
                    dyn_str_add(token_buffer, c);
                }
                else{
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;

                    return token;
                }
                break;

                //Začátek řetězcového literálu po načtení první "
                case STATE_STRING_START:
                if(c == '\\'){
                    state = STATE_ESC;
                }
                else if(c == '"'){
                    state = STATE_EMPTY_OR_MULTI;
                }
                else if(c == '\n'){
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;

                    return token;
                }
                else if(c == EOF){
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;
                    return token;
                }
                else{
                    state = STATE_IN_STRING;
                    dyn_str_add(token_buffer, c);
                }
                break; 

            //Zpracování podporovaných escape sekvencí (\n, \t, \r, \", \\)
            case STATE_ESC:
                switch(c){
                    case 'n':
                        state = STATE_IN_STRING;
                        dyn_str_add(token_buffer, '\n');
                        break;
                    case 't':
                        state = STATE_IN_STRING;
                        dyn_str_add(token_buffer, '\t');
                        break;
                    case 'r':
                        state = STATE_IN_STRING;
                        dyn_str_add(token_buffer, '\r');
                        break;
                    case '"':
                        state = STATE_IN_STRING;
                        dyn_str_add(token_buffer, '\"');
                        break;
                    case '\\':
                        state = STATE_IN_STRING;
                        dyn_str_add(token_buffer, '\\');
                        break; 
                    case EOF:
                        token.type = TOKEN_ERROR_LEXICAL;
                        token.line_number = line_counter;
                        return token;
                    default:
                        token.type = TOKEN_ERROR_LEXICAL;
                        token.line_number = line_counter;
                        return token;

                }

                break;

            //Čtení běžného jednořádkového řetězce
            case STATE_IN_STRING:
                if(c == '\\'){
                    state = STATE_ESC;
                }
                else if(c == '\n'){
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;

                    return token;
                }
                else if(c == '"'){
                    token.type = TOKEN_LITERAL_STRING;
                    token.value.v_string = malloc(token_buffer->length + 1);
                    strcpy(token.value.v_string, token_buffer->text);
                    token.line_number = line_counter;

                    return token;
                }
                else if(c == EOF){
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;
                    return token;
                }
                else{
                    state = STATE_IN_STRING;
                    dyn_str_add(token_buffer, c);
                }
                break;

            //Rozhodnutí mezi prázdným řetězcem "" a víceřádkovým """
            case STATE_EMPTY_OR_MULTI:
                if(c == '"'){
                    state = STATE_IN_MULTI_STRING;
                }
                else{
                    ungetc(c, stdin);
                    token.type = TOKEN_LITERAL_STRING;
                    token.line_number = line_counter;
                    token.value.v_string = malloc(1);
                    if(token.value.v_string != NULL){
                        token.value.v_string[0] = '\0';
                    }

                    return token;
                }
                break;

            //Víceřádkový řetězec (znaky se ukládají doslova bez vyhodnocování escape sekvencí)
            case STATE_IN_MULTI_STRING:
                if(c == '"'){
                    state = STATE_OUT_MULTI_STRING_1;
                }
                else if(c == EOF){
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;
                    return token;
                }
                else{
                    state = STATE_IN_MULTI_STRING;
                    if (c == '\n') {
                        line_counter++; // Zvýšení počítadla řádků uvnitř textu
                    }
                    dyn_str_add(token_buffer, c);
                }
                break;

            //Načtena 1. uvozovka uvnitř víceřádkového řetězce
            case STATE_OUT_MULTI_STRING_1:
                if(c == '"'){
                    state = STATE_OUT_MULTI_STRING_2;
                }
                else if(c == EOF){
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;
                    return token;
                }
                else{
                    //Nebyl to konec řetězce -> doplníme zadrženou uvozovku zpět
                    state = STATE_IN_MULTI_STRING;
                    dyn_str_add(token_buffer, '"');
                    if (c == '\n') {
                        line_counter++; // Zvýšení počítadla řádků uvnitř textu
                    }
                    dyn_str_add(token_buffer, c);
                }
                break;

            //Načtena 2. uvozovka uvnitř víceřádkového řetězce
            case STATE_OUT_MULTI_STRING_2:
                if(c == '"'){
                    token.type = TOKEN_LITERAL_STRING;
                    token.line_number = line_counter;
                    token.value.v_string = malloc(token_buffer->length + 1);
                    strcpy(token.value.v_string, token_buffer->text);

                    return token;
                }
                else if(c == EOF){
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;
                    return token;
                }
                else{
                    //Nebyl to konec řetězce -> doplníme obě zadržené uvozovky zpět
                    state = STATE_IN_MULTI_STRING;
                    dyn_str_add(token_buffer, '"');
                    dyn_str_add(token_buffer, '"');
                    if (c == '\n') {
                        line_counter++; // Zvýšení počítadla řádků uvnitř textu
                    }
                    dyn_str_add(token_buffer, c);
                }
                break;

            //Víceznakové a relační operátory (=, ==, <, <=, >, >=, !=)
            case STATE_ASSIGN:
                if(c == '='){
                    token.type = TOKEN_EQ;
                    token.line_number = line_counter;
                    return token;
                }
                else{
                    ungetc(c, stdin);
                    token.type = TOKEN_ASSIGN;
                    token.line_number = line_counter;
                    return token;
                }
                break;

            case STATE_LESSER:
                if(c == '='){
                    token.type = TOKEN_LESS_EQ;
                    token.line_number = line_counter;
                    return token;
                }
                else{
                    ungetc(c, stdin);
                    token.type = TOKEN_LESSER;
                    token.line_number = line_counter;
                    return token;
                }
                break;

            case STATE_BIGGER:
                if(c == '='){
                    token.type = TOKEN_BIG_EQ;
                    token.line_number = line_counter;
                    return token;
                }
                else{
                    ungetc(c, stdin);
                    token.type = TOKEN_BIGGER;
                    token.line_number = line_counter;
                    return token;
                }
                break;

            case STATE_NOT:
                if(c == '='){
                    token.type = TOKEN_NOT_EQ;
                    token.line_number = line_counter;
                    return token;
                }
                else{
                    ungetc(c, stdin);
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;
                    return token;
                }
                break;

            //Rozlišení operátoru dělení (/), řádkového (//) a blokového (/*) komentáře
            case STATE_COMMENT_START:
                if(c == '/'){
                    state = STATE_IN_COMMENT;
                }
                else if(c == '*'){
                    state = STATE_IN_BLOCK_COMM;
                    full_block_com++;
                }
                else{
                    ungetc(c, stdin);
                    token.type = TOKEN_DIVISION;
                    token.line_number = line_counter;
                    return token;
                }
                break;

            //Řádkový komentář končí na '\n' nebo EOF a chová se jako konec řádku
            case STATE_IN_COMMENT:
                if(c == '\n' || c == EOF){
                    state = STATE_START;
                    token.type = TOKEN_NEWLINE;
                    token.line_number = line_counter;
                    is_at_line_start = true;
                    if(c != EOF){
                        ungetc(c, stdin);
                    }
                    return token;
                }
                else{
                    state = STATE_IN_COMMENT;
                }
                break;

            //Blokový komentář (podporuje vnořování přes počítadlo full_block_com)
            case STATE_IN_BLOCK_COMM:
                if(c == '*'){
                    state = STATE_OUT_BLOCK_COMM;
                }
                else if(c == '/'){
                    state = STATE_START_BLOCK_COMM;
                }
                else if(c == EOF){
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;
                    return token;
                }
                else{
                    state = STATE_IN_BLOCK_COMM;
                    if (c == '\n') {
                        line_counter++; // Zvýšení počítadla řádků uvnitř textu
                        comm_had_newline = true;
                    }
                }
                break;

            //Možné otevření vnořeného blokového komentáře (/*)
            case STATE_START_BLOCK_COMM:
                if(c == '*'){
                    full_block_com++;
                    state = STATE_IN_BLOCK_COMM;
                }
                else if(c == EOF){
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;
                    return token;
                }
                else{
                    ungetc(c, stdin);
                    state = STATE_IN_BLOCK_COMM;
                }
                break;

            //Možné ukončení blokového komentáře (*/)
            case STATE_OUT_BLOCK_COMM:
                if(c == '/'){
                    full_block_com--;
                    if(full_block_com == 0){
                        //Komentář začal na začátku řádku -> návrat ke kontrole odsazení
                        if(comm_from_indent == true){
                            comm_from_indent = false;
                            if(comm_had_newline){
                                space_count = 0;
                                comm_had_newline = false;
                            }
                            state = STATE_INDENTATION;
                            break;
                        }
                        //Víceřádkový komentář za kódem se chová jako NEWLINE
                        state = STATE_START;
                        if(comm_had_newline == true){
                            comm_had_newline = false;
                            token.type = TOKEN_NEWLINE;
                            token.line_number = line_counter;
                            is_at_line_start = true;
                            return token;
                        }
                        break;
                    }
                    else{
                        state = STATE_IN_BLOCK_COMM;
                    }
                }
                else if (c == '*'){
                    state = STATE_OUT_BLOCK_COMM;
                }
                else if(c == EOF){
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;
                    return token;
                }
                else{
                    ungetc(c, stdin);
                    state = STATE_IN_BLOCK_COMM;
                }
                break;
            
        }
    }
}