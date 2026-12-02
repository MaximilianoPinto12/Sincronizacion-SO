Tarea 2 - Sistemas Operativos 2026: Lectores y escritores
=========================================================

Archivos
  src/control_rw.hpp            interfaz ControlRW, enums, AnotacionTraza
  src/monitor_rw.{hpp,cpp}      Parte I: MonitorRW (mutex + condition_variable, 3 politicas, traza)
  src/verificador.{hpp,cpp}     verificar_traza()
  src/control_atomico_rw.{hpp,cpp}  Parte II: ControlAtomicoRW (atomic<uint64_t> + CAS)
  src/rw.cpp                    programa principal (hebras, Registro, invariantes, mediciones)
  Makefile
  scripts/                      run_e1.sh, run_e2.sh, resumen.py
  stubs/                        version provisoria de la Parte II (solo desarrollo; no se entrega)

Compilar (g++ con soporte C++17, Linux)
  make          genera ./rw
  make tsan     genera ./rw_tsan con ThreadSanitizer (apoyo; no prueba correccion)
  make clean

Ejecutar
  ./rw <modo> <politica> <L> <E> <K> <dur_lec_us> <dur_esc_us> [notraza]
    modo     : cond (mutex + variables de condicion) | atomic (atomicos + CAS)
    politica : lectores | escritores | fifo       (atomic solo admite escritores)
    L, E     : lectoras y escritoras (>=1, L+E<=1000);  K: operaciones por hebra
    dur_*_us : trabajo simulado en microsegundos (>=0)
    notraza  : desactiva la traza (solo para mediciones E2)
  Ejemplos:
    ./rw cond escritores 6 2 100 200 500
    ./rw atomic escritores 6 2 100 200 500
    ./rw cond escritores 6 2 100 200 500 notraza
  Codigo de salida: 0 si correcto=SI (y politica_ok=SI cuando hay traza), 1 si no, 2 si parametros invalidos.
  RW_DUMP_TRAZA=archivo.txt vuelca la traza (para el anexo del informe).
  ./rw --csv-header imprime las columnas de la linea "CSV," que emite cada ejecucion.

Reproducir resultados
  make
  scripts/run_e1.sh                                    # -> resultados/e1/e1.csv (+ logs)
  scripts/run_e2.sh                                    # -> resultados/e2/e2.csv
  python3 scripts/resumen.py resultados/e2/e2.csv      # promedios de 5 ejecuciones
  (variables: BIN=./rw REPS=5 OUT=carpeta)

Notas de medicion
  - Region medida: desde antes de crear las hebras hasta completar todos los join();
    el tiempo de creacion de hebras se informa aparte.
  - Todas las hebras arrancan juntas tras una compuerta (mutex + condition_variable en rw.cpp).
  - Tiempo de CPU: clock_gettime(CLOCK_PROCESS_CPUTIME_ID), incluye todas las hebras.
  - Tiempo de espera: desde la llamada a entrar_*() hasta que el metodo retorna.