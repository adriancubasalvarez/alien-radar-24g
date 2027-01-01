/** Instrumento de aproximación: pasillo en líneas finas, panel de medidas y
 *  regla de distancia. Todo lo que se muestra sale del radar o del reloj. */
#include "estilos.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

static const int W = 320, H = 240;
/* Vista del pasillo: x 0-209, y 23-178. Medidas en metros. */
static const int CX = 104, CY = 88, PANEL = 210, ARRIBA = 22, ABAJO = 179;
static const float FOCO = 76, ATRAS = 0.9f, FONDO = 6.0f;
static const float ANCHO = 1.18f, SUELO = 1.0f, TECHO = 0.74f;

namespace { struct Rgb { int r, g, b; }; }
static const Rgb NEGRO = {2, 9, 6}, LINEA = {48, 116, 84}, GRIS = {126, 176, 148}, BLANCO = {236, 255, 240};
static const Rgb VERDE = {70, 255, 100}, ROJO = {255, 92, 72};

static LGFX_Sprite fondo;                   // lo que no cambia se dibuja una sola vez

static float escala(float z) { return FOCO / (z + ATRAS); }
static int suelo_y(float z) { return CY + (int)lroundf(SUELO * escala(z)); }

/* Del fondo (k = 0) al color entero (k = 1) */
static uint32_t color(Rgb c, float k = 1)
{
    return lgfx::color888(NEGRO.r + (int)((c.r - NEGRO.r) * k), NEGRO.g + (int)((c.g - NEGRO.g) * k), NEGRO.b + (int)((c.b - NEGRO.b) * k));
}

static void seccion(LGFX_Sprite &s, float z, uint32_t c)
{
    const float e = escala(z);
    const int x = CX - (int)lroundf(ANCHO * e), y = CY - (int)lroundf(TECHO * e);
    s.drawRect(x, y, 2 * (CX - x) + 1, suelo_y(z) - y + 1, c);
}

static int regla_x(float m) { return 16 + (int)lroundf(m * 48); }

bool preparar_mision()
{
    LGFX_Sprite &s = fondo;
    s.setColorDepth(16);
    s.setPsram(true);
    if (!s.createSprite(W, H)) return false;
    s.fillScreen(color(NEGRO));

    /* Pasillo: una sección por metro y líneas de fuga en el suelo */
    const float e0 = escala(0), e1 = escala(FONDO);
    for (int i = -2; i <= 2; i++) {
        const float m = ANCHO * i / 2;
        s.drawWideLine(CX + m * e0, CY + SUELO * e0, CX + m * e1, CY + SUELO * e1, 0.5f, color(LINEA, abs(i) == 2 ? 0.9f : 0.4f));
    }
    for (int lado = -1; lado <= 1; lado += 2)
        s.drawWideLine(CX + lado * ANCHO * e0, CY - TECHO * e0, CX + lado * ANCHO * e1, CY - TECHO * e1, 0.5f, color(LINEA, 0.6f));
    s.setFont(&fonts::DejaVu9);
    s.setTextDatum(middle_left);
    for (int z = 0; z <= 6; z++) {
        const float k = 1 - z * 0.07f;
        seccion(s, z, color(LINEA, 0.42f * k));
        const int m = (int)lroundf(ANCHO * escala(z));
        s.drawFastHLine(CX - m, suelo_y(z), 2 * m + 1, color(LINEA, k));
        if (z >= 1 && z <= 3) {
            s.setTextColor(color(GRIS));
            s.drawNumber(z, CX + m + 5, suelo_y(z) - 2);
        }
    }

    /* Separadores y rótulos */
    s.drawFastHLine(0, ARRIBA, W, color(LINEA, 0.7f));
    s.drawFastHLine(0, ABAJO, W, color(LINEA, 0.7f));
    s.drawFastVLine(PANEL, ARRIBA, ABAJO - ARRIBA, color(LINEA, 0.7f));
    s.drawFastHLine(PANEL, 83, W - PANEL, color(LINEA, 0.4f));
    s.drawFastHLine(PANEL, 131, W - PANEL, color(LINEA, 0.4f));
    s.setTextColor(color(GRIS));
    s.setTextDatum(top_left);

    /* Regla de 0 a 6 m */
    s.drawFastHLine(regla_x(0), 216, regla_x(6) - regla_x(0) + 1, color(GRIS));
    for (int i = 0; i <= 24; i++)
        s.drawFastVLine(regla_x(i * 0.25f), 216, i % 4 == 0 ? 7 : 3, color(GRIS, i % 4 == 0 ? 1 : 0.6f));
    s.setFont(&fonts::DejaVu9);
    s.setTextDatum(top_center);
    for (int i = 0; i < 6; i++) s.drawNumber(i, regla_x(i), 226);
    s.setTextDatum(top_right);
    s.drawString("6 m", regla_x(6) + 4, 226);
    return true;
}

/* Suma luz verde a un rectángulo sin tapar las líneas que hay debajo */
static void iluminar(LGFX_Sprite &s, int x0, int y0, int x1, int y1, float k)
{
    const int r = (int)lroundf(7 * k), g = (int)lroundf(64 * k), b = (int)lroundf(12 * k);
    uint16_t *buf = (uint16_t *)s.getBuffer();
    for (int y = std::max(y0, ARRIBA + 1); y < std::min(y1, ABAJO); y++)
        for (int x = std::max(x0, 0); x < std::min(x1, PANEL); x++) {
            uint16_t &p = buf[y * W + x];
            const uint16_t v = (uint16_t)(p << 8 | p >> 8);             // el sprite guarda los bytes cambiados
            const uint16_t n = (uint16_t)(std::min(31, (v >> 11) + r) << 11 | std::min(63, ((v >> 5) & 63) + g) << 5 | std::min(31, (v & 31) + b));
            p = (uint16_t)(n << 8 | n >> 8);
        }
}

static void esquinas(LGFX_Sprite &s, float z, uint32_t c)
{
    const float e = escala(z);
    const int x0 = CX - (int)lroundf(ANCHO * e), y0 = CY - (int)lroundf(TECHO * e), x1 = 2 * CX - x0, y1 = suelo_y(z);
    const int l = std::max(3, (int)(0.16f * e));
    for (int i = 0; i < 2; i++) {
        s.drawFastHLine(x0, y0 + i, l, c); s.drawFastHLine(x1 - l + 1, y0 + i, l, c);
        s.drawFastHLine(x0, y1 - i, l, c); s.drawFastHLine(x1 - l + 1, y1 - i, l, c);
        s.drawFastVLine(x0 + i, y0, l, c); s.drawFastVLine(x0 + i, y1 - l + 1, l, c);
        s.drawFastVLine(x1 - i, y0, l, c); s.drawFastVLine(x1 - i, y1 - l + 1, l, c);
    }
}

/* El pasillo se enciende por tramos de medio metro hasta lo que se mueve */
static void activacion(LGFX_Sprite &s, const Rastro &r, uint32_t ms)
{
    const float fin = std::min(r.frente, FONDO), k = r.brillo * (r.continuo ? 1.5f : 1.0f);
    for (float z = 0; z < fin; z += 0.5f) {
        const float z2 = std::min(z + 0.5f, fin), e = escala(z), e2 = escala(z2);
        const float luz = k * (0.10f + 0.16f * z2 / std::max(fin, 0.5f));
        const int x0 = CX - (int)lroundf(ANCHO * e), x1 = 2 * CX - x0 + 1, y0 = CY - (int)lroundf(TECHO * e), y1 = suelo_y(z) + 1;
        const int u0 = CX - (int)lroundf(ANCHO * e2), u1 = 2 * CX - u0 + 1, v0 = CY - (int)lroundf(TECHO * e2), v1 = suelo_y(z2) + 1;
        iluminar(s, x0, y0, x1, v0, luz * 0.7f);
        iluminar(s, x0, v1, x1, y1, luz * 1.3f);            // el suelo, algo más
        iluminar(s, x0, v0, u0, v1, luz);
        iluminar(s, u1, v0, x1, v1, luz);
        if (z > 0) {
            const float a = r.brillo * (0.35f + 0.35f * z / fin);
            if (a < 0.15f) continue;                        // casi apagado: vuelve la línea gris
            seccion(s, z, color(VERDE, a));
            esquinas(s, z, color(VERDE, std::min(1.0f, a + 0.25f)));
        }
    }
    const float p = r.pulso(ms);
    if (p >= 0) seccion(s, std::min(p, FONDO), color(BLANCO, 0.75f));
    const uint32_t c = color(VERDE, r.brillo);            // el plano detectado, más grueso
    const float e = escala(fin);
    const int x = CX - (int)lroundf(ANCHO * e), y = CY - (int)lroundf(TECHO * e);
    for (int i = 0; i < 2; i++) s.drawRect(x - i, y - i, 2 * (CX - x + i) + 1, suelo_y(fin) - y + 1 + 2 * i, c);
}

static void objetivo(LGFX_Sprite &s, const Rastro &r, uint32_t ms)
{
    const float z = std::min(std::max(r.metros, 0.0f), FONDO), e = escala(z), k = r.brillo;
    s.setClipRect(0, ARRIBA + 1, PANEL, ABAJO - ARRIBA - 1);
    activacion(s, r, ms);
    for (const Huella &h : r.huellas) {                     // por dónde ha pasado
        if (!h.ms || ms - h.ms > 1800) continue;
        const float hz = std::min(h.metros, FONDO), a = 1 - (ms - h.ms) / 1800.0f;
        const int m = std::max(2, (int)(0.16f * escala(hz)));
        s.drawFastHLine(CX - m, suelo_y(hz), 2 * m + 1, color(VERDE, 0.8f * a * k));
    }
    const int y = CY + (int)(0.18f * e), l = std::max(6, (int)(0.30f * e)), b = std::max(2, l / 3);
    s.drawFastVLine(CX, y + l, std::max(0, suelo_y(z) - y - l), color(VERDE, 0.5f * k));
    const uint32_t c = color(BLANCO, k);
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sy = -1; sy <= 1; sy += 2) {               // esquinas de la retícula
            const int x0 = CX + sx * l, y0 = y + sy * l;
            s.drawLine(x0, y0, x0 - sx * b, y0, c);
            s.drawLine(x0, y0, x0, y0 - sy * b, c);
        }
    s.fillSmoothCircle(CX, y, std::max(2, (int)(0.06f * e)), color(VERDE, k));
    s.clearClipRect();
}

/* 2.7 -> "2,7" */
static void decimal(char *t, size_t n, const char *formato, float v)
{
    snprintf(t, n, formato, v);
    poner_coma(t);
}

static void panel(LGFX_Sprite &s, const Rastro &r, int hace)
{
    const bool hay = r.brillo > 0;
    const int x = PANEL + 10;
    const bool antes = hace >= 0;               // en tenue, lo último que se movió
    const uint32_t c = hay ? color(BLANCO, 0.2f + 0.8f * r.brillo) : color(GRIS, antes ? 0.75f : 0.6f);
    char t[16] = "--";
    s.setTextDatum(top_left);
    s.setFont(&fonts::DejaVu12);
    s.setTextColor(color(GRIS));
    s.drawString(antes ? txt("ULTIMA", "LAST") : txt("DISTANCIA", "RANGE"), x, 30);
    s.drawString(antes ? txt("HACE", "TIME AGO") : txt("VELOCIDAD", "SPEED"), x, 90);
    s.drawString(txt("ECO", "ECHO"), x, 138);
    s.setTextColor(c);
    if (hay || antes) decimal(t, sizeof t, "%.1f", hay ? r.metros : r.ultimo);
    s.setFont(&fonts::DejaVu40);
    s.drawString(t, x - 2, 42);
    if (hay || antes) {
        s.setFont(&fonts::DejaVu18);
        s.drawString("m", x + 73, 59);
    }

    strcpy(t, "--");
    const bool con_velocidad = hay && r.hay_velocidad;
    if (con_velocidad) decimal(t, sizeof t, "%+.1f", fabsf(r.velocidad) < 0.05f ? 0.0f : r.velocidad);
    if (antes) snprintf(t, sizeof t, "%d s", hace);
    s.setFont(&fonts::DejaVu18);
    s.drawString(t, x, 104);
    if (con_velocidad) {
        s.setFont(&fonts::DejaVu12);
        s.drawString("m/s", x + 56, 109);
    }

    strcpy(t, "--");
    if (hay) snprintf(t, sizeof t, "%d %%", r.eco);
    s.setFont(&fonts::DejaVu12);
    s.setTextDatum(top_right);
    s.drawString(t, 310, 136);
    for (int i = 0; i < 10; i++)
        s.fillRect(x + i * 9, 156, 7, 12, hay && r.eco > i * 10 ? color(VERDE, r.brillo) : color(LINEA, 0.35f));
}

void dibujar_mision(LGFX_Sprite &s, const Rastro &r, uint32_t ms)
{
    memcpy(s.getBuffer(), fondo.getBuffer(), W * H * 2);
    if (r.brillo > 0) objetivo(s, r, ms);
    const int hace = r.hace(ms);
    panel(s, r, hace);

    /* Tiempo desde el encendido */
    char t[16];
    const unsigned seg = ms / 1000;
    snprintf(t, sizeof t, "T+%02u:%02u:%02u", seg / 3600 % 100, seg / 60 % 60, seg % 60);
    s.setFont(&fonts::DejaVu12);
    s.setTextDatum(top_left);
    s.setTextColor(color(BLANCO));
    s.drawString(t, 90, 5);

    /* Estado, con su testigo */
    const bool mueve = r.estado == MOVIMIENTO;
    const Rgb luz = mueve ? VERDE : r.estado == SIN_DATOS ? ROJO : GRIS;
    if (mueve || r.estado == SIN_DATOS) s.fillRect(14, 189, 10, 10, color(luz));
    else s.drawRect(14, 189, 10, 10, color(luz));
    s.setFont(&fonts::DejaVu18);
    s.setTextColor(color(mueve ? BLANCO : luz));
    s.drawString(!mueve ? (r.estado == SIN_DATOS ? txt("SIN DATOS DEL RADAR", "NO RADAR DATA") : r.filtro && r.fijo ? txt("MOV. FIJO FILTRADO", "FIXED MOTION FILTERED") : txt("SIN MOVIMIENTO", "NO MOTION"))
                 : r.tendencia < 0 ? txt("SE ACERCA", "APPROACHING") : r.tendencia > 0 ? txt("SE ALEJA", "MOVING AWAY") : txt("SE MUEVE", "MOVING"), 32, 185);

    if (r.brillo > 0) {
        const int x = regla_x(std::min(r.metros, FONDO));
        s.fillTriangle(x, 215, x - 5, 206, x + 5, 206, color(VERDE, r.brillo));
    }
    if (hace >= 0) {
        const int x = regla_x(std::min(r.ultimo, FONDO));
        s.fillTriangle(x, 215, x - 5, 206, x + 5, 206, color(VERDE, 0.38f));
    }
    if (r.oculto() >= 0) {                      // lo que oculta el filtro: hueca y tenue
        const int x = regla_x(std::min(r.oculto(), FONDO));
        s.drawTriangle(x, 214, x - 5, 206, x + 5, 206, color(GRIS, 0.8f));
    }
}
