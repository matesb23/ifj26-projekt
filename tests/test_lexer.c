#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include "scanner.h"    
#include "dyn_string.h" 

// Externí proměnná ze scanneru
extern int line_counter;

// Pomocná funkce pro hezký výpis
const char* token_type_to_string(int type) {
    switch(type) {
        case TOKEN_IDENTIFIER: return "TOKEN_IDENTIFIER";
        case TOKEN_INT: return "TOKEN_INT";
        case TOKEN_LITERAL_INT: return "TOKEN_LITERAL_INT";
        case TOKEN_VAR: return "TOKEN_VAR";
        case TOKEN_LESS_EQ: return "TOKEN_LESS_EQ";
        case TOKEN_NOT_EQ: return "TOKEN_NOT_EQ";
        case TOKEN_ERROR_LEXICAL: return "TOKEN_ERROR_LEXICAL";
        case TOKEN_EOF: return "TOKEN_EOF";
        case TOKEN_DEF: return "TOKEN_DEF";
        case TOKEN_DO: return "TOKEN_DO";
        case TOKEN_DOUBLE: return "TOKEN_DOUBLE";
        case TOKEN_ELSE: return "TOKEN_ELSE";
        case TOKEN_IF: return "TOKEN_IF";
        case TOKEN_IMPORT: return "TOKEN_IMPORT";
        case TOKEN_RETURN: return "TOKEN_RETURN";
        case TOKEN_STRING: return "TOKEN_STRING";
        case TOKEN_THEN: return "TOKEN_THEN";
        case TOKEN_UNIT: return "TOKEN_UNIT";
        case TOKEN_VAL: return "TOKEN_VAL";
        case TOKEN_WHILE: return "TOKEN_WHILE";
        case TOKEN_PLUS: return "TOKEN_PLUS";
        case TOKEN_MINUS: return "TOKEN_MINUS";
        case TOKEN_ASSIGN: return "TOKEN_ASSIGN";
        case TOKEN_MULTIPLICATION: return "TOKEN_MULTIPLICATION";
        case TOKEN_DIVISION: return "TOKEN_DIVISION";
        case TOKEN_EQ: return "TOKEN_EQ";
        case TOKEN_LESSER: return "TOKEN_LESSER";
        case TOKEN_BIG_EQ: return "TOKEN_BIG_EQ";
        case TOKEN_BIGGER: return "TOKEN_BIGGER";
        case TOKEN_LITERAL_DOUBLE: return "TOKEN_LITERAL_DOUBLE";
        case TOKEN_LITERAL_STRING: return "TOKEN_LITERAL_STRING";
        case TOKEN_EMPTY_STRING: return "TOKEN_EMPTY_STRING";
        default: return "NEZNAMY_TOKEN";
    }
}

// Funkce na porovnávání očekávaného a skutečného tokenu
void assert_token(token_t t, int expected_type, int expected_line) {
    if (t.type != expected_type) {
        printf("CHYBA TYPU: Ocekaval se %s, ale lexer vratil %s (na radku %d)\n", 
               token_type_to_string(expected_type), 
               token_type_to_string(t.type), 
               t.line_number);
    }
    if (t.line_number != expected_line) {
        printf("CHYBA RADKU u tokenu %s: Test ocekaval radek %d, ale lexer hlasi radek %d.\n",
               token_type_to_string(t.type), 
               expected_line, 
               t.line_number);
    }
    
    assert(t.type == expected_type);
    assert(t.line_number == expected_line);
}

void run_test_1() {
    printf("Spoustim Test 1: Operatory a identifikatory...\n");
    freopen("test1.txt", "r", stdin); // Přesměrování souboru na standardní vstup
    line_counter = 1; // Reset počítadla řádků

    assert_token(get_next_token(), TOKEN_IDENTIFIER, 1);
    assert_token(get_next_token(), TOKEN_LESS_EQ, 1);
    assert_token(get_next_token(), TOKEN_IDENTIFIER, 1);
    assert_token(get_next_token(), TOKEN_NOT_EQ, 1);
    assert_token(get_next_token(), TOKEN_IDENTIFIER, 1);
    assert_token(get_next_token(), TOKEN_EOF, 1);
    
    printf("Test 1 PROSEL!\n\n");
}

void run_test_2() {
    printf("Spoustim Test 2: Cisla a zamerne vyvolana chyba...\n");
    freopen("test2.txt", "r", stdin);
    line_counter = 1;

    assert_token(get_next_token(), TOKEN_LITERAL_INT, 1);   // 42
    assert_token(get_next_token(), TOKEN_LITERAL_INT, 1);   // 0
    assert_token(get_next_token(), TOKEN_LITERAL_INT, 1);   // 1000
    // Zde očekáváme pád lexeru na lexikální chybě kvůli "05"
    assert_token(get_next_token(), TOKEN_ERROR_LEXICAL, 1); 
    
    printf("Test 2 PROSEL!\n\n");
}

void run_test_3() {
    printf("Spoustim Test 3: Blokove komentare a pocitani radku...\n");
    freopen("test3.txt", "r", stdin);
    line_counter = 1;

    assert_token(get_next_token(), TOKEN_VAR, 1);
    assert_token(get_next_token(), TOKEN_IDENTIFIER, 3);
    assert_token(get_next_token(), TOKEN_EOF, 3);
    
    printf("Test 3 PROSEL!\n\n");
}

void run_test_4() {
    printf("Spoustim Test 4: Viceradkove retezce...\n");
    freopen("test4.txt", "r", stdin);
    line_counter = 1;

    assert_token(get_next_token(), TOKEN_VAL, 1);
    assert_token(get_next_token(), TOKEN_IDENTIFIER, 1); // s
    assert_token(get_next_token(), TOKEN_ASSIGN, 1);     // =
    assert_token(get_next_token(), TOKEN_LITERAL_STRING, 2); 
    assert_token(get_next_token(), TOKEN_VAR, 3);        // var na novém řádku
    assert_token(get_next_token(), TOKEN_IDENTIFIER, 3); // x
    assert_token(get_next_token(), TOKEN_EOF, 3);        // (nebo 4 podle enteru)
    
    printf("Test 4 PROSEL!\n\n");
}

void run_test_5() {
    printf("Spoustim Test 5: Extremni cisla (podtrzitka a D)...\n");
    freopen("test5.txt", "r", stdin);
    line_counter = 1;

    assert_token(get_next_token(), TOKEN_LITERAL_INT, 1);    // 1000
    assert_token(get_next_token(), TOKEN_LITERAL_DOUBLE, 1); // 3.1415
    assert_token(get_next_token(), TOKEN_LITERAL_DOUBLE, 1); // 0.01
    assert_token(get_next_token(), TOKEN_LITERAL_DOUBLE, 1); // 10.0 (přípona D)
    assert_token(get_next_token(), TOKEN_EOF, 1);
    
    printf("Test 5 PROSEL!\n\n");
}

void run_test_6() {
    printf("Spoustim Test 6: Klicova slova vs. Identifikatory...\n");
    freopen("test6.txt", "r", stdin);
    line_counter = 1;

    assert_token(get_next_token(), TOKEN_DEF, 1);
    assert_token(get_next_token(), TOKEN_IDENTIFIER, 1); // define_func
    
    assert_token(get_next_token(), TOKEN_INT, 2);
    assert_token(get_next_token(), TOKEN_IDENTIFIER, 2); // Integer
    
    assert_token(get_next_token(), TOKEN_IF, 3);
    assert_token(get_next_token(), TOKEN_IDENTIFIER, 3); // iffy
    
    assert_token(get_next_token(), TOKEN_EOF, 3);
    
    printf("Test 6 PROSEL!\n\n");
}

void run_test_7() {
    printf("Spoustim Test 7: Operatorova divocina bez mezer...\n");
    freopen("test7.txt", "r", stdin);
    line_counter = 1;

    // "===" se rozpadne na "==" a "="
    assert_token(get_next_token(), TOKEN_EQ, 1);
    assert_token(get_next_token(), TOKEN_ASSIGN, 1);
    
    // "!==" se rozpadne na "!=" a "="
    assert_token(get_next_token(), TOKEN_NOT_EQ, 1);
    assert_token(get_next_token(), TOKEN_ASSIGN, 1);
    
    // "<=<" se rozpadne na "<=" a "<"
    assert_token(get_next_token(), TOKEN_LESS_EQ, 1);
    assert_token(get_next_token(), TOKEN_LESSER, 1);
    
    // ">=>" se rozpadne na ">=" a ">"
    assert_token(get_next_token(), TOKEN_BIG_EQ, 1);
    assert_token(get_next_token(), TOKEN_BIGGER, 1);
    
    assert_token(get_next_token(), TOKEN_EOF, 1);
    
    printf("Test 7 PROSEL!\n\n");
}

int main() {
    lexer_init(); 
    
    printf("--- START LEXER TESTU ---\n\n");
    
    run_test_1();
    run_test_2();
    run_test_3();
    run_test_4();
    run_test_5();
    run_test_6();
    run_test_7();
    
    printf("--- VSECHNY TESTY USPESNE PROSLY! ---\n");
    
    lexer_free();
    return 0;
}