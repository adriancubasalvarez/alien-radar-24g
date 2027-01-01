#include "ld2410c.h"
#include <cstring>

static const uint8_t CAB_MEDIDA[4] = {0xF4, 0xF3, 0xF2, 0xF1};
static const uint8_t FIN_MEDIDA[4] = {0xF8, 0xF7, 0xF6, 0xF5};
static const uint8_t CAB_ORDEN[4] = {0xFD, 0xFC, 0xFB, 0xFA};
static const uint8_t FIN_ORDEN[4] = {0x04, 0x03, 0x02, 0x01};

static uint16_t u16(const uint8_t *p) { return uint16_t(p[0] | (p[1] << 8)); }

void LectorLD2410C::tirar(size_t cuantos)
{
    n -= cuantos;
    memmove(buf, buf + cuantos, n);
}

bool LectorLD2410C::leer_medida(const uint8_t *d, size_t largo)
{
    // tipo, 0xAA, 9 bytes de medida, ..., 0x55, 0x00
    if (largo < 13 || (d[0] != 0x01 && d[0] != 0x02) || d[1] != 0xAA) return false;
    if (d[0] == 0x02 && largo != 13) return false;
    if (d[largo - 2] != 0x55 || d[largo - 1] != 0x00) return false;
    if (d[2] > 3) return false;
    medida.estado = d[2];
    medida.mov_cm = u16(d + 3);
    medida.mov_energia = d[5];
    medida.quieto_cm = u16(d + 6);
    medida.quieto_energia = d[8];
    medida.deteccion_cm = u16(d + 9);
    return true;
}

LectorLD2410C::Suceso LectorLD2410C::recibir(uint8_t b)
{
    // siguiente() nunca deja el buffer lleno: una trama completa cabe siempre
    buf[n++] = b;
    return siguiente();
}

LectorLD2410C::Suceso LectorLD2410C::siguiente()
{
    while (n > 0) {
        const size_t c = n < 4 ? n : 4;
        const bool es_medida = memcmp(buf, CAB_MEDIDA, c) == 0;
        const bool es_orden = memcmp(buf, CAB_ORDEN, c) == 0;
        if (!es_medida && !es_orden) {
            tirar(1);
            sueltos++;
            continue;
        }
        if (n < 6) return NADA;

        const size_t largo = u16(buf + 4);
        if (largo < 4 || largo > MAX_DATOS) {
            danadas++;
            tirar(1);
            continue;
        }
        if (n < largo + 10) return NADA;

        const uint8_t *d = buf + 6;
        const uint8_t *fin = es_medida ? FIN_MEDIDA : FIN_ORDEN;
        bool bien = memcmp(d + largo, fin, 4) == 0;
        if (bien && es_medida) bien = leer_medida(d, largo);
        if (bien && es_orden) bien = d[1] == 0x01;   // las respuestas llevan orden | 0x0100
        if (!bien) {
            danadas++;
            tirar(1);
            continue;
        }
        if (es_orden) {
            respuesta.orden = d[0];
            respuesta.correcta = u16(d + 2) == 0;
            respuesta.largo = largo - 4;
            if (respuesta.largo > sizeof respuesta.datos) respuesta.largo = sizeof respuesta.datos;
            memcpy(respuesta.datos, d + 4, respuesta.largo);
        } else {
            buenas++;
        }
        tirar(largo + 10);
        return es_orden ? RESPUESTA : MEDIDA;
    }
    return NADA;
}

static size_t montar(uint8_t *s, uint8_t orden, const uint8_t *valor, size_t largo)
{
    memcpy(s, CAB_ORDEN, 4);
    s[4] = uint8_t(2 + largo);
    s[5] = 0;
    s[6] = orden;
    s[7] = 0;
    if (largo) memcpy(s + 8, valor, largo);
    memcpy(s + 8 + largo, FIN_ORDEN, 4);
    return 12 + largo;
}

size_t preparar_orden(uint8_t *salida, uint8_t orden) { return montar(salida, orden, nullptr, 0); }

size_t preparar_orden(uint8_t *salida, uint8_t orden, uint16_t valor)
{
    const uint8_t v[2] = {uint8_t(valor), uint8_t(valor >> 8)};
    return montar(salida, orden, v, 2);
}

size_t preparar_orden(uint8_t *salida, uint8_t orden, uint32_t a, uint32_t b, uint32_t c)
{
    const uint32_t valor[3] = {a, b, c};
    uint8_t v[18];
    for (int i = 0; i < 3; i++) {
        v[i * 6] = uint8_t(i);
        v[i * 6 + 1] = 0;
        for (int j = 0; j < 4; j++) v[i * 6 + 2 + j] = uint8_t(valor[i] >> (8 * j));
    }
    return montar(salida, orden, v, sizeof v);
}
