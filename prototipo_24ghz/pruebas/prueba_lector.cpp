/** Pruebas del lector con las tramas de ejemplo del protocolo de Hi-Link. */
#include "../src/modulo.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using Bytes = std::vector<uint8_t>;
static int fallos = 0;
#define COMPROBAR(x) do { if (!(x)) { printf("FALLO linea %d: %s\n", __LINE__, #x); fallos++; } } while (0)

static const Bytes NORMAL = {0xF4,0xF3,0xF2,0xF1, 0x0D,0x00, 0x02,0xAA,0x02,0x51,0x00,0x00,0x00,0x00,0x3B,0x00,0x00,0x55,0x00,
                             0xF8,0xF7,0xF6,0xF5};
static const Bytes INGENIERIA = {0xF4,0xF3,0xF2,0xF1, 0x23,0x00, 0x01,0xAA,0x03,0x1E,0x00,0x3C,0x00,0x00,0x39,0x00,0x00,0x08,0x08,
                                 0x3C,0x22,0x05,0x03,0x03,0x04,0x03,0x06,0x05,0x00,0x00,0x39,0x10,0x13,
                                 0x06,0x06,0x08,0x04,0x03,0x05,0x55,0x00, 0xF8,0xF7,0xF6,0xF5};
static const Bytes ACK_ACTIVAR = {0xFD,0xFC,0xFB,0xFA, 0x08,0x00, 0xFF,0x01, 0x00,0x00, 0x01,0x00,0x40,0x00, 0x04,0x03,0x02,0x01};

static void meter(LectorLD2410C &l, const Bytes &b, int &medidas, int &respuestas)
{
    for (uint8_t x : b)
        for (auto s = l.recibir(x); s != LectorLD2410C::NADA; s = l.siguiente())
            (s == LectorLD2410C::MEDIDA ? medidas : respuestas)++;
}

/* Módulo de mentira: contesta como dice el protocolo y recuerda lo que se le escribe */
struct Falso {
    uint8_t cfg[24] = {0xAA, 8, 8, 8, 50, 50, 40, 30, 20, 15, 15, 15, 15, 0, 0, 40, 40, 30, 30, 20, 20, 20, 5, 0};
    bool abierto = false, mudo = false, terco = false;
    int leidas = 0;
    Bytes contestar(const uint8_t *o, size_t n)
    {
        if (mudo) return {};
        const uint8_t orden = o[6];
        Bytes d = {orden, 1, 0, 0};
        if (orden == 0xFF) { abierto = true; d.insert(d.end(), {1, 0, 0x40, 0}); }
        else if (!abierto) d[2] = 1;
        else if (orden == 0xFE) abierto = false;
        else if (orden == 0x61) { leidas++; d.insert(d.end(), cfg, cfg + 24); }
        else if (n == 30 && !terco) {
            if (orden == 0x60) { cfg[2] = o[10]; cfg[3] = o[16]; cfg[22] = o[22]; }
            if (orden == 0x64) { cfg[4 + o[10]] = o[16]; cfg[13 + o[10]] = o[22]; }
        }
        Bytes r = {0xFD, 0xFC, 0xFB, 0xFA, uint8_t(d.size()), 0};
        r.insert(r.end(), d.begin(), d.end());
        r.insert(r.end(), {4, 3, 2, 1});
        return r;
    }
};
static uint32_t correr(AjustadorModulo &a, Falso &f, uint32_t &t, uint32_t dura)
{
    LectorLD2410C l;
    Bytes cola;
    uint32_t cuando = 0, ocupado = 0;
    for (const uint32_t fin = t + dura; (int32_t)(fin - t) > 0; t += 5) {
        uint8_t o[32];
        if (const size_t n = a.avanzar(t, o)) { cola = f.contestar(o, n); cuando = t + 20; }
        if (!cola.empty() && (int32_t)(t - cuando) >= 0) {
            for (uint8_t x : cola) for (auto s = l.recibir(x); s != LectorLD2410C::NADA; s = l.siguiente()) if (s == LectorLD2410C::RESPUESTA) a.respuesta(l.respuesta);
            cola.clear();
        }
        if (a.ocupado()) ocupado += 5;
    }
    return ocupado;
}

int main()
{
    {   // ejemplos del documento
        LectorLD2410C l; int m = 0, r = 0;
        meter(l, NORMAL, m, r);
        COMPROBAR(m == 1 && l.medida.estado == 2 && l.medida.mov_cm == 81 && l.medida.quieto_energia == 59);
        meter(l, INGENIERIA, m, r);
        COMPROBAR(m == 2 && l.medida.estado == 3 && l.medida.mov_cm == 30 && l.medida.mov_energia == 60 && l.medida.quieto_energia == 57);
        meter(l, ACK_ACTIVAR, m, r);
        COMPROBAR(r == 1 && l.respuesta.orden == 0xFF && l.respuesta.correcta && l.respuesta.largo == 4);
        COMPROBAR(l.danadas == 0 && l.sueltos == 0);
    }
    {   // empezar a mitad de trama y ruido entre medias
        LectorLD2410C l; int m = 0, r = 0;
        meter(l, Bytes(NORMAL.begin() + 9, NORMAL.end()), m, r);
        meter(l, NORMAL, m, r);
        meter(l, {0x00, 0xF4, 0xF3, 0x12}, m, r);
        meter(l, NORMAL, m, r);
        COMPROBAR(m == 2 && l.sueltos == NORMAL.size() - 9 + 4);
    }
    {   // trama dañada y trama cortada: se pierden ellas, no la siguiente
        LectorLD2410C l; int m = 0, r = 0;
        Bytes mala = NORMAL; mala[17] = 0x54;
        meter(l, mala, m, r);
        COMPROBAR(m == 0 && l.danadas == 1);
        meter(l, Bytes(NORMAL.begin(), NORMAL.begin() + 12), m, r);
        meter(l, NORMAL, m, r);
        COMPROBAR(m == 1);
        Bytes larga = NORMAL; larga[4] = 0xFF;
        meter(l, larga, m, r);
        meter(l, NORMAL, m, r);
        COMPROBAR(m == 2);
    }
    {   // ruido al azar: no debe salirse del buffer ni quedarse bloqueado
        LectorLD2410C l; int m = 0, r = 0;
        srand(1);
        static const uint8_t frecuentes[] = {0xF4,0xF3,0xF2,0xF1,0xFD,0xFC,0xFB,0xFA,0x0D,0x46,0x00,0x55};
        for (int i = 0; i < 2000000; i++)
            meter(l, {uint8_t(rand() % 3 ? frecuentes[rand() % 12] : rand())}, m, r);
        meter(l, Bytes(100, 0x00), m, r);
        const int antes = m;
        meter(l, NORMAL, m, r);
        COMPROBAR(m == antes + 1);
    }
    {   // órdenes iguales a las del documento
        uint8_t s[16];
        const uint8_t activar[] = {0xFD,0xFC,0xFB,0xFA,0x04,0x00,0xFF,0x00,0x01,0x00,0x04,0x03,0x02,0x01};
        const uint8_t leer[] = {0xFD,0xFC,0xFB,0xFA,0x02,0x00,0x61,0x00,0x04,0x03,0x02,0x01};
        COMPROBAR(preparar_orden(s, 0xFF, 1) == sizeof activar && !memcmp(s, activar, sizeof activar));
        COMPROBAR(preparar_orden(s, 0x61) == sizeof leer && !memcmp(s, leer, sizeof leer));
    }
    {   // órdenes con tres parámetros, iguales a las del documento
        uint8_t s[32];
        const uint8_t sens[] = {0xFD,0xFC,0xFB,0xFA,0x14,0x00,0x64,0x00,0,0,3,0,0,0,1,0,0x28,0,0,0,2,0,0x28,0,0,0,0x04,0x03,0x02,0x01};
        COMPROBAR(preparar_orden(s, 0x64, 3, 40, 40) == sizeof sens && !memcmp(s, sens, sizeof sens));
    }
    {   // sensibilidad y alcance
        AjustadorModulo a; Falso f; uint32_t t = 0xFFFFF000u;       // de paso, el reloj da la vuelta
        a.pedir(1, 3, t); correr(a, f, t, 3000);
        COMPROBAR(a.resultado == 1 && a.escritas == 0 && !f.abierto);       // de fábrica: no se escribe nada
        a.pedir(2, 0, t);
        COMPROBAR(a.resultado == 2);
        const uint32_t pausa = correr(a, f, t, 4000);
        COMPROBAR(a.resultado == 1 && a.escritas == 10 && !f.abierto && pausa < 900);   // sin medidas menos de 1 s
        for (int i = 0; i < 9; i++) COMPROBAR(f.cfg[4 + i] == AjustadorModulo::energia(2, i));
        COMPROBAR(f.cfg[2] == 2 && f.cfg[3] == 8 && f.cfg[22] == 5 && f.cfg[15] == 40 && f.cfg[21] == 20);   // lo demás, intacto
        a.pedir(0, 1, t); correr(a, f, t, 850); a.pedir(1, 3, t); correr(a, f, t, 4000);   // se cambia de idea a medias
        const Falso nuevo;
        COMPROBAR(a.resultado == 1 && !memcmp(f.cfg, nuevo.cfg, 24) && !f.abierto);
        f.terco = true; a.pedir(2, 3, t); correr(a, f, t, 9000);
        COMPROBAR(a.resultado == -1 && !f.abierto && !a.ocupado());         // no obedece: se dice
        f.terco = false; f.mudo = true; a.pedir(2, 3, t); correr(a, f, t, 9000);
        COMPROBAR(a.resultado == -1 && !a.ocupado());
        f.mudo = false; a.pedir(2, 3, t); correr(a, f, t, 4000);
        COMPROBAR(a.resultado == 1);
        for (int i = 0; i < 9; i++) COMPROBAR(AjustadorModulo::energia(0, i) > AjustadorModulo::energia(1, i) && AjustadorModulo::energia(1, i) > AjustadorModulo::energia(2, i));
    }
    printf(fallos ? "%d FALLOS\n" : "TODO BIEN\n", fallos);
    return fallos != 0;
}
