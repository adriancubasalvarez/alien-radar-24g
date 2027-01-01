# Cómo funciona Alien Radar 24G, en palabras sencillas

[English](PHYSICS.md) · **Español**

**En una frase:** grita con una onda de radio, escucha el eco y calcula desde qué distancia ha vuelto.

![La onda sale, rebota en una persona y vuelve](docs/img/eco-es.svg)

## 1. Una onda muy corta

El radar trabaja alrededor de 24 GHz, diez veces la frecuencia del WiFi de 2,4 GHz. Su onda es diez veces más corta: unos **12 mm** en vez de 12 cm. Por eso le bastan unas antenas muy pequeñas: son los dos cuadrados dorados del módulo. Una emite y la otra escucha.

## 2. El eco es demasiado rápido para un cronómetro

La onda viaja a la velocidad de la luz. Si estás a 2 metros, el eco vuelve en **13 nanosegundos**. Por eso el radar no lo cronometra directamente. Va cambiando el tono de la onda, como una sirena que sube. Cuando llega el eco, la sirena ya va por una nota más alta. **Cuanto mayor es la diferencia entre las dos notas, más lejos estás.** Se llama radar FMCW.

## 3. Por qué nota el movimiento

Las paredes y los muebles también devuelven eco, pero el suyo no cambia. El tuyo sí: con acercarte solo **3 mm**, el eco se desplaza media onda. Por eso se nota hasta un movimiento pequeño.

## 4. Por qué atraviesa una puerta

La madera seca y el plástico dejan pasar parte de la onda. Cruza la puerta dos veces, al ir y al volver, así que el eco llega más débil. El metal la refleja. El agua la absorbe, y por eso una pared húmeda o gruesa es mucho más difícil. Solo he probado una puerta de interior.

## 5. Por qué no da la dirección

Solo tiene una antena que escucha, como oír con un solo oído: sabe a qué distancia, no en qué sitio. Para saber la dirección hacen falta varias. Para eso será el radar de 360°.

## ¿En qué se diferencia de Fresnel Guard?

[Fresnel Guard](https://github.com/adriancubasalvarez/fresnel-guard) usa dos placas y nota la **sombra** de quien cruza entre ellas. Este usa un solo aparato y escucha el **eco**.
