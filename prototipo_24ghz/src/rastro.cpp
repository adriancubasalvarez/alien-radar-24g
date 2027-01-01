#include "rastro.h"
#include <algorithm>
#include <cmath>

static const uint32_t MARGEN = 700;     // ms sin movimiento antes de darlo por parado
/* Nadie recorre esto entre dos medidas: es otro eco (en el parque, con sensibilidad Alta, de 6 m a
 * 0,7 m al perder a quien se alejaba). Se cambia de golpe: suavizarlo lo pintaba «acercándose» */
static const float SALTO = 1.5f;        // m
static const float APAGADO = 1500;      // ms que tarda en desaparecer
/* Filtro. Ajustado con medidas/fase2: con estos valores oculta un 1 % del
 * movimiento de personas; con 0,6 m y 20 s ocultaba más de la mitad. */
static const float MISMO_SITIO = 0.4f;          // m: menos que esto no es desplazarse
static const uint32_t ESPERA = 30000;           // ms moviéndose en el mismo sitio para ocultarlo
static const uint32_t ESPERA_CONOCIDO = 10000;  // si ese sitio ya se ocultó hace poco
static const uint32_t MEMORIA = 60000;

void Rastro::olvidar()
{
    cuantas = pos = en_historia = 0;
    tendencia = 0;
    hay_velocidad = false;
}

bool Rastro::es_fijo(uint32_t ms)
{
    if (!hay_ancla || ms - t_visto > 5000 || fabsf(destino - ancla) > MISMO_SITIO) {
        hay_ancla = true;
        ancla = destino;
        t_ancla = ms;
        fijo = false;
    }
    t_visto = ms;
    const bool conocido = hay_zona && ms - t_zona < MEMORIA && fabsf(ancla - zona) < MISMO_SITIO;
    if (ms - t_ancla >= (conocido ? ESPERA_CONOCIDO : ESPERA)) {
        fijo = true;
        hay_zona = true;
        zona = ancla;
        t_zona = ms;
    }
    return filtro && fijo;
}

void Rastro::medida(const Medida &m, uint32_t ms)
{
    hay_medida = true;
    t_medida = ms;
    if (estado == SIN_DATOS) estado = SIN_MOVIMIENTO;

    auto parar = [&] {
        if (estado == MOVIMIENTO && ms - t_mov > MARGEN) {
            estado = SIN_MOVIMIENTO;
            tendencia = 0;
            t_final = ms;
        }
    };
    if (!(m.estado & 1) || (alcance > 0 && m.mov_cm > alcance * 100)) {
        seguidas = 0;
        if (ms - t_visto > 5000) fijo = false;
        parar();
        return;
    }

    if (++seguidas == 1 && brillo <= 0 && !(filtro && fijo)) olvidar();      // empieza un punto nuevo
    const float d = m.mov_cm / 100.0f;
    eco = std::min<int>(m.mov_energia, 100);
    if (d < 7.0f) {
        ultimas[pos] = d;
        pos = (pos + 1) % 5;
        if (cuantas < 5) cuantas++;
        float o[5];
        std::copy(ultimas, ultimas + cuantas, o);
        std::sort(o, o + cuantas);
        destino = o[cuantas / 2];                       // la mediana quita los saltos sueltos
        if (cuantas == 1) metros = destino;
        else if (brillo > 0 && fabsf(destino - metros) > SALTO) {
            metros = destino;
            frente = std::min(frente, metros);
            en_historia = 0;
            tendencia = 0;
            hay_velocidad = false;
        }
    }
    if (es_fijo(ms)) { parar(); return; }
    if (seguidas < (filtro ? 4 : 2)) return;            // una suelta no cuenta
    t_mov = ms;
    if (estado != MOVIMIENTO) {
        if (brillo <= 0) {                              // nace donde está, no donde estaba lo anterior
            metros = destino;
            en_historia = 0;
            hay_velocidad = false;
        }
        estado = MOVIMIENTO;
        if (!hubo_mov || ms - t_final > 8000) pendiente = APARECE;
        hubo_mov = true;
    }
}

void Rastro::avanzar(uint32_t ms)
{
    const uint32_t dt = std::min<uint32_t>(ms - t_antes, 200);
    t_antes = ms;
    if (!hay_medida || (int32_t)(ms - t_medida) > 1000) {
        estado = SIN_DATOS;
        brillo = frente = 0;
        fijo = hay_ancla = false;
        seguidas = 0;
        olvidar();
        return;
    }
    brillo = estado == MOVIMIENTO ? 1.0f : std::max(0.0f, brillo - dt / APAGADO);
    if (brillo <= 0) frente = 0;
    if (estado != MOVIMIENTO) return;

    metros += (destino - metros) * (1 - expf(-(float)dt / 300.0f));
    frente = std::min(metros, frente + dt * 0.0035f);       // se enciende a 3,5 m/s
    ultimo = metros;
    if (ms - t_historia >= 100) {
        t_historia = ms;
        for (int i = 10; i > 0; i--) historia[i] = historia[i - 1];
        historia[0] = metros;
        if (en_historia < 11) en_historia++;
        hay_velocidad = en_historia == 11;
        velocidad = hay_velocidad ? (historia[0] - historia[10]) / ((ms - t_segundo[pos_segundo]) / 1000.0f) : 0;
        t_segundo[pos_segundo] = ms;
        pos_segundo = (pos_segundo + 1) % 10;
        tendencia = velocidad > 0.25f ? 1 : velocidad < -0.25f ? -1 : 0;
    }
    if (ms - t_huella >= 150) {
        t_huella = ms;
        huellas[pos_huella] = {metros, ms};
        pos_huella = (pos_huella + 1) % HUELLAS;
    }
}

int Rastro::hace(uint32_t ms) const
{
    if (!hubo_mov || estado != SIN_MOVIMIENTO || brillo > 0 || oculto() >= 0) return -1;
    const uint32_t s = (ms - t_mov) / 1000;
    return s <= (uint32_t)RECUERDO ? (int)s : -1;
}

Sonido Rastro::sonido(uint32_t ms)
{
    if (estado != MOVIMIENTO) {
        pendiente = CALLAR;
        if (brillo <= 0) continuo = false;      // el tono dura lo mismo que el punto en pantalla
        return CALLAR;
    }
    /* Dos umbrales, para que no entre y salga al rozar el límite */
    continuo = tono_desde > 0 && metros < tono_desde + (continuo ? 0.15f : 0.0f);
    if (pendiente == APARECE) {
        pendiente = CALLAR;
        t_pulso = ms;
        dura_pulso = 1200;                      // deja sitio al aviso
        t_ping = ms + dura_pulso;
        return APARECE;
    }
    if (continuo || (int32_t)(ms - t_ping) < 0) return CALLAR;
    t_pulso = ms;
    dura_pulso = (uint32_t)std::max(130.0f, 60 + 340 * metros);     // más cerca, más seguido
    t_ping = ms + dura_pulso;
    return PING;
}

float Rastro::fuerza(float m)
{
    const float db = std::min(15.0f, std::max(0.0f, 3 * (m - 0.2f)));
    return powf(10, -db / 20);
}

float Rastro::pulso(uint32_t ms) const
{
    if (estado != MOVIMIENTO || continuo || !dura_pulso || ms - t_pulso >= dura_pulso) return -1;
    return frente * (ms - t_pulso) / dura_pulso;
}

float Rastro::destello(uint32_t ms) const
{
    if (brillo <= 0) return 0;
    const float baja = dura_pulso ? expf(-(float)(ms - t_pulso) / 220.0f) : 0;
    return brillo * (continuo ? 1.0f : 0.12f + 0.88f * baja);
}
