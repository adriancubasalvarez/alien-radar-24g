/** Mezclador de seis voces y un tono continuo sobre el códec ES8311. Los sonidos son de
 *  ElevenLabs y van dentro del programa (sonidos/*.raw, 16 kHz mono). */
#include "sonido.h"
#include <Arduino.h>
#include <driver/i2s.h>
#include "es8311.h"

#define PIN_AUDIO_EN 1      // amplificador, activo a nivel bajo

extern const uint8_t ping_ini[] asm("_binary_sonidos_ping_raw_start");
extern const uint8_t ping_fin[] asm("_binary_sonidos_ping_raw_end");
extern const uint8_t aparece_ini[] asm("_binary_sonidos_aparece_raw_start");
extern const uint8_t aparece_fin[] asm("_binary_sonidos_aparece_raw_end");

extern const uint8_t tono_ini[] asm("_binary_sonidos_tono_raw_start");
extern const uint8_t tono_fin[] asm("_binary_sonidos_tono_raw_end");

static const int FS = 16000, BLOQUE = 160, VOCES = 6;
static const float TONO = 1.0f;         // volumen del tono continuo

struct Voz {
    const uint8_t *datos = nullptr;     // nullptr: libre
    uint32_t muestras = 0;
    float pos = 0, paso = 1, volumen = 1;
    bool nota = false;                  // los pings se apagan al entrar el tono, para que no choquen
};

static QueueHandle_t cola = nullptr;
static es8311_handle_t codec = nullptr;
static volatile int volumen = 2;
static volatile float tono = 0;         // nivel pedido, de 0 a 1

static int16_t muestra(const uint8_t *d, uint32_t i) { return (int16_t)(d[2 * i] | d[2 * i + 1] << 8); }

static void mezclar(void *)
{
    static Voz voces[VOCES];
    static int16_t b[BLOQUE * 2];
    int turno = 0, silencio = 0;
    bool encendido = false;
    float tono_pos = 0, tono_vol = 0;
    const uint32_t tono_n = (tono_fin - tono_ini) / 2;
    while (true) {
        Voz nueva;
        while (xQueueReceive(cola, &nueva, encendido ? 0 : portMAX_DELAY) == pdTRUE) {
            if (nueva.datos) {                      // sin datos: solo despierta para el tono
                voces[turno] = nueva;
                turno = (turno + 1) % VOCES;
            }
            if (!encendido) { digitalWrite(PIN_AUDIO_EN, LOW); encendido = true; }
            silencio = 0;
        }
        bool suena = false;
        for (int i = 0; i < BLOQUE; i++) {
            float suma = 0;
            for (Voz &v : voces) {
                if (!v.datos) continue;
                const uint32_t n = (uint32_t)v.pos;
                if (n + 1 >= v.muestras) { v.datos = nullptr; continue; }
                const float f = v.pos - n;
                const float x = muestra(v.datos, n) * (1 - f) + muestra(v.datos, n + 1) * f;
                suma += x * v.volumen * (v.nota ? 1 - tono_vol / TONO : 1);
                v.pos += v.paso;
                suena = true;
            }
            const float pedido = tono * TONO;       // entra en unos 60 ms y sale en algo más de 1 s
            tono_vol += (pedido - tono_vol) * (pedido > tono_vol ? 0.003f : 0.00016f);
            if (pedido > 0 || tono_vol > 0.001f) {
                const uint32_t n = (uint32_t)tono_pos;
                const float f = tono_pos - n;
                suma += (muestra(tono_ini, n) * (1 - f) + muestra(tono_ini, (n + 1) % tono_n) * f) * tono_vol;
                tono_pos += 1.38f;                  // la altura del ping a medio metro
                if (tono_pos >= tono_n) tono_pos -= tono_n;
                suena = true;
            }
            b[2 * i] = b[2 * i + 1] = (int16_t)constrain(suma, -32000.0f, 32000.0f);
        }
        size_t escritos;
        i2s_write(I2S_NUM_0, b, sizeof b, &escritos, portMAX_DELAY);
        if (!suena && ++silencio > 15) {            // 150 ms para que salga todo
            digitalWrite(PIN_AUDIO_EN, HIGH);
            encendido = false;
        }
    }
}

bool sonido_iniciar()
{
    pinMode(PIN_AUDIO_EN, OUTPUT);
    digitalWrite(PIN_AUDIO_EN, HIGH);
    i2s_config_t c = {};
    c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    c.sample_rate = FS;
    c.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    c.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    c.dma_buf_count = 4;
    c.dma_buf_len = 256;
    c.tx_desc_auto_clear = true;
    c.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    i2s_pin_config_t p = {};
    p.mck_io_num = 4; p.bck_io_num = 5; p.ws_io_num = 7; p.data_out_num = 8;
    p.data_in_num = I2S_PIN_NO_CHANGE;
    if (i2s_driver_install(I2S_NUM_0, &c, 0, nullptr) != ESP_OK || i2s_set_pin(I2S_NUM_0, &p) != ESP_OK) return false;
    /* El códec se configura con su reloj ya en marcha */
    codec = es8311_create(I2C_NUM_0, ES8311_ADDRESS_0);
    es8311_clock_config_t r = {};
    r.mclk_from_mclk_pin = true;
    r.mclk_frequency = FS * 256;
    r.sample_frequency = FS;
    if (!codec || es8311_init(codec, &r, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) != ESP_OK) return false;
    cola = xQueueCreate(4, sizeof(Voz));
    return cola && xTaskCreate(mezclar, "sonido", 4096, nullptr, 3, nullptr) == pdPASS;
}

void sonido_volumen(int v)
{
    static const int NIVEL[4] = {0, 50, 65, 78};
    volumen = v;
    if (codec) es8311_voice_volume_set(codec, NIVEL[v], nullptr);
}

static void tocar(const Voz &v)
{
    if (cola && volumen) xQueueSend(cola, &v, 0);
}

void sonido_tono(float nivel)
{
    if (!cola) return;
    if (!volumen) nivel = 0;
    const bool empieza = tono <= 0 && nivel > 0;
    tono = nivel;
    if (empieza) xQueueSend(cola, &(const Voz &)Voz(), 0);
}

void sonido_ping(float metros, float fuerza)
{
    Voz v;
    v.datos = ping_ini;
    v.nota = true;
    v.muestras = (ping_fin - ping_ini) / 2;
    v.paso = constrain(1.45f - 0.14f * metros, 0.75f, 1.45f);
    v.volumen = 0.85f * fuerza;
    tocar(v);
}

void sonido_aparece(float fuerza)
{
    Voz v;
    v.datos = aparece_ini;
    v.muestras = (aparece_fin - aparece_ini) / 2;
    v.volumen = 0.9f * fuerza;
    tocar(v);
}
