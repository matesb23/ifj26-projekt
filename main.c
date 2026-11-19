/**
 * Projekt: IFJ26
 * 
 * Autoři: společné
 */

#include "ast.h"
#include "generator.h"
#include "parser.h"
#include "semantic.h"

int main(void) {
    node_t *program = parse();

    int code = semantic_analyze(program);
    if (code != 0) {
        ast_destroy(program);
        return code;
    }

    codegen_program(program);
    ast_destroy(program);
    return 0;
}