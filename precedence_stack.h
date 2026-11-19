#ifndef PRECEDENCE_STACK_H
#define PRECEDENCE_STACK_H

#include "scanner.h"
#include "ast.h"

/*
 *Znaky a symboly, co se můžou dostat na zásobník
 */
typedef enum {
    PS_UNARY,       // unární plus/mínus (např. -5)
    PS_MULDIV,      // násobení a dělení (* /)
    PS_ADDSUB,      // klasické sčítání a odčítání (+ -)
    PS_REL,         // porovnávačky (< <= > >=)
    PS_EQ,          // rovnost (== !=)
    PS_LPAR,        // levá závorka (
    PS_RPAR,        // pravá závorka )
    PS_ID,          // i: identifikátor (proměnná) nebo literál (číslo, string)
    PS_DOLLAR,      // $: úplný spodek zásobníku, nebo konec výrazu na vstupu
    PS_E,           // neterminál E (už hotovej/zredukovanej kousek výrazu)
    PS_HANDLE,      // značka '<' (začátek handle - to, co budeme redukovat)
} prec_symbol_t;

/*
 *Jedna položka v našem zásobníku
 */
typedef struct {
    prec_symbol_t symbol;
    token_t token;
    node_t *node;
} stack_item_t;

/*
 *Dynamický pole pro zásobník
 */
typedef struct {
    stack_item_t *items;
    int size;
    int capacity;
} expr_stack_t;

void initialize_stack(expr_stack_t *s);
void cleanup_stack(expr_stack_t *s);
void push_item_to_stack(expr_stack_t *s, prec_symbol_t symbol, token_t token);

/*
 *Najde index nejvrchnějšího terminálu (přeskakuje už hotový výrazy E a značky '<')
 */
int get_topmost_terminal_tk_index(const expr_stack_t *s);

/*
 *Hodí značku ('<') hned za položku na daném indexu
 */
void insert_handle_mark(expr_stack_t *s, int index);

/*
 *Najde index úplně vrchní značky ('<'), pokuď tam není, vrací -1
 */
int find_handle_mark_index(const expr_stack_t *s);

/*
 *Ssmaže všechno nad danou velikostí
 */
void shrink_stack_size(expr_stack_t *s, int size);

#endif