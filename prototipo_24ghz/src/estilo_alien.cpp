/** Túnel vivo. Cada píxel guarda su profundidad y su textura; en cada
 *  fotograma solo se calcula cuánta luz hay a cada distancia, así que las
 *  paredes se encienden justo donde está lo que se mueve. */
#include "estilos.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

static const int W = 320, H = 240, CX = 160, CY = 108;
static const float FOCO = 120, ATRAS = 0.9f, FONDO = 6.0f, PASO = 0.75f;
static const float BAJO = 0.30f;            // la criatura flota por debajo del eje
static const int NIVELES = 255;             // profundidades: 0 a 6,35 m
static const float POR_NIVEL = 0.025f;
static const float PI_F = 3.14159265f;

namespace { struct Rgb { float r, g, b; }; }
static const Rgb ACERCA = {255, 50, 150}, ALEJA = {50, 150, 255}, MUEVE = {150, 255, 50};

static uint16_t *mapa = nullptr;            // byte alto: profundidad; bajo: textura

static float escala(float z) { return FOCO / (z + ATRAS); }
static float campana(float x, float ancho) { x /= ancho; return expf(-x * x); }
static Rgb mezcla(Rgb a, Rgb b, float k) { return {a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k}; }

static uint32_t color(Rgb c, float k = 1)
{
    return lgfx::color888((int)(c.r * k), (int)(c.g * k), (int)(c.b * k));
}

/* El sprite guarda RGB565 con los bytes cambiados */
static inline uint16_t girar(uint16_t v) { return (uint16_t)(v << 8 | v >> 8); }

static uint16_t a565(Rgb c)
{
    const int r = std::min(255, (int)c.r), g = std::min(255, (int)c.g), b = std::min(255, (int)c.b);
    return girar((uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3));
}

static void sumar(LGFX_Sprite &s, int x, int y, Rgb c, float k)
{
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    uint16_t &p = ((uint16_t *)s.getBuffer())[y * W + x];
    const uint16_t v = girar(p);
    const int r = std::min(31, (v >> 11) + (int)(c.r * k / 8));
    const int g = std::min(63, ((v >> 5) & 63) + (int)(c.g * k / 4));
    const int b = std::min(31, (v & 31) + (int)(c.b * k / 8));
    p = girar((uint16_t)(r << 11 | g << 5 | b));
}

static void resplandor(LGFX_Sprite &s, int cx, int cy, int radio, Rgb c, float fuerza)
{
    uint16_t *b = (uint16_t *)s.getBuffer();
    const int r2 = radio * radio, inv = 65536 / r2;
    const int cr = (int)(c.r * fuerza), cg = (int)(c.g * fuerza), cb = (int)(c.b * fuerza);
    for (int y = std::max(0, cy - radio); y <= std::min(H - 1, cy + radio); y++)
        for (int x = std::max(0, cx - radio); x <= std::min(W - 1, cx + radio); x++) {
            const int d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy);
            if (d2 >= r2) continue;
            const int f = (r2 - d2) * inv >> 8, k = f * f >> 8;      // 0 a 256
            uint16_t &p = b[y * W + x];
            const uint16_t v = girar(p);
            p = girar((uint16_t)(std::min(31, (v >> 11) + (cr * k >> 11)) << 11
                               | std::min(63, ((v >> 5) & 63) + (cg * k >> 10)) << 5
                               | std::min(31, (v & 31) + (cb * k >> 11))));
        }
}

/* Radio del túnel, en metros, en cada ángulo: óvalo con seis lóbulos */
static float radio_tunel(float a)
{
    const float c = cosf(a) / 1.35f, s = sinf(a) / 0.95f;
    return (1 + 0.07f * cosf(6 * a)) / sqrtf(c * c + s * s);
}

static float textura(float a, float z, float ro)
{
    const float px = (z + ATRAS) / ro;                      // metros de fondo que ocupa un píxel
    const float lejos = std::max(0.0f, 1 - z / 4.5f);       // el detalle fino se pierde al fondo

    /* Escamas en filas alternas */
    const float fila = z / 0.25f, nf = floorf(fila), fv = fila - nf;
    float u = a * 15 / PI_F + (((int)nf & 1) ? 0.5f : 0.0f);
    u = 2 * fabsf(u - floorf(u) - 0.5f);
    const float borde = fv - 0.55f * u * u;
    float v = 46 + lejos * (borde > 0 ? 44 * borde : -30);
    v += 16 * sinf(a * 3 + 1.7f * sinf(z * 1.9f));

    /* Diez nervios que serpentean hacia el fondo */
    const float n = 10, giro = a + 0.16f * sinf(z * 2.3f) + 0.07f * sinf(z * 5.1f);
    float d = giro * n / (2 * PI_F);
    d = fabsf(d - roundf(d)) * 2 * PI_F / n;         // radianes hasta el nervio
    v += 120 * campana(d, std::max(0.022f, 0.8f / ro));

    /* Una costilla luminosa cada 0,75 m: son las marcas de distancia */
    const float k = roundf(z / PASO);
    if (k >= 1 && k <= 8)
        v += (150 + 60 * cosf(30 * a) * lejos) * campana(z - k * PASO, std::max(0.028f, 0.7f * px));
    return v;
}

bool preparar_alien()
{
    if (mapa) return true;
    mapa = (uint16_t *)malloc(W * H * 2);
    if (!mapa) return false;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const float dx = x - CX + 0.5f, dy = y - CY + 0.5f, ro = sqrtf(dx * dx + dy * dy);
            const float a = atan2f(dy, dx);
            const float z = std::max(0.0f, radio_tunel(a) * FOCO / ro - ATRAS);
            int nivel = NIVELES, t = 0;                     // NIVELES: más allá del fondo, negro
            if (z < 6.3f) {
                nivel = (int)(z / POR_NIVEL);
                t = std::min(255, std::max(0, (int)textura(a, z, ro)));
            }
            mapa[y * W + x] = (uint16_t)(nivel << 8 | t);
        }
    return true;
}

static void tunel(LGFX_Sprite &s, const Rastro &r, Rgb viva, uint32_t ms)
{
    static float ent[NIVELES + 1];
    static uint16_t luz[NIVELES + 1];
    static uint8_t tono[NIVELES + 1];
    static uint16_t paleta[16][65];
    const bool mudo = r.estado == SIN_DATOS;
    const float zc = std::min(r.metros, FONDO);

    for (int i = 0; i <= NIVELES; i++) ent[i] = 0;
    if (r.brillo > 0)
        for (int i = 0; i < NIVELES; i++) {
            const float d = i * POR_NIVEL - zc;
            ent[i] = r.brillo * (0.9f * campana(d, 0.10f) + 0.5f * expf(-fabsf(d) / 0.5f));
        }
    if (r.estado == MOVIMIENTO)                             // ondas que recorren las paredes
        for (int o = 0; o < 2; o++) {
            const float f = ((ms + o * 700) % 1400) / 1400.0f;
            for (int lado = -1; lado <= 1; lado += 2) {
                const int c = (int)((zc + lado * 1.6f * f) / POR_NIVEL);
                for (int i = std::max(0, c - 6); i <= std::min(NIVELES - 1, c + 6); i++)
                    ent[i] += 0.6f * (1 - f) * campana(i - c, 2.5f);
            }
        }
    if (r.brillo > 0) {                                     // el túnel se enciende hasta donde está
        const int fin = std::min(NIVELES - 1, (int)(r.frente / POR_NIVEL));
        const float base = r.brillo * (r.continuo ? 0.55f : 0.30f);
        for (int i = 0; i <= fin; i++) ent[i] += base * (0.5f + 0.5f * i / std::max(1, fin));
        const float p = r.pulso(ms);
        if (p >= 0) {
            const int c = (int)(p / POR_NIVEL);
            for (int i = std::max(0, c - 8); i <= std::min(NIVELES - 1, c + 8); i++) ent[i] += 0.6f * campana(i - c, 3.5f);
        }
    }
    for (const Huella &h : r.huellas) {                     // la pared recuerda por dónde pasó
        if (!h.ms || ms - h.ms > 1800) continue;
        const float k = 0.35f * (1 - (ms - h.ms) / 1800.0f);
        const int c = (int)(h.metros / POR_NIVEL);
        for (int i = std::max(0, c - 6); i <= std::min(NIVELES - 1, c + 6); i++) ent[i] += k * campana(i - c, 3);
    }
    for (int i = 0; i < NIVELES; i++) {
        const float z = i * POR_NIVEL, fondo = 1 - z / 7.0f;
        const float cerca = std::min(1.0f, 0.45f + z);      // esquinas oscuras: ahí van los textos
        const float amb = fondo * cerca * (mudo ? 0.45f : 0.68f + 0.16f * sinf(z * 2.4f - ms * 0.0013f));
        luz[i] = (uint16_t)(256 * std::min(1.0f, amb + ent[i] * cerca));
        tono[i] = (uint8_t)(15 * std::min(1.0f, ent[i] / (amb + ent[i] + 0.01f) * 1.3f));
    }
    luz[NIVELES] = 0; tono[NIVELES] = 0;

    const Rgb negro = {3, 1, 9};
    const Rgb medio = mudo ? Rgb{90, 14, 20} : Rgb{66, 26, 132};
    const Rgb alto = mudo ? Rgb{210, 50, 40} : Rgb{40, 225, 205};
    for (int t = 0; t < 16; t++)
        for (int i = 0; i <= 64; i++) {
            const float v = i / 64.0f;
            const Rgb fria = v < 0.4f ? mezcla(negro, medio, v / 0.4f) : mezcla(medio, alto, (v - 0.4f) / 0.6f);
            const Rgb calida = v < 0.65f ? mezcla(negro, viva, v / 0.65f) : mezcla(viva, {255, 255, 255}, (v - 0.65f) / 0.35f);
            paleta[t][i] = a565(mezcla(fria, calida, t / 15.0f));
        }

    /* Tramado de 4 × 4: suaviza los degradados en 16 bits */
    static const uint16_t TRAMA[16] = {0, 512, 128, 640, 768, 256, 896, 384, 192, 704, 64, 576, 960, 448, 832, 320};
    uint16_t *b = (uint16_t *)s.getBuffer();
    const uint16_t *m = mapa;
    for (int y = 0; y < H; y++) {
        const uint16_t *tr = &TRAMA[(y & 3) * 4];
        for (int x = 0; x < W; x++) {
            const uint16_t v = *m++;
            const int z = v >> 8;
            *b++ = paleta[tono[z]][((v & 255) * luz[z] + tr[x & 3]) >> 10];
        }
    }
}

/* Un ojo de luz sujeto a las paredes por filamentos. Al apagarse, se cierra. */
static void criatura(LGFX_Sprite &s, const Rastro &r, Rgb viva, uint32_t ms)
{
    const float z = std::min(std::max(r.metros, 0.1f), FONDO), e = escala(z), k = r.brillo;
    const float cy = CY + BAJO * e;
    const Rgb blanco = {255, 255, 255};

    for (int j = 0; j < 9; j++) {
        const float a = j * 2 * PI_F / 9 + 0.35f * sinf(ms * 0.0007f + j * 1.9f);
        const float ra = radio_tunel(a) * e;
        const float dx = ra * cosf(a), dy = CY + ra * sinf(a) - cy;
        const float largo = std::max(1.0f, sqrtf(dx * dx + dy * dy));
        const int n = std::max(6, (int)(largo / 1.3f));
        for (int i = 0; i < n; i++) {
            const float q = (float)i / n;
            const float onda = 0.20f * e * sinf(q * 8 - ms * 0.007f + j * 2.1f) * q * (1 - q) * 2.2f;
            const int x = (int)(CX + dx * q - dy / largo * onda), y = (int)(cy + dy * q + dx / largo * onda);
            const float pulso = 0.45f + 0.55f * std::max(0.0f, sinf(q * 9 - ms * 0.011f + j));
            const float f = k * pulso * (1 - 0.6f * q);
            sumar(s, x, y, mezcla(viva, blanco, 0.35f), 0.9f * f);
            sumar(s, x + 1, y, viva, 0.45f * f);
            sumar(s, x, y + 1, viva, 0.45f * f);
        }
    }
    resplandor(s, CX, (int)cy, std::min(62, std::max(10, (int)(0.55f * e))), viva, 0.75f * k);

    const uint32_t ciclo = ms % 4300;                       // parpadeo
    const float parpado = ciclo < 240 ? fabsf(ciclo / 120.0f - 1) : 1;
    const float ancho = std::max(5.0f, 0.27f * e), alto = 0.62f * ancho * k * parpado;
    uint16_t *b = (uint16_t *)s.getBuffer();
    for (int y = (int)-alto; y <= (int)alto; y++)
        for (int x = (int)-ancho; x <= (int)ancho; x++) {
            const float u = x / ancho, borde = alto * (1 - u * u);
            const int px = CX + x, py = (int)cy + y;
            if (fabsf((float)y) > borde || py < 0 || py >= H || px < 0 || px >= W) continue;
            const float v = y / (0.62f * ancho), ri = sqrtf(u * u + v * v * 0.4f) / 0.62f;
            Rgb c;
            if (fabsf(u) < 0.13f * (1 - v * v)) c = {4, 0, 10};             // pupila
            else if (ri < 1) {
                const float rayos = 0.75f + 0.25f * sinf(atan2f(v, u) * 14 + ri * 5 - ms * 0.002f);
                c = mezcla(blanco, viva, std::min(1.0f, ri * 1.5f));
                c = {c.r * rayos, c.g * rayos, c.b * rayos};
            } else c = {viva.r * 0.28f, viva.g * 0.28f, viva.b * 0.28f};
            b[py * W + px] = a565(c);
        }
    for (int x = (int)-ancho; x <= (int)ancho; x++) {       // línea de los párpados
        const float u = x / ancho, h = alto * (1 - u * u);
        sumar(s, CX + x, (int)(cy - h), blanco, 0.9f * k);
        sumar(s, CX + x, (int)(cy + h), blanco, 0.6f * k);
    }
}

/* Alfabeto propio: trazos entre los nueve puntos de una rejilla de 3 × 3 */
static void runa(LGFX_Sprite &s, int n, int x, int y, int lado, uint32_t c)
{
    static const char *const TRAZOS[8] = {"1784", "013476", "024657", "162642", "03582174", "20461578", "18354602", "0486132657"};
    const int p = lado / 2;
    for (const char *t = TRAZOS[n & 7]; t[0] && t[1]; t += 2) {
        const int a = t[0] - '0', b = t[1] - '0';
        s.drawLine(x + (a % 3) * p, y + (a / 3) * p, x + (b % 3) * p, y + (b / 3) * p, c);
    }
    s.fillRect(x + ((n * 5) % 3) * p, y + ((n * 7 + 1) % 3) * p, 2, 2, c);
}

static void contorno(LGFX_Sprite &s, const char *t, int x, int y, uint32_t c)
{
    s.setTextColor(0x000000u);
    s.drawString(t, x - 1, y); s.drawString(t, x + 2, y);
    s.drawString(t, x, y - 1); s.drawString(t, x + 1, y + 2);
    s.setTextColor(c);
    s.drawString(t, x, y); s.drawString(t, x + 1, y);       // trazo algo más grueso
}

/* El texto llega en runas y se va traduciendo, letra a letra */
static void traducir(LGFX_Sprite &s, const char *t, int x, int y, Rgb c, uint32_t ms)
{
    static const char *antes = nullptr;
    static uint32_t desde = 0;
    if (t != antes) { antes = t; desde = ms; }
    const int hechas = (int)((ms - desde) / 35);
    char l[2] = {0, 0};
    for (int i = 0; t[i]; i++) {
        l[0] = t[i];
        if (i < hechas) {
            contorno(s, l, x, y, color(c));
        } else if (t[i] != ' ') {
            runa(s, (int)(ms / 60) + i * 3, x + 1, y + 6, 10, color(c, 0.8f));
        }
        x += t[i] == ' ' ? 9 : s.textWidth(l) + 1;
    }
}

/* Ocho runas, una por tramo de 0,75 m; se enciende la del tramo ocupado */
static void regla(LGFX_Sprite &s, const Rastro &r, Rgb viva, int hace)
{
    const int activa = r.brillo > 0 ? std::min(7, (int)(r.metros / PASO)) : -1;
    for (int i = 0; i < 8; i++) {
        const int x = 49 + i * 30, y = 217;
        if (i == activa) {
            resplandor(s, x + 6, y + 6, 17, viva, 0.6f * r.brillo);
            runa(s, i, x, y, 12, color(mezcla({70, 120, 140}, {255, 255, 255}, r.brillo)));
        } else if (hace >= 0 && i == std::min(7, (int)(r.ultimo / PASO))) {     // lo último que se movió
            resplandor(s, x + 6, y + 6, 14, {90, 170, 190}, 0.35f);
            runa(s, i, x, y, 12, color({150, 205, 215}));
        } else runa(s, i, x, y, 12, color({80, 145, 165}));
    }
    if (r.oculto() >= 0)                        // lo que oculta el filtro: un marco tenue
        s.drawRoundRect(44 + std::min(7, (int)(r.oculto() / PASO)) * 30, 212, 23, 23, 4, color({120, 180, 190}));
    s.setFont(&fonts::DejaVu12);
    s.setTextColor(color({120, 180, 190}));
    s.setTextDatum(middle_right);
    s.drawString("0", 38, 224);
    s.setTextDatum(middle_left);
    s.drawString("6 m", 286, 224);
}

void dibujar_alien(LGFX_Sprite &s, const Rastro &r, uint32_t ms)
{
    static Rgb viva = MUEVE;                                // cambia de color poco a poco
    if (r.estado == MOVIMIENTO) viva = mezcla(viva, r.tendencia < 0 ? ACERCA : r.tendencia > 0 ? ALEJA : MUEVE, 0.2f);

    tunel(s, r, viva, ms);
    if (r.brillo > 0) criatura(s, r, viva, ms);
    const int hace = r.hace(ms);
    regla(s, r, viva, hace);

    s.setTextDatum(top_left);
    if (r.brillo > 0) {
        char t[16];
        snprintf(t, sizeof t, "%.1f m", r.metros);
        poner_coma(t);
        s.setFont(&fonts::Orbitron_Light_32);
        contorno(s, t, 10, 28, color({255, 255, 255}, 0.15f + 0.85f * r.brillo));
    }
    s.setFont(&fonts::Orbitron_Light_24);
    if (r.estado == MOVIMIENTO)
        traducir(s, r.tendencia < 0 ? txt("SE ACERCA", "APPROACHING") : r.tendencia > 0 ? txt("SE ALEJA", "MOVING AWAY") : txt("SE MUEVE", "MOVING"), 10, 64, mezcla(viva, {255, 255, 255}, 0.25f), ms);
    else if (r.brillo <= 0)
        traducir(s, r.estado == SIN_DATOS ? txt("SIN DATOS", "NO DATA") : r.filtro && r.fijo ? txt("FILTRADO", "FILTERED") : txt("SIN MOVIMIENTO", "NO MOTION"), 10, 30,
                 r.estado == SIN_DATOS ? Rgb{255, 120, 100} : Rgb{120, 215, 210}, ms);
    if (hace >= 0) {
        char m[12], t[48];
        snprintf(m, sizeof m, "%.1f m", r.ultimo);
        poner_coma(m);
        snprintf(t, sizeof t, txt("Ultimo: %s, hace %d s", "Last: %s, %d s ago"), m, hace);
        s.setFont(&fonts::DejaVu12);
        contorno(s, t, 12, 60, color({165, 190, 200}));
    }
}
