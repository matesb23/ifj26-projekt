#include "scanner.h"
#include "dyn_string.h"
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <ctype.h>
#include <string.h>

//TODO v mainu udělat lexer init a free (kvůli buufferu)
static dynamic_string_t *token_buffer = NULL;
int line_counter = 1;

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
    STATE_NUM_D,        //na konci čísla se vyskytlo D
    STATE_IN_EXP,       //čtení exponenciálního čísla
    STATE_EXP_SIGN,     //znaménko v exponenciálním čísle
    STATE_EXP_UNDER,    //načteno _ v exponenciálním čísle
    STATE_ESC,
    STATE_EMPTY_OR_MULTI,
    STATE_IN_MULTI_STRING,
    STATE_OUT_MULTI_STRING_1,
    STATE_OUT_MULTI_STRING_2,
    STATE_IN_BLOCK_COMM,
    STATE_OUT_BLOCK_COMM,
    STATE_START_BLOCK_COMM,


}lex_state_t;


token_t get_next_token(){
    token_t token;
    //token.line_number

    lex_state_t state = STATE_START;
    dyn_str_clear(token_buffer);
    int full_block_com = 0;

    while(true){
        int c = fgetc(stdin);

        switch(state){
            case STATE_START:
                //identifikátor
                if(isalpha(c) || c == '_'){
                    state = STATE_IN_ID;
                    dyn_str_add(token_buffer, c);
                }
                //číslo
                else if(isdigit(c)){
                    if(c == '0'){
                        state = STATE_ZERO;
                        dyn_str_add(token_buffer, c);
                    }
                    else{
                        state = STATE_IN_NUMBER;
                        dyn_str_add(token_buffer, c);
                    }
                }
                //bílý znak a nový řádek
                else if(isspace(c)){
                    //bílé znaky ignorujeme
                    if(c == '\n'){
                        line_counter++;
                    }
                }
                //konec souboru
                else if (c == EOF) {
                    token.type = TOKEN_EOF;
                    return token;
                }
                //řetezový literál
                else if(c == '"'){
                    state = STATE_STRING_START;
                    //tu nebude buffer
                }
                //komentář
                else if(c == '/'){
                    state = STATE_COMMENT_START;
                    //tu nebude buffer
                }
                //rovná se
                else if(c == '='){
                    state = STATE_ASSIGN;
                }
                //menšítko
                    else if(c == '<'){
                    state = STATE_LESSER;
                }
                //většítko
                else if(c == '>'){
                    state = STATE_BIGGER;
                }
                //vykřičník
                else if(c == '!'){
                    state = STATE_NOT;
                }
                else if(c == '+'){
                    token.type = TOKEN_PLUS;
                    token.line_number = line_counter;
                    return token;
                }
                else if(c == '-'){
                    token.type = TOKEN_MINUS;
                    token.line_number = line_counter;
                    return token;
                }
                else if(c == '*'){
                    token.type = TOKEN_MULTIPLICATION;
                    token.line_number = line_counter;
                    return token;
                }
                break;

            //identifikátory
            case STATE_IN_ID:
                if(isalnum(c) || c == '_'){
                    state = STATE_IN_ID;
                    dyn_str_add(token_buffer, c);
                }
                else{
                    ungetc(c, stdin); //vrácení nechtěného znaku zpět na zpracování

                    //klíčová slova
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
                    //není klíčové slovo => název proměnné či funkce
                    else{
                        token.type = TOKEN_IDENTIFIER;
                        token.value.v_string = malloc(token_buffer->length + 1);
                        strcpy(token.value.v_string, token_buffer->text);
                    }
                    
                    token.line_number = line_counter;
                    return token;
                }
                break;

            //čísla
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
                else{
                    ungetc(c, stdin);

                    token.type = TOKEN_LITERAL_INT;
                    token.value.v_int = atoi(token_buffer->text);
                    token.line_number = line_counter;

                    return token;
                }
                break;

            case STATE_NUM_UNDER:
                if(isdigit(c)){
                    state = STATE_IN_NUMBER;
                    dyn_str_add(token_buffer, c);
                }
                else{
                    token.type = TOKEN_ERROR_LEXICAL;
                    token.line_number = line_counter;

                    return token;
                }
                break;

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

            case STATE_NUM_DOT:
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
                else if(c == 'D'){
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

            case STATE_NUM_D:
                ungetc(c, stdin);
                token.type = TOKEN_LITERAL_DOUBLE;
                token.value.v_double = strtod(token_buffer->text, NULL);
                token.line_number = line_counter;

                return token;
                break;    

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
                else if(c == 'D'){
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

            
        }
    }
}