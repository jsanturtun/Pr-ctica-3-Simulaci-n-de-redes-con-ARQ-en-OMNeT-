// RedJackson.ned  (apartado 3.4: señales y parámetros barribles)
package p3_1;

@namespace("");

simple Generador
{
    parameters:
        double lambda;
        double lonmedia;
        @display("i=block/source");
    gates:
        output out;
}

simple Sumidero
{
    parameters:
        @display("i=block/sink");

        @signal[retardoE2E](type=simtime_t);
        @statistic[retardoE2E](title="retardo extremo a extremo"; unit=s; record=mean,max,count,histogram,vector);
    gates:
        input in;
}

simple Conmutador
{
    parameters:
        string tablaRutado = default("");
        double mu = default(0);
        @display("i=abstract/router");

        @signal[ocupacion](type=long);
        @signal[tiempoEnNodo](type=simtime_t);
        @signal[puertoSalida](type=long);

        // N_i de Jackson: paquetes en el nodo (cola + servicio), media temporal
        @statistic[ocupacion](title="paquetes en el nodo"; record=timeavg,max,vector; interpolationmode=sample-hold);
        // T_i de Jackson: tiempo de estancia en el nodo
        @statistic[tiempoEnNodo](title="tiempo en el nodo"; unit=s; record=mean,max,histogram,vector);
        // Reparto real por puertos (comparar con la tabla de rutado)
        @statistic[puertoSalida](title="puerto de salida"; record=histogram);
    gates:
        input in[];
        output out[];
}

module EnlaceARQ
{
    parameters:
        double datarate @unit(bps) = default(1Mbps);
        double delay @unit(s) = default(5ms);
        double ber = default(0);
        @display("i=block/queue");
    gates:
        input in;
        output out;
    types:
        channel CanalDatos extends ned.DatarateChannel
        {
            datarate = parent.datarate;
            delay = parent.delay;
            ber = parent.ber;
        }
        channel CanalControl extends ned.DatarateChannel
        {
            datarate = parent.datarate;
            delay = parent.delay;
            ber = 0;
        }
    submodules:
        tic: TicSW;
        toc: TocSW;
    connections:
        in --> tic.inDatos;
        tic.out --> CanalDatos --> toc.in;
        toc.out --> CanalControl --> tic.in;
        toc.outDatos --> out;
}

network RedJackson
{
    parameters:
        double muNodo = default(3);
        double lambdaGen = default(2);   // tasa de cada generador (barrible desde el .ini)
    submodules:
        gen1: Generador { lambda = default(parent.lambdaGen); }
        gen2: Generador { lambda = default(parent.lambdaGen); }
        gen5: Generador { lambda = default(parent.lambdaGen); }

        nodo1: Conmutador {
            mu = parent.muNodo;
            tablaRutado = "0:1/4, 1:3/4";
        }
        nodo2: Conmutador {
            mu = parent.muNodo;
            tablaRutado = "0:1/3, 1:2/3";
        }
        nodo3: Conmutador {
            mu = parent.muNodo;
            tablaRutado = "0:1, 1:0";
        }
        nodo4: Conmutador {
            mu = parent.muNodo;
            tablaRutado = "0:1";
        }
        nodo5: Conmutador {
            mu = parent.muNodo;
            tablaRutado = "0:1/2, 1:1/2";
        }

        e1_2: EnlaceARQ;
        e1_5: EnlaceARQ;
        e5_2: EnlaceARQ;
        e5_4: EnlaceARQ;
        e2_3: EnlaceARQ;
        e2_4: EnlaceARQ;
        e3_4: EnlaceARQ;

        sumidero3: Sumidero;
        sumidero4: Sumidero;

    connections:
        gen1.out --> nodo1.in++;
        gen2.out --> nodo2.in++;
        gen5.out --> nodo5.in++;

        nodo1.out++ --> e1_2.in; e1_2.out --> nodo2.in++;
        nodo1.out++ --> e1_5.in; e1_5.out --> nodo5.in++;

        nodo5.out++ --> e5_2.in; e5_2.out --> nodo2.in++;
        nodo5.out++ --> e5_4.in; e5_4.out --> nodo4.in++;

        nodo2.out++ --> e2_3.in; e2_3.out --> nodo3.in++;
        nodo2.out++ --> e2_4.in; e2_4.out --> nodo4.in++;

        nodo3.out++ --> sumidero3.in;
        nodo3.out++ --> e3_4.in; e3_4.out --> nodo4.in++;

        nodo4.out++ --> sumidero4.in;
}
