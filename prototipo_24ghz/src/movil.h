/** Ver el radar en el móvil: red WiFi propia, con contraseña, y una página.
 *  Solo funciona cuando se enciende en Ajustes. El servidor va en otra tarea:
 *  lee una copia de los datos y deja las órdenes en una cola. */
#pragma once
#include "pasadas.h"

struct EstadoMovil {
    uint32_t ms;
    int estado, tendencia, hace, sensibilidad, alcance, modulo, bluetooth;
    float metros, ultimo;
    bool fijo, ingles;
    Pasadas pasadas;
};
/* s0-2 sensibilidad, a0-3 alcance, b0-1 Bluetooth, p empezar o parar la serie, z poner a cero */
struct OrdenMovil { char que; uint8_t valor; };

#define MOVIL_RED "AlienRadar"
bool movil_encender(const char *clave);
void movil_apagar();
int movil_conectados();
void movil_estado(const EstadoMovil &e);
void movil_muestra(const Muestra &m);
bool movil_orden(OrdenMovil &o);        // false si no hay
