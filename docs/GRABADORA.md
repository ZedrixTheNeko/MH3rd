# Grabadora v2

Encender/apagar: L+R+SELECT (o Tools > Grabadora). Marca manual: L+R+START mientras graba (o Tools > Grabadora > marca).
Salida: `grabaciones/cajaN.rec`. Para analizar: adjunta el .rec y el `indice.csv`/`informe.csv` del extractor.
Registros nuevos respecto a la v1:

| reg | contenido |
|---|---|
| 6 | lectura de archivo: dir = posicion en el archivo, valor = direccion de RAM donde cayo |
| 7 | dir = bytes pedidos, valor = bytes leidos (24 bits) / ranura (bits 24-27) / asincrona (bit 31) |
| 8 | nombre del archivo en trozos de 4 letras (llega despues del reg 9) |
| 9 | abrir/cerrar archivo: dir = ranura / DATA.BIN(bit 8) / abre(bit 9), valor = fd |
| 10 | marcas: 1 version del formato (2), 2 gremio, 3 marca manual, 5 en caza |

Con el indice de DATA.BIN, `herramientas/analizar_rec.py` (lo uso yo, no hace falta PC) resuelve de que archivo viene cada lectura
y en que direccion de RAM quedo: `ram`, `archivo`, `dir`, `valor`, `eventos`, `resumen`.
Las lecturas se vuelcan en el cuadro siguiente (retraso maximo de 1 cuadro).
