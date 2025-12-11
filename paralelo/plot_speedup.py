#!/usr/bin/env python3
import matplotlib.pyplot as plt
import csv
import os

if os.path.exists("tiempos.csv"):
    procs = []
    times = []
    with open("tiempos.csv","r") as f:
        reader = csv.reader(f)
        next(reader)  # cabecera
        for row in reader:
            if len(row) < 2:
                continue
            procs.append(int(row[0]))
            times.append(float(row[1]))
else:
    procs = [1,2,4,8]
    times = [1.247657381, 0.886455520, 0.699399609, 0.740680623]

t1 = times[0]
speedup = [t1 / t for t in times]

plt.figure(figsize=(7,4))
plt.plot(procs, speedup, marker='o', linestyle='-', label='Speed-up')
plt.plot(procs, procs, linestyle='--', label='Ideal speed-up (linear)')
plt.xticks(procs)
plt.xlabel('Número de procesos')
plt.ylabel('Speed-up')
plt.title('Strong scaling: Speed-up vs procesos')
plt.grid(True)
plt.legend()
plt.tight_layout()
plt.savefig("speedup.png", dpi=200)
print("Guardado speedup.png")

