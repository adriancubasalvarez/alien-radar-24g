/** Para las pruebas con el móvil: cuenta las pasadas que el radar detecta y
 *  guarda lo que va viendo. No depende de Arduino: se prueba en el ordenador. */
#pragma once
#include <cstdint>

/* Una serie de 10 con un solo toque. Antes de cada pasada espera a que no se mueva
 * nada, para que el gesto de tocar la pantalla no cuente; entonces avisa y mide. */
class Pasadas {
public:
    static const uint32_t VENTANA = 10000;      // ms para detectar una pasada; después, fallada
    static const uint32_t CALMA = 2000;         // ms sin movimiento antes de avisar
    static const int SERIE = 10;
    enum Fase { PARADA, QUIETO, PASA };

    /* Empieza la serie, o la para. Lo ya contado se conserva, salvo que estuviera completa */
    void tocar(uint32_t ms)
    {
        if (fase != PARADA) { fase = PARADA; return; }
        if (total >= SERIE) cero();
        esperar(ms);
    }
    /* Devuelve true en el momento de avisar «pasa» */
    bool avanzar(uint32_t ms, bool mueve, bool datos)
    {
        if (fase == PARADA) return false;
        if (!datos) { esperar(ms); return false; }      // sin radar no se puede dar por fallada
        if (fase == QUIETO) {
            if (mueve) desde = ms;
            if (ms - desde < CALMA) return false;
            fase = PASA;
            desde = ms;
            return true;
        }
        if (mueve) { bien++; suma += ms - desde; ultima = (int)(ms - desde); }
        else if (ms - desde >= VENTANA) ultima = -1;
        else return false;
        if (++total >= SERIE) fase = PARADA;
        else esperar(ms);
        return false;
    }
    void cero() { *this = Pasadas(); }
    int media() const { return bien ? (int)(suma / bien) : 0; }      // ms

    int total = 0, bien = 0;
    int ultima = -2;                            // ms que tardó; -1 no detectada, -2 ninguna todavía
    Fase fase = PARADA;
private:
    void esperar(uint32_t ms) { fase = QUIETO; desde = ms; }
    uint32_t desde = 0, suma = 0;
};

struct Muestra {
    enum { MUEVE = 1, CRUDO = 2, MARCA = 4 };   // en pantalla, según el módulo, y aviso de «pasa»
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
