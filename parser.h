#ifndef PARSER_H
#define PARSER_H

#include <stdbool.h>
#include "scanner.h"
#include "ast.h"

extern token_t tok;

void cleanup(void);
_Noreturn void syntax_error(void);
void next_token(void);
token_t peek_token(void);
node_t *parse(void);

#endif // PARSER_H