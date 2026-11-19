#include "precedence_stack.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 *Inicializace stacku
 */
void initialize_stack(expr_stack_t *s) {
    s->items = NULL;
    s->size = 0;
    s->capacity = 0;
}

/*
 *Uvolní pamět stacku
 */
void cleanup_stack(expr_stack_t *s) {
    free(s->items);
    initialize_stack(s);
}

/*
 *Zkontroluje, jestli máme na zásobníku místo, default 16 popřípade se vždy *2
 */
static void expand_stack_capacity(expr_stack_t *s) {
    if (s->size < s->capacity)
        return;

    int capacity = s->capacity == 0 ? 16 : s->capacity * 2;
    stack_item_t *items = realloc(s->items, capacity * sizeof(stack_item_t));
    if (items == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(99);
    }
    s->items = items;
    s->capacity = capacity;
}

/*
 *Hodí na vršek zásobníku novou položku
 */
void push_item_to_stack(expr_stack_t *s, prec_symbol_t symbol, token_t token) {
    expand_stack_capacity(s);
    s->items[s->size].symbol = symbol;
    s->items[s->size].token = token;
    s->items[s->size].node = NULL;
    s->size++;
}

/*
 *Projede zásobník a najde první terminální token
 */
int get_topmost_terminal_tk_index(const expr_stack_t *s) {
    for (int i = s->size - 1; i >= 0; i--) {
        if (s->items[i].symbol < 9)
            return i;
    }
    return -1;
}

/*
 *Posune prvky o 1, a  hodí značku < za daný index
 */
void insert_handle_mark(expr_stack_t *s, int index) {
    expand_stack_capacity(s);
    memmove(&s->items[index + 2], &s->items[index + 1],
            (s->size - index - 1) * sizeof(stack_item_t));
    s->items[index + 1].symbol = PS_HANDLE;
    s->items[index + 1].token = (token_t){0};
    s->items[index + 1].node = NULL;
    s->size++;
}

/*
 *Hledá <, pokud nenade, vrací -1 jinak index
 */
int find_handle_mark_index(const expr_stack_t *s) {
    for (int i = s->size - 1; i >= 0; i--) {
        if (s->items[i].symbol == PS_HANDLE)
            return i;
    }
    return -1;
}

/*
 *Změní velikost stacku na požadovanou velikost
 */
void shrink_stack_size(expr_stack_t *s, int size) {
    s->size = size;
}