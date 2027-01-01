/** Sonidos por el altavoz de la Freenove. */
#pragma once
bool sonido_iniciar();           // después de Wire.begin()
void sonido_volumen(int v);      // 0 (mudo) a 3
/* Más cerca suena más agudo; fuerza, de 0 a 1. No espera a que termine. */
void sonido_ping(float metros, float fuerza);
void sonido_aparece(float fuerza);
void sonido_tono(float nivel);      // tono continuo, de 0 a 1; se puede llamar en cada vuelta
