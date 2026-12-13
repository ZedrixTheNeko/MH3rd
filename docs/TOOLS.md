# Menu Tools (SELECT + IZQUIERDA)

Cada herramienta tiene su carpeta en `ms0:/PSP/PLUGINS/mhp3hud/Tools/<id>/` con un `tool.ini`
(`nombre=`, `desc=`, y opcional `tipo=lista` + `archivos=17,18,100-120`). El plugin crea las carpetas la primera vez.

## Extractor (Tools/extractor)
- Informe completo: lee y descifra los ~6044 archivos de DATA.BIN sin guardarlos y escribe el informe.
- Extraer todo + informe: ademas guarda cada archivo en `salida/archivos/<TIPO>/NNNN.ext` (ocupa ~1.2 GB).
- Continuar: si se pausa (CRUZ) o se corta, sigue donde se quedo (`salida/progreso.bin`).
- Solo indice y metodo: genera `indice.csv`, `indice_raw.bin` y `descifrado.md` en segundos.
- Salida para analizar: `salida/subir/` (indice.csv, informe.csv, partes.csv, informe.md, descifrado.md).
  Desde Android: copia esa carpeta con el explorador de archivos y adjuntala en el chat, o subela a GitHub desde la web/app.

## Herramienta de lista
Una carpeta con `tipo=lista` y `archivos=` extrae solo esos archivos a su propia `salida/`.

## Grabadora v2
Ver GRABADORA.md.
