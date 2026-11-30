#ifndef CONTROL_RW_HPP
#define CONTROL_RW_HPP

#include <vector>

//identificador lógico por hebra (requerido para la traza en R6)
extern thread_local int id_hebra;

enum class Politica {
    Lectores,
    Escritores,
    Fifo
};

enum class Tipo {
    Lectora,
    Escritora
};

enum class Accion {
    Pide,
    Entra,
    Sale
};

struct AnotacionTraza {
    int hebra;      // identificador lógico de la hebra
    Tipo tipo;
    Accion accion;
    long turno;     // turno FIFO; -1 en las otras políticas
};

class ControlRW {
public:
    virtual ~ControlRW() = default;
    virtual void entrar_lectura() = 0;
    virtual void salir_lectura() = 0;
    virtual void entrar_escritura() = 0;
    virtual void salir_escritura() = 0;
};

#endif // CONTROL_RW_HPP