.PHONY = all
all: main

main: main.c
	cc -Wall -Wextra -pedantic -o main main.c -lz

run: main
	./main
