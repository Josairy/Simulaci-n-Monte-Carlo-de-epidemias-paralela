CC=mpicc
CFLAGS=-O3

all: sir_mpi

sir_mpi: src/sir_mpi.c
	$(CC) $(CFLAGS) -o sir_mpi src/sir_mpi.c -lm

clean:
	rm -f sir_mpi
