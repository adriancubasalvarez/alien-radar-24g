#include "pasillo.h"
#include <cstdio>
#include "estilos.h"
#include "movil.h"

bool en_ingles = true;

struct Estilo {
    const char *es, *en;
    bool (*preparar)();
    void (*dibujar)(LGFX_Sprite &, const Rastro &, uint32_t);
};
static const Estilo TABLA[ESTILOS] = {
    {"MISION", "MISSION", preparar_mision, dibujar_mision},
    {"ALIEN", "ALIEN", preparar_alien, dibujar_alien},
};

static const uint32_t FONDO = lgfx::color888(2, 9, 6), CAJA = lgfx::color888(14, 36, 26), BORDE = lgfx::color888(48, 116, 84);
static const uint32_t GRIS = lgfx::color888(126, 176, 148), BLANCO = lgfx::color888(236, 255, 240), VERDE = lgfx::color888(70, 255, 100);
static const int FILA0 = 36, PASO = 41, FILAS = 4;      // filas por página; la quinta cambia de página
static const int PAGINAS = 4;
static const Boton FILA[PAGINAS][FILAS] = {{VOLUMEN, TONO, AVISO, LED}, {FILTRO, ESTILO, BRILLO, BLUETOOTH}, {SENSIBILIDAD, ALCANCE, SESION, RECORD}, {MOVIL, NINGUNO, NINGUNO, NINGUNO}};

bool preparar_pasillo()
{
    for (const Estilo &e : TABLA) if (!e.preparar()) return false;
    return true;
}

static void boton(LGFX_Sprite &s, int x, int y, int w, int h, const char *t, bool activo, uint32_t c = BLANCO)
{
    s.fillRoundRect(x, y, w, h, 3, activo ? VERDE : CAJA);
    s.drawRoundRect(x, y, w, h, 3, activo ? VERDE : BORDE);
    s.setTextDatum(middle_center);
    s.setTextColor(activo ? FONDO : c);
    s.drawString(t, x + w / 2, y + h / 2);
}

static void barra(LGFX_Sprite &s, const Ajustes &a)
{
    s.setFont(&fonts::DejaVu12);
    boton(s, 4, 1, 72, 19, txt("SIGILO", "STEALTH"), a.sigilo);
    boton(s, 188, 1, 82, 19, txt("AJUSTES", "SETTINGS"), false);
    if (a.movil == 1) s.fillSmoothCircle(268, 3, 3, VERDE);     // recuerda que el WiFi está encendido
    const int v = a.volumen_real();
    const uint32_t c = v ? BLANCO : GRIS;
    s.fillRect(284, 8, 4, 7, c);
    s.fillTriangle(286, 11, 293, 4, 293, 18, c);
    for (int i = 0; i < 3; i++) s.fillRect(298 + i * 5, 14 - i * 3, 3, 4 + i * 3, i < v ? c : CAJA);
}

/* 462 -> "7 h 42 min" */
static void duracion(char *t, size_t n, uint32_t minutos)
{
    if (!minutos) snprintf(t, n, "--");
    else if (minutos < 60) snprintf(t, n, "%u min", (unsigned)minutos);
    else snprintf(t, n, "%u h %u min", (unsigned)(minutos / 60), (unsigned)(minutos % 60));
}

/* Primero el QR de la red; cuando el móvil ya está conectado, el de la página */
static void pantalla_movil(LGFX_Sprite &s, const Ajustes &a)
{
    s.fillScreen(FONDO);
    s.setFont(&fonts::DejaVu18);
    s.setTextDatum(middle_left);
    s.setTextColor(BLANCO);
    s.drawString(txt("VER EN EL MOVIL", "SEE ON PHONE"), 12, 16);
    boton(s, 214, 3, 98, 27, txt("VOLVER", "BACK"), false);
    if (a.movil != 1) {
        s.setTextDatum(middle_left);
        s.setTextColor(GRIS);
        s.drawString(a.movil < 0 ? txt("No se ha podido encender", "Could not turn it on") : txt("Encendiendo...", "Starting..."), 12, 110);
        return;
    }
    const bool dentro = a.conectados > 0;
    char t[64] = "http://192.168.4.1";
    if (!dentro) snprintf(t, sizeof t, "WIFI:T:WPA;S:%s;P:%s;;", MOVIL_RED, a.clave);
    s.fillRect(10, 42, 166, 166, 0xFFFFFFu);
    s.qrcode(t, 20, 52, 146, dentro ? 2 : 3);
    const char *const filas[3][2] = {{txt("RED WIFI", "WIFI NETWORK"), MOVIL_RED}, {txt("CONTRASENA", "PASSWORD"), a.clave}, {txt("DESPUES ABRE", "THEN OPEN"), "192.168.4.1"}};
    for (int i = 0; i < 3; i++) {
        s.setTextDatum(top_left);
        s.setFont(&fonts::DejaVu12);
        s.setTextColor(GRIS);
        s.drawString(filas[i][0], 186, 42 + i * 42);
        if (i < 2) s.setFont(&fonts::DejaVu18);
        s.setTextColor(dentro == (i == 2) ? VERDE : BLANCO);        // en verde, lo que toca ahora
        s.drawString(filas[i][1], 186, 56 + i * 42);
    }
    s.setFont(&fonts::DejaVu12);
    boton(s, 186, 175, 126, 33, txt("APAGAR WIFI", "TURN WIFI OFF"), false);
    s.setTextDatum(middle_left);
    s.setTextColor(GRIS);
    s.drawString(dentro ? txt("2. Conectado. Escanea y abre la pagina", "2. Connected. Scan to open the page") : txt("1. Conectate: escanea con la camara", "1. Scan with the camera to connect"), 10, 224);
}

static void pantalla_ajustes(LGFX_Sprite &s, const Ajustes &a)
{
    static const char *const NIVELES[2][4] = {{"NO", "BAJO", "MEDIO", "ALTO"}, {"OFF", "LOW", "MEDIUM", "HIGH"}};
    static const char *const TONO_A[2][4] = {{"NO", "A 0,5 m", "A 1,0 m", "A 1,5 m"}, {"OFF", "AT 0.5 m", "AT 1.0 m", "AT 1.5 m"}};
    static const char *const SENS[2][3] = {{"BAJA", "NORMAL", "ALTA"}, {"LOW", "NORMAL", "HIGH"}};
    static const char *const METROS[4] = {"2 m", "3 m", "4 m", "6 m"};
    const char *const *NIVEL = NIVELES[en_ingles];
    const char *const SIGILOSO = txt("SIGILO", "STEALTH"), *const SI = txt("SI", "ON"), *const NO = txt("NO", "OFF");
    s.fillScreen(FONDO);
    s.setFont(&fonts::DejaVu18);
    s.setTextDatum(middle_left);
    s.setTextColor(BLANCO);
    s.drawString(txt("AJUSTES", "SETTINGS"), 12, 16);
    boton(s, 126, 3, 36, 27, "EN", en_ingles);
    boton(s, 164, 3, 36, 27, "ES", !en_ingles);
    boton(s, 214, 3, 98, 27, txt("VOLVER", "BACK"), false);
    for (int i = 0; i < FILAS; i++) {
        const char *rotulo = "", *valor = "";
        char t[24];
        bool caja = true;                           // false: solo informa
        bool cerrado = false;                       // lo manda el sigilo
        if (FILA[a.pagina][i] == NINGUNO) break;
        switch (FILA[a.pagina][i]) {
        case VOLUMEN: rotulo = txt("Sonido", "Sound"); valor = NIVEL[a.volumen]; cerrado = a.sigilo; break;
        case TONO:    rotulo = txt("Tono continuo", "Steady tone"); valor = TONO_A[en_ingles][a.tono]; break;
        case AVISO:   rotulo = txt("Aviso inicial", "Start alert"); valor = a.aviso ? SI : NO; break;
        case LED:     rotulo = txt("Luz LED", "LED light"); valor = NIVEL[a.led]; cerrado = a.sigilo; break;
        case FILTRO:  rotulo = txt("Filtro", "Filter"); valor = a.filtro ? SI : NO; break;
        case ESTILO:  rotulo = txt("Estilo", "Style"); valor = txt(TABLA[a.estilo].es, TABLA[a.estilo].en); break;
        case BRILLO:  rotulo = txt("Brillo", "Brightness"); valor = NIVEL[a.brillo + 1]; cerrado = a.sigilo; break;
        case BLUETOOTH: rotulo = "Bluetooth"; valor = a.bluetooth == 1 ? SI : a.bluetooth == 0 ? NO : a.bluetooth == 2 ? "..." : "?"; break;
        case SENSIBILIDAD: case ALCANCE: {
            const bool es_sens = FILA[a.pagina][i] == SENSIBILIDAD;
            rotulo = es_sens ? txt("Sensibilidad", "Sensitivity") : txt("Alcance", "Range");
            /* Con «?», el módulo no lo ha confirmado */
            snprintf(t, sizeof t, "%s%s", es_sens ? SENS[en_ingles][a.sensibilidad] : METROS[a.alcance], a.modulo == 2 ? "..." : a.modulo < 0 ? " ?" : "");
            valor = t;
            break;
        }
        case SESION:  rotulo = txt("Ultima sesion", "Last session"); duracion(t, sizeof t, a.ultima); valor = t; caja = false; break;
        case RECORD:
            rotulo = txt("Record", "Longest");
            if (a.borrando) snprintf(t, sizeof t, "%s", txt("BORRAR?", "ERASE?")); else duracion(t, sizeof t, a.record);
            valor = t;
            caja = a.record > 0;
            break;
        case MOVIL:   rotulo = txt("Ver en movil", "See on phone"); valor = a.movil == 1 ? SI : NO; break;
        default: break;
        }
        const int y = FILA0 + i * PASO;
        s.drawFastHLine(0, y - 2, 320, CAJA);
        s.setTextDatum(middle_left);
        s.setTextColor(GRIS);
        s.drawString(rotulo, 12, y + 18);
        if (caja) boton(s, 180, y + 2, 132, 33, cerrado ? SIGILOSO : valor, cerrado);
        else { s.setTextDatum(middle_center); s.setTextColor(BLANCO); s.drawString(valor, 246, y + 18); }
    }
    if (a.pagina == 3) {
        static const char *const AYUDA[2][4] = {{"Crea su propia red WiFi, con contrasena.", "El movil ve la distancia, cuenta las", "pasadas y cambia la sensibilidad.", "Se apaga al reiniciar. Gasta mas bateria."},
                                                {"It makes its own WiFi, with a password.", "Your phone shows the distance, counts", "passes and changes the sensitivity.", "Off after a restart. Uses more battery."}};
        s.setFont(&fonts::DejaVu12);
        s.setTextDatum(middle_left);
        s.setTextColor(GRIS);
        for (int i = 0; i < 4; i++) s.drawString(AYUDA[en_ingles][i], 12, 96 + i * 22);
        s.setFont(&fonts::DejaVu18);
    }
    const int y = FILA0 + FILAS * PASO;
    s.drawFastHLine(0, y - 2, 320, CAJA);
    s.setTextDatum(middle_left);
    s.setTextColor(GRIS);
    char p[8];
    snprintf(p, sizeof p, "%d / %d", a.pagina + 1, PAGINAS);
    s.drawString(p, 12, y + 18);
    boton(s, 180, y + 2, 132, 33, a.pagina == PAGINAS - 1 ? txt("PRIMERA", "FIRST") : txt("MAS", "MORE"), false);
}

void dibujar_pasillo(LGFX_Sprite &s, const Rastro &r, const Ajustes &a, bool en_ajustes, uint32_t ms)
{
    static int antes = -1;
    static uint32_t cambio = 0;
    en_ingles = a.ingles;
    if (en_ajustes) { antes = a.estilo; a.pagina == PAGINA_MOVIL ? pantalla_movil(s, a) : pantalla_ajustes(s, a); return; }
    if (a.estilo != antes) { antes = a.estilo; cambio = ms; }
    TABLA[a.estilo].dibujar(s, r, ms);
    barra(s, a);
    if (cambio && ms - cambio < 1500) {         // nombre del estilo, un momento
        s.setFont(&fonts::DejaVu18);
        boton(s, 100, 104, 120, 32, txt(TABLA[a.estilo].es, TABLA[a.estilo].en), false);
    }
}

Boton boton_en(int x, int y, bool en_ajustes, int pagina)
{
    if (en_ajustes && pagina == PAGINA_MOVIL) return y < 36 && x > 207 ? VOLVER : y > 165 && x > 180 ? APAGAR_MOVIL : NINGUNO;
    if (en_ajustes) {
        if (y < FILA0 - 2) return x > 207 ? VOLVER : x > 120 ? IDIOMA : NINGUNO;
        const int f = (y - FILA0 + 2) / PASO;
        return x <= 160 ? NINGUNO : f < FILAS ? FILA[pagina][f] : PAGINA;
    }
    if (y < 45) return x < 100 ? SIGILO : x > 276 ? VOLUMEN : x > 180 ? AJUSTES : NINGUNO;
    return y > 60 ? ESTILO : NINGUNO;
}

bool pulsar(Boton b, Ajustes &a, bool &en_ajustes)
{
    const bool seguro = a.borrando && b == RECORD;      // cualquier otro toque lo cancela
    a.borrando = false;
    if (a.sigilo && (b == VOLUMEN || b == BRILLO || b == LED)) return false;    // en sigilo no se enciende nada sin querer
    switch (b) {
    case SIGILO:  a.sigilo = !a.sigilo; return true;
    case VOLUMEN: a.volumen = (a.volumen + 1) % 4; return true;
    case TONO:    a.tono = (a.tono + 1) % 4; return true;
    case AVISO:   a.aviso = !a.aviso; return true;
    case ESTILO:  a.estilo = (a.estilo + 1) % ESTILOS; return true;
    case BRILLO:  a.brillo = (a.brillo + 1) % 3; return true;
    case IDIOMA:  a.ingles = !a.ingles; return true;
    case FILTRO:  a.filtro = !a.filtro; return true;
    case LED:     a.led = (a.led + 1) % 4; return true;
    case AJUSTES: en_ajustes = true; a.pagina = 0; return false;
    case SENSIBILIDAD: a.sensibilidad = (a.sensibilidad + 1) % 3; return true;
    case ALCANCE: a.alcance = (a.alcance + 1) % 4; return true;
    case RECORD:
        if (seguro) a.record = 0; else a.borrando = a.record > 0;
        return seguro;
    case MOVIL:   a.quiere_movil = true; a.movil = a.movil == 1; a.pagina = PAGINA_MOVIL; return false;
    case APAGAR_MOVIL: a.quiere_movil = false; a.pagina = 3; return false;
    case PAGINA:  a.pagina = (a.pagina + 1) % PAGINAS; return false;
    case VOLVER:  en_ajustes = false; return false;
    default: return false;
    }
}
