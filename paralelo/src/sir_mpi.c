#include <mpi.h>
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>

/*
Estados:
0 = S
1 = I
2 = R
3 = M
*/

#define S 0
#define I 1
#define R 2
#define M 3

// Parámetros globales
const int Nx = 1000;
const int Ny = 1000;
const int DAYS = 365;

double BETA  = 0.30;
double GAMMA = 0.10;
double MU    = 0.01;

/***********************************************************
 * RNG DETERMINISTA POR CELDA (garantiza igualdad exacta)
 ***********************************************************/
static inline double rng_cell(int x, int y, int day) {
    // Semilla fija del sistema secuencial
    unsigned long long s = 0x123456789ABCDEFULL;

    // Combinación determinista de coordenadas y día
    s ^= (unsigned long long)x * 0x9E3779B97F4A7C15ULL;
    s ^= (unsigned long long)y * 0xBF58476D1CE4E5B9ULL;
    s ^= (unsigned long long)day * 0x94D049BB133111EBULL;

    // mezclar un poco
    s ^= s >> 30;
    s *= 0xBF58476D1CE4E5B9ULL;
    s ^= s >> 27;
    s *= 0x94D049BB133111EBULL;
    s ^= s >> 31;

    // convertir a double [0,1)
    return (s & 0xFFFFFFFFFFFFULL) / (double)0xFFFFFFFFFFFFULL;
}

/***********************************************************
 * Cuenta infectados alrededor (incluye ghost cells)
 ***********************************************************/
int count_infected(uint8_t *grid, int x, int y, int local_ny) {
    int count = 0;

    for(int dy=-1; dy<=1; dy++){
        for(int dx=-1; dx<=1; dx++){
            if(dx==0 && dy==0) continue;

            int xx = x + dx;
            int yy = y + dy;

            if(xx < 1 || xx > Nx) continue;
            if(yy < 1 || yy > local_ny) continue;

            if(grid[yy*(Nx+2) + xx] == I)
                count++;
        }
    }
    return count;
}

int main(int argc, char **argv) {

    MPI_Init(&argc, &argv);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    // División por filas
    int base = Ny / size;
    int resto = Ny % size;

    int local_ny = base + (rank < resto ? 1 : 0);

    // Offset global para calcular RNG por celda
    int offset = rank * base + (rank < resto ? rank : resto);

    // Buffers locales con ghost rows
    uint8_t *grid_old = malloc((local_ny + 2) * (Nx + 2));
    uint8_t *grid_new = malloc((local_ny + 2) * (Nx + 2));

    // Inicializar a S
    for(int i=0; i<(local_ny+2)*(Nx+2); i++)
        grid_old[i] = S;

    /***********************************************************
     * INICIALIZACIÓN GLOBAL EXACTA (Igual que el secuencial)
     ***********************************************************/
    uint8_t *global_grid = NULL;

    if(rank == 0){
        global_grid = malloc(Nx * Ny);

        // todos susceptibles
        for(int i=0; i<Nx*Ny; i++)
            global_grid[i] = S;

        // infectar 100 aleatorios (idéntico al secuencial)
        unsigned long long seed = 123456;
        for(int k=0; k<100; k++){
            seed ^= seed << 7;
            seed ^= seed >> 9;
            seed ^= seed << 8;
            int idx = (seed & 0xFFFFFFFFFFFFULL) % (Nx*Ny);
            global_grid[idx] = I;
        }
    }

    // Preparar Scatterv
    int *sendcounts = malloc(size * sizeof(int));
    int *displs = malloc(size * sizeof(int));

    int offset_rows = 0;
    for(int r=0; r<size; r++){
        int rows = base + (r < resto ? 1 : 0);
        sendcounts[r] = rows * Nx;
        displs[r] = offset_rows * Nx;
        offset_rows += rows;
    }

    // Scatterv de la grilla completa
    MPI_Scatterv(
        global_grid, sendcounts, displs, MPI_UINT8_T,
        &grid_old[1*(Nx+2) + 1],    // destino interior
        local_ny * Nx,
        MPI_UINT8_T,
        0,
        MPI_COMM_WORLD
    );

    if(rank == 0) free(global_grid);
    free(sendcounts);
    free(displs);

    /***********************************************************
     * ARCHIVO DE SALIDA
     ***********************************************************/
    FILE *csv = NULL;
    if(rank == 0){
        csv = fopen("stats_paralelo.csv", "w");
        fprintf(csv, "day,S,I,R,M,new_infections,cumulative\n");
    }

    long cumulative = 100;

    int up    = (rank == 0 ? MPI_PROC_NULL : rank-1);
    int down  = (rank == size-1 ? MPI_PROC_NULL : rank+1);

    MPI_Request reqs[4];

    /***********************************************************
     * BUCLE DE SIMULACIÓN
     ***********************************************************/
    for(int day=0; day<DAYS; day++){

        // Intercambio ghost rows
        MPI_Irecv(&grid_old[0*(Nx+2)],            Nx+2, MPI_UINT8_T, up,   0, MPI_COMM_WORLD, &reqs[0]);
        MPI_Irecv(&grid_old[(local_ny+1)*(Nx+2)], Nx+2, MPI_UINT8_T, down, 0, MPI_COMM_WORLD, &reqs[1]);

        MPI_Isend(&grid_old[1*(Nx+2)],            Nx+2, MPI_UINT8_T, up,   0, MPI_COMM_WORLD, &reqs[2]);
        MPI_Isend(&grid_old[local_ny*(Nx+2)],     Nx+2, MPI_UINT8_T, down, 0, MPI_COMM_WORLD, &reqs[3]);

        MPI_Waitall(4, reqs, MPI_STATUSES_IGNORE);

        long local_S=0,local_I=0,local_R=0,local_M=0;
        long new_inf = 0;

        // Actualización paralela con RNG determinista por celda
        #pragma omp parallel for reduction(+:local_S,local_I,local_R,local_M,new_inf)
        for(int y=1; y<=local_ny; y++){
            for(int x=1; x<=Nx; x++){

                int idx = y*(Nx+2) + x;
                uint8_t state = grid_old[idx];

                // coordenadas globales para RNG
                int gy = y - 1 + offset;
                int gx = x - 1;

                if(state == S){
                    int k = count_infected(grid_old, x, y, local_ny);
                    double p_inf = 1.0 - pow(1.0 - BETA, k);

                    double r = rng_cell(gx, gy, day);

                    if(r < p_inf){
                        grid_new[idx] = I;
                        new_inf++;
                    } else {
                        grid_new[idx] = S;
                    }
                }
                else if(state == I){
                    double r = rng_cell(gx, gy, day + 1000000);

                    if(r < MU)             grid_new[idx] = M;
                    else if(r < MU+GAMMA) grid_new[idx] = R;
                    else                  grid_new[idx] = I;
                }
                else {
                    grid_new[idx] = state;
                }

                // contadores locales
                if(grid_new[idx] == S) local_S++;
                if(grid_new[idx] == I) local_I++;
                if(grid_new[idx] == R) local_R++;
                if(grid_new[idx] == M) local_M++;
            }
        }

        // Reducir estadísticas
        long S_tot, I_tot, R_tot, M_tot, new_tot;

        MPI_Reduce(&local_S, &S_tot, 1, MPI_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
        MPI_Reduce(&local_I, &I_tot, 1, MPI_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
        MPI_Reduce(&local_R, &R_tot, 1, MPI_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
        MPI_Reduce(&local_M, &M_tot, 1, MPI_LONG, MPI_SUM, 0, MPI_COMM_WORLD);
        MPI_Reduce(&new_inf, &new_tot,1, MPI_LONG, MPI_SUM, 0, MPI_COMM_WORLD);

        if(rank == 0){
            cumulative += new_tot;
            fprintf(csv,"%d,%ld,%ld,%ld,%ld,%ld,%ld\n",
                day, S_tot, I_tot, R_tot, M_tot, new_tot, cumulative);
        }

        // swap buffers
        uint8_t *tmp = grid_old;
        grid_old = grid_new;
        grid_new = tmp;
    }

    if(rank == 0) fclose(csv);

    free(grid_old);
    free(grid_new);

    MPI_Finalize();
    return 0;
}
