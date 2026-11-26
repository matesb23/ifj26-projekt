#include "precedence.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "parser.h"
#include "precedence_stack.h"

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
 *Vytvoří list stromu pro operand
 */
static node_t *make_operand_node(stack_item_t *item) {
    if (item->node != NULL)
        return item->node;
    if (item->token.type == TOKEN_IDENTIFIER) {
        node_t *var = ast_create_var(item->token.value.v_string);
        free(item->token.value.v_string);
        item->token.value.v_string = NULL;
        return var;
    }
    node_t *literal = ast_create_literal(item->token);
    if (item->token.type == TOKEN_LITERAL_STRING) {
        free(item->token.value.v_string);
        item->token.value.v_string = NULL;
    }
    return literal;
}

/*
 *Uvolní rozpracované podstromy a zásobník
 */
_Noreturn static void trigger_syntax_error(expr_stack_t *stack) {
    for (int i = 0; i < stack->size; i++)
        ast_destroy(stack->items[i].node);
    cleanup_stack(stack);
    syntax_error();
}

/*
 *Přiřadí vstupnímu tokenu kategorii dle tabulky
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
 *Je op binarní
 */
static bool is_two_sided_operator(prec_symbol_t symbol) {
    return symbol == PS_MULDIV || symbol == PS_ADDSUB || symbol == PS_REL || symbol == PS_EQ;
}

/*
 *Zpracuje volání fce
 */
static node_t *parse_call(void) {
    node_t *call = ast_create_call(tok.value.v_string);
    free(tok.value.v_string);
    next_token();
    next_token();

    if (tok.type != TOKEN_RIGHT_PAREN) {
        while (true) {
            node_t *arg = parse_expr();
            ast_append_arg(call, arg);
            if (tok.type != TOKEN_COMMA)
                break;
            next_token();
            if (tok.type == TOKEN_RIGHT_PAREN /* TODO scanner: && tok.newline_before */)
                break;
        }
    }
    if (tok.type != TOKEN_RIGHT_PAREN) {
        ast_destroy(call);
        syntax_error();
    }
    next_token();
    return call;
}

/*
 * Redukce od '<'
 */
static void reduce(expr_stack_t *stack) {
    int handle = find_handle_mark_index(stack);
    if (handle < 0)
        trigger_syntax_error(stack);

    int count = stack->size - handle - 1;     // počet symbolů nad značkou
    stack_item_t *item = &stack->items[handle + 1];

    node_t *result = NULL;
    if (count == 1 && item[0].symbol == PS_ID) {
        // E -> i
        result = make_operand_node(&item[0]);
    } else if (count == 2 && item[0].symbol == PS_UNARY && item[1].symbol == PS_E) {
        // E -> u E
        result = ast_create_unary(item[0].token.type, item[1].node);
    } else if (count == 3 && item[0].symbol == PS_LPAR && item[1].symbol == PS_E && item[2].symbol == PS_RPAR) {
        // E -> ( E ),
        result = item[1].node;
    } else if (count == 3 && item[0].symbol == PS_E && is_two_sided_operator(item[1].symbol) &&
               item[2].symbol == PS_E) {
        // E -> E op E
        result = ast_create_binary(item[1].token.type, item[0].node, item[2].node);
    } else {
        trigger_syntax_error(stack);
    }

    shrink_stack_size(stack, handle);
    push_item_to_stack(stack, PS_E, (token_t){0});
    stack->items[stack->size - 1].node = result;
}

/*
 *Precedenční analýza od aktuálního tokenu, vrací strom výrazu
 */
node_t *parse_expr(void) {
    expr_stack_t stack;
    initialize_stack(&stack);
    int paren_depth = 0;

    push_item_to_stack(&stack, PS_DOLLAR, (token_t){0});

    while (true) {
        const int top = get_topmost_terminal_tk_index(&stack);
        const prec_symbol_t a = stack.items[top].symbol;
        prec_symbol_t b = categorize_incoming_token(&stack, paren_depth);

        if (a == PS_DOLLAR && b == PS_DOLLAR) {
            if (stack.size == 2 && stack.items[1].symbol == PS_E)
                break;
            trigger_syntax_error(&stack);
        }

        switch (table[a][b]) {
            case '<': {
                insert_handle_mark(&stack, top);
                node_t *ready = NULL;
                if (b == PS_ID && tok.type == TOKEN_IDENTIFIER && peek_token().type == TOKEN_LEFT_PAREN) {
                    ready = parse_call();
                } else if (b == PS_LPAR && peek_token().type == TOKEN_RIGHT_PAREN) {
                    next_token();
                    next_token();
                    ready = ast_create_unit();
                    b = PS_ID;
                }
                if (ready != NULL) {
                    push_item_to_stack(&stack, PS_ID, (token_t){0});
                    stack.items[stack.size - 1].node = ready;
                } else {
                    push_item_to_stack(&stack, b, tok);
                    if (b == PS_LPAR)
                        paren_depth++;
                    next_token();
                }
                break;
            }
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

    node_t *tree = stack.items[1].node;
    cleanup_stack(&stack);
    return tree;
}
