# Alien Radar 24G

**Un pequeño radar para tu escritorio**

[English](README.md) · **Español**

Apúntalo a una puerta: te avisa cuando algo se mueve al otro lado y a qué distancia. Es una placa Freenove con pantalla y un pequeño módulo de radar de 24 GHz. No hay que poner nada al otro lado.

![El radar ante una puerta cerrada, marcando 1,5 m en movimiento](docs/img/alien-radar-24g.jpg)

**Mira el vídeo:** [cómo lo hice y cómo lo probé](https://youtu.be/NaYDv_piKj8) (en inglés).

**Instálalo desde el navegador:** [adriancubasalvarez.github.io/alien-radar-24g](https://adriancubasalvarez.github.io/alien-radar-24g/instalar/) (Chrome o Edge en un ordenador).

**¿Cómo funciona?** [La física, en palabras sencillas](FUNDAMENTOS.md).

> **Estado: montado y funcionando.** Probado con dos puertas de interior: una con marco de madera y un panel que parece de plástico, y otra de madera. Detrás de la de madera, cerrada, detectó las tres pasadas que cronometré, y en toda la prueba la tablet contó 6 de 7: muy pocas para prometer nada. Con esa puerta entornada, en ángulo, dejó de verme unos 17 segundos. Aún no he probado pladur ni ladrillo. El metal lo bloquea.

Es el paso intermedio entre [Fresnel Guard](https://github.com/adriancubasalvarez/fresnel-guard), que necesita una placa a cada lado, y el radar de 360° que estoy planeando.

## Qué necesitas

| Pieza | Notas |
|---|---|
| Freenove FNK0104, versión «2.8 Inch IPS Touch» | El altavoz y el cable de 4 hilos vienen en el kit |
| Hi-Link HLK-LD2410C | Con los pines ya soldados. La letra C importa. [Amazon EE. UU.](https://link.amazon/B01Q9lWr2) (paquete de 4, solo necesitas uno) · [Amazon España](https://link.amazon/B0f01hLg4) |
| Cable USB-C de datos | |
| Carcasa impresa en 3D | [Archivos, tornillos y casquillo de trípode](carcasa_ld2410c/README.md) · [Perfil de impresión en MakerWorld](https://makerworld.com/en/models/3999253) |

Los enlaces de Amazon son de afiliado. En calidad de Afiliado de Amazon, obtengo ingresos por las compras adscritas que cumplen los requisitos aplicables.

## Conexiones

Desenchufa antes el USB. Usa el conector marcado **UART**, no el I2C: ese no da los 5 V que necesita el radar.

![Conexiones](docs/img/cables-es.svg)

## Opcional: una pequeña bocina (en pruebas)

Se encaja sobre el radar para concentrar las ondas. **Mejora la respuesta, no el alcance:** en un parque, sin ella el radar me siguió bien hasta unos 5 m; con ella, hasta 6 m, el límite del módulo. Fue un solo día, leyendo la pantalla y sin comprobar que la sensibilidad fuera la misma. Falta comprobar el límite legal de potencia: solo pruebas cortas. [Cómo se hace](https://adriancubasalvarez.github.io/alien-radar-24g/instalar/) · [Plantilla de aluminio](docs/plantilla/plantilla-aluminio.pdf) · [Archivos](carcasa_ld2410c/README.md)

![La bocina se encaja sobre el radar](docs/img/esquema-bocina.jpg)

## Pantallas

| Clásico | Alien |
|---|---|
| ![Estilo clásico](docs/img/clasico-acerca-es.png) | ![Estilo alien](docs/img/alien-acerca-es.png) |

- **Tocar el centro:** cambia el estilo.
- **Sigilo:** sin sonido y con la pantalla oscurecida.
- **Último movimiento:** si todo se para, queda en tenue durante un minuto, con la distancia y el tiempo que ha pasado.
- **Ajustes:** idioma (arranca en inglés), sonido, tono continuo cuando está muy cerca, aviso inicial, luz de color, filtro, brillo y el Bluetooth propio del módulo.
- **Ver en móvil:** la Freenove crea su propia red WiFi, con contraseña. Escanea los dos códigos para ver la distancia en directo, contar pasadas, cambiar la sensibilidad y el alcance, y descargar los datos. Siempre arranca apagado. Probado con una tablet Android.
- **Bluetooth del módulo radar:** va aparte de la Freenove y viene encendido. Quien esté cerca y tenga la app del fabricante, HLKRadarTool ([Android](https://play.google.com/store/apps/details?id=com.hlk.hlkradartool) · [iPhone](https://apps.apple.com/app/hlkradartool/id1638651152)), puede conectarse y cambiar sus ajustes. No lo necesitas: recomiendo apagarlo en Ajustes. No he probado la app con este aparato.
- **Filtro:** oculta lo que se mueve siempre en el mismo sitio, como un ventilador.
- **Sensibilidad y alcance:** Baja, Normal o Alta, y 2, 3, 4 o 6 m. El módulo los recuerda. Normal y 6 m son los valores de fábrica.
- **Última sesión y récord:** cuánto tiempo estuvo encendido. Sirve para saber cuánto dura una power bank.

## Qué no puede hacer

Da una distancia: ni la dirección, ni cuántos son, ni quién. Solo muestra lo que se mueve: si alguien se queda congelado, se calla, así que el silencio no significa que no haya nadie. Puede activarlo una mascota, una cortina o un ventilador. Si las ondas rebotan, puede detectar tus propios movimientos. Es un aviso, **no una alarma de seguridad**. Úsalo en tu casa y avisa a quienes viven contigo.

Su WiFi propio está apagado salvo que lo enciendas. No entra en tu red y no graba sonido ni vídeo.

## Compilarlo con PlatformIO

    cd prototipo_24ghz
    pio run -e freenove -t upload    compila y carga
    pio run -e pc -t exec            prueba el lector del radar en el ordenador
    pio run -e pc_pasillo -t exec    prueba y dibuja las pantallas en el ordenador

## Apoya el proyecto

Es gratis. Si te resulta útil, puedes [☕ invitarme a un café](https://buymeacoffee.com/adriancubas).

Más proyectos en mi canal de YouTube: [@AdrianCubas1980](https://www.youtube.com/@AdrianCubas1980).

## Licencias

- **Código:** GPL-3.0, ver [`LICENSE`](LICENSE).
- **Contenido** (textos, dibujos, fotos, sonidos y carcasa): CC BY-NC-SA 4.0, ver [`LICENSE-CONTENIDO.md`](LICENSE-CONTENIDO.md).

Biblioteca de pantalla: [LovyanGFX](https://github.com/lovyan03/LovyanGFX). Instalador: [ESP Web Tools](https://esphome.github.io/esp-web-tools/). Controlador del ES8311: Espressif (Apache-2.0).
