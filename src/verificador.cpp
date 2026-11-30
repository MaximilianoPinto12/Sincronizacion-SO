#include "verificador.hpp"
#include <iostream>

ResultadoTraza verificar_traza(const std::vector<AnotacionTraza>& traza, Politica politica) {
    int lectoras_activas = 0;
    int escritoras_activas = 0;
    int lectoras_pendientes = 0;
    int escritoras_pendientes = 0;

    long evidencia = 0;
    long k_entra_fifo = 0;

    for (size_t idx = 0; idx < traza.size(); ++idx) {
        const AnotacionTraza& ev = traza[idx];

        if (ev.accion == Accion::Pide) {
            if (ev.tipo == Tipo::Lectora) {
                if (politica == Politica::Escritores && escritoras_pendientes > 0) {
                    evidencia++;
                }

                if (politica == Politica::Lectores && escritoras_activas == 0) {
                    bool siguiente_es_su_entra =
                        (idx + 1 < traza.size()) &&
                        (traza[idx + 1].accion == Accion::Entra) &&
                        (traza[idx + 1].tipo == Tipo::Lectora) &&
                        (traza[idx + 1].hebra == ev.hebra);

                    if (!siguiente_es_su_entra) {
                        std::string msg = "Anotacion " + std::to_string(idx) +
                                          ": lectora pidio sin escritora activa en politica Lectores "
                                          "y la siguiente anotacion no fue su Entra.";
                        std::cerr << "[VERIFICADOR] " << msg << "\n";
                        return {false, evidencia, msg};
                    }
                }

                lectoras_pendientes++;
            } else {
                escritoras_pendientes++;
            }
        } else if (ev.accion == Accion::Entra) {
            //regla común a todas las políticas
            if (ev.tipo == Tipo::Escritora) {
                if (lectoras_activas > 0 || escritoras_activas > 0) {
                    std::string msg = "Anotacion " + std::to_string(idx) +
                                      ": escritora entro con lectoras o escritora activas.";
                    std::cerr << "[VERIFICADOR] " << msg << "\n";
                    return {false, evidencia, msg};
                }
            } else {
                if (escritoras_activas > 0) {
                    std::string msg = "Anotacion " + std::to_string(idx) +
                                      ": lectora entro con una escritora activa.";
                    std::cerr << "[VERIFICADOR] " << msg << "\n";
                    return {false, evidencia, msg};
                }
            }

            //eeglas especificas e indicador de evidencia
            if (politica == Politica::Lectores) {
                if (ev.tipo == Tipo::Escritora && lectoras_pendientes > 0) {
                    std::string msg = "Anotacion " + std::to_string(idx) +
                                      ": escritora entro existiendo lectoras pendientes.";
                    std::cerr << "[VERIFICADOR] " << msg << "\n";
                    return {false, evidencia, msg};
                }
                if (ev.tipo == Tipo::Lectora && escritoras_pendientes > 0) {
                    evidencia++;
                }
            } else if (politica == Politica::Escritores) {
                if (ev.tipo == Tipo::Lectora && escritoras_pendientes > 0) {
                    std::string msg = "Anotacion " + std::to_string(idx) +
                                      ": lectora entro existiendo escritoras pendientes.";
                    std::cerr << "[VERIFICADOR] " << msg << "\n";
                    return {false, evidencia, msg};
                }
            } else if (politica == Politica::Fifo) {
                if (ev.turno != k_entra_fifo) {
                    std::string msg = "Anotacion " + std::to_string(idx) +
                                      ": orden FIFO infringido; se esperaba turno " +
                                      std::to_string(k_entra_fifo) + " y llego " +
                                      std::to_string(ev.turno) + ".";
                    std::cerr << "[VERIFICADOR] " << msg << "\n";
                    return {false, evidencia, msg};
                }
                k_entra_fifo++;

                if (ev.tipo == Tipo::Lectora && lectoras_activas > 0) {
                    evidencia++;
                }
            }

            if (ev.tipo == Tipo::Lectora) {
                lectoras_pendientes--;
                lectoras_activas++;
            } else {
                escritoras_pendientes--;
                escritoras_activas++;
            }
        } else if (ev.accion == Accion::Sale) {
            if (ev.tipo == Tipo::Lectora) {
                lectoras_activas--;
            } else {
                escritoras_activas--;
            }
        }
    }

    return {true, evidencia, "OK"};
}