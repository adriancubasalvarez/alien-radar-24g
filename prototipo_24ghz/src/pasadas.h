/** Para las pruebas con el móvil: cuenta las pasadas que el radar detecta y
 *  guarda lo que va viendo. No depende de Arduino: se prueba en el ordenador. */
#pragma once
#include <cstdint>

class Pasadas {
public:
    static const uint32_t VENTANA = 10000;      // ms para detectar una pasada; después, fallada
    /* Con algo ya moviéndose no se puede saber qué se detecta: no se apunta */
    bool marcar(uint32_t ms, bool mueve)
    {
        if (esperando || mueve) return false;
        esperando = true;
        desde = ms;
        return true;
    }
    void avanzar(uint32_t ms, bool mueve)
    {
        if (!esperando) return;
        if (mueve) { bien++; suma += ms - desde; ultima = (int)(ms - desde); }
        else if (ms - desde >= VENTANA) ultima = -1;
        else return;
        total++;
        esperando = false;
    }
    void cero() { *this = Pasadas(); }
    int media() const { return bien ? (int)(suma / bien) : 0; }      // ms

    int total = 0, bien = 0;
    int ultima = -2;                            // ms que tardó; -1 no detectada, -2 ninguna todavía
    bool esperando = false;
private:
    uint32_t desde = 0, suma = 0;
};

struct Muestra {
    enum { MUEVE = 1, CRUDO = 2, MARCA = 4 };   // en pantalla, según el módulo, y «paso ahora»
    uint32_t ms;
    uint16_t cm;                                // lo que da el módulo
    uint8_t eco, avisos, sensibilidad, alcance;
};

/* Las últimas N muestras. Cada una tiene un número que no se repite */
class Registro {
public:
    void usar(Muestra *memoria, uint32_t cuantas) { m = memoria; n = cuantas; total = 0; }
    void anadir(const Muestra &x) { if (m) m[total++ % n] = x; }
    uint32_t primera() const { return total > n ? total - n : 0; }
    bool leer(uint32_t i, Muestra &x) const
    {
        if (!m || i < primera() || i >= total) return false;
        x = m[i % n];
        return true;
    }
    uint32_t total = 0;
private:
    Muestra *m = nullptr;
    uint32_t n = 1;
};
