#include "hashtable.h"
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