#include "monitor_rw.hpp"

thread_local int id_hebra = -1;

MonitorRW::MonitorRW(Politica p, bool t) : politica(p), traza_activa(t) {}

bool MonitorRW::puede_entrar_lectura(long turno_propio) const {
    if (escritora_activa) {
        return false;
    }

    switch (politica) {
        case Politica::Lectores:
            return true;

        case Politica::Escritores:
            return escritoras_esperando == 0;

        case Politica::Fifo: {
            //debe ser la primera solicitud aún no admitida de la cola: así las lectoras
            //consecutivas entran juntas, pero respetando el orden de sus turnos
            for (const auto& sol : cola_fifo) {
                if (sol.admitida) {
                    continue;
                }
                return sol.turno == turno_propio;
            }
            return false;
        }
    }
    return false;
}

bool MonitorRW::puede_entrar_escritura(long turno_propio) const {
    if (escritora_activa || lectores_activos > 0) {
        return false;
    }

    switch (politica) {
        case Politica::Lectores:
            return lectores_esperando == 0;

        case Politica::Escritores:
            return true;

        case Politica::Fifo:
            //debe ser la solicitud de menor turno aún en la cola
            return !cola_fifo.empty() && cola_fifo.front().turno == turno_propio;
    }
    return false;
}

void MonitorRW::marcar_admitida_fifo(long turno_propio) {
    if (politica != Politica::Fifo) {
        return;
    }
    for (auto& sol : cola_fifo) {
        if (sol.turno == turno_propio) {
            sol.admitida = true;
            break;
        }
    }
}

void MonitorRW::retirar_fifo_al_salir(Tipo tipo) {
    if (politica != Politica::Fifo) {
        return;
    }
    for (auto it = cola_fifo.begin(); it != cola_fifo.end(); ++it) {
        if (it->tipo == tipo && it->admitida) {
            cola_fifo.erase(it);
            break;
        }
    }
}

void MonitorRW::notificar_segun_politica() {
    switch (politica) {
        case Politica::Lectores:
            if (lectores_esperando > 0) {
                cv_lectores.notify_all();
            } else if (escritoras_esperando > 0) {
                cv_escritores.notify_one();
            }
            break;

        case Politica::Escritores:
            if (escritoras_esperando > 0) {
                cv_escritores.notify_one();
            } else if (lectores_esperando > 0) {
                cv_lectores.notify_all();
            }
            break;

        case Politica::Fifo:
            if (!cola_fifo.empty()) {
                if (cola_fifo.front().tipo == Tipo::Escritora) {
                    cv_escritores.notify_all();
                } else {
                    cv_lectores.notify_all();
                }
            }
            break;
    }
}

void MonitorRW::entrar_lectura() {
    std::unique_lock<std::mutex> lk(m);

    long turno_propio = -1;
    if (politica == Politica::Fifo) {
        turno_propio = siguiente_turno++;
        cola_fifo.push_back({turno_propio, Tipo::Lectora, false});
    }

    //registrar, pide al adquirir el mutex, antes de esperar
    anotar({id_hebra, Tipo::Lectora, Accion::Pide, turno_propio});

    ++lectores_esperando;
    cv_lectores.wait(lk, [&]() {
        return puede_entrar_lectura(turno_propio);
    });
    --lectores_esperando;

    ++lectores_activos;
    marcar_admitida_fifo(turno_propio);
    if (politica == Politica::Fifo) {
        cv_lectores.notify_all();   //la siguiente lectora consecutiva ya puede ser la primera no admitida
    }

    //registrar, entra justo antes de retornar
    anotar({id_hebra, Tipo::Lectora, Accion::Entra, turno_propio});
}

void MonitorRW::salir_lectura() {
    std::unique_lock<std::mutex> lk(m);

    --lectores_activos;
    retirar_fifo_al_salir(Tipo::Lectora);

    //registrar, sale (turno -1 fuera de la admisión)
    anotar({id_hebra, Tipo::Lectora, Accion::Sale, -1});

    notificar_segun_politica();
}

void MonitorRW::entrar_escritura() {
    std::unique_lock<std::mutex> lk(m);

    long turno_propio = -1;
    if (politica == Politica::Fifo) {
        turno_propio = siguiente_turno++;
        cola_fifo.push_back({turno_propio, Tipo::Escritora, false});
    }

    //registrar, pide al adquirir el mutex, antes de esperar
    anotar({id_hebra, Tipo::Escritora, Accion::Pide, turno_propio});

    ++escritoras_esperando;
    cv_escritores.wait(lk, [&]() {
        return puede_entrar_escritura(turno_propio);
    });
    --escritoras_esperando;

    escritora_activa = true;
    marcar_admitida_fifo(turno_propio);

    //registrar, entra justo antes de retornar
    anotar({id_hebra, Tipo::Escritora, Accion::Entra, turno_propio});
}

void MonitorRW::salir_escritura() {
    std::unique_lock<std::mutex> lk(m);

    escritora_activa = false;
    retirar_fifo_al_salir(Tipo::Escritora);

    //registrar, sale (turno -1 fuera de la admisión)
    anotar({id_hebra, Tipo::Escritora, Accion::Sale, -1});

    notificar_segun_politica();
}

std::vector<AnotacionTraza> MonitorRW::obtener_traza() {
    std::unique_lock<std::mutex> lk(m);
    return traza;
}