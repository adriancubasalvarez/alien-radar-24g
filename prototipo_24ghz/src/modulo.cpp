#include "modulo.h"
#include <cstring>

static const uint32_t PLAZO = 300;      // ms para que conteste a una orden
static const uint32_t REPOSO = 800;     // ms sin más toques antes de aplicar
static const int INTENTOS = 3;

/* NORMAL son los valores que trae el módulo de fábrica, leídos en el de Adrián.
 * BAJA y ALTA son provisionales: falta probarlos detrás de una puerta. */
static const uint8_t ENERGIA[3][ConfigModulo::TRAMOS] = {
    {70, 70, 60, 45, 35, 28, 28, 28, 28},
    {50, 50, 40, 30, 20, 15, 15, 15, 15},
    {35, 35, 28, 20, 14, 11, 11, 11, 11},
};
/* 2, 3, 4 y 6 m. El tramo que corta el límite entra entero; el resto lo quita Rastro */
static const uint8_t FINAL[4] = {2, 3, 5, 8};

uint8_t AjustadorModulo::energia(int sensibilidad, int tramo) { return ENERGIA[sensibilidad][tramo]; }
uint8_t AjustadorModulo::tramo_final(int alcance) { return FINAL[alcance]; }

bool leer_config(const Respuesta &r, ConfigModulo &c)
{
    if (r.orden != 0x61 || !r.correcta || r.largo < 24 || r.datos[0] != 0xAA || r.datos[1] != 8) return false;
    c.alcance_mov = r.datos[2];
    c.alcance_quieto = r.datos[3];
    memcpy(c.mov, r.datos + 4, ConfigModulo::TRAMOS);
    memcpy(c.quieto, r.datos + 13, ConfigModulo::TRAMOS);
    c.espera = uint16_t(r.datos[22] | r.datos[23] << 8);
    return true;
}

void AjustadorModulo::pedir(int sensibilidad, int alcance, uint32_t ms)
{
    sens = sensibilidad;
    alc = alcance;
    cuando = ms + REPOSO;
    por_hacer = true;
    intentos = 0;
    resultado = CAMBIANDO;
}

void AjustadorModulo::respuesta(const Respuesta &r)
{
    if (fase == PARADO || r.orden != esperada) return;
    contestada = true;
    correcta = r.correcta;
    if (r.orden == 0x61) leida = leer_config(r, tiene);
}

bool AjustadorModulo::como_se_quiere() const
{
    return tiene.alcance_mov == FINAL[alc_ahora] && !memcmp(tiene.mov, ENERGIA[sens_ahora], sizeof tiene.mov);
}

size_t AjustadorModulo::enviada(uint8_t orden, size_t largo, uint32_t ms)
{
    esperada = orden;
    contestada = correcta = false;
    t = ms;
    return largo;
}

size_t AjustadorModulo::avanzar(uint32_t ms, uint8_t *o)
{
    if (fase == PARADO) {
        if (!por_hacer || (int32_t)(ms - cuando) < 0) return 0;
        por_hacer = false;
        sens_ahora = sens;
        alc_ahora = alc;
        leida = false;
        fase = ABRIR;
        return enviada(0xFF, preparar_orden(o, 0xFF, 0x0001), ms);
    }
    if (!contestada && ms - t < PLAZO) return 0;

    switch (fase) {
    case ABRIR:
        fase = LEER;
        return enviada(0x61, preparar_orden(o, 0x61), ms);
    case LEER:
        if (!leida || como_se_quiere()) break;
        fase = ALCANCE_MAX;
        if (tiene.alcance_mov != FINAL[alc_ahora]) {
            escritas++;
            return enviada(0x60, preparar_orden(o, 0x60, FINAL[alc_ahora], tiene.alcance_quieto, tiene.espera), ms);
        }
        /* sigue */
    case ALCANCE_MAX:
        fase = TRAMO;
        tramo = 0;
        /* sigue */
    case TRAMO:
        while (tramo < ConfigModulo::TRAMOS && tiene.mov[tramo] == ENERGIA[sens_ahora][tramo]) tramo++;
        if (tramo < ConfigModulo::TRAMOS) {
            const int i = tramo++;
            escritas++;
            return enviada(0x64, preparar_orden(o, 0x64, i, ENERGIA[sens_ahora][i], tiene.quieto[i]), ms);
        }
        leida = false;
        fase = RELEER;
        return enviada(0x61, preparar_orden(o, 0x61), ms);
    case RELEER:
        break;
    default:                                        // CERRAR
        fase = PARADO;
        if (por_hacer) return 0;                    // han vuelto a tocar: se repite
        if (leida && como_se_quiere()) resultado = CONFIRMADO;
        else if (++intentos < INTENTOS) { por_hacer = true; cuando = ms + REPOSO; }
        else resultado = SIN_CONFIRMAR;
        return 0;
    }
    fase = CERRAR;
    return enviada(0xFE, preparar_orden(o, 0xFE), ms);
}
