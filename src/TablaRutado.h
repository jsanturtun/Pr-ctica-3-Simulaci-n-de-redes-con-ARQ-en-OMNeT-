#ifndef TABLARUTADO_H_
#define TABLARUTADO_H_

#include <map>
#include <string>
#include <vector>
#include <omnetpp.h>

struct EntradaRuta {
    int puertoSalida;
    double probabilidad;
    double probAcumulada;
};

class TablaRutado
{
  private:
    std::map<int, std::vector<EntradaRuta>> tabla;

    static double parsearNumeroOFraccion(const std::string &token);
    static std::string recortar(const std::string &s);
    void parsearListaSalidas(int puertoEntrada, const std::string &listaStr);

  public:
    TablaRutado() = default;
    explicit TablaRutado(const std::string &configStr);

    void cargarDesdeString(const std::string &configStr);
    int seleccionarPuertoSalida(int puertoEntrada, omnetpp::cComponent *ctx) const;
    bool estaVacia() const { return tabla.empty(); }
};

#endif
