#ifndef SYMTABLE_H
#define SYMTABLE_H

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    TYPE_NONE,
    TYPE_INT,
    TYPE_DOUBLE,
    TYPE_STR,
    TYPE_UNIT,
    TYPE_BOOL,
} data_type_t;

typedef enum {
    SYM_VAR,
    SYM_FUNC,
} symbol_kind_t;

typedef struct {
    char *name;
    symbol_kind_t kind;
    data_type_t type;
    bool is_mutable;
    const char *unique_name;
    int param_count;
    data_type_t *param_types;
} symbol_t;

typedef struct {
    symbol_t **slots;
    size_t capacity;
    size_t size;
} symtable_t;


symtable_t *symtable_create(void);

void symtable_free(symtable_t *table);

symbol_t *symtable_find(const symtable_t *table, const char *name);

symbol_t *symtable_insert(symtable_t *table, const char *name, symbol_kind_t kind);

void symbol_add_param(symbol_t *func, data_type_t type);

typedef struct {
    symtable_t **tables;
    int count;
    int capacity;
} scopes_t;

void scopes_init(scopes_t *scopes);
void scopes_free(scopes_t *scopes);
void scopes_push(scopes_t *scopes);
void scopes_pop(scopes_t *scopes);

symbol_t *scopes_find(const scopes_t *scopes, const char *name);

symbol_t *scopes_insert(scopes_t *scopes, const char *name, symbol_kind_t kind);

#endif
