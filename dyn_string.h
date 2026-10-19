#ifndef DYN_STR_H
#define DYN_STR_H

#include <stdbool.h>
#include <stdio.h>

//dynamický řetezec
typedef struct dynamic_string{
    char *text;
    size_t length;
    size_t capacity;
}dynamic_string_t;

//inicializace dynamického řetězce
dynamic_string_t *dyn_str_init();

// přidání znaku (vrací true pokud se povedlo, false při chybě paměti)
bool dyn_str_add(dynamic_string_t *dynam_string, char scanned_char);

//vyčištění dynamického řetězce
void dyn_str_clear(dynamic_string_t *dynam_string);

//uvolnění paměti
void dyn_str_free(dynamic_string_t *dynam_string);

#endif