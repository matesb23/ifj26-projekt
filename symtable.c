#include "symtable.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define START_CAPACITY 16

static void *xcalloc(size_t count, size_t size) {
    void *p = calloc(count, size);
    if (p == NULL) {
        fprintf(stderr, "Chyba: nedostatek paměti\n");
        exit(99);
    }
    return p;
}

// djb2
static size_t hash(const char *name) {
    size_t h = 5381;
    for (const unsigned char *p = (const unsigned char *)name; *p != '\0'; p++)
        h = h * 33 + *p;
    return h;
}

/*
 *Index slotu, kde je jméno / kde je volné místo
 */
static size_t find_slot(symbol_t **slots, size_t capacity, const char *name) {
    size_t i = hash(name) % capacity;
    while (slots[i] != NULL && strcmp(slots[i]->name, name) != 0)
        i = (i + 1) % capacity;
    return i;
}

/*
 *Zdvojnásobí pole a každý symbol vloží na jeho nové místo
 */
static void grow(symtable_t *table) {
    size_t new_capacity = table->capacity * 2;
    symbol_t **new_slots = xcalloc(new_capacity, sizeof(symbol_t *));

    for (size_t i = 0; i < table->capacity; i++) {
        symbol_t *symbol = table->slots[i];
        if (symbol != NULL)
            new_slots[find_slot(new_slots, new_capacity, symbol->name)] = symbol;
    }

    free(table->slots);
    table->slots = new_slots;
    table->capacity = new_capacity;
}

/*
 *Vytvoří symtable se základní kapacitou 16
 */
symtable_t *symtable_create(void) {
    symtable_t *table = xcalloc(1, sizeof(symtable_t));
    table->capacity = START_CAPACITY;
    table->slots = xcalloc(table->capacity, sizeof(symbol_t *));
    return table;
}

/*
 *Uvolnění místra
 */
void symtable_free(symtable_t *table) {
    if (table == NULL)
        return;
    for (size_t i = 0; i < table->capacity; i++) {
        symbol_t *symbol = table->slots[i];
        if (symbol != NULL) {
            free(symbol->name);
            free(symbol->param_types);
            free(symbol);
        }
    }
    free(table->slots);
    free(table);
}

/*
 *Hledání v symtable podle jména, vrací symbol
 */
symbol_t *symtable_find(const symtable_t *table, const char *name) {
    return table->slots[find_slot(table->slots, table->capacity, name)];
}

/*
 *Zvětší tabulku pokud jde přes 70%, vrací null pokud již existuje
 */
symbol_t *symtable_insert(symtable_t *table, const char *name, symbol_kind_t kind) {
    if ((table->size + 1) * 10 > table->capacity * 7)
        grow(table);

    size_t i = find_slot(table->slots, table->capacity, name);
    if (table->slots[i] != NULL)
        return NULL;

    symbol_t *symbol = xcalloc(1, sizeof(symbol_t));
    symbol->name = xcalloc(strlen(name) + 1, 1);
    strcpy(symbol->name, name);
    symbol->kind = kind;

    table->slots[i] = symbol;
    table->size++;
    return symbol;
}

/*
 *Přidání parametru
 */
void symbol_add_param(symbol_t *func, data_type_t type) {
    data_type_t *types = realloc(func->param_types, (func->param_count + 1) * sizeof(data_type_t));
    if (types == NULL) {
        fprintf(stderr, "Chyba: nedostatek paměti\n");
        exit(99);
    }
    types[func->param_count] = type;
    func->param_types = types;
    func->param_count++;
}

void scopes_init(scopes_t *scopes) {
    scopes->tables = NULL;
    scopes->count = 0;
    scopes->capacity = 0;
}

void scopes_free(scopes_t *scopes) {
    while (scopes->count > 0)
        scopes_pop(scopes);
    free(scopes->tables);
    scopes_init(scopes);
}

/*
*Přidá novou prázdnou tabulku
*/
void scopes_push(scopes_t *scopes) {
    if (scopes->count == scopes->capacity) {
        int capacity = scopes->capacity == 0 ? 8 : scopes->capacity * 2;
        symtable_t **tables = realloc(scopes->tables, capacity * sizeof(symtable_t *));
        if (tables == NULL) {
            fprintf(stderr, "Chyba: nedostatek paměti\n");
            exit(99);
        }
        scopes->tables = tables;
        scopes->capacity = capacity;
    }
    scopes->tables[scopes->count++] = symtable_create();
}

void scopes_pop(scopes_t *scopes) {
    if (scopes->count > 0)
        symtable_free(scopes->tables[--scopes->count]);
}

/*
 *Hledá jméno od nejhlubšího bloku
 */
symbol_t *scopes_find(const scopes_t *scopes, const char *name) {
    for (int i = scopes->count - 1; i >= 0; i--) {
        symbol_t *symbol = symtable_find(scopes->tables[i], name);
        if (symbol != NULL)
            return symbol;
    }
    return NULL;
}

/*
 *Vloží symbol do nejhlubšího bloku
 */
symbol_t *scopes_insert(scopes_t *scopes, const char *name, symbol_kind_t kind) {
    return symtable_insert(scopes->tables[scopes->count - 1], name, kind);
}
