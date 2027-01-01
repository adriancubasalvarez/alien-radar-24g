/** El pasillo: radar de presencia (LD2410C) en la Freenove FNK0104.
 *  Del módulo solo cambia su Bluetooth, si se pide en Ajustes, y su sensibilidad y alcance, si no son los de Ajustes. El WiFi de la placa solo se enciende desde Ajustes, para verlo en el móvil; su Bluetooth no se usa.
 *
 *  Por USB:  D,ms,estado,mov_cm,mov_energia,quieto_cm,quieto_energia,deteccion_cm
 *            E,ms,buenas,danadas,sueltos,hueco_max_ms       (cada 5 s)
 *            I,texto                                         (información)
 *  Teclas: ? lee versión y ajustes del módulo, s sigilo, e estilo, a abre y cierra Ajustes, f filtro, l luz, i idioma, b Bluetooth del módulo,
 *          n sensibilidad, m alcance, w WiFi para el móvil. */
#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>
#include "ld2410c.h"
#include "luz.h"
#include "modulo.h"
#include "movil.h"
#include "pasillo.h"
#include "rastro.h"
#include "sonido.h"

/* Conector UART (P2) de la Freenove */
#define PIN_RADAR_RX 44   // RXD <- TX del módulo
#define PIN_RADAR_TX 43   // TXD -> RX del módulo
/* Pines comprobados en Radio Mundial y Fresnel Guard */
#define PIN_SDA 16
#define PIN_SCL 15
#define PIN_TOUCH_RST 18
#define PIN_LED_RGB 42

class Pantalla : public lgfx::LGFX_Device {
    lgfx::Panel_ILI9341 panel;
    lgfx::Bus_SPI bus;
    lgfx::Light_PWM luz;
public:
    Pantalla()
    {
        auto b = bus.config();
        b.spi_host = SPI2_HOST;
        b.freq_write = 40000000;
        b.pin_sclk = 12; b.pin_mosi = 11; b.pin_miso = 13; b.pin_dc = 46;
        bus.config(b);
        panel.setBus(&bus);
        auto p = panel.config();
        p.pin_cs = 10; p.pin_rst = -1;
        p.panel_width = 240; p.panel_height = 320;
        p.invert = true; p.bus_shared = false;
        panel.config(p);
        auto l = luz.config();
        l.pin_bl = 45; l.freq = 12000; l.pwm_channel = 7;
        luz.config(l);
        panel.setLight(&luz);
        setPanel(&panel);
    }
};

static Pantalla lcd;
static LGFX_Sprite lienzo(&lcd);           // aquí se dibuja
static LGFX_Sprite salida(&lcd);           // copia que se está enviando a la pantalla
static SemaphoreHandle_t hay_imagen, pantalla_libre;
static LectorLD2410C lector;
static Rastro rastro;
static Preferences guardado;
static Ajustes ajustes;
static AjustadorModulo modulo;
static bool en_ajustes = false;
static bool hay_lienzo = false, suena = false;
static uint32_t ultima_ms = 0, hueco_max = 0, bytes_recibidos = 0, fotogramas = 0, pings = 0, us_dibujo = 0;

/* Por USB solo se escribe si cabe: si el PC no lee, la línea se pierde y el
 * radar sigue. Nunca se debe esperar aquí. */
static void decir(const char *formato, ...)
{
    char t[200];
    va_list v;
    va_start(v, formato);
    const int n = min(vsnprintf(t, sizeof t, formato, v), (int)sizeof t - 1);
    va_end(v);
    if (n > 0 && Serial.availableForWrite() >= n) Serial.write((const uint8_t *)t, n);
}

static int leido_bt = -1;                  // última lectura del Bluetooth del módulo

static void atender_radar()
{
    while (Serial1.available()) {
        bytes_recibidos++;
        for (auto s = lector.recibir(Serial1.read()); s != LectorLD2410C::NADA; s = lector.siguiente()) {
            const uint32_t ahora = millis();
            if (s == LectorLD2410C::MEDIDA) {
                if (ultima_ms && ahora - ultima_ms > hueco_max) hueco_max = ahora - ultima_ms;
                ultima_ms = ahora;
                const Medida &m = lector.medida;
                rastro.medida(m, ahora);
                decir("D,%lu,%u,%u,%u,%u,%u,%u\n", (unsigned long)ahora, m.estado, m.mov_cm,
                              m.mov_energia, m.quieto_cm, m.quieto_energia, m.deteccion_cm);
            } else {
                const Respuesta &r = lector.respuesta;
                modulo.respuesta(r);
                if (r.orden == 0xA5) {                    // con el Bluetooth apagado da siempre esta dirección
                    static const uint8_t APAGADO[6] = {0x08, 0x05, 0x04, 0x03, 0x02, 0x01};
                    leido_bt = !r.correcta || r.largo < 6 ? -1 : memcmp(r.datos, APAGADO, 6) != 0;
                }
                char t[160];
                int n = snprintf(t, sizeof t, "I,respuesta %02X %s:", r.orden, r.correcta ? "correcta" : "rechazada");
                for (size_t i = 0; i < r.largo && n < (int)sizeof t - 4; i++) n += snprintf(t + n, sizeof t - n, " %02X", r.datos[i]);
                decir("%s\n", t);
            }
        }
    }
}

static void enviar(const uint8_t *orden, size_t largo)
{
    Serial1.write(orden, largo);
    for (uint32_t t = millis(); millis() - t < 200;) { atender_radar(); delay(1); }
}

/* Todas son órdenes de lectura */
static void preguntar()
{
    uint8_t o[16];
    enviar(o, preparar_orden(o, 0xFF, 0x0001));   // abrir la configuración
    enviar(o, preparar_orden(o, 0xA0));           // versión
    enviar(o, preparar_orden(o, 0x61));           // alcance, sensibilidades y retardo
    enviar(o, preparar_orden(o, 0xAB));           // metros por tramo
    enviar(o, preparar_orden(o, 0xFE));           // cerrar la configuración
    ultima_ms = 0;                                // esta pausa no cuenta como pérdida
    hueco_max = 0;
}

/* Táctil FT6336. Giro y corrección medidos en la placa para Radio Mundial */
static bool tocar(int &x, int &y)
{
    uint8_t d[5];
    Wire.beginTransmission(0x38);
    Wire.write(0x02);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(0x38, 5) != 5) return false;
    for (uint8_t &b : d) b = Wire.read();
    const int dedos = d[0] & 0x0F;
    if (dedos == 0 || dedos > 2) return false;
    const int px = (d[1] & 0x0F) << 8 | d[2], py = (d[3] & 0x0F) << 8 | d[4];
    x = constrain(((319 - py) * 1132 - 25100) / 1000, 0, 319);
    y = constrain((px * 1174 - 26700) / 1000, 0, 239);
    return true;
}

static void aplicar()
{
    lcd.setBrightness(ajustes.brillo_real());
    sonido_volumen(ajustes.volumen_real());
    rastro.tono_desde = ajustes.tono_desde();
    rastro.filtro = ajustes.filtro;
    rastro.alcance = ajustes.alcance_m();
}

/* Bluetooth del módulo, paso a paso para no parar la pantalla ni el sonido.
 * El cambio necesita reiniciar el módulo; al final se lee cómo ha quedado. */
static int paso_bt = -1, quiere_bt = -1;       // quiere_bt = -1: solo leer
static uint32_t t_bt = 0;

static void pedir_bluetooth(int quiere)
{
    if (paso_bt >= 0) return;
    quiere_bt = quiere;
    leido_bt = -1;
    paso_bt = quiere < 0 ? 3 : 0;
    t_bt = millis();
    ajustes.bluetooth = 2;
}

static void atender_bluetooth(uint32_t ahora)
{
    if (paso_bt < 0 || (int32_t)(ahora - t_bt) < 0) return;
    uint8_t o[16];
    uint32_t espera = 150;
    switch (paso_bt++) {
    case 0: case 3: Serial1.write(o, preparar_orden(o, 0xFF, 0x0001)); break;      // abrir la configuración
    case 1: Serial1.write(o, preparar_orden(o, 0xA4, quiere_bt ? 0x0001 : 0x0000)); break;
    case 2: Serial1.write(o, preparar_orden(o, 0xA3)); espera = 3000; break;        // reiniciar
    case 4: Serial1.write(o, preparar_orden(o, 0xA5, 0x0001)); break;
    case 5: Serial1.write(o, preparar_orden(o, 0xFE)); break;
    default:
        paso_bt = -1;
        ajustes.bluetooth = leido_bt;
        ultima_ms = 0;                         // esta pausa no cuenta como pérdida
        hueco_max = 0;
        decir("I,bluetooth del modulo: %s\n", leido_bt < 0 ? "no se sabe" : leido_bt ? "encendido" : "apagado");
    }
    t_bt = ahora + espera;
}

/* Sensibilidad y alcance. No se mezcla con el cambio de Bluetooth */
static void atender_modulo(uint32_t ahora)
{
    if (paso_bt < 0) {
        uint8_t o[32];
        const bool antes = modulo.ocupado();
        const size_t n = modulo.avanzar(ahora, o);
        if (n) Serial1.write(o, n);
        if (antes && !modulo.ocupado()) {
            ultima_ms = 0;                     // esta pausa no cuenta como pérdida
            hueco_max = 0;
            decir("I,sensibilidad %d, alcance %d: %s, %d cambios\n", ajustes.sensibilidad, ajustes.alcance,
                  modulo.resultado == 1 ? "confirmados" : modulo.resultado == 2 ? "se repite" : "sin confirmar", modulo.escritas);
        }
    }
    ajustes.modulo = modulo.resultado;
}

/* Cuánto dura encendido (sirve para medir una batería). Se apunta cada minuto;
 * al encender, lo apuntado pasa a ser la última sesión. Menos de un minuto no cuenta */
static void leer_sesion()
{
    ajustes.ultima = guardado.getUInt("ultima", 0);
    ajustes.record = guardado.getUInt("record", 0);
    const uint32_t s = guardado.getUInt("sesion", 0);
    if (!s) return;
    ajustes.ultima = s;
    guardado.putUInt("ultima", s);
    if (s > ajustes.record) guardado.putUInt("record", ajustes.record = s);
    guardado.putUInt("sesion", 0);
}

static void apuntar_sesion()
{
    static uint32_t apuntado = 0;
    const uint32_t minutos = (uint32_t)(esp_timer_get_time() / 60000000);
    if (minutos == apuntado) return;
    apuntado = minutos;
    guardado.putUInt("sesion", minutos);
}

static void guardar_ajustes()
{
    guardado.putBool("ingles", ajustes.ingles);
    guardado.putInt("volumen", ajustes.volumen);
    guardado.putInt("tono", ajustes.tono);
    guardado.putBool("aviso", ajustes.aviso);
    guardado.putInt("estilo", ajustes.estilo);
    guardado.putInt("brillo", ajustes.brillo);
    guardado.putBool("filtro", ajustes.filtro);
    guardado.putInt("led", ajustes.led);
    guardado.putInt("sensib", ajustes.sensibilidad);
    guardado.putInt("alcance", ajustes.alcance);
    guardado.putBool("sigilo", ajustes.sigilo);
}

/* Una contraseña al azar por placa, sin letras que se confundan. Se crea una vez */
static void leer_clave()
{
    static const char LETRAS[] = "abcdefghjkmnpqrstuvwxyz23456789";
    if (guardado.isKey("clave") && guardado.getString("clave", ajustes.clave, sizeof ajustes.clave) == 10) return;
    for (int i = 0; i < 9; i++) ajustes.clave[i] = i == 4 ? '-' : LETRAS[esp_random() % (sizeof LETRAS - 1)];
    ajustes.clave[9] = 0;
    guardado.putString("clave", ajustes.clave);
}

static Pasadas pasadas;

static void atender_movil(uint32_t ahora)
{
    if (ajustes.quiere_movil != (ajustes.movil == 1)) {
        static uint32_t dibujado = 0;
        if (ajustes.quiere_movil && !dibujado) { dibujado = ahora; return; }
        if (ajustes.quiere_movil && ahora - dibujado < 120) return;     // que dé tiempo a ver «Encendiendo»
        dibujado = 0;
        if (ajustes.quiere_movil) {
            leer_clave();                      // aquí, para que el azar ya sea bueno
            pasadas.cero();
            ajustes.movil = movil_encender(ajustes.clave) ? 1 : -1;
            ajustes.quiere_movil = ajustes.movil == 1;
        } else {
            movil_apagar();
            ajustes.movil = 0;
        }
        ultima_ms = 0;                         // esta pausa no cuenta como pérdida
        hueco_max = 0;
        decir("I,wifi %d, memoria libre %lu\n", ajustes.movil, (unsigned long)ESP.getFreeHeap());
    }
    if (ajustes.movil != 1) return;
    const bool mueve = rastro.estado == MOVIMIENTO;
    static bool marca = false;
    OrdenMovil o;
    while (movil_orden(o)) {
        if (o.que == 'p') pasadas.tocar(ahora);
        else if (o.que == 'z') pasadas.cero();
        else if (o.que == 'b') { if (ajustes.bluetooth != 2 && ajustes.bluetooth != o.valor && !modulo.ocupado()) pedir_bluetooth(o.valor); }
        else {
            (o.que == 's' ? ajustes.sensibilidad : ajustes.alcance) = o.valor;
            aplicar();
            modulo.pedir(ajustes.sensibilidad, ajustes.alcance, ahora);
            guardar_ajustes();
        }
    }
    if (pasadas.avanzar(ahora, mueve, rastro.estado != SIN_DATOS)) marca = true;
    static uint32_t t_muestra = 0, t_estado = 0;
    if (ahora - t_muestra >= 200) {
        t_muestra = ahora - t_muestra < 400 ? t_muestra + 200 : ahora;
        const Medida &m = lector.medida;
        const bool datos = rastro.estado != SIN_DATOS, crudo = datos && (m.estado & 1);
        movil_muestra({ahora, (uint16_t)(crudo ? m.mov_cm : mueve ? lroundf(rastro.metros * 100) : 0), (uint8_t)(crudo ? m.mov_energia : 0),
                       (uint8_t)((mueve ? Muestra::MUEVE : 0) | (crudo ? Muestra::CRUDO : 0) | (marca ? Muestra::MARCA : 0)), (uint8_t)ajustes.sensibilidad, (uint8_t)ajustes.alcance});
        marca = false;
    }
    if (ahora - t_estado >= 50) {
        t_estado = ahora;
        ajustes.conectados = movil_conectados();
        movil_estado({ahora, rastro.estado, rastro.tendencia, rastro.hace(ahora), ajustes.sensibilidad, ajustes.alcance, ajustes.modulo, ajustes.bluetooth,
                      rastro.metros, rastro.ultimo, rastro.oculto() >= 0, ajustes.ingles, pasadas});
    }
}

static void accionar(Boton b)
{
    if (b == BLUETOOTH && modulo.ocupado()) return;
    if (b == BLUETOOTH) {
        if (ajustes.bluetooth != 2) pedir_bluetooth(ajustes.bluetooth < 0 ? -1 : !ajustes.bluetooth);
        return;
    }
    if (!pulsar(b, ajustes, en_ajustes)) return;
    aplicar();
    if (b == SENSIBILIDAD || b == ALCANCE) modulo.pedir(ajustes.sensibilidad, ajustes.alcance, millis());
    if (b == RECORD) guardado.putUInt("record", ajustes.record);
    if (b == VOLUMEN) sonido_ping(1, 1);           // muestra cómo suena
    if (b == AVISO && ajustes.aviso) sonido_aparece(1);
    guardar_ajustes();
}

static void leer_ajustes()
{
    guardado.begin("pasillo", false);
    ajustes.ingles = guardado.getBool("ingles", true);
    ajustes.volumen = constrain(guardado.getInt("volumen", 2), 0, 3);
    ajustes.tono = constrain(guardado.getInt("tono", 1), 0, 3);
    ajustes.aviso = guardado.getBool("aviso", true);
    ajustes.estilo = constrain(guardado.getInt("estilo", 0), 0, ESTILOS - 1);
    ajustes.brillo = constrain(guardado.getInt("brillo", 1), 0, 2);
    ajustes.filtro = guardado.getBool("filtro", true);
    ajustes.led = constrain(guardado.getInt("led", 1), 0, 3);
    ajustes.sigilo = guardado.getBool("sigilo", false);
    ajustes.sensibilidad = constrain(guardado.getInt("sensib", 1), 0, 2);
    ajustes.alcance = constrain(guardado.getInt("alcance", 3), 0, 3);
    leer_sesion();
}

/* Solo se manda al LED cuando cambia */
static void atender_led(uint32_t ahora)
{
    static Luz antes;
    static uint32_t t = 0;
    if (ahora - t < 20) return;
    t = ahora;
    const Luz l = luz_led(rastro, ajustes, ahora);
    if (l == antes) return;
    antes = l;
    neopixelWrite(PIN_LED_RGB, l.r, l.g, l.b);
}

static void atender_dedo()
{
    static bool tocando = false;
    static uint32_t soltado = 0;
    int x, y;
    if (!tocar(x, y)) {
        if (tocando) { tocando = false; soltado = millis(); }
        return;
    }
    if (tocando) return;                          // un toque, una acción
    tocando = true;
    if (millis() - soltado < 80) return;          // rebote
    accionar(boton_en(x, y, en_ajustes, ajustes.pagina));
}

/* El otro núcleo envía la imagen mientras aquí se dibuja la siguiente */
static void enviar_imagenes(void *)
{
    while (true) {
        xSemaphoreTake(hay_imagen, portMAX_DELAY);
        salida.pushSprite(0, 0);
        xSemaphoreGive(pantalla_libre);
    }
}

void setup()
{
    neopixelWrite(PIN_LED_RGB, 0, 0, 0);
    /* No poner 0: en esta versión de Arduino, si el PC deja de leer, espera sin fin */
    Serial.setTxTimeoutMs(5);
    Serial.setTxBufferSize(2048);
    Serial.begin(115200);
    Serial1.setRxBufferSize(4096);
    Serial1.begin(256000, SERIAL_8N1, PIN_RADAR_RX, PIN_RADAR_TX);

    lcd.init();
    lcd.setBrightness(0);
    lcd.setRotation(1);
    lienzo.setColorDepth(16);
    lienzo.setPsram(false);                       // la memoria interna es más rápida
    hay_lienzo = lienzo.createSprite(320, 240) != nullptr;
    if (!hay_lienzo) { lienzo.setPsram(true); hay_lienzo = lienzo.createSprite(320, 240) != nullptr; }
    salida.setColorDepth(16);
    salida.setPsram(true);
    hay_lienzo = hay_lienzo && preparar_pasillo() && salida.createSprite(320, 240);

    leer_ajustes();

    pinMode(PIN_TOUCH_RST, OUTPUT);
    digitalWrite(PIN_TOUCH_RST, LOW);
    delay(10);
    digitalWrite(PIN_TOUCH_RST, HIGH);
    delay(300);
    Wire.begin(PIN_SDA, PIN_SCL, 400000);
    suena = sonido_iniciar();
    decir("I,lienzo %s, sonido %s\n", hay_lienzo ? "bien" : "FALLO", suena ? "bien" : "FALLO");
    if (!hay_lienzo) { lcd.setFont(&fonts::DejaVu18); lcd.drawString("Out of memory", 10, 100); }
    aplicar();
    hay_imagen = xSemaphoreCreateBinary();
    pantalla_libre = xSemaphoreCreateBinary();
    xSemaphoreGive(pantalla_libre);
    if (hay_lienzo) hay_lienzo = xTaskCreatePinnedToCore(enviar_imagenes, "pantalla", 4096, nullptr, 2, nullptr, 0) == pdPASS;
}

void loop()
{
    static uint32_t t_dibujo = 0, t_resumen = 0, t_dedo = 0;
    atender_radar();
    const uint32_t ahora = millis();
    rastro.avanzar(ahora);
    switch (rastro.sonido(ahora)) {
    case PING: sonido_ping(rastro.metros, Rastro::fuerza(rastro.metros)); pings++; break;
    case APARECE: if (ajustes.aviso) sonido_aparece(Rastro::fuerza(rastro.metros)); break;
    default: break;
    }
    sonido_tono(rastro.nivel_tono());
    atender_led(ahora);
    static bool preguntado = false;
    if (!preguntado && lector.buenas > 10) {
        preguntado = true;
        pedir_bluetooth(-1);
        modulo.pedir(ajustes.sensibilidad, ajustes.alcance, ahora);
    }
    atender_bluetooth(ahora);
    atender_modulo(ahora);
    apuntar_sesion();
    atender_movil(ahora);
    if (ahora - t_dedo >= 40) { t_dedo = ahora; atender_dedo(); }
    if (Serial.available()) switch (Serial.read()) {
    case '?': if (paso_bt < 0 && !modulo.ocupado()) preguntar(); break;
    case 's': accionar(SIGILO); break;
    case 'b': accionar(BLUETOOTH); break;
    case 'i': accionar(IDIOMA); break;
    case 'f': accionar(FILTRO); break;
    case 'n': accionar(SENSIBILIDAD); break;
    case 'm': accionar(ALCANCE); break;
    case 'w': ajustes.quiere_movil = !ajustes.quiere_movil; break;
    case 'l': accionar(LED); break;
    case 'e': accionar(ESTILO); break;
    case 'a': accionar(en_ajustes ? VOLVER : AJUSTES); break;
    default: break;
    }
    if (hay_lienzo && ahora - t_dibujo >= 40) {
        t_dibujo = ahora;
        const uint32_t t0 = micros();
        dibujar_pasillo(lienzo, rastro, ajustes, en_ajustes, ahora);
        us_dibujo += micros() - t0;
        xSemaphoreTake(pantalla_libre, portMAX_DELAY);
        memcpy(salida.getBuffer(), lienzo.getBuffer(), 320 * 240 * 2);
        xSemaphoreGive(hay_imagen);
        fotogramas++;
    }
    if (ahora - t_resumen >= 5000) {
        const uint32_t callado = ultima_ms ? ahora - ultima_ms : 0;
        decir("E,%lu,%lu,%lu,%lu,%lu\n", (unsigned long)ahora, (unsigned long)lector.buenas,
                      (unsigned long)lector.danadas, (unsigned long)lector.sueltos,
                      (unsigned long)max(hueco_max, callado));
        decir("I,%.1f fotogramas/s, dibujo %lu ms, %lu pings, sonido %s, memoria libre %lu\n", fotogramas * 1000.0f / (ahora - t_resumen),
                      (unsigned long)(fotogramas ? us_dibujo / fotogramas / 1000 : 0),
                      (unsigned long)pings, suena ? "bien" : "FALLO", (unsigned long)ESP.getFreeHeap());
        decir("I,estilo %d, sigilo %d, volumen %d, brillo %d, tono %d (%s), ajustes %s\n", ajustes.estilo, ajustes.sigilo,
                      ajustes.volumen_real(), ajustes.brillo_real(), ajustes.tono, rastro.continuo ? "sonando" : "callado",
                      en_ajustes ? "abiertos" : "cerrados");
        const Luz l = luz_led(rastro, ajustes, ahora);
        decir("I,idioma %s, filtro %s%s, luz %d (%u %u %u)\n", ajustes.ingles ? "en" : "es", ajustes.filtro ? "si" : "no", rastro.fijo ? " (algo fijo)" : "", ajustes.led, l.r, l.g, l.b);
        decir("I,sensibilidad %d, alcance %d (%d), ultima sesion %lu min, record %lu min\n", ajustes.sensibilidad, ajustes.alcance, ajustes.modulo,
              (unsigned long)ajustes.ultima, (unsigned long)ajustes.record);
        if (!lector.buenas) decir("I,sin medidas; bytes recibidos: %lu\n", (unsigned long)bytes_recibidos);
        t_resumen = ahora;
        hueco_max = 0;
        fotogramas = 0;
        us_dibujo = 0;
    }
    delay(1);
}
