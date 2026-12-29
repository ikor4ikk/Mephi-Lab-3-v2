.PHONY: all run

run: lab3.exe
	@.\lab3.exe

all: lab3.exe

lab3.exe: main.o stack.o benchmark.o
	gcc -o lab3.exe main.o stack.o benchmark.o

main.o: main.c stack.h benchmark.h
	gcc -c main.c

stack.o: stack.c stack.h
	gcc -c stack.c

benchmark.o: benchmark.c benchmark.h stack.h
	gcc -c benchmark.c