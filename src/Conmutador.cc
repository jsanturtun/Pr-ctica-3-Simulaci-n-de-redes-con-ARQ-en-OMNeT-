// Conmutador.cc  (apartado 3.4: instrumentado con señales y escalares)
#include <cstdio>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include <omnetpp.h>
#include "TablaRutado.h"

using namespace omnetpp;

// ======================= LOGICA DE CONMUTACION =======================
class LogicaConmutacion
{
  private:
    TablaRutado tablaRutado;
    std::vector<long> paquetesPorSalida;

  public:
    void inicializar(const std::string &configRutado, int numSalidas)
    {
        tablaRutado.cargarDesdeString(configRutado);
        paquetesPorSalida.assign(numSalidas, 0);
    }

    int conmutar(cSimpleModule *modulo, cPacket *pkt, int puertoEntrada)
    {
        int puertoSalida = tablaRutado.seleccionarPuertoSalida(puertoEntrada, modulo);
        if (puertoSalida < 0 || puertoSalida >= (int)paquetesPorSalida.size()) {
            throw cRuntimeError("Puerto de salida %d fuera de rango", puertoSalida);
        }
        paquetesPorSalida[puertoSalida]++;
        modulo->send(pkt, "out", puertoSalida);
        return puertoSalida;
    }

    long getPaquetesSalida(int idx) const { return paquetesPorSalida[idx]; }
};

// ======================= CONMUTADOR (MULTIPLEXOR + RUTADO) =======================
class Conmutador : public cSimpleModule
{
  private:
    double mu = 0.0;
    cPacketQueue cola;            // contiene también el paquete en servicio
    cMessage *finServicio = nullptr;
    LogicaConmutacion logica;

    long numRecibidos = 0;
    long numConmutados = 0;

    simsignal_t sigOcupacion;     // paquetes en el nodo (cola + servicio) -> N de Jackson
    simsignal_t sigTiempoEnNodo;  // tiempo de estancia (espera + servicio) -> T de Jackson
    simsignal_t sigPuertoSalida;  // puerto elegido (para comprobar la tabla de rutado)

    void iniciarServicioSiguiente();

  protected:
    virtual void initialize() override;
    virtual void handleMessage(cMessage *msg) override;
    virtual void finish() override;

  public:
    virtual ~Conmutador() override
    {
        cancelAndDelete(finServicio);
        while (!cola.isEmpty()) {
            delete cola.pop();
        }
    }
};

void Conmutador::initialize()
{
    mu = par("mu");
    std::string cfg = par("tablaRutado").stdstringValue();
    logica.inicializar(cfg, gateSize("out"));

    sigOcupacion    = registerSignal("ocupacion");
    sigTiempoEnNodo = registerSignal("tiempoEnNodo");
    sigPuertoSalida = registerSignal("puertoSalida");

    if (mu > 0.0) {
        finServicio = new cMessage("finServicio");
        emit(sigOcupacion, 0L);
    }
}

void Conmutador::handleMessage(cMessage *msg)
{
    if (msg == finServicio) {
        cPacket *pkt = cola.pop();
        emit(sigOcupacion, (long)cola.getLength());
        emit(sigTiempoEnNodo, simTime() - pkt->getArrivalTime());

        int puertoIn = (int)(intptr_t)pkt->getContextPointer();
        pkt->setContextPointer(nullptr);

        int puertoOut = logica.conmutar(this, pkt, puertoIn);
        emit(sigPuertoSalida, (long)puertoOut);
        numConmutados++;

        iniciarServicioSiguiente();
        return;
    }

    cPacket *pkt = check_and_cast<cPacket *>(msg);
    int puertoIn = pkt->getArrivalGate()->getIndex();
    numRecibidos++;

    if (mu <= 0.0) {
        int puertoOut = logica.conmutar(this, pkt, puertoIn);
        emit(sigPuertoSalida, (long)puertoOut);
        numConmutados++;
    }
    else {
        pkt->setContextPointer((void *)(intptr_t)puertoIn);
        bool estabaVacia = cola.isEmpty();
        cola.insert(pkt);
        emit(sigOcupacion, (long)cola.getLength());
        if (estabaVacia) {
            iniciarServicioSiguiente();
        }
    }
}

void Conmutador::iniciarServicioSiguiente()
{
    if (!cola.isEmpty() && !finServicio->isScheduled()) {
        scheduleAt(simTime() + exponential(1.0 / mu), finServicio);
    }
}

void Conmutador::finish()
{
    simtime_t T = simTime();
    double Td = T.dbl();

    recordScalar("recibidos", numRecibidos);
    recordScalar("conmutados", numConmutados);
    recordScalar("tasaLlegada", Td > 0 ? numRecibidos / Td : 0, "pkt/s");
    recordScalar("enColaFinal", cola.getLength());

    // Valores teóricos M/M/1 (Jackson) con la tasa de llegada medida en este nodo,
    // para comparar en la herramienta de análisis con tiempoEnNodo:mean y ocupacion:timeavg
    if (mu > 0.0 && Td > 0) {
        double gamma = numRecibidos / Td;
        double rho = gamma / mu;
        recordScalar("rhoTeorico", rho);
        if (rho < 1.0) {
            recordScalar("T_teorico", 1.0 / (mu - gamma), "s");
            recordScalar("N_teorico", rho / (1.0 - rho));
        }
        else {
            EV_WARN << getFullName() << ": rho=" << rho << " >= 1, cola inestable\n";
        }
    }

    EV << "=== ESTADISTICAS " << getFullName() << " ===\n"
       << "Recibidos:   " << numRecibidos << " (tasa = " << (Td > 0 ? numRecibidos / Td : 0) << " pkt/s)\n"
       << "Conmutados:  " << numConmutados << "\n"
       << "En cola fin: " << cola.getLength() << "\n";

    for (int i = 0; i < gateSize("out"); ++i) {
        long n = logica.getPaquetesSalida(i);
        char nombre[32];
        snprintf(nombre, sizeof(nombre), "tasaSalida[%d]", i);
        recordScalar(nombre, Td > 0 ? n / Td : 0, "pkt/s");
        EV << "  -> out[" << i << "]: " << n << " pkts (tasa = " << (Td > 0 ? n / Td : 0) << " pkt/s)\n";
    }
}

// ======================= GENERADOR DE TRAFICO EXTERNO =======================
class Generador : public cSimpleModule
{
  private:
    double lambda = 0.0;
    double lonmedia = 1000.0;
    cMessage *timerGen = nullptr;
    long numGenerados = 0;

  protected:
    virtual void initialize() override
    {
        lambda = par("lambda");
        lonmedia = par("lonmedia");
        timerGen = new cMessage("timerGen");
        if (lambda > 0.0) {
            scheduleAt(simTime() + exponential(1.0 / lambda), timerGen);
        }
    }

    virtual void handleMessage(cMessage *msg) override
    {
        if (msg == timerGen) {
            // El nombre "genX-n" identifica el flujo de origen en el sumidero
            char nombre[48];
            snprintf(nombre, sizeof(nombre), "%s-%ld", getFullName(), numGenerados++);
            cPacket *pkt = new cPacket(nombre);

            long bits = (long)exponential(lonmedia);
            if (bits < 1) bits = 1;
            pkt->setBitLength(bits);
            pkt->setTimestamp(simTime());

            send(pkt, "out");
            scheduleAt(simTime() + exponential(1.0 / lambda), timerGen);
        }
    }

    virtual void finish() override
    {
        double T = simTime().dbl();
        recordScalar("generados", numGenerados);
        recordScalar("tasaGeneracion", T > 0 ? numGenerados / T : 0, "pkt/s");
        EV << "[GEN " << getFullName() << "] Generados=" << numGenerados
           << " (tasa=" << (T > 0 ? numGenerados / T : 0) << " pkt/s)\n";
    }

  public:
    virtual ~Generador() override
    {
        cancelAndDelete(timerGen);
    }
};

// ======================= SUMIDERO =======================
// Retardo extremo a extremo:
//  - global (todos los flujos)  -> señal retardoE2E + @statistic en el NED   (método 2)
//  - por flujo (genX -> este sumidero) -> cOutVector + cHistogram en código  (método 1)
class Sumidero : public cSimpleModule
{
  private:
    struct EstadFlujo {
        cOutVector *vec = nullptr;
        cHistogram *hist = nullptr;
    };

    long numRecibidos = 0;
    simtime_t sumaRetardos = 0;
    simsignal_t sigRetardoE2E;
    std::map<std::string, EstadFlujo> flujos;

    EstadFlujo &getFlujo(const std::string &origen)
    {
        auto it = flujos.find(origen);
        if (it != flujos.end()) return it->second;

        std::string nombre = "retardo_" + origen;
        EstadFlujo f;
        f.vec = new cOutVector(nombre.c_str());
        f.vec->setUnit("s");
        f.hist = new cHistogram(nombre.c_str());
        return flujos.emplace(origen, f).first->second;
    }

  protected:
    virtual void initialize() override
    {
        sigRetardoE2E = registerSignal("retardoE2E");
    }

    virtual void handleMessage(cMessage *msg) override
    {
        cPacket *pkt = check_and_cast<cPacket *>(msg);
        simtime_t d = simTime() - pkt->getTimestamp();
        numRecibidos++;
        sumaRetardos += d;

        emit(sigRetardoE2E, d);  // el @statistic ya respeta warmup-period

        // Estadística por flujo: el origen es el prefijo del nombre ("gen1-37" -> "gen1")
        if (simTime() >= getSimulation()->getWarmupPeriod()) {
            std::string nombre = pkt->getName();
            std::string origen = nombre.substr(0, nombre.find('-'));
            EstadFlujo &f = getFlujo(origen);
            f.vec->record(d);
            f.hist->collect(d.dbl());
        }
        delete pkt;
    }

    virtual void finish() override
    {
        double T = simTime().dbl();
        recordScalar("recibidos", numRecibidos);
        recordScalar("throughput", T > 0 ? numRecibidos / T : 0, "pkt/s");

        for (auto &kv : flujos) {
            kv.second.hist->record();  // graba count, mean, stddev, min, max e histograma
            recordScalar(("retardoMedio_" + kv.first).c_str(), kv.second.hist->getMean(), "s");
            recordScalar(("paquetes_" + kv.first).c_str(), kv.second.hist->getCount());
        }

        EV << "[SUMIDERO " << getFullName() << "] Recibidos=" << numRecibidos
           << " | Tasa=" << (T > 0 ? numRecibidos / T : 0) << " pkt/s"
           << " | Retardo medio=" << (numRecibidos > 0 ? (sumaRetardos / numRecibidos).dbl() : 0) << " s\n";
    }

  public:
    virtual ~Sumidero() override
    {
        for (auto &kv : flujos) {
            delete kv.second.vec;
            delete kv.second.hist;
        }
    }
};

Define_Module(Conmutador);
Define_Module(Generador);
Define_Module(Sumidero);
