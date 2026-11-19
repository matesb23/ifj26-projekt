CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -g

SOURCES = main.c scanner.c dyn_string.c parser.c precedence.c precedence_stack.c ast.c symtable.c semantic.c generator.c
OBJECTS = $(SOURCES:.c=.o)
EXECUTABLE = compiler

build: $(EXECUTABLE)

$(EXECUTABLE): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^

clean:
	rm -f $(OBJECTS) $(EXECUTABLE)

.PHONY: build clean