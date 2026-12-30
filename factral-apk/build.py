"""Mete los archivos de factral-apk/love en el game.love del APK base (sin firmar)."""
import io, pathlib, zipfile
def copia(z, o, cambios):
    for i in z.infolist():
        if i.filename.startswith("META-INF/") and i.filename.endswith((".SF", ".RSA", ".DSA", ".EC", "MANIFEST.MF")):
            continue
        o.writestr(i, cambios.get(i.filename, z.read(i.filename)), compress_type=i.compress_type)
with zipfile.ZipFile("factral-apk/base.apk") as apk:
    love = io.BytesIO()
    with zipfile.ZipFile(io.BytesIO(apk.read("assets/game.love"))) as z, zipfile.ZipFile(love, "w") as o:
        raiz = pathlib.Path("factral-apk/love")
        cambios = {f.relative_to(raiz).as_posix(): f.read_bytes() for f in raiz.rglob("*") if f.is_file()}
        copia(z, o, cambios)
        for nombre in sorted(set(cambios) - set(z.namelist())):   # archivos nuevos
            o.writestr(nombre, cambios[nombre], compress_type=zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile("sin_firmar.apk", "w") as o:
        copia(apk, o, {"assets/game.love": love.getvalue()})
print("ok")
