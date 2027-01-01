/** Convierte las medidas del radar en un punto que se mueve con suavidad.
 *  Solo cuenta lo que se mueve: al pararse, el punto se apaga.
 *  El LD2410C solo da distancia: aquí no se inventa ninguna dirección. */
#pragma once
#include "ld2410c.h"

enum Estado { SIN_DATOS, SIN_MOVIMIENTO, MOVIMIENTO };
enum Sonido { CALLAR, PING, APARECE };

struct Huella { float metros; uint32_t ms; };

class Rastro {
public:
    static const int HUELLAS = 20;

    void medida(const Medida &m, uint32_t ms);
    void avanzar(uint32_t ms);          // llamar en cada fotograma
    /* Filtro: oculta lo que se mueve mucho rato sin cambiar de sitio (ventiladores,
     * cortinas) y los destellos sueltos. No sabe si algo está vivo. */
    bool filtro = false;
    bool fijo = false;                  // ahora mismo se está ocultando algo así
    float oculto() const { return filtro && fijo ? ancla : -1; }    // metros de lo que oculta el filtro; -1 si nada
    float alcance = 0;                  // metros; no cuenta lo que pase de aquí. 0 = sin límite
    float tono_desde = 0.5f;            // metros; 0 = sin tono continuo
    bool continuo = false;              // tan cerca que los pings se unen en un tono
    /* Fuerza del sonido, de 0 a 1: lejos tenue, cerca fuerte (3 dB por metro) */
    static float fuerza(float m);
    float nivel_tono() const { return continuo ? brillo * brillo * fuerza(metros) : 0; }    // se apaga con el punto
    Sonido sonido(uint32_t ms);         // qué toca sonar ahora

    Estado estado = SIN_DATOS;
    float brillo = 0;                   // 1 en movimiento; baja a 0 al pararse
    float metros = 0;                   // distancia suavizada
    float frente = 0;                   // hasta dónde se ha encendido el pasillo, en metros
    float pulso(uint32_t ms) const;     // metros por donde va el pulso del último ping; -1 si no hay
    float destello(uint32_t ms) const;  // luz de 0 a 1: salta con cada ping y baja despacio
    float velocidad = 0;                // m/s, media del último segundo; negativa si se acerca
    bool hay_velocidad = false;         // hace falta un segundo de movimiento
    int eco = 0;                        // fuerza de la señal que da el módulo, 0 a 100
    int tendencia = 0;                  // -1 se acerca, +1 se aleja
    /* Último movimiento visto: no dice que siga ahí. Segundos que hace, o -1 si no toca enseñarlo */
    static const int RECUERDO = 60;
    int hace(uint32_t ms) const;
    float ultimo = 0;                   // metros
    Huella huellas[HUELLAS] = {};       // ms = 0: hueco vacío

private:
    float ultimas[5] = {};
    int cuantas = 0, pos = 0;
    float destino = 0;
    uint32_t t_medida = 0, t_mov = 0, t_antes = 0, t_historia = 0, t_huella = 0, t_ping = 0, t_final = 0;
    uint32_t t_pulso = 0, dura_pulso = 0;
    int seguidas = 0;
    bool hay_medida = false, hubo_mov = false;
    float historia[11] = {};
    uint32_t t_segundo[10] = {};        // cuándo se tomaron las diez últimas
    int pos_segundo = 0;
    int en_historia = 0, pos_huella = 0;
    Sonido pendiente = CALLAR;

    float ancla = 0, zona = 0;          // sitio donde está ahora y último sitio ocultado
    uint32_t t_ancla = 0, t_visto = 0, t_zona = 0;
    bool hay_ancla = false, hay_zona = false;

    void olvidar();
    bool es_fijo(uint32_t ms);
};
