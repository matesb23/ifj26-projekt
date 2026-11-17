// generated
#include <setjmp.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "parser.h"
#include "precedence.h"

static const struct {
    const char *source;
    const char *postfix;    // NULL: syntax error expected
    const char *stop;       // the token the expression must stop at (NULL = end of line)
} tests[] = {
    // precedence and associativity
    {"a",                     "a",                  NULL},
    {"a + b * c",             "a b c * +",          NULL},
    {"a * b + c",             "a b * c +",          NULL},
    {"a - b - c",             "a b - c -",          NULL},
    {"a / b * c",             "a b / c *",          NULL},
    {"a + 1 < b * 2",         "a 1 + b 2 * <",      NULL},
    {"a < b == c",            "a b < c ==",         NULL},
    {"a != b + 1",            "a b 1 + !=",         NULL},
    {"1.5 * \"s\"",           "1.5 \"s\" *",        NULL},
    // parentheses
    {"( a + b ) * c",         "a b + c *",          NULL},
    {"a * ( b + c ) / d",     "a b c + * d /",      NULL},
    {"( ( a ) )",             "a",                  NULL},
    // unary
    {"- a * b",               "a u- b *",           NULL},
    {"a * - b",               "a b u- *",           NULL},
    {"- - a",                 "a u- u-",            NULL},
    {"- ( a + b )",           "a b + u-",           NULL},
    // where the expression stops
    {"x + 1 then",            "x 1 +",              "then"},
    {"x < 10 do",             "x 10 <",             "do"},
    {"a + b )",               "a b +",              ")"},
    {"a , b",                 "a",                  ","},
    // errors
    {"",                      NULL, NULL},
    {"a < b < c",             NULL, NULL},
    {"a == b != c",           NULL, NULL},
    {"a +",                   NULL, NULL},
    {"+",                     NULL, NULL},
    {"a b",                   NULL, NULL},
    {"a * * b",               NULL, NULL},
    {"( a",                   NULL, NULL},
    {"( )",                   NULL, NULL},
    {"( a + ) * b",           NULL, NULL},
    {"( a ) ( b )",           NULL, NULL},
};

// ---- fake lexer: splits the test string at spaces ----

static const struct {
    const char *text;
    token_type_t type;
} words[] = {
    {"+", TOKEN_PLUS}, {"-", TOKEN_MINUS}, {"*", TOKEN_MULTIPLICATION}, {"/", TOKEN_DIVISION},
    {"<", TOKEN_LESSER}, {"<=", TOKEN_LESS_EQ}, {">", TOKEN_BIGGER}, {">=", TOKEN_BIG_EQ},
    {"==", TOKEN_EQ}, {"!=", TOKEN_NOT_EQ}, {"(", TOKEN_LEFT_PAREN}, {")", TOKEN_RIGHT_PAREN},
    {",", TOKEN_COMMA}, {"then", TOKEN_THEN}, {"do", TOKEN_DO},
};

static char text[256];
static token_t input[64];
static int count;
static int position;

static token_t make_token(char *word) {
    token_t t = {0};
    for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++) {
        if (strcmp(word, words[i].text) == 0) {
            t.type = words[i].type;
            return t;
        }
    }
    if (word[0] >= '0' && word[0] <= '9') {
        if (strchr(word, '.') != NULL) {
            t.type = TOKEN_LITERAL_DOUBLE;
            t.value.v_double = strtod(word, NULL);
        } else {
            t.type = TOKEN_LITERAL_INT;
            t.value.v_int = atoi(word);
        }
    } else if (word[0] == '"') {
        word[strlen(word) - 1] = '\0';      // drop the quotes
        t.type = TOKEN_LITERAL_STRING;
        t.value.v_string = word + 1;
    } else {
        t.type = TOKEN_IDENTIFIER;
        t.value.v_string = word;
    }
    return t;
}

static void tokenize(const char *source) {
    snprintf(text, sizeof(text), "%s", source);
    count = 0;
    for (char *word = strtok(text, " "); word != NULL; word = strtok(NULL, " "))
        input[count++] = make_token(word);
    input[count++] = (token_t){.type = TOKEN_EOF};
    input[count++] = (token_t){.type = TOKEN_EOF};
    position = 0;
}

// ---- what precedence.c needs from parser.c, replaced for the test ----

token_t tok;

void next_token(void) {
    tok = input[position];
    if (tok.type != TOKEN_EOF)
        position++;
}

static jmp_buf on_error;

// The real one does exit(2). Here it jumps back into main(), so the next test can run.
void syntax_error(void) {
    longjmp(on_error, 1);
}

// ---- the tests ----

int main(void) {
    int n = sizeof(tests) / sizeof(tests[0]);
    int failed = 0;

    for (int i = 0; i < n; i++) {
        tokenize(tests[i].source);
        next_token();

        bool accepted = false;
        if (setjmp(on_error) == 0) {
            parse_expr();
            accepted = true;
        }

        bool ok;
        if (tests[i].postfix == NULL) {
            ok = !accepted;
        } else {
            token_t expected_stop = tests[i].stop == NULL
                ? (token_t){.type = TOKEN_EOF}
                : make_token((char *)tests[i].stop);
            ok = accepted
                && strcmp(get_postfix_result(), tests[i].postfix) == 0
                && tok.type == expected_stop.type;
        }

        if (!ok)
            failed++;
        printf("%s  %-22s", ok ? "ok  " : "FAIL", tests[i].source);
        if (accepted)
            printf("  -> %s", get_postfix_result());
        else
            printf("  -> syntax error");
        if (!ok && tests[i].postfix != NULL)
            printf("   (expected %s)", tests[i].postfix);
        printf("\n");
    }

    printf("\n%d of %d passed\n", n - failed, n);
    return failed != 0;
}
