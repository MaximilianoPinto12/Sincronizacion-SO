#ifndef CONTROL_ATOMICO_RW_HPP
#define CONTROL_ATOMICO_RW_HPP

#include "control_rw.hpp"
#include <atomic>
#include <cstdint>

// Contadores de intentos fallidos al pedir acceso
struct FallosAdmision
{
    long ocupado = 0;
    long escritoras_esperando = 0;
    long cas_fallido = 0;
};

// Cada hebra tiene su propia copia de contadores
extern thread_local FallosAdmision fallos_hebra;

class ControlAtomicoRW : public ControlRW
{
public:

    void entrar_lectura() override;
    void salir_lectura() override;
    void entrar_escritura() override;
    void salir_escritura() override;

private:
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

    /*
    Formato de la palabra de estado:
    Bits del 0 al 15: lectoras activas
    Bit 16: escritora activa
    Bits 17 al 32: escritoras esperando
    Bits 33 al 63: sin uso

    Con L+E <= 1000, tanto lectoras activas como escritoras esperando
    tienen un máximo de 1000, muy por debajo del límite de 16 bits (equivalente a 65535).
    El campo de escritora activa solo toma valores 0 o 1 por exclusión mutua. 
    */
    std::atomic<std::uint64_t> estado{0};
};

#endif