// TictocSw.ned  (apartado 3.4: señales y estadísticas del enlace ARQ)
package p3_1;

@namespace("");

simple TicSW
{
    parameters:
        double timeout @unit(s) = default(50ms);
        int longControl = default(64);
        @display("i=block/tx");

        // ---------- Señales emitidas desde ticsw.cc ----------
        @signal[ocupacionTx](type=long);
        @signal[retardoColaTx](type=simtime_t);
        @signal[retardoEnlace](type=simtime_t);
        @signal[numTxPorPaquete](type=long);
        @signal[enlaceOcupado](type=bool);

        // ---------- Qué se calcula y graba con cada señal ----------
        // Ocupación del buffer del enlace (cola + paquete pendiente de ACK)
        @statistic[ocupacionTx](title="paquetes en el buffer del enlace"; record=timeavg,max,vector; interpolationmode=sample-hold);
        // Espera en cola antes de la primera transmisión
        @statistic[retardoColaTx](title="espera en cola del enlace"; unit=s; record=mean,max,vector);
        // Retardo total en el enlace: llegada al buffer -> ACK recibido
        @statistic[retardoEnlace](title="retardo en el enlace (llegada->ACK)"; unit=s; record=mean,max,histogram,vector);
        // Número de transmisiones por paquete (1 = sin retransmisiones)
        @statistic[numTxPorPaquete](title="transmisiones por paquete"; record=mean,max,histogram);
        // Utilización del enlace = fracción de tiempo transmitiendo
        @statistic[utilizacion](source=enlaceOcupado; title="utilizacion del enlace"; record=timeavg; interpolationmode=sample-hold);

    gates:
        input inDatos;
        input in;
        output out;
}

simple TocSW
{
    parameters:
        double p_perdida = default(0.0);
        int longControl = default(64);
        @display("i=block/rx");
    gates:
        input in;
        output out;
        output outDatos;
}
