#include "TablaRutado.h"
#include <cmath>
#include <sstream>

using namespace omnetpp;

std::string TablaRutado::recortar(const std::string &s)
{
    size_t ini = s.find_first_not_of(" \t\r\n");
    if (ini == std::string::npos) return "";
    size_t fin = s.find_last_not_of(" \t\r\n");
    return s.substr(ini, fin - ini + 1);
}

double TablaRutado::parsearNumeroOFraccion(const std::string &token)
{
    std::string t = recortar(token);
    size_t barra = t.find('/');
    if (barra != std::string::npos) {
        double num = std::stod(t.substr(0, barra));
        double den = std::stod(t.substr(barra + 1));
        if (den == 0.0) {
            throw cRuntimeError("Denominador cero en TablaRutado: %s", t.c_str());
        }
        return num / den;
    }
    return std::stod(t);
}

void TablaRutado::parsearListaSalidas(int puertoEntrada, const std::string &listaStr)
{
    std::vector<EntradaRuta> entradas;
    std::stringstream ss(listaStr);
    std::string item;
    double acum = 0.0;

    while (std::getline(ss, item, ',')) {
        item = recortar(item);
        if (item.empty()) continue;

        size_t dosPuntos = item.find(':');
        if (dosPuntos == std::string::npos) {
            throw cRuntimeError("Formato invalido en entrada de rutado: '%s'", item.c_str());
        }

        int pOut = std::stoi(recortar(item.substr(0, dosPuntos)));
        double prob = parsearNumeroOFraccion(item.substr(dosPuntos + 1));
        if (prob < 0.0) {
            throw cRuntimeError("Probabilidad negativa en TablaRutado: %f", prob);
        }

        acum += prob;
        entradas.push_back({pOut, prob, acum});
    }

    if (!entradas.empty() && std::fabs(acum - 1.0) > 1e-4) {
        EV_WARN << "Aviso en TablaRutado: las probabilidades para entrada "
                << puertoEntrada << " suman " << acum << " (esperado 1.0)\n";
    }

    tabla[puertoEntrada] = std::move(entradas);
}

TablaRutado::TablaRutado(const std::string &configStr)
{
    cargarDesdeString(configStr);
}

void TablaRutado::cargarDesdeString(const std::string &configStr)
{
    tabla.clear();
    std::stringstream ss(configStr);
    std::string bloque;

    while (std::getline(ss, bloque, ';')) {
        bloque = recortar(bloque);
        if (bloque.empty()) continue;

        size_t flecha = bloque.find('>');
        if (flecha != std::string::npos) {
            int pIn = std::stoi(recortar(bloque.substr(0, flecha)));
            parsearListaSalidas(pIn, bloque.substr(flecha + 1));
        } else {
            parsearListaSalidas(-1, bloque);
        }
    }
}

int TablaRutado::seleccionarPuertoSalida(int puertoEntrada, cComponent *ctx) const
{
    auto it = tabla.find(puertoEntrada);
    if (it == tabla.end()) {
        it = tabla.find(-1);
    }
    if (it == tabla.end() || it->second.empty()) {
        throw cRuntimeError("No existe regla de rutado para el puerto de entrada %d", puertoEntrada);
    }

    const auto &entradas = it->second;
    double u = ctx->uniform(0.0, 1.0);

    for (const auto &e : entradas) {
        if (e.probabilidad > 0.0 && u <= e.probAcumulada) {
            return e.puertoSalida;
        }
    }
    for (int i = (int)entradas.size() - 1; i >= 0; --i) {
        if (entradas[i].probabilidad > 0.0) return entradas[i].puertoSalida;
    }
    return entradas.back().puertoSalida;
}
