#ifndef MONITOR_RW_HPP
#define MONITOR_RW_HPP

#include "control_rw.hpp"
#include <mutex>
#include <condition_variable>
#include <vector>
#include <list>

class MonitorRW : public ControlRW {
public:
    explicit MonitorRW(Politica p, bool traza_activa = true);  // false <=> "notraza"

    void entrar_lectura() override;
    void salir_lectura() override;
    void entrar_escritura() override;
    void salir_escritura() override;

    std::vector<AnotacionTraza> obtener_traza();

private:
    struct SolicitudFifo {
        long turno;
        Tipo tipo;
        bool admitida;
    };

    Politica politica;
    bool traza_activa;
    std::mutex m;    // mutex del monitor
    std::condition_variable cv_lectores;
    std::condition_variable cv_escritores;
    std::vector<AnotacionTraza> traza;

    //estado privado de admisión
    int lectores_activos = 0;
    int lectores_esperando = 0;
    bool escritora_activa = false;
    int escritoras_esperando = 0;

    //control de orden para Politica::Fifo
    long siguiente_turno = 0;
    std::list<SolicitudFifo> cola_fifo;

    //métodos auxiliares (siempre invocados con mutex m adquirido)
    bool puede_entrar_lectura(long turno_propio) const;
    bool puede_entrar_escritura(long turno_propio) const;
    void marcar_admitida_fifo(long turno_propio);
    void retirar_fifo_al_salir(Tipo tipo);
    void notificar_segun_politica();
    void anotar(const AnotacionTraza& a) { if (traza_activa) traza.push_back(a); }
};

#endif // MONITOR_RW_HPP