/** Lector de las tramas del LD2410C.
 *  Escrito a partir de «HLK-LD2410C Serial communication protocol V1.00» (Hi-Link).
 *  No depende de Arduino: se prueba también en el ordenador. */
#pragma once
#include <cstddef>
#include <cstdint>

struct Medida {
    uint8_t estado = 0;          // 0 nadie, 1 movimiento, 2 quieto, 3 los dos
    uint16_t mov_cm = 0;
    uint8_t mov_energia = 0;     // 0..100
    uint16_t quieto_cm = 0;
    uint8_t quieto_energia = 0;  // 0..100
    uint16_t deteccion_cm = 0;
};

struct Respuesta {
    uint8_t orden = 0;
    bool correcta = false;
    uint8_t datos[64] = {};      // lo que sigue al resultado
    size_t largo = 0;
};

class LectorLD2410C {
public:
    enum Suceso { NADA, MEDIDA, RESPUESTA };

    Suceso recibir(uint8_t b);   // un byte del puerto serie
    Suceso siguiente();          // lo que quede pendiente; llamar hasta NADA

    Medida medida;
    Respuesta respuesta;
    uint32_t buenas = 0;         // tramas de medida correctas
    uint32_t danadas = 0;        // cabecera correcta y contenido no
    uint32_t sueltos = 0;        // bytes fuera de una trama

private:
    static constexpr size_t MAX_DATOS = 70;
    uint8_t buf[MAX_DATOS + 10] = {};
    size_t n = 0;

    void tirar(size_t cuantos);
    bool leer_medida(const uint8_t *d, size_t largo);
};

/** Prepara una orden sin parámetros o con uno de 2 bytes. Devuelve su tamaño. */
size_t preparar_orden(uint8_t *salida, uint8_t orden);
size_t preparar_orden(uint8_t *salida, uint8_t orden, uint16_t valor);
/** Con tres parámetros numerados de 4 bytes (órdenes 0x60 y 0x64). Ocupa 30 bytes. */
size_t preparar_orden(uint8_t *salida, uint8_t orden, uint32_t a, uint32_t b, uint32_t c);
