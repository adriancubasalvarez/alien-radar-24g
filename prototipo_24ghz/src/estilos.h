/** Estilos gráficos. Para añadir otro: su archivo, sus dos funciones aquí y
 *  una línea en la tabla de pasillo.cpp. */
#pragma once
#include "pasillo.h"

extern bool en_ingles;          // lo fija dibujar_pasillo con el ajuste
inline const char *txt(const char *es, const char *en) { return en_ingles ? en : es; }
/* Coma decimal en español, punto en inglés */
inline void poner_coma(char *t) { if (!en_ingles) for (; *t; t++) if (*t == '.') *t = ','; }

bool preparar_mision();
void dibujar_mision(LGFX_Sprite &s, const Rastro &r, uint32_t ms);

bool preparar_alien();
void dibujar_alien(LGFX_Sprite &s, const Rastro &r, uint32_t ms);
