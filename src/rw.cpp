// rw.cpp - Programa principal: parametros, hebras, Registro, invariantes y mediciones (Persona 3).
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <climits>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <vector>
#include <time.h>

#include "control_rw.hpp"
#include "control_atomico_rw.hpp"   // Persona 2: ControlAtomicoRW, FallosAdmision, fallos_hebra
#include "monitor_rw.hpp"
#include "verificador.hpp"

// id_hebra (thread_local) esta definida en monitor_rw.cpp

// R2: registro compartido. Solo se accede dentro del intervalo admitido por el protocolo.
struct Registro {
    long version = 0;
    long doble_version = 0;
};

using Reloj = std::chrono::steady_clock;

struct alignas(64) Resultado {            // uno por hebra (evita falso compartido)
    long ops = 0;
    long long esp_sum_ns = 0;
    long long esp_max_ns = 0;
    long incons = 0;
    FallosAdmision fallos;
};

struct Contexto {
    ControlRW* ctl = nullptr;
    Registro reg;
    long K = 0;
    long dur_lec_us = 0, dur_esc_us = 0;
    // Diagnostico (R2): separado del estado con que la clase decide la admision.
    std::atomic<int> lect_act{0};
    std::atomic<int> esc_act{0};
    std::atomic<int> max_lect{0};
    std::atomic<long> violaciones{0};
    // Compuerta de inicio: todas las hebras arrancan juntas (sin pausas ni espera activa).
    std::mutex gate_m;
    std::condition_variable gate_cv;
    bool gate_abierta = false;
    bool abortar = false;
};

static void pausa(long us) {
    if (us > 0) std::this_thread::sleep_for(std::chrono::microseconds(us));
}

static void trabajo(int id, bool lectora, Contexto& c, Resultado& r) {
    id_hebra = id;
    {
        std::unique_lock<std::mutex> lk(c.gate_m);
        c.gate_cv.wait(lk, [&] { return c.gate_abierta; });
        if (c.abortar) return;
    }
    for (long k = 0; k < c.K; ++k) {
        auto t0 = Reloj::now();
        if (lectora) c.ctl->entrar_lectura(); else c.ctl->entrar_escritura();
        long long esp = std::chrono::duration_cast<std::chrono::nanoseconds>(Reloj::now() - t0).count();
        r.esp_sum_ns += esp;
        r.esp_max_ns = std::max(r.esp_max_ns, esp);

        if (lectora) {
            int n = c.lect_act.fetch_add(1) + 1;
            if (c.esc_act.load() != 0) c.violaciones.fetch_add(1);
            int prev = c.max_lect.load();
            while (prev < n && !c.max_lect.compare_exchange_weak(prev, n)) {}
            long v = c.reg.version;
            long d = c.reg.doble_version;
            if (d != 2 * v) ++r.incons;
            pausa(c.dur_lec_us);
            c.lect_act.fetch_sub(1);
            c.ctl->salir_lectura();
        } else {
            int e = c.esc_act.fetch_add(1) + 1;
            if (e != 1 || c.lect_act.load() != 0) c.violaciones.fetch_add(1);
            c.reg.version++;
            pausa(c.dur_esc_us);   // la pausa expone inconsistencias si la exclusion fallara
            c.reg.doble_version = 2 * c.reg.version;
            c.esc_act.fetch_sub(1);
            c.ctl->salir_escritura();
        }
        ++r.ops;
    }
    r.fallos = fallos_hebra;
}

static bool leer_long(const char* s, long& out) {
    char* fin = nullptr;
    errno = 0;
    long v = std::strtol(s, &fin, 10);
    if (errno != 0 || fin == s || *fin != '\0') return false;
    out = v;
    return true;
}

static double cpu_proceso_s() {
    timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

static const char* CSV_HEADER =
    "modo,politica,L,E,K,dur_lec_us,dur_esc_us,traza,pared_s,creacion_s,cpu_s,max_lect,"
    "version,doble_version,incons,viol,correcto,politica_ok,evidencia,fallo_ocupado,"
    "fallo_esp_escr,fallo_cas,esp_lec_prom_us,esp_lec_max_us,esp_esc_prom_us,esp_esc_max_us";

static int uso(const char* prog) {
    std::fprintf(stderr,
        "Uso: %s <modo: cond|atomic> <politica: lectores|escritores|fifo> <L> <E> <K> "
        "<dur_lec_us> <dur_esc_us> [notraza]\n"
        "  modo atomic solo implementa la politica escritores.\n", prog);
    return 2;
}

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--csv-header") == 0) { std::puts(CSV_HEADER); return 0; }
    if (argc != 8 && argc != 9) return uso(argv[0]);

    // ---- Validacion de parametros (R1) ----
    std::string modo = argv[1], pol_s = argv[2];
    if (modo != "cond" && modo != "atomic") { std::fprintf(stderr, "Error: modo invalido '%s'\n", argv[1]); return uso(argv[0]); }
    Politica pol;
    if (pol_s == "lectores") pol = Politica::Lectores;
    else if (pol_s == "escritores") pol = Politica::Escritores;
    else if (pol_s == "fifo") pol = Politica::Fifo;
    else { std::fprintf(stderr, "Error: politica invalida '%s'\n", argv[2]); return uso(argv[0]); }
    if (modo == "atomic" && pol != Politica::Escritores) {
        std::fprintf(stderr, "Error: el modo atomic solo implementa la politica escritores\n");
        return 2;
    }
    long L, E, K, dl, de;
    if (!leer_long(argv[3], L) || !leer_long(argv[4], E) || !leer_long(argv[5], K) ||
        !leer_long(argv[6], dl) || !leer_long(argv[7], de)) {
        std::fprintf(stderr, "Error: L, E, K y duraciones deben ser enteros\n");
        return 2;
    }
    bool traza_on = true;
    if (argc == 9) {
        if (std::strcmp(argv[8], "notraza") != 0) { std::fprintf(stderr, "Error: parametro opcional invalido '%s'\n", argv[8]); return uso(argv[0]); }
        traza_on = false;
    }
    if (L < 1 || E < 1 || L + E > 1000 || K < 1 || dl < 0 || de < 0) {
        std::fprintf(stderr, "Error: se exige L>=1, E>=1, L+E<=1000, K>=1 y duraciones>=0\n");
        return 2;
    }
    if (K > LONG_MAX / (2 * E) || K > LONG_MAX / (L + E)) {   // 2EK y (L+E)K deben caber en long
        std::fprintf(stderr, "Error: K demasiado grande (2*E*K o (L+E)*K desborda long)\n");
        return 2;
    }
    const bool es_cond = (modo == "cond");
    traza_on = traza_on && es_cond;        // la traza solo existe en el monitor

    // ---- Construccion de la implementacion ----
    std::unique_ptr<MonitorRW> monitor;
    std::unique_ptr<ControlAtomicoRW> atomico;
    Contexto c;
    c.K = K; c.dur_lec_us = dl; c.dur_esc_us = de;
    if (es_cond) { monitor.reset(new MonitorRW(pol, traza_on)); c.ctl = monitor.get(); }
    else         { atomico.reset(new ControlAtomicoRW());        c.ctl = atomico.get(); }

    // ---- Hebras: region de medicion = antes de crear hebras hasta completar los join() ----
    const int N = static_cast<int>(L + E);
    std::vector<Resultado> res(N);
    std::vector<std::thread> hebras;
    hebras.reserve(N);
    bool fallo_creacion = false;

    auto pared0 = Reloj::now();
    double cpu0 = cpu_proceso_s();
    for (int i = 0; i < N; ++i) {
        try {
            hebras.emplace_back(trabajo, i, i < L, std::ref(c), std::ref(res[i]));
        } catch (const std::system_error& ex) {
            std::fprintf(stderr, "Error: no se pudo crear la hebra %d: %s\n", i, ex.what());
            fallo_creacion = true;
            break;
        }
    }
    auto creada = Reloj::now();
    {
        std::lock_guard<std::mutex> lk(c.gate_m);
        c.abortar = fallo_creacion;
        c.gate_abierta = true;
    }
    c.gate_cv.notify_all();
    for (auto& h : hebras) h.join();
    auto pared1 = Reloj::now();
    double cpu1 = cpu_proceso_s();
    if (fallo_creacion) return 1;

    const double pared_s = std::chrono::duration<double>(pared1 - pared0).count();
    const double creacion_s = std::chrono::duration<double>(creada - pared0).count();
    const double cpu_s = cpu1 - cpu0;

    // ---- Agregacion de resultados por hebra ----
    long ops_l = 0, ops_e = 0, incons = 0;
    long long sum_l = 0, sum_e = 0, max_l = 0, max_e = 0;
    FallosAdmision f;
    for (int i = 0; i < N; ++i) {
        const Resultado& r = res[i];
        incons += r.incons;
        f.ocupado += r.fallos.ocupado;
        f.escritoras_esperando += r.fallos.escritoras_esperando;
        f.cas_fallido += r.fallos.cas_fallido;
        if (i < L) { ops_l += r.ops; sum_l += r.esp_sum_ns; max_l = std::max(max_l, r.esp_max_ns); }
        else       { ops_e += r.ops; sum_e += r.esp_sum_ns; max_e = std::max(max_e, r.esp_max_ns); }
    }
    const double prom_l = ops_l ? sum_l / 1000.0 / ops_l : 0.0;
    const double prom_e = ops_e ? sum_e / 1000.0 / ops_e : 0.0;

    // ---- Verificacion final (R2) ----
    const long esp_ver = E * K, esp_dob = 2 * E * K;
    long v_fin = c.reg.version, d_fin = c.reg.doble_version;
    long viol = c.violaciones.load();
    bool correcto = (v_fin == esp_ver) && (d_fin == esp_dob) && incons == 0 && viol == 0 &&
                    ops_l == L * K && ops_e == E * K;

    // ---- Verificador de traza (R6), solo modo cond con traza ----
    bool tiene_pol = false, pol_ok = false;
    long evidencia = -1;
    ResultadoTraza rv;
    if (es_cond && traza_on) {
        std::vector<AnotacionTraza> tr = monitor->obtener_traza();
        rv = verificar_traza(tr, pol);
        tiene_pol = true;
        evidencia = rv.evidencia;
        pol_ok = rv.politica_ok && tr.size() == static_cast<size_t>(3 * (L + E) * K);
        if (const char* ruta = std::getenv("RW_DUMP_TRAZA")) {   // para el anexo del informe
            std::ofstream out(ruta);
            for (size_t i = 0; i < tr.size(); ++i)
                out << i << ' ' << tr[i].hebra << ' ' << (tr[i].tipo == Tipo::Lectora ? 'L' : 'E') << ' '
                    << (tr[i].accion == Accion::Pide ? "Pide" : tr[i].accion == Accion::Entra ? "Entra" : "Sale")
                    << ' ' << tr[i].turno << '\n';
        }
        if (tr.size() != static_cast<size_t>(3 * (L + E) * K))
            std::fprintf(stderr, "Aviso: la traza tiene %zu anotaciones (se esperaban %ld)\n", tr.size(), 3 * (L + E) * K);
    }

    // ---- Resumen ----
    std::printf("modo=%s politica=%s L=%ld E=%ld K=%ld dur_lec_us=%ld dur_esc_us=%ld traza=%s\n",
                modo.c_str(), pol_s.c_str(), L, E, K, dl, de, traza_on ? "SI" : "NO");
    std::printf("operaciones: lecturas=%ld escrituras=%ld\n", ops_l, ops_e);
    std::printf("version_final=%ld (esperado %ld) doble_version_final=%ld (esperado %ld)\n", v_fin, esp_ver, d_fin, esp_dob);
    std::printf("inconsistencias=%ld violaciones_exclusion=%ld lectores_simultaneos_max=%d\n", incons, viol, c.max_lect.load());
    std::printf("tiempo_pared_s=%.6f (creacion_hebras_s=%.6f) tiempo_cpu_s=%.6f\n", pared_s, creacion_s, cpu_s);
    std::printf("espera_lectoras_us:   prom=%.2f max=%.2f\n", prom_l, max_l / 1000.0);
    std::printf("espera_escritoras_us: prom=%.2f max=%.2f\n", prom_e, max_e / 1000.0);
    if (!es_cond)
        std::printf("intentos_fallidos: ocupado=%ld escritoras_esperando=%ld cas_fallido=%ld\n",
                    f.ocupado, f.escritoras_esperando, f.cas_fallido);
    std::printf("correcto=%s\n", correcto ? "SI" : "NO");
    if (tiene_pol) {
        std::printf("politica_ok=%s evidencia=%ld\n", pol_ok ? "SI" : "NO", evidencia);
        if (!rv.politica_ok)
            std::printf("violacion: %s\n", rv.detalle.c_str());
    }
    std::printf("CSV,%s,%s,%ld,%ld,%ld,%ld,%ld,%s,%.6f,%.6f,%.6f,%d,%ld,%ld,%ld,%ld,%s,%s,%ld,%ld,%ld,%ld,%.2f,%.2f,%.2f,%.2f\n",
                modo.c_str(), pol_s.c_str(), L, E, K, dl, de, traza_on ? "SI" : "NO",
                pared_s, creacion_s, cpu_s, c.max_lect.load(), v_fin, d_fin, incons, viol,
                correcto ? "SI" : "NO", tiene_pol ? (pol_ok ? "SI" : "NO") : "NA", evidencia,
                f.ocupado, f.escritoras_esperando, f.cas_fallido, prom_l, max_l / 1000.0, prom_e, max_e / 1000.0);
    return (correcto && (!tiene_pol || pol_ok)) ? 0 : 1;
}