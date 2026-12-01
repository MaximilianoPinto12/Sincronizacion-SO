#include "control_atomico_rw.hpp"
#include <thread>

thread_local FallosAdmision fallos_hebra{};

static const std::uint64_t MASK_LECTORAS = 0xFFFFULL;
static const std::uint64_t UN_LECTOR = 1ULL;
static const std::uint64_t BIT_ESCRITORA_ACTIVA = 1ULL << 16;
static const int SHIFT_ESCR_ESPERANDO = 17;
static const std::uint64_t UNA_ESCRITORA_ESPERANDO = 1ULL << SHIFT_ESCR_ESPERANDO;
static const std::uint64_t MASK_ESCR_ESPERANDO = 0xFFFFULL << SHIFT_ESCR_ESPERANDO;

static std::uint64_t lectoras_activas(std::uint64_t s){
    return s & MASK_LECTORAS;
}
static bool escritoras_activa(std::uint64_t s){
    return (s & BIT_ESCRITORA_ACTIVA)!=0;
}
static std::uint64_t escritoras_esperando(std::uint64_t s){
    return (s & MASK_ESCR_ESPERANDO) >> SHIFT_ESCR_ESPERANDO;
}

static std::uint64_t empaquetar(std::uint64_t lectoras, bool esc_activa, std::uint64_t esc_esperando){
    std::uint64_t bit_activa=esc_activa ? BIT_ESCRITORA_ACTIVA:0;
    return lectoras | bit_activa | (esc_esperando << SHIFT_ESCR_ESPERANDO);
}

void ControlAtomicoRW::entrar_lectura()
{
    std::uint64_t actual = estado.load();

    while(1)
    {
        if (escritoras_activa(actual))
        {
            ++fallos_hebra.ocupado;
            std::this_thread::yield();
            actual = estado.load();
            continue;
        }
        if (escritoras_esperando(actual) > 0)
        {
            ++fallos_hebra.escritoras_esperando;
            std::this_thread::yield();
            actual = estado.load();
            continue;
        }
        std::uint64_t nuevo = empaquetar(lectoras_activas(actual)+1,false,escritoras_esperando(actual));
        if (estado.compare_exchange_weak(actual, nuevo))
        {
            return;
        }

        ++fallos_hebra.cas_fallido;
    }
}

void ControlAtomicoRW::salir_lectura()
{
    estado.fetch_sub(UN_LECTOR);
}

void ControlAtomicoRW::entrar_escritura()
{
    estado.fetch_add(UNA_ESCRITORA_ESPERANDO);
    std::uint64_t actual = estado.load();

    while(1) {
        if (escritoras_activa(actual) || lectoras_activas(actual) > 0)
        {
            ++fallos_hebra.ocupado;
            std::this_thread::yield();
            actual = estado.load();
            continue;
        }

        std::uint64_t nuevo = empaquetar(0,true,escritoras_esperando(actual)-1);
        if (estado.compare_exchange_weak(actual, nuevo))
        {
            return;
        }
        ++fallos_hebra.cas_fallido;
    }
}

void ControlAtomicoRW::salir_escritura()
{
    estado.fetch_sub(BIT_ESCRITORA_ACTIVA);
}