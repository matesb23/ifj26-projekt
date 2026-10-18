#include "dyn_string.h"
#include <stdlib.h>
#include <stdio.h>

//inicializace dynamického řetězce
dynamic_string_t *dyn_str_init(){
    dynamic_string_t *dynam_string = malloc(sizeof(dynamic_string_t));
    if (dynam_string == NULL){
        return NULL;
    }

    dynam_string->text = malloc(8);
    if (dynam_string->text == NULL) {
        free(dynam_string);
        return NULL;
    }

    dynam_string->capacity = 8;
    dynam_string->length = 0;
    dynam_string->text[0] = '\0';

    return dynam_string;    
}

// přidání znaku (vrací true pokud se povedlo, false při chybě paměti)
bool dyn_str_add(dynamic_string_t *dynam_string, char scanned_char) {
    if (dynam_string->length >= dynam_string->capacity - 1) {
        size_t new_capacity = dynam_string->capacity * 2;
        
        char *new_text = realloc(dynam_string->text, new_capacity);
        if (new_text == NULL) {
            fprintf(stderr, "Chyba v alokování paměti při zvětšování řetězce\n");
            return false; 
        }   
        dynam_string->text = new_text;
        dynam_string->capacity = new_capacity;
    }

    dynam_string->text[dynam_string->length] = scanned_char;
    dynam_string->length++;
    dynam_string->text[dynam_string->length] = '\0';
    
    return true;
}

//vyčištění dynamického řetězce
void dyn_str_clear(dynamic_string_t *dynam_string){
    dynam_string->length = 0;
    dynam_string->text[0] = '\0';
}

//uvolnění paměti
void dyn_str_free(dynamic_string_t *dynam_string){
    free(dynam_string->text);
    free(dynam_string);
}