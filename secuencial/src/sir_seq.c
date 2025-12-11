#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <time.h>

/*
Estados:
0 = S
1 = I
2 = R
3 = M  (muerto)
*/

#define S 0
#define I 1
#define R 2
#define M 3

// Parámetros del modelo
const int Nx = 1000;
const int Ny = 1000;
const int DAYS = 365;

double BETA   = 0.30;   // prob por vecino infectado
double GAMMA  = 0.10;   // prob recuperación
double MU     = 0.01;   // prob muerte

// RNG reproducible
static unsigned long long seed = 123456789ULL;
double rand01() {
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return (seed & 0xFFFFFFFFFFFFULL) / (double)0xFFFFFFFFFFFFULL;
}

// Devuelve cantidad de infectados alrededor de (x,y)
int count_infected(uint8_t *grid, int x, int y) {
    int count = 0;

    for(int dy=-1; dy<=1; dy++){
        for(int dx=-1; dx<=1; dx++){
            if(dx==0 && dy==0) continue;

            int xx = x + dx;
            int yy = y + dy;

            if(xx < 0 || xx >= Nx) continue;
            if(yy < 0 || yy >= Ny) continue;

            if(grid[yy*Nx + xx] == I) count++;
        }
    }
    return count;
}

int main() {

    // buffers
    uint8_t *grid_old = (uint8_t*) malloc(Nx*Ny);
    uint8_t *grid_new = (uint8_t*) malloc(Nx*Ny);

    if(!grid_old || !grid_new){
        printf("Error de memoria\n");
        return 1;
    }

    // Inicializar grilla
    for(int i=0; i<Nx*Ny; i++){
        grid_old[i] = S;
    }

    // Infectados iniciales (100 aleatorios)
    for(int k=0; k<100; k++){
        int idx = rand01() * Nx * Ny;
        grid_old[idx] = I;
    }

    FILE *csv = fopen("stats_secuencial.csv", "w");
    fprintf(csv, "day,S,I,R,M,new_infections,cumulative\n");

    long cumulative_infections = 100;

    // Simulación
    for(int day = 0; day < DAYS; day++){
        long S_count=0, I_count=0, R_count=0, M_count=0;
        long new_inf = 0;

        for(int y=0; y<Ny; y++){
            for(int x=0; x<Nx; x++){

                int idx = y*Nx + x;
                uint8_t state = grid_old[idx];

                if(state == S){
                    int k = count_infected(grid_old, x, y);
                    double p_infected = 1.0 - pow(1.0 - BETA, k);

                    if(rand01() < p_infected){
                        grid_new[idx] = I;
                        new_inf++;
                    } else {
                        grid_new[idx] = S;
                    }
                }
                else if(state == I){
                    double r = rand01();
                    if(r < MU){
                        grid_new[idx] = M;
                    }
                    else if(r < MU + GAMMA){
                        grid_new[idx] = R;
                    }
                    else {
                        grid_new[idx] = I;
                    }
                }
                else {
                    // R o M se mantienen
                    grid_new[idx] = state;
                }
            }
        }

        cumulative_infections += new_inf;

        // Contar estados
        for(int i=0; i<Nx*Ny; i++){
            if(grid_new[i] == S) S_count++;
            if(grid_new[i] == I) I_count++;
            if(grid_new[i] == R) R_count++;
            if(grid_new[i] == M) M_count++;
        }

        // Escribir estadísticas
        fprintf(csv, "%d,%ld,%ld,%ld,%ld,%ld,%ld\n",
                day, S_count, I_count, R_count, M_count, new_inf, cumulative_infections);

        // Intercambiar buffers
        uint8_t *tmp = grid_old;
        grid_old = grid_new;
        grid_new = tmp;

        printf("Día %d: S=%ld I=%ld R=%ld M=%ld\n",
               day, S_count, I_count, R_count, M_count);
    }

    fclose(csv);
    free(grid_old);
    free(grid_new);

    printf("\nSimulación completada. Stats en stats_secuencial.csv\n");
    return 0;
}
