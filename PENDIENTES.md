# Pendientes del plugin MHP3rd

## Por probar
- Furia de sangre (SELECT + triangulo) y borde rojo
- Records por monstruo
- Menu por pestanas y depuracion

## Siguiente
- Probar Vampiro completo (robo de vida y doble dano)
- Probar animaciones del Vampiro y robo de vida
- Gremio del Cazador
- Detectar la captura
- Gremio del Cazador y despues uno cada vez
- Separar el dano propio del de los gatos (incierto)

## Hecho
- Doble dano del Vampiro comprobado en el juego
- Vida (09649B16, roja 09649B56, max 09649B58) y aguante (float 09649DF0, max 0964A49A)
- Records por monstruo comprobados
- Barra de jefe con marco, capturable al 20%, solo en mi zona (A)
- Dano, combo, DPS, resumen con rango, auto-recoger
- Funciona en multijugador (cuenta el dano de todos)

## Clase Arco (plan, a distancia)
- Nombre provisional: Cazador de Sombras / Arquero. Habilidades SELECT+TRI/CIR/CUAD/X.
- TRI: Flecha Perforante (dano x en linea, ignora parte de defensa). CIR: Lluvia de flechas (dano repartido en 3 s). CUAD: Marca de presa (+dano a ese monstruo por tiempo). X: Voltereta (reusa el Dash de Samurai hacia atras).
- Recurso: barra de Enfoque, sube con flechas que impactan en puntos debiles, baja al recibir dano.
- Pendiente: grabacion con arco (R, cargar, disparar) para detectar tipo de arma y flechas.

## Menu ARCHIVOS / exportador / mod loader (aldea y caza)
- Explorador en el juego: sceIoDopen/sceIoDread sobre ms0:/ y disc0:/ ; ver tamano; copiar a ms0:/PSP/PLUGINS/<plugin>/exportados/. Debe abrirse en aldea y en caza.
- Volcado de memoria por rango (base del Cheat Engine propio).
- Texturas: PPSSPP ya lo hace sin tocar el ISO. Ajustes > Herramientas > Desarrollador > "Guardar texturas" vuelca a PSP/TEXTURES/NPJB40001/new/ ; las editadas van en PSP/TEXTURES/NPJB40001/ con textures.ini (hash=xxh64, ignoreAddress=true) y "Reemplazar texturas" activado. El plugin no necesita hacer nada salvo, quiza, listar/abrir la carpeta.
- Archivos del juego (modelos/armas): empaquetados en data.bin; herramientas existentes: mhtools/mhtrans (codestation), mhff (svanheulen), mod-builder/mhp patch tool. Sacar el data.bin crudo con el explorador y descomprimir en PC.
- Cargador de mods sin tocar el ISO: hookear sceIoOpen/sceIoLseek/sceIoRead del plugin para redirigir lecturas de disc0:/ a ms0:/mods/. Ojo: MHP3rd lee data.bin por offsets, asi que hay que mapear (offset,tamano) de cada entrada a un archivo reemplazo. Por investigar (ver como lo hace mod loader existente).

### Estado
- v1 explorador: SELECT+ABAJO (aldea y caza). Hecho, sin probar en el juego. Falta: volcado de memoria por rango, cargador por redireccion.
- v1.1: registro de IO del juego (io.h): al abrir el explorador vuelca grabaciones/io.txt con los ultimos 2048 eventos (O abrir, S lseek, R read, A readasync, T lseekasync, C close). Sirve para ver como lee data.bin y luego redirigir lecturas a un data.bin propio.
- v1.2: explorador: CUADRADO exporta solo los primeros 64KB (cabecera/tabla de DATA.BIN). Hallazgo: el juego lee disc0:/PSP_GAME/USRDIR/DATA.BIN sincrono (lseek+read), offsets alineados a 0x800, lecturas de 128KB en streaming; posiciones hasta ~0x4800_0000 (~1.2GB). Plan: parche por offsets (sobrescribir el buffer tras la lectura real si el rango coincide con un reemplazo del mismo tamano).
- v1.3: al abrir el explorador tambien se vuelca grabaciones/imports.txt (modulo + NID + direccion del stub de cada funcion importada por el juego). Objetivo: localizar la llamada de descifrado de DATA.BIN (mhtools usa funciones KIRK del PSP, o sea cripto de sistema que el plugin puede enganchar: ver entrada/salida, parchear ya descifrado, o cifrar).
- v2.0 CARGADOR DE MODS (mods.h): el juego NO usa cripto del sistema (sin imports KIRK/Utils); DATA.BIN usa cifrado de flujo software (claves publicas de mhtools: tabla 256 + LCG 0x7F8D/0xFFF1 y 0x2345/0xFFD9). Indice (6044 archivos, ends en 1152 MB) verificado con la cabecera del usuario. El plugin lee el indice, y si existe mods/NNNN.ext (NNNN=numero de archivo, contenido SIN cifrar, tamano <= original) cifra al vuelo (salto del LCG con pot modular) y lo pone en el buffer de la lectura. Probado en Python (cifrar/descifrar), sin probar en el juego.
- Siguiente: extraer archivo N descifrado desde el explorador a mods/ (flujo sin PC); lista de archivos con tamano; visor hex; extraccion de texturas/TMH.
- v2.1: explorador con START = extraer archivo N de DATA.BIN descifrado a mods/NNNN.bin (identico al original: prueba segura del cargador y base para editar). Sin probar en el juego.
- v3.0 gestor: DATA.BIN se abre como carpeta (6044 archivos numerados con tipo detectado y tamano). CIRCULO = menu: extraer a mods/ (editable, se carga solo) o a exportados/. Pendiente: copiar/pegar/borrar/renombrar en mods y exportados, visor hex, editor de bytes, buscador de numeros de archivo de armas/objetos (necesita mapa de numeros: pedir a usuario lista de mhtools o descifrar tablas del juego).
- v3.1 ARMAS (equip.h, de las listas de MH3Loader en espanol): START en el explorador abre las 12 categorias de arma (397 armas, ID hex y numero de archivo = ID+1). Opciones: marcar origen, reemplazar por el origen (extrae el modelo descifrado a ms0:/P3rdML/FILES/<ID destino en hex>, que es lo que usa mhp3reload/MH3Loader y no tiene limite de tamano), extraer a mods/. Descubrimiento del usuario: Katana de Hierro 06C7 -> archivo 1736, Yukumo 06B3 -> 1716; copiar el pak de una al ID de otra cambia el modelo.
- Nota: el cargador propio (mods/NNNN) SI limita el tamano al del original; para modelos mas grandes usar P3rdML/FILES (ML). Posible conflicto si ambos cargan lo mismo.
- Pendiente: armaduras (HEAD/BODY/ARMS/WAIST/LEGS, ids por sexo), tablas de precios/objetos, visor hex/editor de bytes, copiar/pegar/borrar.
- v3.2: en la carpeta DATA.BIN del gestor, START crea exportados/lista.txt con los 6044 archivos (num, tipo, bytes, sector) por tandas. Objetivo: mapear el contenido (modelos .pak, texturas .tmh, tablas .bin) para ingenieria inversa.
- Ingenieria inversa de modelos .pak -> OBJ -> .pak: no hay herramienta publica conocida para MHP3rd (mhff/mhtools cubren textos, graficos TMH, savedata, misiones). Camino: analizar el formato de pak/modelo a partir de archivos exportados (katana 1736 + otras armas), escribir conversor en Python (pak->obj, obj->pak). Necesita muestras.

## Cargador propio (sin ModLoader) - 2026-12-10
- mods/NNNN.ext (archivo N) o mods/eXXXX.ext (ID de equipo hex, archivo = ID+1). Tamano util (sin ceros finales) debe caber en el hueco del original (sectores x 2048); si no, "NO CABEN n" y no se aplica.
- ARMAS > REEMPLAZAR POR EL ORIGEN ahora escribe mods/NNNN.bin (ya no usa P3rdML).
- herramientas/pmotool.py: pac<->obj (formato PMO: 16-bit pos, 8-bit normal/peso/indice, lista GE; pac alineado a 16).
- Pendiente: mods mayores que el hueco (parchear indice en RAM / reubicar), menu activar-desactivar mods, borrar/copiar/renombrar, texturas TMH a PNG.

## Gancho de dano + clases - 2026-12-11 (SIN PROBAR en el juego)
- Gancho en 0x088AB41C (rutina de vida del juego): solo cazador local y solo dano; mult/256 (0 = invulnerable). Se instala solo si las 4 instrucciones originales coinciden; si no, queda el sistema antiguo.
- Samurai: postura/contraataque anula el golpe de verdad. Guardian: recibe 40% (30% lleno nv15+), barrera = 0 dano, medidor/curacion con el dano original.
- Sakura: antirrebote de cortes 120 -> 70 ms (cuenta por filo o por dano).
- ARCHIVOS > circulo: LOTE 20 tablas (17-21,117-131) o este+19 siguientes, a mods/.
- Siguiente: mandar los BIN extraidos para localizar tablas (armas/items/precios/monstruos). Multijugador: pendiente (necesita grabacion como invitado).

## Asesino (clase 5, antes Evasor) - 2026-12-11 (SIN PROBAR)
- Ritmo 0-100: +4 por golpe, baja 3/s tras 3 s sin golpear, /2 al recibir dano. Velocidad de todo el cazador 1.10 -> 1.45x (Danza 1.8x). Dano bajo (-35%) + sangrado (ritmo>=30). Recibe 130% (gancho).
- SELECT+TRI Kunais (nv5), +CUAD Paso fantasma (nv10, invulnerable 40 cuadros, esquiva perfecta +15 ritmo), +CRUZ Dash de sombra (nv15), +CIR Danza (nv20, ritmo lleno, 150 cuadros sin nerf).
- Pendiente: bono doble daga (no se detecta el arma), medidor de demonio 0x0964AD18 (verificar con grabacion), afinidad, veneno en kunais, efecto de puntos de nivel propios.
- Ideas: DATA.BIN virtual (indice ampliado en RAM), buscar efectos/colores en los BIN, estados del monstruo +0x23C/+0x24E/+0x25A/+0xC5C, rabia +0xBC8, resistencias +0xB32.

## Camara (experimental) - 2026-12-12
- MODS y menu de caza (pagina CAMARA): normal / 1ra persona, distancia, giro 45 (una vez). Modo "detras fija" quitado (bucle con la palanca). D-pad del juego: arriba/abajo cambia zoom (490,450,160,220), izq/der mueve yaw; E3A4 = botones de camara.
- Hallado en estados RAM: giro u16 en 0x09F4E3A0/A2, distancia horizontal float en 0x09F4E3B8. Altura/pitch NO encontrada (no es campo simple).
- Sin probar: si el juego reescribe esos campos antes del render, no se nota. El grabador guarda reg 4 (camara) para analizar.

## Asesino: Modo Sombra - 2026-12-12
- Ritmo 100 (nv20) activa solo el Modo Sombra: dura hasta recibir un golpe real; la barra no baja. Habilidades mejoradas: kunais x1.5 dano y paralisis (+0x25A/+0x258) en vez de veneno, fantasma 120 cuadros, bomba x1.5.
- Dash en Modo Sombra = salto de 600 unidades + 5 s ultravelocidad (a_ult 300). Kawarimi en Modo Sombra: esquive x2.5 + 15 s (900).
- Sin probar. Dano indirecto deja al monstruo en 1 de vida (intencional).

## Lucky (clase 6, antes Bombardero) - 2026-12-12
- Al empezar cada caza: 4 habilidades al azar (KUNAIS, ESCUDO, SALTO, SANGRADO, CURA, FURIA, VELOCIDAD, BOMBA) a 77% (sube a 100% con el nivel) y 3 atributos al azar (VIDA, DANO, DEFENSA, VELOCIDAD, AGUANTE) de -90 a +90.
- 12% por hueco de bendicion (triple dano, dano a zenny al final) o maldicion (-7% vida/defensa/dano/velocidad).
- SELECT+TRI/CIR/CUAD/CRUZ usa las habilidades; SELECT+L repite la tirada (1 vez). Barra de suerte: cada 34 golpes tira un 7% de JACKPOT 777 (dano x7 5 s).
- Animacion tragaperras 5 s. Sin probar. Falta: karma, habilidad nv20 "Suerte 777", habilidades reales de otras clases (ahora son versiones simples).

## Monstruo Alfa - 2026-12-12
- DEPURAR > MONSTRUO ALFA (NO / 15% / 100%). El monstruo principal, recien aparecido, se vuelve Alfa: vida x2 (+0x288/+0x246, tope 32000), tamano x1.4 (+0xD0, si MODS no fija otro), ira extendida (+0xBC8 si +0xBCA activo; sin verificar), pega 50% mas (multiplicador del gancho x384/256), etiqueta ALFA en la barra de jefe. Premio al terminar: +8000 z y 400 XP de la clase.
- No hecho: velocidad del monstruo (direccion desconocida) y mas materiales (tabla de drops no hallada).

## Taller PAC v2 - 2026-12-12
- ZIP: boton "Descomprimir (ZIP)" saca modelo.obj, bloques originales, texturas PNG, informe, mod.ini. "Importar OBJ / ZIP" lo reempaqueta (obj + textura PNG).
- Armas pesadas: "Ajustar al hueco" simplifica el modelo (agrupacion de vertices) hasta que quepa en el hueco del donante. El plugin sigue sin aceptar mods mayores que el hueco (la solucion real seria un DATA.BIN virtual con desplazamiento: pendiente, riesgo alto sin pruebas).
- Capas/tiras: cada tira conserva los 2 bytes de cabecera del donante segun su material (antes siempre 0,1). Tabla de huesos completa. Sufijo _mN en el nombre del objeto = usar la malla N del donante (otros tipos de arma). Sin probar en el juego.
- Fix materiales (2026-12-12): si el OBJ usa mat1, mat2... y el donante tiene menos materiales, la tabla se amplia clonando el material 0 (antes el juego leia basura y el arma quedaba inservible; ej. diamond.pac). Aplicado en taller_core.js, taller_pac.html y pmotool.py.

## Analisis caza6.rec (Alfa) - 2026-12-12
- Alfa funciona: tipo 42, maxHP 4400 (doble de 2200), tamano 1.4, la ira se mantiene (+0xBC8 baja de 1800 a 300 y se pone a 600 cada ~300 cuadros; sin fin hasta morir: demasiado?). Murio en el cuadro 8416 (~140 s).
- Medidor de demonio de las dagas CONFIRMADO: 0x0964AD18 (0..100): +3 a +5 por golpe, -2 cada 60 cuadros, tope 100; baja de golpe (70->50) al gastarlo. 0x0964AD10 marca eventos de 1 cuadro (0x20000 / 0x40000).
- mision.txt: columnas = mis[0..4] (A..E), tipo de monstruo (+0x62), HP, maxHP. D=1 con B=3 y luego B=4 al terminar; capturas se veran con HP>0.
- Grabadora v2: reg 5 = zona 0x09FAC000..+0x8000 (dinero 0x09FAC8D4, bolsa 0x09FAF7FE, mision 0x09FB2B18..): para ver materiales, cofre y recompensas en la siguiente grabacion.

## Tools + grabadora v2 (dic 2026)
- tools.h: menu Tools (SELECT+IZQUIERDA), extractor de todo DATA.BIN con informe (salida/subir), herramientas por carpeta con tool.ini.
- Grabadora v2: reg 6-10 (lecturas de archivos con direccion de RAM, nombres, marcas). Lector: herramientas/analizar_rec.py. Sin probar en el juego.
- El usuario solo tiene Android: los informes se adjuntan al chat desde el telefono; Claude los analiza.
