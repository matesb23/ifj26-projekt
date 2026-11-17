#include "precedence.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "precedence_stack.h"
#include "parser.h"

#define PREC_TABLE_SIZE 9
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
    cleanup_stack(stack);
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

/*
 *Záměna '<'
 */
static void reduce(expr_stack_t *stack) {
    int handle = find_handle_mark_index(stack); // index pro '<'
    if (handle < 0) {
        trigger_syntax_error(stack);
    }

    int numOfSymolsAbove = stack->size - handle - 1;
    stack_item_t *item = &stack->items[handle + 1];

    if (numOfSymolsAbove == 1 && item[0].symbol == PS_ID) {
        // E -> i ; např. "a"
        append_value_to_output(&item[0].token);
    } else if (numOfSymolsAbove ==  2 && item[0].symbol == PS_UNARY && item[1].symbol == PS_E) {
        // E -> u E ; např. "- E"
        append_to_output(item[0].token.type == TOKEN_MINUS ? "u-" : "u+");
    } else if (numOfSymolsAbove == 3 && item[0].symbol == PS_LPAR && item[1].symbol == PS_E && item[2].symbol == PS_RPAR) {
        // E → ( E ) ; nic
    } else if (numOfSymolsAbove == 3 && item[0].symbol == PS_E && is_two_sided_operator(item[1].symbol) && item[2].symbol == PS_E) {
        // E → E operator E ; např. "E + E"
        append_to_output(get_operator_string(item[1].token.type));
    } else {
        trigger_syntax_error(stack);
    }

    shrink_stack_size(stack, handle);
    push_item_to_stack(stack, PS_E, (token_t){0});
}

void parse_expr(void) {
    expr_stack_t stack;
    initialize_stack(&stack);
    postfix[0] = '\0';
    int paren_depth = 0; // '(' count

    push_item_to_stack(&stack, PS_DOLLAR, (token_t){0});

    while (true) {
        const int top = get_topmost_terminal_tk_index(&stack);
        const prec_symbol_t a = stack.items[top].symbol;
        const prec_symbol_t b = categorize_incoming_token(&stack, paren_depth);

        if (a == PS_DOLLAR && b == PS_DOLLAR) {
            if (stack.size == 2 && stack.items[1].symbol == PS_E)
                break;
            trigger_syntax_error(&stack);
        }

        switch (table[a][b]) {
            case '<':
                insert_handle_mark(&stack, top);
                push_item_to_stack(&stack, b, tok);
                if (b == PS_LPAR)
                    paren_depth++;
                next_token();
                break;
            case '=':
                push_item_to_stack(&stack, b, tok);
                paren_depth--;
                next_token();
                break;
            case '>':
                reduce(&stack);
                break;
            default:
                trigger_syntax_error(&stack);
        }
    }

    cleanup_stack(&stack);
}