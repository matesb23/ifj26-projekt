#include "ast.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Alokuje vynulovanou paměť
 */
static void *alloc_zeroed(size_t size) {
    void *ptr = calloc(1, size);
    if (ptr == NULL) {
        fprintf(stderr, "Interní chyba: nedostatek paměti při alokaci AST.\n");
        exit(99);
    }
    return ptr;
}

/*
 *Vytvoří kopii stringu
 */
static char *clone_string(const char *str) {
    char *copy = alloc_zeroed(strlen(str) + 1);
    strcpy(copy, str);
    return copy;
}

/*
 *Alokuje prázdný uzel daného typu type
 */
static node_t *alloc_node(node_type_t type) {
    node_t *node = alloc_zeroed(sizeof(node_t));
    node->type = type;
    return node;
}

/*
 *Alokuje uzel s identifikátorem a zkopíruje do něj název
 */
static node_t *alloc_named_node(node_type_t type, const char *name) {
    node_t *node = alloc_node(type);
    node->token.type = TOKEN_IDENTIFIER;
    node->token.value.v_string = clone_string(name);
    return node;
}

/*
 *Přidá nový uzel na konec
 */
static void list_push_back(node_t **head, node_t *item) {
    while (*head != NULL) {
        head = &(*head)->next;
    }
    *head = item;
}

/*
 *Zjistí, zda uzel obsahuje řetězec, který se při mazání má uvolnit
 */
static bool has_owned_string(const node_t *node) {
    return node->token.type == TOKEN_IDENTIFIER || node->token.type == TOKEN_LITERAL_STRING;
}

/*
 *Vytvoří uzel pro fce
 */
node_t *ast_create_func(const char *name, data_type_t return_type, bool is_main) {
    node_t *func = alloc_named_node(N_FUNC, name);
    func->data_type = return_type;
    func->is_main = is_main;
    return func;
}

/*
 * Vytvoří uzel parametru pro fce
 */
node_t *ast_create_param(const char *name, data_type_t type) {
    node_t *param = alloc_named_node(N_PARAM, name);
    param->data_type = type;
    return param;
}

/*
 *Přidá parametr na konec seznamu
 */
void ast_append_param(node_t *func, node_t *param) {
    list_push_back(&func->left, param);
}

/*
 *Vytvoří prázdný blok
 */
node_t *ast_create_seq(void) {
    return alloc_node(N_SEQ);
}

/*
 *Přidá příkaz na konec
 */
void ast_append_stmt(node_t *seq, node_t *statement) {
    list_push_back(&seq->left, statement);
}

/*
 *Vytvoří uzel val
 */
node_t *ast_create_val_def(const char *name, data_type_t type, node_t *value) {
    node_t *def = alloc_node(N_VAL_DEF);
    def->data_type = type;
    def->left = ast_create_var(name);
    def->right = value;
    return def;
}

/*
 *Vytvoří uzel var
 */
node_t *ast_create_var_def(const char *name, data_type_t type, node_t *value) {
    node_t *def = ast_create_val_def(name, type, value);
    def->type = N_VAR_DEF;
    return def;
}

/*
 *Vytvoří uzel pro přiřazení hodnoty
 */
node_t *ast_create_assign(const char *name, node_t *value) {
    node_t *assign = alloc_node(N_ASSIGN);
    assign->left = ast_create_var(name);
    assign->right = value;
    return assign;
}

/*
 *Vytvoří uzel pro  if-else
 */
node_t *ast_create_branch(node_t *condition, node_t *if_body, node_t *else_body) {
    node_t *branch = alloc_node(N_BRANCH);
    branch->left = condition;
    branch->right = if_body;
    branch->third = else_body;
    return branch;
}

/*
 *Vytvoří uzel pro while
 */
node_t *ast_create_while(node_t *condition, node_t *body) {
    node_t *loop = alloc_node(N_WHILE);
    loop->left = condition;
    loop->right = body;
    return loop;
}

/*
 *Vytvoří uzel pro return
 */
node_t *ast_create_return(node_t *value) {
    node_t *ret = alloc_node(N_RETURN);
    ret->left = value;
    return ret;
}

/*
 *Vytvoří uzel pro volání fce
 */
node_t *ast_create_call(const char *name) {
    return alloc_named_node(N_CALL, name);
}

/*
 *Přidá argument na konec seznamu argumentů dané fce
 */
void ast_append_arg(node_t *call, node_t *arg) {
    list_push_back(&call->left, arg);
}

/*
 *Vytvoří uzel binární nebo relační operace podle typu operátoru
 */
node_t *ast_create_binary(token_type_t op, node_t *lhs, node_t *rhs) {
    bool is_comparison = op == TOKEN_LESSER || op == TOKEN_LESS_EQ || op == TOKEN_BIGGER
                      || op == TOKEN_BIG_EQ || op == TOKEN_EQ || op == TOKEN_NOT_EQ;
    node_t *node = alloc_node(is_comparison ? N_COMPARE : N_BINOP);
    node->token.type = op;
    node->left = lhs;
    node->right = rhs;
    return node;
}

/*
 *Vytvoří uzel pro unární operace
 */
node_t *ast_create_unary(token_type_t op, node_t *operand) {
    node_t *node = alloc_node(N_UNOP);
    node->token.type = op;
    node->left = operand;
    return node;
}

/*
 *Vytvoří uzel ptr na proměnnou
 */
node_t *ast_create_var(const char *name) {
    return alloc_named_node(N_VARIABLE, name);
}

/*
 *Vytvoří uzel celočíselného literálu
 */
node_t *ast_create_int(int value) {
    node_t *node = alloc_node(N_CONSTANT);
    node->token.type = TOKEN_LITERAL_INT;
    node->token.value.v_int = value;
    return node;
}

/*
 *Vytvoří uzel desetinného literálu
 */
node_t *ast_create_double(double value) {
    node_t *node = alloc_node(N_CONSTANT);
    node->token.type = TOKEN_LITERAL_DOUBLE;
    node->token.value.v_double = value;
    return node;
}

/*
 *Vytvoří uzel řetězcového literálu
 */
node_t *ast_create_string(const char *value) {
    node_t *node = alloc_node(N_CONSTANT);
    node->token.type = TOKEN_LITERAL_STRING;
    node->token.value.v_string = clone_string(value);
    return node;
}

/*
 *Vytvoří uzel prázdné hodnoty Unit
 */
node_t *ast_create_unit(void) {
    node_t *node = alloc_node(N_CONSTANT);
    node->token.type = TOKEN_UNIT;
    return node;
}

/*
 *Vytvoří uzel konstanty na základě předaného tokenu literálu
 */
node_t *ast_create_literal(token_t literal) {
    switch (literal.type) {
        case TOKEN_LITERAL_INT:    return ast_create_int(literal.value.v_int);
        case TOKEN_LITERAL_DOUBLE: return ast_create_double(literal.value.v_double);
        case TOKEN_LITERAL_STRING: return ast_create_string(literal.value.v_string);
        default:                   return ast_create_unit();
    }
}

/*
 *Uvolní celý strom
 */
void ast_destroy(node_t *node) {
    while (node != NULL) {
        node_t *next_sibling = node->next;
        ast_destroy(node->left);
        ast_destroy(node->right);
        ast_destroy(node->third);

        if (has_owned_string(node)) {
            free(node->token.value.v_string);
        }
        free(node);
        node = next_sibling;
    }
}

/*
 *Vrátí textovou reprezentaci op dle tokenu
 */
static const char *operator_to_str(token_type_t type) {
    switch (type) {
        case TOKEN_PLUS:           return "+";
        case TOKEN_MINUS:          return "-";
        case TOKEN_MULTIPLICATION: return "*";
        case TOKEN_DIVISION:       return "/";
        case TOKEN_LESSER:         return "<";
        case TOKEN_LESS_EQ:        return "<=";
        case TOKEN_BIGGER:         return ">";
        case TOKEN_BIG_EQ:         return ">=";
        case TOKEN_EQ:             return "==";
        case TOKEN_NOT_EQ:         return "!=";
        default:                   return "?";
    }
}

/*
 *Zapíše textovou podobu tokenu
 */
void ast_format_token(const node_t *node, char *buffer, size_t size) {
    switch (node->type) {
        case N_FUNC:
        case N_PARAM:
        case N_CALL:
        case N_VARIABLE:
            snprintf(buffer, size, "%s", node->token.value.v_string);
            break;
        case N_COMPARE:
        case N_BINOP:
        case N_UNOP:
            snprintf(buffer, size, "%s", operator_to_str(node->token.type));
            break;
        case N_CONSTANT:
            if (node->token.type == TOKEN_LITERAL_INT)
                snprintf(buffer, size, "%d", node->token.value.v_int);
            else if (node->token.type == TOKEN_LITERAL_DOUBLE)
                snprintf(buffer, size, "%g", node->token.value.v_double);
            else if (node->token.type == TOKEN_LITERAL_STRING)
                snprintf(buffer, size, "\"%s\"", node->token.value.v_string);
            else
                snprintf(buffer, size, "()");
            break;
        default:
            snprintf(buffer, size, "%s", "");
            break;
    }
}