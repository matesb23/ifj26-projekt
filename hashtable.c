#include "hashtable.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//inicializace tabulky
htab_t *htab_init(size_t capacity){
    htab_t *table = malloc(sizeof(htab_t));
    if (table == NULL){
        fprintf(stderr, "Chyba v alokování paměti\n");
        return NULL;
    }

    //inicializace
    table->capacity = capacity;
    table->size = 0;

    table->arr = calloc(capacity, sizeof(htab_item_t *));
    if (table->arr == NULL){
        fprintf(stderr, "Chyba v alokování paměti\n");
        free(table);
        return NULL;
    }

    return table;
}

//uvolnění tabulky
void htab_clear(htab_t *table){
    if (table == NULL){
        return;
    }

    for (size_t idx = 0; idx < table->capacity; idx++)
    {
        //vymazání celého lineárního seznamu
        htab_item_t *current = table->arr[idx];
        while (current != NULL)
        {
            htab_item_t *next = current->next;

            free(current->key);
            free(current);

            current = next;
        }
        
        table->arr[idx] = NULL;
    }
    table->size = 0;
}

//smazání tabulky
void htab_free(htab_t *table){
    htab_clear(table);
    free(table->arr);
    free(table);
}

//hashovací funkce
static size_t hash_fnc(const char* key){
    size_t result = 5381;

    while(*key != '\0'){
        result = result * 33 + *key;
        key++;
    }

    return result;
}

//hledání v tabulce(jen čtení)
htab_item_t *htab_find(htab_t *table, const char* key){
    size_t hash_key = hash_fnc(key)%table->capacity;

    htab_item_t *current = table->arr[hash_key];
    while (current != NULL){
        if(strcmp(key, current->key) == 0){
            return current;
        }

        current = current->next;
    }

    return NULL;
}

//hledání nebo přidání
htab_item_t *htab_lookup_add(htab_t *table, const char* key){
    size_t hash_key = hash_fnc(key)%table->capacity;

    htab_item_t *current = table->arr[hash_key];
    while (current != NULL){
        if(strcmp(key, current->key) == 0){
            return current;
        }

        current = current->next;
    }
    //dalo by se nahradit voláním htab_find => hash_key by se ale počítal nadvakrát

    htab_item_t *new_item = malloc(sizeof(htab_item_t));
    if(new_item == NULL){
        fprintf(stderr, "Chyba v alokování paměti\n");
        return NULL;
    }

    new_item->key = malloc(strlen(key) + 1);
    if(new_item->key == NULL){
        fprintf(stderr, "Chyba v alokování paměti\n");
        free(new_item);
        return NULL;
    }
    strcpy(new_item->key, key);
    new_item->data_type = TYPE_UNIT;
    new_item->is_function = false;
    new_item->is_mutable = false;


    new_item->next = table->arr[hash_key];
    table->arr[hash_key] = new_item;

    table->size++;

    return new_item;
}
