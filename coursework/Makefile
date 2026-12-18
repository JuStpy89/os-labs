CC = gcc
CFLAGS = -Wall -Wextra -Wpedantic -std=c11

all: dag

dag: main.c
	$(CC) $(CFLAGS) -o dag main.c

clean:
	rm -f dag

.PHONY: all clean
