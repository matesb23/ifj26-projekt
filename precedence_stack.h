#ifndef PRECEDENCE_STACK_H
#define PRECEDENCE_STACK_H

#include "scanner.h"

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
} stack_item_t;

/*
 *Dynamický pole pro zásobník
 */
typedef struct {
    stack_item_t *items;
    int size;
    int capacity;
} expr_stack_t;

void stack_init(expr_stack_t *s);
void stack_free(expr_stack_t *s);
void stack_push(expr_stack_t *s, prec_symbol_t symbol, token_t token);

/*
 *Najde index nejvrchnějšího terminálu (přeskakuje už hotový výrazy E a značky '<')
 */
int stack_top(const expr_stack_t *s);

/*
 *Hodí značku ('<') hned za položku na daném indexu
 */
void stack_insert_handle(expr_stack_t *s, int index);

/*
 *Najde index úplně vrchní značky ('<'), pokuď tam není, vrací -1
 */
int stack_find_handle(const expr_stack_t *s);

/*
 *Ssmaže všechno nad danou velikostí
 */
void stack_pop_to(expr_stack_t *s, int size);

#endif