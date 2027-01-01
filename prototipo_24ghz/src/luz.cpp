#include "luz.h"
#include <algorithm>
#include <cmath>

Luz luz_led(const Rastro &r, const Ajustes &a, uint32_t ms)
{
    static const float NIVEL[4] = {0, 0.3f, 0.6f, 1};
    const float maximo = a.sigilo ? 0 : NIVEL[a.led];
    auto sale = [&](float c) { const float x = c * maximo; return (uint8_t)lroundf(x * x * 255); };     // el ojo ve al cuadrado
    if (r.estado == SIN_DATOS) {
        const uint32_t t = ms % 3000;
        return Luz(0, 0, sale(t < 1500 && t % 500 < 200 ? 1 : 0));
    }
    /* 0 a medio metro o menos, 1 a 3,5 m o más; amarillo en el centro */
    const float k = std::min(1.0f, std::max(0.0f, (r.metros - 0.5f) / 3.0f)), n = r.destello(ms);
    return Luz(sale(n * std::min(1.0f, 2 * (1 - k))), sale(n * std::min(1.0f, 2 * k)), 0);
}
