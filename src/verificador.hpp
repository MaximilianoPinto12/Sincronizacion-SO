#ifndef VERIFICADOR_HPP
#define VERIFICADOR_HPP

#include "control_rw.hpp"
#include <vector>
#include <string>

struct ResultadoTraza {
    bool politica_ok = true;
    long evidencia = 0;
    std::string detalle;
};

ResultadoTraza verificar_traza(const std::vector<AnotacionTraza>& traza, Politica politica);

#endif // VERIFICADOR_HPP