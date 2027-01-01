/** Señales con el LED de color de la placa. Misma idea que la luz de Radio Mundial:
 *  sube de golpe, baja despacio y se corrige el brillo para el ojo.
 *    lejos verde, a media distancia amarillo, muy cerca rojo;
 *    un destello con cada ping y fijo con el tono continuo;
 *    tres destellos azules cada 3 s si el radar no da datos;
 *    apagado sin movimiento, en sigilo o con la opción en NO. */
#pragma once
#include "pasillo.h"

struct Luz {
    uint8_t r, g, b;
    Luz(uint8_t r = 0, uint8_t g = 0, uint8_t b = 0) : r(r), g(g), b(b) {}
    bool operator==(const Luz &o) const { return r == o.r && g == o.g && b == o.b; }
};
Luz luz_led(const Rastro &r, const Ajustes &a, uint32_t ms);
