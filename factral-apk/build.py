"""Mete los archivos de factral-apk/src en el game.love del APK base (sin firmar)."""
import io, zipfile
def copia(z, o, cambios):
    for i in z.infolist():
        if i.filename.startswith("META-INF/") and i.filename.endswith((".SF", ".RSA", ".DSA", ".EC", "MANIFEST.MF")):
            continue
        o.writestr(i, cambios.get(i.filename, z.read(i.filename)), compress_type=i.compress_type)
with zipfile.ZipFile("factral-apk/base.apk") as apk:
    love = io.BytesIO()
    with zipfile.ZipFile(io.BytesIO(apk.read("assets/game.love"))) as z, zipfile.ZipFile(love, "w") as o:
        assert "src/red/init.lua" in z.namelist()
        copia(z, o, {"src/red/init.lua": open("factral-apk/src/init.lua", "rb").read(), "src/ui/hud.lua": open("factral-apk/src/hud.lua", "rb").read()})
    with zipfile.ZipFile("sin_firmar.apk", "w") as o:
        copia(apk, o, {"assets/game.love": love.getvalue()})
print("ok")
