// ticsw.cc  (apartado 3.4: instrumentado con señales y escalares)
#include <cstdio>
#include <cstring>
#include <omnetpp.h>

using namespace omnetpp;

// ======================= EMISOR (Stop & Wait entre conmutadores) =======================
class TicSW : public cSimpleModule
{
  private:
    simtime_t timeoutVal;
    int longControl = 64;
    int seqActual = 0;

    cMessage *finTx = nullptr;
    cMessage *timerTimeout = nullptr;

    cPacketQueue cola;
    cPacket *pktEnCurso = nullptr;
    bool esperandoAck = false;

    // Datos del paquete en curso (para las estadísticas por paquete)
    simtime_t tLlegadaActual;   // instante en que el paquete entró en el buffer del enlace
    int numTxActual = 0;        // nº de transmisiones del paquete en curso

    // Contadores (se vuelcan como escalares en finish)
    long numRecibidosDeNodo = 0;
    long numEnviadosOrig = 0;
    long numReenviosNack = 0;
    long numReenviosTimeout = 0;
    long numAckRecibidos = 0;
    long numNackRecibidos = 0;

    // Señales (método 2: se declaran en el NED con @signal/@statistic)
    simsignal_t sigOcupacion;      // paquetes en el buffer del enlace (cola + el que espera ACK)
    simsignal_t sigRetardoCola;    // espera desde la llegada hasta la 1ª transmisión
    simsignal_t sigRetardoEnlace;  // desde la llegada hasta recibir el ACK
    simsignal_t sigNumTx;          // transmisiones necesarias por paquete
    simsignal_t sigEnlaceOcupado;  // 1 mientras se transmite, 0 si no -> timeavg = utilización

    void intentaEnviar();
    void transmitirCopiaActual();
    void emitirOcupacion();

  protected:
    virtual void initialize() override;
    virtual void handleMessage(cMessage *msg) override;
    virtual void finish() override;

  public:
    virtual ~TicSW() override
    {
        cancelAndDelete(finTx);
        cancelAndDelete(timerTimeout);
        delete pktEnCurso;
        while (!cola.isEmpty()) {
            delete cola.pop();
        }
    }
};

void TicSW::initialize()
{
    timeoutVal  = par("timeout");
    longControl = par("longControl");

    finTx        = new cMessage("finTx");
    timerTimeout = new cMessage("timerTimeout");

    sigOcupacion     = registerSignal("ocupacionTx");
    sigRetardoCola   = registerSignal("retardoColaTx");
    sigRetardoEnlace = registerSignal("retardoEnlace");
    sigNumTx         = registerSignal("numTxPorPaquete");
    sigEnlaceOcupado = registerSignal("enlaceOcupado");

    // Valores iniciales para que las medias temporales empiecen en 0
    emit(sigOcupacion, 0L);
    emit(sigEnlaceOcupado, false);
}

void TicSW::emitirOcupacion()
{
    long n = cola.getLength() + (esperandoAck ? 1 : 0);
    emit(sigOcupacion, n);
}

void TicSW::handleMessage(cMessage *msg)
{
    if (msg == finTx) {
        emit(sigEnlaceOcupado, false);
        scheduleAt(simTime() + timeoutVal, timerTimeout);
    }
    else if (msg == timerTimeout) {
        if (esperandoAck && pktEnCurso != nullptr) {
            numReenviosTimeout++;
            transmitirCopiaActual();
        }
    }
    else if (msg->arrivedOn("inDatos")) {
        cPacket *pkt = check_and_cast<cPacket *>(msg);
        numRecibidosDeNodo++;
        cola.insert(pkt);
        emitirOcupacion();
        intentaEnviar();
    }
    else {
        cPacket *ctrl = check_and_cast<cPacket *>(msg);

        if (!ctrl->hasBitError()) {
            if (strcmp(ctrl->getName(), "ACK") == 0 && esperandoAck) {
                numAckRecibidos++;
                cancelEvent(timerTimeout);

                // Estadísticas del paquete que acaba de confirmarse
                emit(sigRetardoEnlace, simTime() - tLlegadaActual);
                emit(sigNumTx, (long)numTxActual);

                delete pktEnCurso;
                pktEnCurso = nullptr;
                esperandoAck = false;
                seqActual = 1 - seqActual;

                intentaEnviar();
                emitirOcupacion();
            }
            else if (strcmp(ctrl->getName(), "NACK") == 0) {
                numNackRecibidos++;
                numReenviosNack++;
                cancelEvent(timerTimeout);
                transmitirCopiaActual();
            }
        }
        delete ctrl;
    }
}

void TicSW::intentaEnviar()
{
    if (esperandoAck || cola.isEmpty()) return;

    pktEnCurso = cola.pop();
    pktEnCurso->setKind(seqActual);
    tLlegadaActual = pktEnCurso->getArrivalTime();  // llegada a este buffer
    numTxActual = 0;
    esperandoAck = true;
    numEnviadosOrig++;
    transmitirCopiaActual();
}

void TicSW::transmitirCopiaActual()
{
    if (pktEnCurso == nullptr) return;

    cChannel *canal = gate("out")->getTransmissionChannel();
    if (canal->isBusy()) return;

    cPacket *copia = pktEnCurso->dup();
    send(copia, "out");
    scheduleAt(canal->getTransmissionFinishTime(), finTx);

    numTxActual++;
    if (numTxActual == 1) {
        emit(sigRetardoCola, simTime() - tLlegadaActual);
    }
    emit(sigEnlaceOcupado, true);
}

void TicSW::finish()
{
    // Método 1: escalares grabados directamente en el .sca
    recordScalar("recibidosDeNodo", numRecibidosDeNodo);
    recordScalar("enviadosNuevos", numEnviadosOrig);
    recordScalar("reenviosNack", numReenviosNack);
    recordScalar("reenviosTimeout", numReenviosTimeout);
    recordScalar("ackRecibidos", numAckRecibidos);
    recordScalar("nackRecibidos", numNackRecibidos);
    recordScalar("pendientesFinal", cola.getLength());

    EV << "=== ESTADISTICAS EMISOR (" << getParentModule()->getFullName() << ".tic) ===\n"
       << "Paquetes recibidos del nodo: " << numRecibidosDeNodo << "\n"
       << "Paquetes nuevos enviados:    " << numEnviadosOrig << "\n"
       << "Reenvios por NACK:           " << numReenviosNack << "\n"
       << "Reenvios por TIMEOUT:        " << numReenviosTimeout << "\n"
       << "ACKs recibidos:              " << numAckRecibidos << "\n"
       << "NACKs recibidos:             " << numNackRecibidos << "\n"
       << "Pendientes en cola al final: " << cola.getLength() << "\n";
}

// ======================= RECEPTOR (Stop & Wait entre conmutadores) =======================
class TocSW : public cSimpleModule
{
  private:
    double p_perdida = 0.0;
    int longControl = 64;
    int seqEsperado = 0;

    long numRecibidosTotal = 0;
    long numRecibidosOk = 0;
    long numRecibidosError = 0;
    long numPerdidos = 0;
    long numDuplicados = 0;
    long numAckEnviados = 0;
    long numNackEnviados = 0;

    void enviarControl(const char *tipo);

  protected:
    virtual void initialize() override;
    virtual void handleMessage(cMessage *msg) override;
    virtual void finish() override;
};

void TocSW::initialize()
{
    p_perdida   = par("p_perdida");
    longControl = par("longControl");
}

void TocSW::handleMessage(cMessage *msg)
{
    cPacket *pkt = check_and_cast<cPacket *>(msg);
    numRecibidosTotal++;

    if (pkt->hasBitError()) {
        numRecibidosError++;
        if (uniform(0.0, 1.0) < p_perdida) {
            numPerdidos++;
        }
        else {
            enviarControl("NACK");
        }
        delete pkt;
    }
    else {
        numRecibidosOk++;
        enviarControl("ACK");

        if (pkt->getKind() == seqEsperado) {
            seqEsperado = 1 - seqEsperado;
            send(pkt, "outDatos");
        }
        else {
            numDuplicados++;
            delete pkt;
        }
    }
}

void TocSW::enviarControl(const char *tipo)
{
    cPacket *ctrl = new cPacket(tipo);
    ctrl->setBitLength(longControl);

    if (strcmp(tipo, "ACK") == 0) numAckEnviados++;
    else numNackEnviados++;

    send(ctrl, "out");
}

void TocSW::finish()
{
    recordScalar("recibidosTotal", numRecibidosTotal);
    recordScalar("recibidosOk", numRecibidosOk);
    recordScalar("entregados", numRecibidosOk - numDuplicados);
    recordScalar("duplicados", numDuplicados);
    recordScalar("recibidosError", numRecibidosError);
    recordScalar("perdidos", numPerdidos);
    recordScalar("nackEnviados", numNackEnviados);
    // Tasa de error de trama observada (comparar con 1-(1-ber)^L)
    recordScalar("tasaErrorTrama",
                 numRecibidosTotal > 0 ? (double)numRecibidosError / numRecibidosTotal : 0.0);

    EV << "=== ESTADISTICAS RECEPTOR (" << getParentModule()->getFullName() << ".toc) ===\n"
       << "Paquetes recibidos total:    " << numRecibidosTotal << "\n"
       << "Paquetes correctos:          " << numRecibidosOk << "\n"
       << "  - Entregados al nodo:      " << (numRecibidosOk - numDuplicados) << "\n"
       << "  - Duplicados descartados:  " << numDuplicados << "\n"
       << "Paquetes con error:          " << numRecibidosError << "\n"
       << "  - De ellos, perdidos:      " << numPerdidos << "\n"
       << "  - De ellos, con NACK:      " << numNackEnviados << "\n";
}

Define_Module(TicSW);
Define_Module(TocSW);
