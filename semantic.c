#include "semantic.h"

#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "symtable.h"

typedef enum {
    NOT_CHECKED,
    IN_PROGRESS,
    CHECKED,
} func_state_t;

typedef struct {
    symbol_t *sym;
    node_t *node;
    bool explicit_type;
    func_state_t state;
} func_info_t;

typedef struct {
    func_info_t *func;
    scopes_t scopes;
    symtable_t *used_names;
} context_t;

typedef struct {
    data_type_t type;
    bool all_return;
    bool all_unit;
    bool ends_with_if;
} block_result_t;

static symtable_t *functions;
static func_info_t *funcs;
static int func_count;
static int func_capacity;

static context_t **active;
static int active_count;
static int active_capacity;

static jmp_buf on_error;
static int error_code;

static const struct {
    const char *name;
    data_type_t ret;
    int param_count;
    data_type_t params[3];
} builtins[] = {
    {"print", TYPE_UNIT, 1, {TYPE_NONE}},
    {"readLine", TYPE_STR, 0, {TYPE_NONE}},
    {"readInt", TYPE_INT, 0, {TYPE_NONE}},
    {"readDouble", TYPE_DOUBLE, 0, {TYPE_NONE}},
    {"toStr", TYPE_STR, 1, {TYPE_NONE}},
    {"toInt", TYPE_INT, 1, {TYPE_DOUBLE}},
    {"strLength", TYPE_INT, 1, {TYPE_STR}},
    {"subStr", TYPE_STR, 3, {TYPE_STR, TYPE_INT, TYPE_INT}},
    {"ord", TYPE_INT, 2, {TYPE_STR, TYPE_INT}},
    {"chr", TYPE_STR, 1, {TYPE_INT}},
};

static void analyze_function(func_info_t *func);

/*
 *Vypíše sémantickou chybu
 */
_Noreturn static void sem_error(int code, const char *format, ...) {
    va_list args;
    va_start(args, format);
    fprintf(stderr, "Semanticka chyba (%d): ", code);
    vfprintf(stderr, format, args);
    fprintf(stderr, "\n");
    va_end(args);

    error_code = code;
    longjmp(on_error, 1);
}

static void *xrealloc(void *ptr, size_t size) {
    void *p = realloc(ptr, size);
    if (p == NULL) {
        fprintf(stderr, "Interní chyba: nedostatek paměti.\n");
        exit(99);
    }
    return p;
}

/*
 *Vrátí jméno uložené v node tk val
 */
static const char *name_of(const node_t *node) {
    return node->token.value.v_string;
}

static const char *type_name(data_type_t type) {
    switch (type) {
        case TYPE_INT: return "Int";
        case TYPE_DOUBLE: return "Double";
        case TYPE_STR: return "String";
        case TYPE_UNIT: return "Unit";
        case TYPE_BOOL: return "Boolean";
        default: return "?";
    }
}

static bool is_number(data_type_t type) {
    return type == TYPE_INT || type == TYPE_DOUBLE;
}

/*
 *Zjistí jestli jde hodnota typu actual použít jako expected
 */
static bool compatible(data_type_t actual, data_type_t expected) {
    if (actual == TYPE_BOOL)
        return false;
    return actual == expected || (actual == TYPE_INT && expected == TYPE_DOUBLE);
}

/*
 *Najde fci podle jména
 */
static func_info_t *find_function(const char *name) {
    symbol_t *sym = symtable_find(functions, name);
    if (sym == NULL)
        return NULL;
    for (int i = 0; i < func_count; i++) {
        if (funcs[i].sym == sym)
            return &funcs[i];
    }
    return NULL;
}

/*
 *Přidá fci do pole fcí
 */
static void add_function(symbol_t *sym, node_t *node, bool explicit_type) {
    if (func_count == func_capacity) {
        func_capacity = func_capacity == 0 ? 16 : func_capacity * 2;
        funcs = xrealloc(funcs, func_capacity * sizeof(func_info_t));
    }
    funcs[func_count].sym = sym;
    funcs[func_count].node = node;
    funcs[func_count].explicit_type = explicit_type;
    funcs[func_count].state = node == NULL ? CHECKED : NOT_CHECKED;
    func_count++;
}

/*
 *Zapamatuje si kontext, aby šel uvolnit i po chybě -> longjmp
 */
static void push_active(context_t *ctx) {
    if (active_count == active_capacity) {
        active_capacity = active_capacity == 0 ? 8 : active_capacity * 2;
        active = xrealloc(active, active_capacity * sizeof(context_t *));
    }
    active[active_count++] = ctx;
}

static void free_context(context_t *ctx) {
    scopes_free(&ctx->scopes);
    symtable_free(ctx->used_names);
    free(ctx);
}

static void rename_node(node_t *node, const char *new_name) {
    if (strcmp(name_of(node), new_name) == 0)
        return;
    char *copy = malloc(strlen(new_name) + 1);
    if (copy == NULL) {
        fprintf(stderr, "Interní chyba: nedostatek paměti.\n");
        exit(99);
    }
    strcpy(copy, new_name);
    free(node->token.value.v_string);
    node->token.value.v_string = copy;
}

static void assign_unique_name(context_t *ctx, symbol_t *sym, node_t *node) {
    symbol_t *seen = symtable_find(ctx->used_names, name_of(node));
    if (seen == NULL) {
        symtable_insert(ctx->used_names, name_of(node), SYM_VAR);
    } else {
        seen->param_count++;
        char buffer[512];
        snprintf(buffer, sizeof(buffer), "%s$%d", name_of(node), seen->param_count);
        rename_node(node, buffer);
    }
    sym->unique_name = name_of(node);
}

static data_type_t check_expr(context_t *ctx, node_t *node);

/*
 *Kontrola volání fce: existence, počet a argumenty
 */
static data_type_t check_call(context_t *ctx, node_t *call) {
    const char *name = name_of(call);
    func_info_t *func = find_function(name);
    if (func == NULL)
        sem_error(3, "volani nedefinovane funkce '%s'", name);

    int arg_count = 0;
    for (node_t *arg = call->left; arg != NULL; arg = arg->next) {
        check_expr(ctx, arg);
        arg_count++;
    }
    if (arg_count != func->sym->param_count)
        sem_error(5, "funkce '%s' ceka %d argumentu, dostala %d", name, func->sym->param_count, arg_count);

    int i = 0;
    for (node_t *arg = call->left; arg != NULL; arg = arg->next, i++) {
        data_type_t expected = func->sym->param_types[i];
        bool ok = expected == TYPE_NONE
                      ? arg->data_type != TYPE_BOOL
                      : compatible(arg->data_type, expected);
        if (!ok)
            sem_error(5, "%d. argument funkce '%s': ceka se %s, je %s", i + 1, name,
                      expected == TYPE_NONE ? "hodnota" : type_name(expected), type_name(arg->data_type));
    }

    if (!func->explicit_type)
        analyze_function(func);
    return func->sym->type;
}

/*
 *Kontrola výrazu, vrací jeho typ a zapíše ho do uzlu
 */
static data_type_t check_expr(context_t *ctx, node_t *node) {
    data_type_t type = TYPE_NONE;

    switch (node->type) {
        case N_CONSTANT:
            switch (node->token.type) {
                case TOKEN_LITERAL_INT: type = TYPE_INT;
                    break;
                case TOKEN_LITERAL_DOUBLE: type = TYPE_DOUBLE;
                    break;
                case TOKEN_LITERAL_STRING: type = TYPE_STR;
                    break;
                default: type = TYPE_UNIT;
                    break;
            }
            break;

        case N_VARIABLE: {
            symbol_t *sym = scopes_find(&ctx->scopes, name_of(node));
            if (sym == NULL)
                sem_error(3, "nedefinovana promenna '%s'", name_of(node));
            type = sym->type;
            rename_node(node, sym->unique_name);
            break;
        }

        case N_UNOP:
            type = check_expr(ctx, node->left);
            if (!is_number(type))
                sem_error(6, "unarni operator na hodnote typu %s", type_name(type));
            break;

        case N_BINOP: {
            data_type_t left = check_expr(ctx, node->left);
            data_type_t right = check_expr(ctx, node->right);
            if (node->token.type == TOKEN_PLUS && left == TYPE_STR && right == TYPE_STR)
                type = TYPE_STR;
            else if (is_number(left) && is_number(right))
                type = left == TYPE_INT && right == TYPE_INT ? TYPE_INT : TYPE_DOUBLE;
            else
                sem_error(6, "aritmeticky operator na typech %s a %s", type_name(left), type_name(right));
            break;
        }

        case N_COMPARE: {
            data_type_t left = check_expr(ctx, node->left);
            data_type_t right = check_expr(ctx, node->right);
            bool equality = node->token.type == TOKEN_EQ || node->token.type == TOKEN_NOT_EQ;
            bool ok = (is_number(left) && is_number(right))
                      || (left == TYPE_STR && right == TYPE_STR)
                      || (equality && left == right && left != TYPE_BOOL);
            if (!ok)
                sem_error(6, "porovnani typu %s a %s", type_name(left), type_name(right));
            type = TYPE_BOOL;
            break;
        }

        case N_CALL:
            type = check_call(ctx, node);
            break;

        default:
            sem_error(99, "neocekavany uzel ve vyrazu");
    }

    node->data_type = type;
    return type;
}

static void check_condition(context_t *ctx, node_t *condition, const char *where) {
    data_type_t type = check_expr(ctx, condition);
    if (type != TYPE_BOOL)
        sem_error(6, "podminka %s musi byt relacni vyraz, je typu %s", where, type_name(type));
}

static block_result_t check_block(context_t *ctx, node_t *seq);

/*
 *Výsledek bloku typu Unit
 */
static block_result_t unit_result(void) {
    return (block_result_t){TYPE_UNIT, false, true, false};
}

/*
 *Kontrola definice val / var
 */
static void check_definition(context_t *ctx, node_t *def) {
    const char *name = name_of(def->left);
    data_type_t init = check_expr(ctx, def->right);
    data_type_t type = def->data_type;

    if (type != TYPE_NONE) {
        if (!compatible(init, type))
            sem_error(6, "promenna '%s' typu %s nejde inicializovat hodnotou typu %s",
                      name, type_name(type), type_name(init));
    } else {
        if (init == TYPE_BOOL)
            sem_error(6, "typ promenne '%s' nejde odvodit (Boolean)", name);
        type = init;
    }

    symbol_t *sym = scopes_insert(&ctx->scopes, name, SYM_VAR);
    if (sym == NULL)
        sem_error(4, "promenna '%s' uz je v tomto bloku definovana", name);
    sym->type = type;
    sym->is_mutable = def->type == N_VAR_DEF;
    assign_unique_name(ctx, sym, def->left);

    def->data_type = type;
    def->left->data_type = type;
}

/*
 *Kontrola přiřazení, proměnná musí existovat
 */
static void check_assign(context_t *ctx, node_t *assign) {
    const char *name = name_of(assign->left);
    symbol_t *sym = scopes_find(&ctx->scopes, name);
    if (sym == NULL)
        sem_error(3, "prirazeni do nedefinovane promenne '%s'", name);
    if (!sym->is_mutable)
        sem_error(7, "'%s' je val nebo parametr, nejde do nej zapisovat", name);

    data_type_t value = check_expr(ctx, assign->right);
    if (!compatible(value, sym->type))
        sem_error(6, "do promenne '%s' typu %s nejde priradit %s", name, type_name(sym->type), type_name(value));
    assign->left->data_type = sym->type;
    rename_node(assign->left, sym->unique_name);
}

/*
 *Kontrola return
 */
static void check_return(context_t *ctx, node_t *ret) {
    func_info_t *func = ctx->func;
    if (!func->explicit_type)
        sem_error(6, "funkce '%s' obsahuje return, musi mit uvedeny navratovy typ", func->sym->name);

    data_type_t expected = func->sym->type;
    if (ret->left == NULL) {
        if (expected != TYPE_UNIT)
            sem_error(6, "samostatny return je povolen jen ve funkci typu Unit ('%s')", func->sym->name);
        return;
    }

    data_type_t value = check_expr(ctx, ret->left);
    if (expected != TYPE_UNIT && !compatible(value, expected))
        sem_error(6, "funkce '%s' vraci %s, return ma typ %s", func->sym->name, type_name(expected), type_name(value));
}

/*
 *Kontrola jednoho příkazu
 */
static block_result_t check_statement(context_t *ctx, node_t *stmt) {
    switch (stmt->type) {
        case N_VAL_DEF:
        case N_VAR_DEF:
            check_definition(ctx, stmt);
            return unit_result();

        case N_ASSIGN:
            check_assign(ctx, stmt);
            return unit_result();

        case N_WHILE:
            check_condition(ctx, stmt->left, "while");
            check_block(ctx, stmt->right);
            return unit_result();

        case N_BRANCH: {
            check_condition(ctx, stmt->left, "if");
            block_result_t if_body = check_block(ctx, stmt->right);
            block_result_t else_body = check_block(ctx, stmt->third);
            block_result_t result;
            result.ends_with_if = true;
            result.all_return = if_body.all_return && else_body.all_return;
            result.all_unit = if_body.all_unit && else_body.all_unit;
            result.type = result.all_unit ? TYPE_UNIT : TYPE_NONE;
            return result;
        }

        case N_RETURN:
            check_return(ctx, stmt);
            return (block_result_t){TYPE_NONE, true, false, false};

        case N_CALL:
        case N_COMPARE:
        case N_BINOP:
        case N_UNOP:
        case N_VARIABLE:
        case N_CONSTANT: {
            data_type_t type = check_expr(ctx, stmt);
            return (block_result_t){type, false, type == TYPE_UNIT, false};
        }

        default:
            sem_error(99, "neocekavany uzel v bloku");
    }
}

/*
 *Kontrola bloku v rozsahu
 */
static block_result_t check_block(context_t *ctx, node_t *seq) {
    block_result_t result = unit_result();
    scopes_push(&ctx->scopes);
    for (node_t *stmt = seq != NULL ? seq->left : NULL; stmt != NULL; stmt = stmt->next)
        result = check_statement(ctx, stmt);
    scopes_pop(&ctx->scopes);
    return result;
}

/*
 *Kontrola těla fce
 */
static void analyze_function(func_info_t *func) {
    if (func->state == CHECKED)
        return;
    if (func->state == IN_PROGRESS)
        sem_error(6, "rekurzivni funkce '%s' musi mit uvedeny navratovy typ", func->sym->name);
    func->state = IN_PROGRESS;

    context_t *ctx = calloc(1, sizeof(context_t));
    if (ctx == NULL) {
        fprintf(stderr, "Interní chyba: nedostatek paměti.\n");
        exit(99);
    }
    ctx->func = func;
    scopes_init(&ctx->scopes);
    ctx->used_names = symtable_create();
    push_active(ctx);

    scopes_push(&ctx->scopes);
    for (node_t *param = func->node->left; param != NULL; param = param->next) {
        symbol_t *sym = scopes_insert(&ctx->scopes, name_of(param), SYM_VAR);
        if (sym == NULL)
            sem_error(4, "funkce '%s' ma dva parametry '%s'", func->sym->name, name_of(param));
        sym->type = param->data_type;
        sym->is_mutable = false;
        assign_unique_name(ctx, sym, param);
    }

    block_result_t body = check_block(ctx, func->node->right);
    data_type_t ret = func->sym->type;

    if (func->explicit_type) {
        if (ret != TYPE_UNIT) {
            if (body.ends_with_if) {
                if (!body.all_return)
                    sem_error(6, "funkce '%s' konci if, vsechny vetve musi koncit returnem", func->sym->name);
            } else if (!body.all_return && !compatible(body.type, ret)) {
                sem_error(6, "funkce '%s' vraci %s, telo konci hodnotou typu %s",
                          func->sym->name, type_name(ret), type_name(body.type));
            }
        }
    } else {
        if (body.ends_with_if) {
            if (!body.all_unit)
                sem_error(6, "funkce '%s' bez navratoveho typu konci if, jehoz vetve nejsou Unit", func->sym->name);
            ret = TYPE_UNIT;
        } else {
            if (body.type == TYPE_BOOL)
                sem_error(6, "navratovy typ funkce '%s' nejde odvodit (Boolean)", func->sym->name);
            ret = body.type;
        }
        func->sym->type = ret;
        func->node->data_type = ret;
    }

    if (func->node->is_main && ret != TYPE_UNIT)
        sem_error(6, "funkce s @main musi vracet Unit");

    active_count--;
    free_context(ctx);
    func->state = CHECKED;
}

/*
 *Vloží fce do tabulky, kontrola main
 */
static void declare_functions(node_t *program) {
    for (size_t i = 0; i < sizeof(builtins) / sizeof(builtins[0]); i++) {
        symbol_t *sym = symtable_insert(functions, builtins[i].name, SYM_FUNC);
        sym->type = builtins[i].ret;
        for (int p = 0; p < builtins[i].param_count; p++)
            symbol_add_param(sym, builtins[i].params[p]);
        add_function(sym, NULL, true);
    }

    int main_count = 0;
    for (node_t *func = program; func != NULL; func = func->next) {
        if (func->type != N_FUNC)
            sem_error(99, "na nejvyssi urovni muze byt jen definice funkce");

        symbol_t *sym = symtable_insert(functions, name_of(func), SYM_FUNC);
        if (sym == NULL)
            sem_error(4, "funkce '%s' uz je definovana", name_of(func));
        sym->type = func->data_type;
        for (node_t *param = func->left; param != NULL; param = param->next)
            symbol_add_param(sym, param->data_type);
        add_function(sym, func, func->data_type != TYPE_NONE);

        if (func->is_main) {
            if (++main_count > 1)
                sem_error(4, "vice funkci s anotaci @main");
            if (func->left != NULL)
                sem_error(5, "funkce s @main nesmi mit parametry");
            if (func->data_type != TYPE_NONE && func->data_type != TYPE_UNIT)
                sem_error(6, "funkce s @main musi vracet Unit");
        }
    }
    if (main_count == 0)
        sem_error(3, "chybi funkce s anotaci @main");
}

/*
 *Dá se z uzlu dá voláním dostat do fce target
 */
static bool reaches(node_t *node, func_info_t *target, bool *visited) {
    for (; node != NULL; node = node->next) {
        if (node->type == N_CALL) {
            func_info_t *callee = find_function(name_of(node));
            if (callee != NULL && callee->node != NULL) {
                if (callee == target)
                    return true;
                int index = (int) (callee - funcs);
                if (!visited[index]) {
                    visited[index] = true;
                    if (reaches(callee->node->right, target, visited))
                        return true;
                }
            }
        }
        if (reaches(node->left, target, visited) || reaches(node->right, target, visited)
            || reaches(node->third, target, visited))
            return true;
    }
    return false;
}

/*
 *Kontrola rekurzivní fce, musí mít napsaný návratový typ
 */
static void check_recursion(void) {
    for (int i = 0; i < func_count; i++) {
        if (funcs[i].node == NULL || funcs[i].explicit_type)
            continue;
        bool *visited = calloc(func_count, sizeof(bool));
        if (visited == NULL) {
            fprintf(stderr, "Interní chyba: nedostatek paměti.\n");
            exit(99);
        }
        bool recursive = reaches(funcs[i].node->right, &funcs[i], visited);
        free(visited);
        if (recursive)
            sem_error(6, "rekurzivni funkce '%s' musi mit uvedeny navratovy typ", funcs[i].sym->name);
    }
}

static void cleanup(void) {
    for (int i = 0; i < active_count; i++)
        free_context(active[i]);
    free(active);
    active = NULL;
    active_count = active_capacity = 0;

    symtable_free(functions);
    functions = NULL;
    free(funcs);
    funcs = NULL;
    func_count = func_capacity = 0;
}

int semantic_analyze(node_t *program) {
    functions = symtable_create();
    funcs = NULL;
    func_count = func_capacity = 0;
    active = NULL;
    active_count = active_capacity = 0;

    if (setjmp(on_error) != 0) {
        cleanup();
        return error_code;
    }

    declare_functions(program);
    for (int i = 0; i < func_count; i++) {
        if (funcs[i].node != NULL)
            analyze_function(&funcs[i]);
    }
    check_recursion();

    cleanup();
    return 0;
}
