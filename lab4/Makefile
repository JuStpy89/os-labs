CC = gcc
CFLAGS = -std=c99 -Wall -Wextra

all: lib1.so lib2.so prog1 prog2

lib1.so: lib1.c library.h
	$(CC) $(CFLAGS) -fPIC -shared lib1.c -o lib1.so -lm

lib2.so: lib2.c library.h
	$(CC) $(CFLAGS) -fPIC -shared lib2.c -o lib2.so -lm

prog1: prog1.c library.h lib1.so
	$(CC) $(CFLAGS) prog1.c -Wl,-rpath,. -o prog1 -L. -l1 -lm

prog2: prog2.c library.h
	$(CC) $(CFLAGS) prog2.c -o prog2 -ldl

clean:
	rm -f lib1.so lib2.so prog1 prog2
