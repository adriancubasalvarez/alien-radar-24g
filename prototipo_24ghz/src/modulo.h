/** Sensibilidad y alcance del LD2410C, que se guardan dentro del propio módulo.
 *  Primero lee lo que tiene, cambia solo lo distinto y vuelve a leer para confirmarlo.
 *  No depende de Arduino ni espera: se prueba también en el ordenador. */
#pragma once
#include "ld2410c.h"

struct ConfigModulo {
    static const int TRAMOS = 9;            // de 0,75 m
    uint8_t alcance_mov = 0, alcance_quieto = 0;    // último tramo que mira
    uint8_t mov[TRAMOS] = {};               // energía que hace falta: menos es más sensible
    uint8_t quieto[TRAMOS] = {};
    uint16_t espera = 0;
};
bool leer_config(const Respuesta &r, ConfigModulo &c);      // respuesta a la orden 0x61

class AjustadorModulo {
public:
    enum Resultado { SIN_CONFIRMAR = -1, CONFIRMADO = 1, CAMBIANDO = 2 };

    void pedir(int sensibilidad, int alcance, uint32_t ms);     // 0..2 y 0..3, como en Ajustes
    bool ocupado() const { return fase != PARADO; }
    bool pendiente() const { return por_hacer; }
    size_t avanzar(uint32_t ms, uint8_t *orden);    // orden que hay que enviar (hasta 30 bytes) o 0
    void respuesta(const Respuesta &r);
    Resultado resultado = SIN_CONFIRMAR;
    int escritas = 0;                               // órdenes que han cambiado algo

    static uint8_t energia(int sensibilidad, int tramo);
    static uint8_t tramo_final(int alcance);

private:
    enum Fase { PARADO, ABRIR, LEER, ALCANCE_MAX, TRAMO, RELEER, CERRAR };
    Fase fase = PARADO;
    ConfigModulo tiene;
    int sens = 1, alc = 3, sens_ahora = 1, alc_ahora = 3, tramo = 0, intentos = 0;
    bool por_hacer = false, contestada = false, correcta = false, leida = false;
    uint8_t esperada = 0;
    uint32_t t = 0, cuando = 0;

    bool como_se_quiere() const;
    size_t enviada(uint8_t orden, size_t largo, uint32_t ms);
};
