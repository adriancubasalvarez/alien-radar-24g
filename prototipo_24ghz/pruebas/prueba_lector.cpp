/** Pruebas del lector con las tramas de ejemplo del protocolo de Hi-Link. */
#include "../src/ld2410c.h"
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
    printf(fallos ? "%d FALLOS\n" : "TODO BIEN\n", fallos);
    return fallos != 0;
}
