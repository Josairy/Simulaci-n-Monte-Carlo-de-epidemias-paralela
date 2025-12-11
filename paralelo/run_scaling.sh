

#!/bin/bash

echo "procs,time_sec" > tiempos.csv

for p in 1 2 4 8
do
    echo "=== Ejecutando con $p procesos ==="
    start=$(date +%s.%N)
    mpirun -np $p ./sir_mpi > /dev/null
    end=$(date +%s.%N)

    runtime=$(echo "$end - $start" | bc -l)

    echo "$p,$runtime" >> tiempos.csv
    echo "Tiempo con $p procesos: $runtime segundos"
done


