# Práctica 3: Simulación de redes con ARQ en OMNeT++

Simulación en OMNeT++ de una red de conmutación de paquetes de 5 nodos con enlaces Stop & Wait,
y comparación de su rendimiento con el modelo de redes de Jackson.

Probado con OMNeT++ 6.1.

## Estructura

| Fichero | Contenido |
| --- | --- |
| `src/RedJackson.ned` | Generador, Sumidero, Conmutador, `EnlaceARQ` y la red de referencia |
| `src/TictocSw.ned` | Emisor (`TicSW`) y receptor (`TocSW`) Stop & Wait con sus señales |
| `src/Conmutador.cc` | Conmutador (multiplexación + conmutación), Generador y Sumidero |
| `src/ticsw.cc` | Emisor y receptor Stop & Wait |
| `src/TablaRutado.h`, `src/TablaRutado.cc` | Lectura de la tabla de rutado y elección del puerto de salida |
| `src/omnetpp.ini` | Escenarios base y barridos paramétricos |
| `src/package.ned` | Paquete `p3_1` |
| `resultados/` | Resumen (media, nº de réplicas e IC 95 %) de las 170 simulaciones |

## Escenarios del `omnetpp.ini`

| Configuración | Qué estudia |
| --- | --- |
| `SoloMultiplexacion` | Red con enlaces ideales y colas M/M/1 en los nodos (λ = 2, μ = 3: los nodos 2 y 4 son inestables) |
| `ConARQyErrores` | Nodos sin cola y enlaces Stop & Wait a 10 kbit/s con BER y pérdidas |
| `BarridoCarga` | λ de 0,2 a 1,2 pkt/s con μ = 3 (comparación con Jackson) |
| `BarridoMu` | μ de 5 a 12 pkt/s con λ = 2 |
| `BarridoBER` | BER de 0 a 2·10⁻⁴ |
| `BarridoTimeout` | Timeout de 20 ms a 1 s |
| `BarridoBERyPerdida` | BER × probabilidad de pérdida (NACK frente a timeout) |

Cada punto se repite 5 veces (`repeat = 5`) con 1000 s de simulación y 100 s de calentamiento.

## Cómo ejecutarlo

Desde el IDE: importar el proyecto, compilar y lanzar una de las configuraciones.

Desde la línea de comandos (en `src/`):

```
opp_makemake -f -o p3_1
make MODE=release
opp_runall -j4 ./p3_1 -u Cmdenv -c BarridoCarga
```

Los resultados quedan en `src/results/` y se pueden abrir con la herramienta de análisis del IDE
(ficheros `.anf`) o exportar con `opp_scavetool export -F CSV-R -o carga.csv results/BarridoCarga-*.sca`.

## Estadísticas principales

- Conmutador: `ocupacion:timeavg`, `tiempoEnNodo:mean` y sus valores teóricos M/M/1 (`N_teorico`, `T_teorico`).
- Enlace: `retardoEnlace`, `ocupacionTx`, `numTxPorPaquete`, `utilizacion`, `tasaErrorTrama`, reenvíos por NACK y por timeout.
- Sumidero: `retardoE2E` (total) y `retardo_genX` (por flujo).
