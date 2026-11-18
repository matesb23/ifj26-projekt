#ifndef AST_H
#define AST_H

#include <stdbool.h>
#include <stddef.h>

#include "scanner.h"
#include "symtable.h"

/*
 *Typy jednotlivých nodes v AST
 */
typedef enum {
    N_FUNC,      //fce
    N_PARAM,     //param fce
    N_SEQ,       //sequence block
    N_VAL_DEF,   //value definition
    N_VAR_DEF,   //variable definition
    N_ASSIGN,    //assign
    N_BRANCH,    // if/else
    N_WHILE,     // while
    N_RETURN,    // return
    N_CALL,      // call fce
    N_COMPARE,   // < > >= etc..
    N_BINOP,     //binary operator + - etc..
    N_UNOP,      //unary op + -
    N_VARIABLE,  //var
    N_CONSTANT,  //Int,Double,String,UInt
} node_type_t;

typedef struct node {
    node_type_t type;
    token_t token;
    data_type_t data_type;
    bool is_main;
    struct node *left;
    struct node *right;
    struct node *third;
    struct node *next;
} node_t;

node_t *ast_create_func(const char *name, data_type_t return_type, bool is_main);

node_t *ast_create_param(const char *name, data_type_t type);

void ast_append_param(node_t *func, node_t *param);

node_t *ast_create_seq(void);

void ast_append_stmt(node_t *seq, node_t *statement);

node_t *ast_create_val_def(const char *name, data_type_t type, node_t *value);

node_t *ast_create_var_def(const char *name, data_type_t type, node_t *value);

node_t *ast_create_assign(const char *name, node_t *value);

node_t *ast_create_branch(node_t *condition, node_t *if_body, node_t *else_body);

node_t *ast_create_while(node_t *condition, node_t *body);

node_t *ast_create_return(node_t *value);

node_t *ast_create_call(const char *name);

void ast_append_arg(node_t *call, node_t *arg);

node_t *ast_create_binary(token_type_t op, node_t *lhs, node_t *rhs);

node_t *ast_create_unary(token_type_t op, node_t *operand);

node_t *ast_create_var(const char *name);

node_t *ast_create_int(int value);

node_t *ast_create_double(double value);

node_t *ast_create_string(const char *value);

node_t *ast_create_unit(void);

node_t *ast_create_literal(token_t literal);


void ast_destroy(node_t *node);

void ast_format_token(const node_t *node, char *buffer, size_t size);

#endif