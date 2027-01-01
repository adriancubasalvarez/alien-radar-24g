/** «El pasillo»: la distancia se ve como profundidad. 320 × 240, 16 bits.
 *  Aquí está lo común a todos los estilos: barra de arriba, ajustes y botones. */
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "rastro.h"

enum Boton { NINGUNO, SIGILO, AJUSTES, VOLUMEN, TONO, AVISO, ESTILO, BRILLO, FILTRO, LED, IDIOMA, BLUETOOTH, SENSIBILIDAD, ALCANCE, SESION, RECORD, MOVIL, APAGAR_MOVIL, PAGINA, VOLVER };
static const int ESTILOS = 2;
static const int PAGINA_MOVIL = 4;       // la del código QR; no sale con MAS

struct Ajustes {
    bool ingles = true;         // arranca en inglés
    int volumen = 2;            // 0 (mudo) a 3
    int tono = 1;               // tono continuo: 0 no, y a menos de 0,5, 1 o 1,5 m
    bool aviso = true;          // golpe grave al empezar el movimiento
    int estilo = 0;
    int brillo = 1;             // 0 a 2
    bool filtro = true;         // oculta lo que se mueve sin cambiar de sitio
    int sensibilidad = 1;       // 0 baja, 1 la de fábrica, 2 alta
    int alcance = 3;            // 2, 3, 4 o 6 m
    int led = 1;                // luz de color: 0 (apagada) a 3
    bool sigilo = false;        // sin sonido y a oscuras; no cambia lo demás

    /* No se guardan */
    int pagina = 0;             // de la pantalla de ajustes
    int bluetooth = -1;         // el del módulo: 1 encendido, 0 apagado, 2 cambiando, -1 no se sabe

    int modulo = -1;            // sensibilidad y alcance: 1 confirmados, 2 cambiando, -1 sin confirmar
    uint32_t ultima = 0, record = 0;    // minutos encendido: la vez anterior y la más larga
    bool quiere_movil = false;  // red WiFi para ver el radar en el móvil; siempre arranca apagada
    int movil = 0;              // 1 encendida, 0 apagada, -1 no ha podido
    int conectados = 0;
    char clave[10] = "";        // contraseña de la red, distinta en cada placa
    bool borrando = false;      // un toque más en el récord lo borra

    float alcance_m() const { static const float M[4] = {2, 3, 4, 0}; return M[alcance]; }     // 0: todo
    float tono_desde() const { return tono * 0.5f; }
    int volumen_real() const { return sigilo ? 0 : volumen; }
    int brillo_real() const { static const int N[3] = {50, 170, 255}; return sigilo ? 8 : N[brillo]; }
};

bool preparar_pasillo();         // una vez, antes de dibujar; false si falta memoria
void dibujar_pasillo(LGFX_Sprite &s, const Rastro &r, const Ajustes &a, bool en_ajustes, uint32_t ms);
Boton boton_en(int x, int y, bool en_ajustes, int pagina = 0);
bool pulsar(Boton b, Ajustes &a, bool &en_ajustes);     // true si hay algo que guardar
