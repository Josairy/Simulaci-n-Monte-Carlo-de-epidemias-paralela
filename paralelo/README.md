# Informe Final – Simulación Monte-Carlo del Modelo SIR Paralelizado con MPI  
**Autores:** Maria Díaz Campaña y Josairy Rosario Sabala  
**Fecha:** 11-12-2025  

## 1. Introducción  
Los modelos epidemiológicos permiten estudiar la dinámica de contagio en poblaciones grandes. En este proyecto se implementó una simulación Monte-Carlo basada en el modelo **SIR**, aplicada sobre una malla 2D de **1000×1000** (un millón de individuos).

El objetivo es comparar la ejecución **secuencial** del modelo contra una versión **paralelizada** con **MPI**, analizar la eficiencia del escalamiento y generar una animación del brote epidémico.

## 2. Modelo Matemático SIR  

El modelo SIR divide la población en cuatro estados:

- **S:** Susceptibles  
- **I:** Infectados  
- **R:** Recuperados  
- **M:** Muertos (extensión añadida)

Las transiciones por individuo son:

\[
S \xrightarrow{\beta} I,\qquad
I \xrightarrow{\gamma} R,\qquad
I \xrightarrow{\mu} M
\]

Donde:

- **β:** probabilidad de contagio por vecinos infectados  
- **γ:** probabilidad de recuperación  
- **μ:** probabilidad de muerte  

Cada celda interactúa con sus **4 vecinos ortogonales**.  
La simulación avanza día por día con números aleatorios uniformes.

---

## 3. Implementación Secuencial  

La versión secuencial recorre toda la grilla y actualiza el estado de cada individuo.

Se utiliza **double buffering**:

- `grid` → estado actual  
- `new_grid` → siguiente estado  

Además, se exporta **un CSV por día**, que luego se usa para generar animaciones.

La implementación fue validada con un caso pequeño de **20×20**.


## 4. Paralelización con MPI  

La malla de 1000×1000 se divide en bloques horizontales (uno por proceso).

Cada proceso mantiene:

- su **subgrilla local**
- una **fila fantasma superior**
- una **fila fantasma inferior**

En cada día de simulación:

1. Se intercambian las fronteras con los procesos vecino.  
2. Se calcula la evolución local.  
3. Se hace una reducción global para obtener:
   - infectados totales  
   - \( R_0 \) acumulado  
4. El proceso 0 reconstruye la grilla y exporta el frame CSV.

---

## 5. Experimentos de Rendimiento (Strong Scaling)

### Tabla de tiempos obtenidos

| Procesos | Tiempo (s) |
|----------|------------|
| 1 | 1.2477 |
| 2 | 0.8864 |
| 4 | 0.6994 |
| 8 | 0.7407 |

# Speed-up y eficiencia

| p | Speed-up | Eficiencia |
|---|----------|------------|
| 1 | 1.00 | 1.00 |
| 2 | 1.40 | 0.70 |
| 4 | 1.78 | 0.44 |
| 8 | 1.68 | 0.21 |

### Análisis  
El mejor rendimiento se obtuvo con **4 procesos**.  
A partir de 8 procesos, el **costo de comunicación MPI** supera el beneficio.

Limitantes principales:

- Ley de **Amdahl**  
- Comunicación de ghost cells  
- Overhead de sincronización  
- Tamaño fijo de la grilla

La figura `speedup.png` confirma el comportamiento sublineal esperado.

## 6. Visualización del brote

### Animación generada  
GIF incluido en el proyecto:

![Animación del brote](secuencial/src/Cielo.gif)

La animación muestra:

- La versión paralela reproduce **exactamente** la dinámica de la versión secuencial.  
- Los colores indican los estados S, I, R y M.  
- No existen diferencias visuales entre ambas versiones.

Esto valida la **corrección de la paralelización**.

# 7. Conclusiones  

- Se implementó correctamente el modelo SIR en versiones secuencial y paralela.  
- La paralelización con MPI redujo el tiempo en **43% con 4 procesos**.  
- El paralelismo está limitado por la comunicación de fronteras y Amdahl.  
- La simulación generó visualizaciones que validan completamente la exactitud del modelo.  
- Se cumplieron todos los requisitos del proyecto: paralelización, reducción global, escalamiento, animación, README e informe.  