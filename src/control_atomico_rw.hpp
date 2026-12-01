#ifndef CONTROL_ATOMICO_RW_HPP
#define CONTROL_ATOMICO_RW_HPP

#include "control_rw.hpp"
#include <atomic>
#include <cstdint>

struct FallosAdmision
{
    long ocupado = 0;
    long escritoras_esperando = 0;
    long cas_fallido = 0;
};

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

    std::atomic<std::uint64_t> estado{0};
};

#endif