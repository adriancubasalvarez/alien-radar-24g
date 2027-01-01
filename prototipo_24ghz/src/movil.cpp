#include "movil.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include <lwip/sockets.h>

extern const uint8_t PAGINA_INI[] asm("_binary_web_movil_html_start");
extern const uint8_t PAGINA_FIN[] asm("_binary_web_movil_html_end");
extern const uint8_t PING_INI[] asm("_binary_web_ping_mp3_start");
extern const uint8_t PING_FIN[] asm("_binary_web_ping_mp3_end");
extern const uint8_t PASA_INI[] asm("_binary_web_pasa_mp3_start");
extern const uint8_t PASA_FIN[] asm("_binary_web_pasa_mp3_end");

static const uint32_t MUESTRAS = 9000;          // media hora, a 5 por segundo
static httpd_handle_t servidor = nullptr;
static QueueHandle_t ordenes = nullptr;
static portMUX_TYPE cerrojo = portMUX_INITIALIZER_UNLOCKED;
static EstadoMovil copia = {};
static Registro registro;

static esp_err_t dar_pagina(httpd_req_t *r)
{
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    return httpd_resp_send(r, (const char *)PAGINA_INI, PAGINA_FIN - PAGINA_INI);
}

static esp_err_t dar_ping(httpd_req_t *r)
{
    httpd_resp_set_type(r, "audio/mpeg");
    return httpd_resp_send(r, (const char *)PING_INI, PING_FIN - PING_INI);
}

static esp_err_t dar_pasa(httpd_req_t *r)
{
    httpd_resp_set_type(r, "audio/mpeg");
    return httpd_resp_send(r, (const char *)PASA_INI, PASA_FIN - PASA_INI);
}

static uint32_t cuantas()
{
    portENTER_CRITICAL(&cerrojo);
    const uint32_t t = registro.total;
    portEXIT_CRITICAL(&cerrojo);
    return t;
}

static bool leer(uint32_t i, Muestra &m)
{
    portENTER_CRITICAL(&cerrojo);
    const bool hay = registro.leer(i, m);
    portEXIT_CRITICAL(&cerrojo);
    return hay;
}

/* /estado?n=12: cómo está y las muestras desde la 12, como mucho el último minuto */
static esp_err_t dar_estado(httpd_req_t *r)
{
    static char t[4096];                        // un solo servidor: no se pisa
    char q[32], v[12];
    uint32_t n = 0;
    if (httpd_req_get_url_query_str(r, q, sizeof q) == ESP_OK && httpd_query_key_value(q, "n", v, sizeof v) == ESP_OK) n = strtoul(v, nullptr, 10);
    portENTER_CRITICAL(&cerrojo);
    const EstadoMovil e = copia;
    portEXIT_CRITICAL(&cerrojo);
    const uint32_t fin = cuantas();
    if (n > fin) n = 0;                         // la placa se ha reiniciado
    if (fin - n > 300) n = fin - 300;
    int k = snprintf(t, sizeof t, "{\"e\":%d,\"m\":%.2f,\"d\":%d,\"h\":%d,\"u\":%.2f,\"f\":%d,\"s\":%d,\"a\":%d,\"mod\":%d,\"bt\":%d,\"en\":%d,"
                     "\"p\":{\"n\":%d,\"ok\":%d,\"t\":%d,\"u\":%d,\"w\":%d},\"n\":%lu,\"x\":[",
                     e.estado, e.metros, e.tendencia, e.hace, e.ultimo, e.fijo, e.sensibilidad, e.alcance, e.modulo, e.bluetooth, e.ingles,
                     e.pasadas.total, e.pasadas.bien, e.pasadas.media(), e.pasadas.ultima, e.pasadas.fase, (unsigned long)fin);
    Muestra m;
    for (uint32_t i = n; i < fin && k < (int)sizeof t - 16; i++)      // cm si se ve movimiento; +10000 si es una marca
        k += snprintf(t + k, sizeof t - k, "%s%d", i == n ? "" : ",", leer(i, m) ? (m.avisos & Muestra::MUEVE ? m.cm : 0) + (m.avisos & Muestra::MARCA ? 10000 : 0) : 0);
    k += snprintf(t + k, sizeof t - k, "]}");
    httpd_resp_set_type(r, "application/json");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    return httpd_resp_send(r, t, k);
}

static esp_err_t dar_datos(httpd_req_t *r)
{
    static const char *const SENS[3] = {"low", "normal", "high"};
    static const int METROS[4] = {2, 3, 4, 6};
    httpd_resp_set_type(r, "text/csv; charset=utf-8");
    httpd_resp_set_hdr(r, "Content-Disposition", "attachment; filename=\"alien-radar.csv\"");
    String t = "seconds,shown,module_motion,distance_m,echo,pass_mark,sensitivity,range_m\r\n";
    const uint32_t fin = cuantas();
    Muestra m;
    for (uint32_t i = fin > MUESTRAS ? fin - MUESTRAS : 0; i < fin; i++) {
        if (!leer(i, m)) continue;
        char l[80];
        snprintf(l, sizeof l, "%.1f,%d,%d,%.2f,%d,%d,%s,%d\r\n", m.ms / 1000.0f, !!(m.avisos & Muestra::MUEVE), !!(m.avisos & Muestra::CRUDO),
                 m.cm / 100.0f, m.eco, !!(m.avisos & Muestra::MARCA), SENS[m.sensibilidad], METROS[m.alcance]);
        t += l;
        if (t.length() > 2000) {
            if (httpd_resp_send_chunk(r, t.c_str(), t.length()) != ESP_OK) return ESP_FAIL;
            t = "";
        }
    }
    if (t.length() && httpd_resp_send_chunk(r, t.c_str(), t.length()) != ESP_OK) return ESP_FAIL;
    return httpd_resp_send_chunk(r, nullptr, 0);
}

/* /orden?q=s2. La cabecera propia impide que otra página web la mande a escondidas */
static esp_err_t recibir_orden(httpd_req_t *r)
{
    char q[16], v[4] = "";
    const bool nuestra = httpd_req_get_hdr_value_len(r, "X-Radar") > 0;
    if (httpd_req_get_url_query_str(r, q, sizeof q) == ESP_OK) httpd_query_key_value(q, "q", v, sizeof v);
    const int maximo = v[0] == 's' ? 2 : v[0] == 'a' ? 3 : v[0] == 'b' ? 1 : -1;
    const int n = v[1] - '0';
    const bool vale = maximo >= 0 ? v[1] && !v[2] && n >= 0 && n <= maximo : (v[0] == 'p' || v[0] == 'z') && !v[1];
    const OrdenMovil o = {v[0], (uint8_t)(maximo >= 0 ? n : 0)};
    if (!nuestra || !vale || xQueueSend(ordenes, &o, 0) != pdTRUE) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "no");
    return httpd_resp_sendstr(r, "ok");
}

bool movil_encender(const char *clave)
{
    if (servidor) return true;
    static Muestra *memoria = nullptr;
    if (!memoria) memoria = (Muestra *)ps_malloc(MUESTRAS * sizeof(Muestra));
    if (!ordenes) ordenes = xQueueCreate(8, sizeof(OrdenMovil));
    if (!memoria || !ordenes) return false;
    portENTER_CRITICAL(&cerrojo);
    registro.usar(memoria, MUESTRAS);
    portEXIT_CRITICAL(&cerrojo);
    WiFi.persistent(false);
    httpd_config_t c = HTTPD_DEFAULT_CONFIG();
    c.stack_size = 6144;
    c.lru_purge_enable = true;
    c.open_fn = [](httpd_handle_t, int fd) {         // que las respuestas cortas salgan sin esperar
        const int si = 1;
        setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &si, sizeof si);
        return ESP_OK;
    };
    if (!WiFi.mode(WIFI_AP) || !WiFi.softAP(MOVIL_RED, clave, 6, 0, 2) || httpd_start(&servidor, &c) != ESP_OK) {
        servidor = nullptr;
        movil_apagar();
        return false;
    }
    const httpd_uri_t rutas[] = {
        {"/", HTTP_GET, dar_pagina, nullptr}, {"/estado", HTTP_GET, dar_estado, nullptr},
        {"/datos.csv", HTTP_GET, dar_datos, nullptr}, {"/ping.mp3", HTTP_GET, dar_ping, nullptr}, {"/pasa.mp3", HTTP_GET, dar_pasa, nullptr}, {"/orden", HTTP_POST, recibir_orden, nullptr},
    };
    for (const auto &u : rutas) httpd_register_uri_handler(servidor, &u);
    return true;
}

void movil_apagar()
{
    if (servidor) httpd_stop(servidor);
    servidor = nullptr;
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    if (ordenes) xQueueReset(ordenes);
}

int movil_conectados() { return servidor ? WiFi.softAPgetStationNum() : 0; }

void movil_estado(const EstadoMovil &e)
{
    portENTER_CRITICAL(&cerrojo);
    copia = e;
    portEXIT_CRITICAL(&cerrojo);
}

void movil_muestra(const Muestra &m)
{
    portENTER_CRITICAL(&cerrojo);
    registro.anadir(m);
    portEXIT_CRITICAL(&cerrojo);
}

bool movil_orden(OrdenMovil &o) { return ordenes && xQueueReceive(ordenes, &o, 0) == pdTRUE; }
