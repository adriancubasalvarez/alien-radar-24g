/** Prueba en el PC: lógica del punto con medidas simuladas, repetición de las
 *  medidas reales y dibujo de las pantallas en pruebas/salida. */
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include "../src/luz.h"
#include "../src/pasadas.h"

static int fallos = 0;
#define COMPROBAR(x) do { if (!(x)) { printf("FALLO linea %d: %s\n", __LINE__, #x); fallos++; } } while (0)

static Medida hacer(int estado, float m)
{
    Medida x;
    x.estado = estado;
    x.mov_cm = x.quieto_cm = (uint16_t)lroundf(m * 100);
    x.mov_energia = 80;
    return x;
}

struct Cuenta { int pings = 0, avisos = 0; };
static Cuenta correr(Rastro &r, uint32_t &t, float seg, int estado, float m0, float m1)
{
    Cuenta c;
    const uint32_t ini = t, dura = (uint32_t)(seg * 1000);
    for (; t < ini + dura; t += 50) {
        const float k = (float)(t - ini) / dura;
        if (t % 100 == 0) r.medida(hacer(estado, m0 + (m1 - m0) * k), t);
        r.avanzar(t);
        const Sonido s = r.sonido(t);
        c.pings += s == PING;
        c.avisos += s == APARECE;
    }
    return c;
}

static void guardar(LGFX_Sprite &s, const std::string &nombre)
{
    FILE *f = fopen(("pruebas/salida/" + nombre + ".ppm").c_str(), "wb");
    fprintf(f, "P6 320 240 255\n");
    for (int y = 0; y < 240; y++)
        for (int x = 0; x < 320; x++) {
            auto c = s.readPixelRGB(x, y);
            const uint8_t p[3] = {c.r, c.g, c.b};
            fwrite(p, 1, 3, f);
        }
    fclose(f);
}

int main()
{
    std::filesystem::create_directories("pruebas/salida");
    LGFX_Sprite s;
    s.setColorDepth(16);
    if (!s.createSprite(320, 240) || !preparar_pasillo()) return 1;
    /* Varios fotogramas, para que el texto y el color terminen de cambiar */
    auto foto = [&](const Rastro &r, int v, uint32_t t, const char *n) {
        for (int e = 0; e < ESTILOS; e++) {
            for (int i = 0; i < 100; i++) { Ajustes a; a.estilo = e; a.volumen = v; dibujar_pasillo(s, r, a, false, t + i * 20); }
            guardar(s, std::to_string(e) + "_" + n);
            for (int i = 0; i < 100; i++) { Ajustes a; a.ingles = false; a.estilo = e; a.volumen = v; dibujar_pasillo(s, r, a, false, t + 2000 + i * 20); }
            guardar(s, "es_" + std::to_string(e) + "_" + n);
        }
    };

    {   // sin módulo, nadie, y una persona que se acerca, se para y se va
        Rastro r; uint32_t t = 1000;
        r.avanzar(t);
        COMPROBAR(r.estado == SIN_DATOS && r.brillo == 0);
        foto(r, 2, t, "1_sin_datos");
        correr(r, t, 2, 0, 0, 0);
        COMPROBAR(r.estado == SIN_MOVIMIENTO && r.sonido(t) == CALLAR);
        correr(r, t, 5, 2, 2, 2);                           // alguien quieto: no se ve ni suena
        COMPROBAR(r.estado == SIN_MOVIMIENTO && r.brillo == 0);
        foto(r, 2, t, "2_sin_movimiento");
        Cuenta lejos = correr(r, t, 4, 3, 4.5f, 2.4f);
        COMPROBAR(r.estado == MOVIMIENTO && r.tendencia == -1 && r.brillo == 1 && lejos.avisos == 1);
        COMPROBAR(r.hay_velocidad && fabsf(r.velocidad + 0.525f) < 0.1f && r.eco == 80);   // 2,1 m en 4 s
        COMPROBAR(fabsf(r.metros - 2.4f) < 0.35f);
        foto(r, 2, t, "3_se_acerca");
        Cuenta cerca = correr(r, t, 4, 1, 1.2f, 0.7f);
        COMPROBAR(!r.continuo);
        COMPROBAR(cerca.pings > lejos.pings && cerca.avisos == 0);
        foto(r, 0, t, "4_cerca_mudo");
        Cuenta pegado = correr(r, t, 3, 1, 0.6f, 0.3f);     // muy cerca: tono continuo
        COMPROBAR(r.continuo && pegado.pings < 14);
        COMPROBAR(correr(r, t, 1, 1, 0.3f, 0.3f).pings == 0 && r.continuo);
        for (float m = 0; m < 6.5f; m += 0.1f) COMPROBAR(Rastro::fuerza(m) >= Rastro::fuerza(m + 0.1f) && Rastro::fuerza(m) > 0.15f);
        COMPROBAR(Rastro::fuerza(0.2f) == 1 && Rastro::fuerza(5) < 0.25f);
        COMPROBAR(r.nivel_tono() > 0.9f);
        float nivel = 1;                                    // al parar baja poco a poco, sin saltos
        for (int i = 0; i < 30; i++) {
            correr(r, t, 0.05f, 2, 0.3f, 0.3f);
            COMPROBAR(r.nivel_tono() <= nivel + 0.002f && nivel - r.nivel_tono() < 0.08f);
            nivel = r.nivel_tono();
        }
        COMPROBAR(r.continuo && r.brillo > 0 && nivel < 0.6f);              // una pausa corta no lo corta
        correr(r, t, 1.5f, 2, 0.3f, 0.3f);
        COMPROBAR(!r.continuo && r.brillo == 0);            // al desaparecer el punto, calla
        correr(r, t, 1, 1, 0.3f, 0.3f);
        correr(r, t, 1, 1, 0.58f, 0.58f);
        COMPROBAR(r.continuo);                              // al rozar el límite no se corta
        correr(r, t, 2, 1, 0.8f, 0.8f);
        COMPROBAR(!r.continuo);
        Cuenta para = correr(r, t, 1.6f, 2, 0.6f, 0.6f);    // se para: se va apagando
        COMPROBAR(r.estado == SIN_MOVIMIENTO && r.brillo > 0.1f && r.brillo < 0.8f && para.pings <= 3 && !r.continuo);
        foto(r, 2, t, "5_apagandose");
        Cuenta quieto = correr(r, t, 2, 2, 0.6f, 0.6f);
        COMPROBAR(r.brillo == 0 && quieto.pings == 0);
        correr(r, t, 3, 1, 0.8f, 4.5f);
        COMPROBAR(r.tendencia == 1);
        foto(r, 3, t, "6_se_aleja");
        correr(r, t, 11, 0, 0, 0);
        COMPROBAR(r.estado == SIN_MOVIMIENTO && r.brillo == 0);
        COMPROBAR(correr(r, t, 2, 1, 3, 3).avisos == 1);
        t += 2000; r.avanzar(t);
        COMPROBAR(r.estado == SIN_DATOS && r.brillo == 0 && r.sonido(t) == CALLAR);
    }
    {   // una medida suelta de movimiento y un salto suelto de distancia no cuentan
        Rastro r; uint32_t t = 1000;
        correr(r, t, 1, 2, 2, 2);
        r.medida(hacer(1, 2), t); r.avanzar(t);
        COMPROBAR(r.estado == SIN_MOVIMIENTO && r.brillo == 0);
        t += 100;
        correr(r, t, 1, 1, 2, 2);
        r.medida(hacer(1, 6), t); r.avanzar(t);
        COMPROBAR(fabsf(r.metros - 2) < 0.05f);
    }
    {   // filtro: lo que no se desplaza se oculta; quien anda, no
        Rastro r; r.filtro = true; uint32_t t = 1000;
        correr(r, t, 1, 0, 0, 0);
        correr(r, t, 0.2f, 1, 2, 2);                        // destello suelto
        correr(r, t, 1, 0, 0, 0);
        COMPROBAR(r.brillo == 0);
        correr(r, t, 15, 1, 2, 2);
        COMPROBAR(r.brillo == 1 && !r.fijo && r.oculto() < 0);
        correr(r, t, 20, 1, 2.1f, 1.9f);                     // ventilador
        COMPROBAR(r.fijo && r.brillo == 0 && r.sonido(t) == CALLAR && fabsf(r.oculto() - 2) < 0.2f);
        foto(r, 2, t, "7_filtrado");
        COMPROBAR(correr(r, t, 30, 1, 2, 2).pings == 0 && r.brillo == 0);
        correr(r, t, 1.5f, 1, 3.6f, 3.4f);                  // alguien pasa más lejos
        COMPROBAR(!r.fijo && r.oculto() < 0 && r.brillo == 1 && fabsf(r.metros - 3.45f) < 0.2f);
        correr(r, t, 3, 1, 3.4f, 1.0f);                     // y cruza por delante del ventilador
        COMPROBAR(!r.fijo && r.brillo == 1);
        correr(r, t, 14, 1, 2, 2);                          // queda el ventilador: ya lo conoce
        COMPROBAR(r.fijo && r.brillo == 0);
        for (int i = 0; i < 10; i++) { correr(r, t, 4, 1, 1, 4); COMPROBAR(r.brillo == 1); correr(r, t, 4, 1, 4, 1); COMPROBAR(r.brillo == 1); }
        r.filtro = false; correr(r, t, 40, 1, 2, 2);
        COMPROBAR(r.brillo == 1 && r.oculto() < 0);         // sin filtro se ve todo
    }
    {   // parque, 1-1-2027: se aleja hasta 6 m y el eco salta a 0,7 m. No se acerca nadie
        for (float pausa : {0.0f, 0.9f}) {          // seguido, o mientras el punto se apaga
            Rastro r; uint32_t t = 1000;
            correr(r, t, 5, 1, 1, 6);
            COMPROBAR(r.tendencia == 1 && r.metros > 5.2f);
            if (pausa > 0) correr(r, t, pausa, 0, 0, 0);
            bool acerca = false, medio = false;
            for (int i = 0; i < 15; i++) {
                correr(r, t, 0.1f, 1, 0.7f, 0.7f);
                acerca |= r.tendencia == -1 || (r.hay_velocidad && r.velocidad < -0.5f);
                medio |= r.metros > 0.9f && r.metros < 5;
            }
            COMPROBAR(!acerca && !medio && fabsf(r.metros - 0.7f) < 0.1f && r.frente <= r.metros);
        }
    }
    {   // último movimiento: tenue, mudo y se borra al minuto
        Rastro r; uint32_t t = 1000;
        correr(r, t, 2, 0, 0, 0); COMPROBAR(r.hace(t) < 0);
        correr(r, t, 3, 1, 3.0f, 2.7f); COMPROBAR(r.hace(t) < 0);
        correr(r, t, 1, 2, 2.7f, 2.7f); COMPROBAR(r.hace(t) < 0 && r.brillo > 0);
        COMPROBAR(correr(r, t, 11.5f, 2, 2.7f, 2.7f).pings == 0);
        COMPROBAR(r.hace(t) == 12 && fabsf(r.ultimo - 2.7f) < 0.15f && r.sonido(t) == CALLAR);
        foto(r, 2, t, "8_ultimo");
        Rastro z = r; z.avanzar(t + 1500); COMPROBAR(z.estado == SIN_DATOS && z.hace(t + 1500) < 0);
        correr(r, t, 47, 0, 0, 0); COMPROBAR(r.hace(t) >= 58);
        correr(r, t, 3, 0, 0, 0); COMPROBAR(r.hace(t) < 0);
    }
    {   // alcance: lo que está más lejos no cuenta
        Rastro r; r.alcance = 2; uint32_t t = 1000;
        correr(r, t, 1, 0, 0, 0);
        COMPROBAR(correr(r, t, 5, 1, 3, 3).pings == 0 && r.brillo == 0 && r.estado == SIN_MOVIMIENTO && r.hace(t) < 0);
        correr(r, t, 2, 1, 1.5f, 1.5f); COMPROBAR(r.estado == MOVIMIENTO && fabsf(r.metros - 1.5f) < 0.1f);
        correr(r, t, 3, 1, 3, 3); COMPROBAR(r.brillo == 0);
        r.alcance = 0; correr(r, t, 2, 1, 5, 5); COMPROBAR(r.estado == MOVIMIENTO);
    }
    {   // pasadas contadas desde el móvil
        Pasadas p;
        COMPROBAR(!p.avanzar(0, true, true) && p.total == 0);                // sin tocar no cuenta nada
        p.tocar(1000); COMPROBAR(p.fase == Pasadas::QUIETO);
        COMPROBAR(!p.avanzar(1500, true, true) && !p.avanzar(3400, false, true) && p.total == 0);    // el gesto de tocar no cuenta
        COMPROBAR(p.avanzar(3500, false, true) && p.fase == Pasadas::PASA);
        COMPROBAR(!p.avanzar(3600, false, true) && p.total == 0);
        p.avanzar(4400, true, true); COMPROBAR(p.total == 1 && p.bien == 1 && p.ultima == 900 && p.fase == Pasadas::QUIETO);
        p.avanzar(6000, true, true); COMPROBAR(p.total == 1);                 // sigue andando: es la misma
        COMPROBAR(p.avanzar(8000, false, true));
        p.avanzar(17999, false, true); COMPROBAR(p.total == 1);
        p.avanzar(18000, false, true); COMPROBAR(p.total == 2 && p.bien == 1 && p.ultima == -1 && p.media() == 900);
        COMPROBAR(p.avanzar(20000, false, true)); p.avanzar(20100, false, false);
        COMPROBAR(p.total == 2 && p.fase == Pasadas::QUIETO);                 // se va el radar: se repite
        p.tocar(21000); COMPROBAR(p.fase == Pasadas::PARADA && p.total == 2);
        uint32_t t = 0xFFFFF000u;                                             // y el reloj da la vuelta
        p.tocar(t);
        for (int i = 0; i < 8; i++) { t += 2000; COMPROBAR(p.avanzar(t, false, true)); t += 300; p.avanzar(t, true, true); }
        COMPROBAR(p.total == 10 && p.bien == 9 && p.fase == Pasadas::PARADA && p.media() == (900 + 8 * 300) / 9);
        COMPROBAR(!p.avanzar(t + 5000, true, true) && p.total == 10);
        p.tocar(t); COMPROBAR(p.total == 0 && p.fase == Pasadas::QUIETO);     // otra serie
        p.cero(); COMPROBAR(p.total == 0 && p.media() == 0 && p.fase == Pasadas::PARADA);
        Registro g; Muestra memoria[5], m;
        g.anadir({}); COMPROBAR(g.total == 0 && !g.leer(0, m));
        g.usar(memoria, 5);
        for (uint32_t i = 0; i < 12; i++) { Muestra q = {}; q.ms = i; g.anadir(q); }
        COMPROBAR(g.total == 12 && g.primera() == 7 && !g.leer(6, m) && !g.leer(12, m) && g.leer(7, m) && m.ms == 7 && g.leer(11, m) && m.ms == 11);
    }
    {   // luz
        Rastro r; Ajustes a; a.led = 3; uint32_t t = 3000;
        r.avanzar(t);
        COMPROBAR(luz_led(r, a, 3000).b == 255 && luz_led(r, a, 3300).b == 0 && luz_led(r, a, 5000).b == 0);
        correr(r, t, 2, 0, 0, 0); COMPROBAR(luz_led(r, a, t) == Luz());
        auto brillante = [&](float m) { Luz x; for (int i = 0; i < 80; i++) { correr(r, t, 0.05f, 1, m, m); const Luz l = luz_led(r, a, t); if (l.r + l.g > x.r + x.g) x = l; } return x; };
        const Luz lejos = brillante(4), medio = brillante(2), cerca = brillante(0.4f);
        COMPROBAR(lejos.g > 120 && lejos.r == 0 && medio.g > 120 && medio.r > 120 && cerca.r > 240 && cerca.g == 0);
        correr(r, t, 1, 1, 0.4f, 0.4f);
        COMPROBAR(r.continuo && luz_led(r, a, t) == cerca);      // fija con el tono
        a.led = 1; COMPROBAR(luz_led(r, a, t).r < 30 && luz_led(r, a, t).r > 0);
        a.led = 0; COMPROBAR(luz_led(r, a, t) == Luz());
        a.led = 3; a.sigilo = true; COMPROBAR(luz_led(r, a, t) == Luz());
        a.sigilo = false; correr(r, t, 4, 0, 0, 0); COMPROBAR(luz_led(r, a, t) == Luz());
    }
    {   // todas las distancias: no se sale del dibujo
        Rastro r; uint32_t t = 1000;
        for (float d = 0; d < 7; d += 0.1f) {
            correr(r, t, 0.4f, 1, d, d);
            for (int e = 0; e < ESTILOS; e++) { Ajustes a; a.estilo = e; dibujar_pasillo(s, r, a, false, t); }
        }
    }
    for (int e = 0; e < ESTILOS; e++) {   // activación del túnel, paso a paso
        Rastro r; uint32_t t = 1000; Ajustes a; a.estilo = e;
        auto ver = [&](int n) { for (int i = 0; i < 30; i++) dibujar_pasillo(s, r, a, false, t); guardar(s, "act" + std::to_string(e) + std::to_string(n)); };
        correr(r, t, 2, 0, 0, 0);
        COMPROBAR(r.frente == 0 && r.pulso(t) < 0);
        correr(r, t, 0.35f, 1, 3.5f, 3.5f); COMPROBAR(r.frente > 0 && r.frente < 1.5f); ver(1);
        correr(r, t, 0.4f, 1, 3.5f, 3.5f); COMPROBAR(r.frente > 1.5f && r.frente < 3.3f); ver(2);
        correr(r, t, 1.1f, 1, 3.5f, 3.5f); COMPROBAR(fabsf(r.frente - r.metros) < 0.01f && r.pulso(t) <= r.frente); ver(3);
        correr(r, t, 3, 1, 3.5f, 1.2f); COMPROBAR(r.frente <= r.metros); ver(4);
        correr(r, t, 2, 1, 0.4f, 0.4f); COMPROBAR(r.continuo && r.pulso(t) < 0); ver(5);
        correr(r, t, 1.5f, 2, 0.4f, 0.4f); COMPROBAR(r.brillo > 0 && r.frente > 0); ver(6);
        correr(r, t, 1.5f, 2, 0.4f, 0.4f); COMPROBAR(r.frente == 0);
    }
    if (FILE *f = fopen("medidas/fase2_2026-12-29.csv", "r")) {   // repetición de lo grabado
        Rastro r; char l[160]; unsigned v[7]; bool sonaba = false; unsigned desde = 0; int tonos = 0, cortos = 0; int n = 0, cuenta[3] = {}, visto = 0, pings = 0, avisos = 0;
        while (fgets(l, sizeof l, f)) {
            if (sscanf(l, "D,%u,%u,%u,%u,%u,%u,%u", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6) != 7) continue;
            Medida m; m.estado = v[1]; m.mov_cm = v[2]; m.quieto_cm = v[4];
            r.medida(m, v[0]); r.avanzar(v[0]);
            const Sonido so = r.sonido(v[0]);
            if (r.continuo != sonaba) { if (sonaba) { tonos++; cortos += v[0] - desde < 1000; } sonaba = r.continuo; desde = v[0]; }
            pings += so == PING; avisos += so == APARECE; cuenta[r.estado]++; visto += r.brillo > 0; n++;
        }
        fclose(f);
        printf("grabado: %d medidas; sin movimiento %d, movimiento %d, punto visible %d; %d pings, %d avisos\n", n, cuenta[SIN_MOVIMIENTO], cuenta[MOVIMIENTO], visto, pings, avisos);
        rewind(f = fopen("medidas/fase2_2026-12-29.csv", "r"));
        Rastro q; q.filtro = true; int visto2 = 0, fijas = 0;
        while (fgets(l, sizeof l, f)) {
            if (sscanf(l, "D,%u,%u,%u,%u,%u,%u,%u", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6) != 7) continue;
            Medida m; m.estado = v[1]; m.mov_cm = v[2]; q.medida(m, v[0]); q.avanzar(v[0]); visto2 += q.brillo > 0; fijas += q.fijo;
        }
        fclose(f);
        COMPROBAR(visto2 > visto * 0.9f);                   // casi no oculta a personas de verdad
        printf("con filtro: punto visible %d, fijo %d\n", visto2, fijas);
        printf("tono continuo: %d veces, %d de menos de 1 s\n", tonos, cortos);
        COMPROBAR(n > 6000);
    }
    {   // botones, ajustes y sigilo
        Ajustes a; bool en = false; Rastro r;
        COMPROBAR(boton_en(30, 10, false) == SIGILO && boton_en(230, 10, false) == AJUSTES && boton_en(300, 10, false) == VOLUMEN && boton_en(160, 120, false) == ESTILO);
        COMPROBAR(!pulsar(AJUSTES, a, en) && en);
        const Boton filas[12] = {VOLUMEN, TONO, AVISO, LED, FILTRO, ESTILO, BRILLO, BLUETOOTH, SENSIBILIDAD, ALCANCE, SESION, RECORD};
        for (int i = 0; i < 12; i++) COMPROBAR(boton_en(240, 36 + i % 4 * 41 + 18, true, i / 4) == filas[i] && boton_en(40, 36 + i % 4 * 41 + 18, true, i / 4) == NINGUNO);
        COMPROBAR(boton_en(240, 218, true, 0) == PAGINA && boton_en(240, 218, true, 1) == PAGINA);
        COMPROBAR(!pulsar(PAGINA, a, en) && a.pagina == 1);
        for (int b = -1; b < 3; b++) { a.bluetooth = b; dibujar_pasillo(s, r, a, en, 5000); guardar(s, "bt" + std::to_string(b + 1)); }
        a.ingles = false; a.bluetooth = 1; dibujar_pasillo(s, r, a, en, 5000); guardar(s, "es_bt"); a.ingles = true;
        pulsar(PAGINA, a, en); COMPROBAR(a.pagina == 2);
        for (int i = 0; i < 2; i++) {
            const char *const n = i ? "es_mas" : "mas";
            a.ingles = !i; a.modulo = 1; a.ultima = a.record = 0; a.borrando = false;
            dibujar_pasillo(s, r, a, en, 5000); guardar(s, std::string(n) + "1");
            a.modulo = 2; a.ultima = 462; a.record = 59999; a.sensibilidad = 2; a.alcance = 0;
            dibujar_pasillo(s, r, a, en, 5000); guardar(s, std::string(n) + "2");
            a.modulo = -1; a.ultima = 45; a.record = 462; a.sensibilidad = 1; a.alcance = 3;
            COMPROBAR(!pulsar(RECORD, a, en) && a.borrando && a.record == 462);
            dibujar_pasillo(s, r, a, en, 5000); guardar(s, std::string(n) + "3");
        }
        a.ingles = true;
        pulsar(SESION, a, en); COMPROBAR(!a.borrando);      // otro toque lo cancela
        COMPROBAR(!pulsar(RECORD, a, en) && a.record == 462 && pulsar(RECORD, a, en) && a.record == 0 && !a.borrando);
        COMPROBAR(!pulsar(RECORD, a, en) && !a.borrando);   // nada que borrar
        pulsar(PAGINA, a, en); COMPROBAR(a.pagina == 3 && boton_en(240, 54, true, 3) == MOVIL && boton_en(240, 95, true, 3) == NINGUNO);
        for (int i = 0; i < 2; i++) {
            const std::string n = i ? "es_movil" : "movil";
            a.ingles = !i; a.pagina = 3; a.movil = 0; a.conectados = 0; snprintf(a.clave, sizeof a.clave, "abcd-2345");
            dibujar_pasillo(s, r, a, en, 5000); guardar(s, n + "0");
            COMPROBAR(!pulsar(MOVIL, a, en) && a.quiere_movil && a.pagina == PAGINA_MOVIL && en);
            dibujar_pasillo(s, r, a, en, 5000); guardar(s, n + "1");
            a.movil = 1; dibujar_pasillo(s, r, a, en, 5000); guardar(s, n + "2");
            a.conectados = 1; dibujar_pasillo(s, r, a, en, 5000); guardar(s, n + "3");
            a.movil = -1; dibujar_pasillo(s, r, a, en, 5000); guardar(s, n + "4");
        }
        COMPROBAR(boton_en(260, 15, true, PAGINA_MOVIL) == VOLVER && boton_en(250, 190, true, PAGINA_MOVIL) == APAGAR_MOVIL && boton_en(90, 120, true, PAGINA_MOVIL) == NINGUNO);
        a.movil = 1; dibujar_pasillo(s, r, a, false, 9000); guardar(s, "movil_punto");
        pulsar(APAGAR_MOVIL, a, en); COMPROBAR(!a.quiere_movil && a.pagina == 3 && en);
        a.ingles = true; a.movil = 0;
        pulsar(PAGINA, a, en); COMPROBAR(a.pagina == 0);
        pulsar(PAGINA, a, en); pulsar(VOLVER, a, en); pulsar(AJUSTES, a, en); COMPROBAR(a.pagina == 0 && en);
        dibujar_pasillo(s, r, a, en, 5000); guardar(s, "ajustes");
        COMPROBAR(a.ingles && boton_en(160, 15, true) == IDIOMA && pulsar(IDIOMA, a, en) && !a.ingles && en);
        dibujar_pasillo(s, r, a, en, 5000); guardar(s, "es_ajustes");
        COMPROBAR(pulsar(IDIOMA, a, en) && a.ingles);
        const Ajustes antes = a;
        COMPROBAR(pulsar(SIGILO, a, en) && a.volumen_real() == 0 && a.brillo_real() == 8);
        COMPROBAR(!pulsar(VOLUMEN, a, en) && !pulsar(BRILLO, a, en) && !pulsar(LED, a, en));
        dibujar_pasillo(s, r, a, en, 5000); guardar(s, "ajustes_sigilo");
        pulsar(SIGILO, a, en);
        COMPROBAR(a.volumen_real() == antes.volumen && a.brillo_real() == antes.brillo_real());
        for (int i = 0; i < 12; i++) for (Boton b : filas) pulsar(b, a, en);     // doce vueltas: todo vuelve a su sitio
        COMPROBAR(a.volumen == antes.volumen && a.tono == antes.tono && a.aviso == antes.aviso && a.estilo == antes.estilo && a.brillo == antes.brillo && a.filtro == antes.filtro && a.led == antes.led && a.sensibilidad == antes.sensibilidad && a.alcance == antes.alcance);
        COMPROBAR(boton_en(260, 15, true) == VOLVER && !pulsar(VOLVER, a, en) && !en);
        uint32_t t = 1000; r.tono_desde = 0;
        correr(r, t, 2, 1, 0.2f, 0.2f);
        COMPROBAR(!r.continuo && r.estado == MOVIMIENTO);
    }
    printf(fallos ? "%d FALLOS\n" : "TODO BIEN\n", fallos);
    return fallos != 0;
}
