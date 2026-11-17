/*
 * Projekt: Překladač jazyka IFJ26
 * Soubor:  generator.h
 * Popis:   Generátor cílového kódu IFJcode26 - průchod AST (DFS) a výpis
 *          instrukcí na stdout.
 * Autoři:  <doplňte login a jména>
 */
#ifndef GENERATOR_H
#define GENERATOR_H

#include "ast.h"

/* Vygeneruje celý program na stdout. Očekává strom po sémantické kontrole. */
void codegen_program(ast_program_t *program);

#endif /* GENERATOR_H */
