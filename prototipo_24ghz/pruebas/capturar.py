"""Guarda lo que envía el lector por USB y resume si es fiable.

    python capturar.py COM4 600 salida.csv
"""
import sys
import time
from collections import Counter

import serial

puerto, segundos, salida = sys.argv[1], float(sys.argv[2]), sys.argv[3]
s = serial.Serial()
s.port, s.baudrate, s.timeout = puerto, 115200, 0.5
s.open()
s.reset_input_buffer()
s.write(b"?")  # pide versión y configuración

medidas, estados, resumenes, avisos, rotas = [], Counter(), [], [], 0
primera = True
fin = time.time() + segundos
with open(salida, "w", encoding="utf-8", newline="\n") as f:
    while time.time() < fin:
        cruda = s.readline()
        if not cruda.endswith(b"\n"):
            continue
        linea = cruda.decode("ascii", "replace").strip()
        if primera:  # la primera puede venir cortada
            primera = False
            continue
        f.write(linea + "\n")
        c = linea.split(",")
        try:
            if c[0] == "D" and len(c) == 8:
                v = list(map(int, c[1:]))
                medidas.append(v)
                estados[v[1]] += 1
            elif c[0] == "E" and len(c) == 6:
                resumenes.append(list(map(int, c[1:])))
            elif c[0] == "I":
                avisos.append(linea)
            else:
                rotas += 1
        except ValueError:
            rotas += 1
s.close()

for a in dict.fromkeys(avisos):
    print(a)
print("medidas:", len(medidas), " lineas USB rotas:", rotas)
if len(medidas) > 1:
    dur = (medidas[-1][0] - medidas[0][0]) / 1000
    huecos = [b[0] - a[0] for a, b in zip(medidas, medidas[1:])]
    print(f"duracion {dur:.1f} s, {len(huecos) / dur:.2f} por segundo, hueco mayor {max(huecos)} ms")
    print("reinicios:", sum(h < 0 for h in huecos))
    nombres = {0: "nadie", 1: "movimiento", 2: "quieto", 3: "los dos"}
    print({nombres[k]: n for k, n in sorted(estados.items())})
    print("ultimas:", medidas[-3:])
if len(resumenes) > 1:
    a, b = resumenes[0], resumenes[-1]
    buenas, malas = b[1] - a[1], b[2] - a[2]
    print(f"en la placa: {buenas} buenas, {malas} danadas ({100 * malas / max(1, buenas + malas):.3f} %), "
          f"{b[3] - a[3]} bytes sueltos, hueco mayor {max(r[4] for r in resumenes[1:])} ms")
