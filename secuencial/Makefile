CC=gcc
CFLAGS=-O3 -fopenmp

all: sir_seq

sir_seq: src/sir_seq.c
	$(CC) $(CFLAGS) -o sir_seq src/sir_seq.c -lm

clean:
	rm -f sir_seq
