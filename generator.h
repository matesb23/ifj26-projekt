/*
 * Projekt: Překladač jazyka IFJ26
 * Soubor:  generator.h
 * Autoři:  xbalcam00, Matěj Balcar
 */
#ifndef GENERATOR_H
#define GENERATOR_H

#include "ast.h"

// vygeneruje cely program na stdout, funcs = prvni funkce, dalsi jsou pres ->next
void codegen_program(node_t *funcs);

#endif
