# Hallazgos de DATA.BIN (informe del extractor, 6044 archivos)

- 2148 PAC (modelos: 1442 son `pmo + huesos + TMH`; 452 tienen 4 partes; el resto son paquetes de 7-41 partes), 355 con magia `MWo3` (117..5553), 699 HEAD + 101 DBST (bancos de sonido, siempre `HEAD n`, datos `n-1`), 255 WAV/RIFF (5789..6043), 79 GIF (24..104), 12 TMH, 6 PNG, 2 GIM.
- Archivos 105..116: **peliculas PSMF0015 (.pmf) guardadas SIN cifrar** (530 MB). El cifrado del informe v1 las marcaba BIN "aleatorias": con el cifrado aplicado a bytes planos sale ruido. Corregido: ahora se detecta la magia cruda y se extraen tal cual.
- "VACIO" v1 era un nombre enganoso: son 702 archivos cuyos 16 primeros bytes son cero y que si tienen datos (hasta 1.4 MB, p. ej. 4667); casi siempre son el cuerpo de un banco de sonido (`HEAD n`, `CERO16 n-1`). Ahora se llaman CERO16.
- 838 archivos (2848..4058) de 2048 bytes con el MISMO contenido descifrado (`5b03c3aa f0693f3b 2bf86474 e2fd82db`): relleno.
- 226 BIN (4879..5570, ~420 KB) empiezan por `00000014 00000010`: formato aun sin identificar.
- caza7.rec (aldea, luego mision): todas las lecturas de DATA.BIN caen en un buffer de paso fijo (0x08B48900), asi que la direccion de RAM de la lectura no dice donde queda el dato final. Para ubicar un archivo en RAM hay que buscar su contenido en un volcado de RAM.

## Segunda pasada (con cab_cruda)
- Con el extractor corregido: PMF 12 (514 MB), MWO 355, CERO16 702, BIN 1673. Todos los demas tipos se descifran bien (las cabeceras BIN descifradas tienen ceros y numeros pequenos, no ruido).
- Archivos 18-21: la cabecera cruda empieza por `~SCE` (plano, sin cifrar; 22528 y 2048 bytes). Probablemente modulos de PSP o paquetes SCE.
- caza1.rec (450 s, aldea y mision de un monstruo de 1520 PV): al empezar la mision se leen 5192-5199 (BIN + el PAC 5196 del monstruo), 4279/4287, 124, 1482/1444 y los bancos HEAD/CERO16/DBST 2404-2408, 2425-2427, 2739-2740.
- Cada monstruo parece usar un grupo consecutivo de archivos (5192-5199: tablas BIN + un PAC de modelo).
