#ifndef PARSER_H
#define PARSER_H

#include <stdbool.h>
#include "scanner.h"
#include "hashtable.h"

// Syntakticka Analyza
bool parse(void);

// Ukoncenie programu pri syntax errore
_Noreturn void syntax_error(void);

#endif