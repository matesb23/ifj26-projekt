#ifndef HTAB_H
#define HTAB_H

#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>

typedef enum {
    TYPE_INT,
    TYPE_DOUBLE,
    TYPE_STR,
    TYPE_UNIT,
} data_type_t;

typedef struct htab_item{
    char* key;              //název proměnné (nebo funkce)
    bool is_function;       //je to funkce? nebo proměnná
    bool is_mutable;        //můžu jí modifikovat? true pro var, false pro val
    data_type_t data_type;  //typ proměnné nebo návratový typ
    struct htab_item *next; //pointer na další prvek kvůli kolizi
} htab_item_t;

typedef struct htab{
    size_t capacity;               //velikost tabulky, fixní číslo
    size_t size;                   //kolik reálně je prvků v tabulce
    htab_item_t **arr;               //samotné pole ukazatelů
}htab_t;

//inicializace tabulky
htab_t *htab_init(size_t capacity);

//uvolnění tabulky
void htab_clear(htab_t *table);

//smazání tabulky
void htab_free(htab_t *table);

//hledání v tabulce(jen čtení)
htab_item_t *htab_find(htab_t *table, const char* key);

//hledání nebo přidání
htab_item_t *htab_lookup_add(htab_t *table, const char* key);

#endif