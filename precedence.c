#include "precedence.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "precedence_stack.h.h"
#include "parser.h"

static const char PREC_TABLE_SIZE = 9;
static const char table[PREC_TABLE_SIZE][PREC_TABLE_SIZE] = {
    //             u    */   +-   rel  eq   (    )    i    $
    /* u   */   { '<', '>', '>', '>', '>', '<', '>', '<', '>' },
    /* mul */   { '<', '>', '>', '>', '>', '<', '>', '<', '>' },
    /* add */   { '<', '<', '>', '>', '>', '<', '>', '<', '>' },
    /* rel */   { '<', '<', '<', ' ', '>', '<', '>', '<', '>' },
    /* eq  */   { '<', '<', '<', '<', ' ', '<', '>', '<', '>' },
    /* (   */   { '<', '<', '<', '<', '<', '<', '=', '<', ' ' },
    /* )   */   { ' ', '>', '>', '>', '>', ' ', '>', ' ', '>' },
    /* i   */   { ' ', '>', '>', '>', '>', ' ', '>', ' ', '>' },
    /* $   */   { '<', '<', '<', '<', '<', '<', ' ', '<', ' ' },
};

/*
 *Postfix buffer, který bude vracet řetěz tokenů
 */
static char postfix[1024];

/*
 *Vrací finální, převedený postfix string
 */
const char *get_postfix_result(void) {
    return postfix;
}

/*
 *Přidá text k našemu postfix stringu
 */
static void append_to_output(const char *text) {
    size_t len = strlen(postfix);
    snprintf(postfix + len, sizeof(postfix) - len, "%s%s", len > 0 ? " " : "", text);
}

/*
 *Vezme hodnotu (číslo, string...) a přidá ji to do outputu -> vypíše se ihned
 */
static void append_value_to_output(const token_t *t) {
    char text[64];
    switch (t->type) {
    case TOKEN_IDENTIFIER:
        snprintf(text, sizeof(text), "%s", t->value.v_string);
        break;
    case TOKEN_LITERAL_INT:
        snprintf(text, sizeof(text), "%d", t->value.v_int);
        break;
    case TOKEN_LITERAL_DOUBLE:
        snprintf(text, sizeof(text), "%g", t->value.v_double);
        break;
    default:
        snprintf(text, sizeof(text), "\"%s\"", t->value.v_string);
    }
    append_to_output(text);
}

/*
 *Přemění token na jeho hodnotu
 */
static const char *get_operator_string(token_type_t type) {
    switch (type) {
    case TOKEN_PLUS:           return "+";
    case TOKEN_MINUS:          return "-";
    case TOKEN_MULTIPLICATION: return "*";
    case TOKEN_DIVISION:       return "/";
    case TOKEN_LESSER:         return "<";
    case TOKEN_LESS_EQ:        return "<=";
    case TOKEN_BIGGER:         return ">";
    case TOKEN_BIG_EQ:         return ">=";
    case TOKEN_EQ:             return "==";
    case TOKEN_NOT_EQ:         return "!=";
    default:                   return "?";
    }
}

/*
 *Pokuď nastane error, stopne aplikaci a uklidí paměť
 */
_Noreturn static void trigger_syntax_error(expr_stack_t *stack) {
    stack_free(stack);
    syntax_error();
}

/*
 *Koukne na příchozí token a přiřadí mu kategorii, dle tabulky
 */
static prec_symbol_t categorize_incoming_token(const expr_stack_t *stack, int paren_depth) {
    prec_symbol_t last = stack->items[stack->size - 1].symbol;

    bool operand_expected = last != PS_ID && last != PS_RPAR && last != PS_E;

    switch (tok.type) {
    case TOKEN_PLUS:
    case TOKEN_MINUS:
        return operand_expected ? PS_UNARY : PS_ADDSUB;
    case TOKEN_MULTIPLICATION:
    case TOKEN_DIVISION:
        return PS_MULDIV;
    case TOKEN_LESSER:
    case TOKEN_LESS_EQ:
    case TOKEN_BIGGER:
    case TOKEN_BIG_EQ:
        return PS_REL;
    case TOKEN_EQ:
    case TOKEN_NOT_EQ:
        return PS_EQ;
    case TOKEN_LEFT_PAREN:
        return PS_LPAR;
    case TOKEN_RIGHT_PAREN:
        return paren_depth > 0 ? PS_RPAR : PS_DOLLAR;
    case TOKEN_IDENTIFIER:
    case TOKEN_LITERAL_INT:
    case TOKEN_LITERAL_DOUBLE:
    case TOKEN_LITERAL_STRING:
        return PS_ID;
    default:
        return PS_DOLLAR;
    }
}

/*
 *Pomocná metoda pro kontrolu, jestli operátor potřebuje levou i pravou stranu (např. +, *, <, ==)
 */
static bool is_two_sided_operator(prec_symbol_t symbol) {
    return symbol == PS_MULDIV || symbol == PS_ADDSUB || symbol == PS_REL || symbol == PS_EQ;
}