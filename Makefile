CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -g

# siource files
SOURCES = main.c scanner.c parser.c symtable.c hashtable.c
OBJECTS = $(SOURCES:.c=.o)
EXECUTABLE = compiler

build: $(EXECUTABLE)

$(EXECUTABLE): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^

clean:
	rm -f $(OBJECTS) $(EXECUTABLE)

.PHONY: build clean