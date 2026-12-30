#!/usr/bin/env python3
"""Compila Factral Codice para la web con love.js y lo deja listo para jugar sin conexion (PWA).
Uso: python3 factral-web/build.py   -> carpeta factral-web/dist"""
import hashlib, json, os, shutil, struct, subprocess, sys, zlib, zipfile

AQUI = os.path.dirname(os.path.abspath(__file__))
SALIDA = os.path.join(AQUI, "dist")
TMP = os.path.join(AQUI, "tmp")


def parchea_love():
    os.makedirs(TMP, exist_ok=True)
    stub = open(os.path.join(AQUI, "web_stub.lua"), encoding="utf-8").read()
    destino = os.path.join(TMP, "factral.love")
    with zipfile.ZipFile(os.path.join(AQUI, "game.love")) as z, zipfile.ZipFile(destino, "w", zipfile.ZIP_DEFLATED) as o:
        for i in z.infolist():
            d = z.read(i.filename)
            if i.filename == "main.lua":
                d = stub.encode("utf-8") + b"\n" + d
            o.writestr(i.filename, d)
    return destino


CSS = """* { box-sizing: border-box; }
html, body { margin: 0; padding: 0; width: 100%; height: 100%; background: #000; overflow: hidden; overscroll-behavior: none; touch-action: none; -webkit-user-select: none; user-select: none; -webkit-tap-highlight-color: transparent; }
center, center > div { margin: 0; padding: 0; }
#canvas { position: fixed; left: 50%; top: 50%; transform: translate(-50%, -50%); display: block; border: 0 none; padding: 0; visibility: hidden; background: #000; }
#loadingCanvas { position: fixed; left: 50%; top: 50%; transform: translate(-50%, -50%); max-width: 100vw; max-height: 100vh; }
#girar { display: none; position: fixed; inset: 0; background: #000; color: #fff; font: 22px sans-serif; text-align: center; align-items: center; justify-content: center; z-index: 9; }
@media (orientation: portrait) { #girar { display: flex; } }
"""

JS = """<div id="girar">Gira el telefono<br>(pantalla horizontal)</div><script>
(function(){
  var c=document.getElementById('canvas');
  function ajusta(){
    var w=c.width,h=c.height,W=window.innerWidth,H=window.innerHeight;
    if(!w||!h)return;
    var s=Math.min(W/w,H/h);
    c.style.width=Math.round(w*s)+'px';c.style.height=Math.round(h*s)+'px';
  }
  setInterval(ajusta,400);window.addEventListener('resize',ajusta);window.addEventListener('orientationchange',ajusta);
  function pantalla(){
    try{var d=document.documentElement;if(!document.fullscreenElement&&d.requestFullscreen)d.requestFullscreen().catch(function(){});}catch(e){}
    try{if(screen.orientation&&screen.orientation.lock)screen.orientation.lock('landscape').catch(function(){});}catch(e){}
  }
  window.addEventListener('pointerdown',pantalla,{once:true});
})();
</script>"""


def retoca_pagina(dist):
    import re
    open(os.path.join(dist, "theme", "love.css"), "w").write(CSS)
    p = os.path.join(dist, "index.html")
    t = open(p, encoding="utf-8", errors="ignore").read()
    t = re.sub(r"<h1>.*?</h1>", "", t, flags=re.S)
    t = re.sub(r"<footer>.*?</footer>", "", t, flags=re.S)
    t = t.replace("</body>", JS + "</body>", 1) if "</body>" in t else t + JS
    open(p, "w", encoding="utf-8").write(t)


def icono(n, rgb):
    fila = b"\x00" + bytes(rgb) * n
    raw = fila * n
    def ch(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    return b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", n, n, 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(raw, 9)) + ch(b"IEND", b"")


def main():
    shutil.rmtree(SALIDA, ignore_errors=True)
    love = parchea_love()
    cmd = ["npx", "--yes", "love.js", "-c", "-t", "Factral Codice", love, SALIDA]
    print(" ".join(cmd), flush=True)
    subprocess.run(cmd, check=True)
    if not os.path.isfile(os.path.join(SALIDA, "index.html")):
        sys.exit("love.js no genero index.html")
    # iconos y manifiesto (para instalarlo como app)
    for n in (192, 512):
        open(os.path.join(SALIDA, "icono%d.png" % n), "wb").write(icono(n, (120, 40, 20)))
    json.dump({"name": "Factral Codice", "short_name": "Factral", "start_url": "./index.html", "display": "fullscreen",
               "orientation": "landscape", "background_color": "#000000", "theme_color": "#782814",
               "icons": [{"src": "icono192.png", "sizes": "192x192", "type": "image/png"},
                         {"src": "icono512.png", "sizes": "512x512", "type": "image/png"}]},
              open(os.path.join(SALIDA, "manifest.webmanifest"), "w"))
    # service worker: guarda todos los archivos la primera vez; despues funciona sin conexion
    arch = []
    for r, _, fs in os.walk(SALIDA):
        for f in fs:
            if f == "sw.js":
                continue
            arch.append(os.path.relpath(os.path.join(r, f), SALIDA).replace(os.sep, "/"))
    arch.sort()
    h = hashlib.sha1()
    for a in arch:
        h.update(a.encode()); h.update(open(os.path.join(SALIDA, a), "rb").read())
    ver = h.hexdigest()[:10]
    sw = """const V='factral-%s';
const LISTA=%s;
self.addEventListener('install',e=>{e.waitUntil(caches.open(V).then(c=>c.addAll(['./'].concat(LISTA))).then(()=>self.skipWaiting()));});
self.addEventListener('activate',e=>{e.waitUntil(caches.keys().then(k=>Promise.all(k.filter(x=>x!==V).map(x=>caches.delete(x)))).then(()=>self.clients.claim()));});
self.addEventListener('fetch',e=>{if(e.request.method!=='GET')return;
e.respondWith(caches.match(e.request,{ignoreSearch:true}).then(r=>r||fetch(e.request).then(n=>{const c=n.clone();caches.open(V).then(x=>x.put(e.request,c));return n;}).catch(()=>caches.match('./index.html'))));});
""" % (ver, json.dumps(arch))
    open(os.path.join(SALIDA, "sw.js"), "w").write(sw)
    retoca_pagina(SALIDA)
    p = os.path.join(SALIDA, "index.html")
    t = open(p, encoding="utf-8", errors="ignore").read()
    ins = ('<link rel="manifest" href="manifest.webmanifest"><meta name="theme-color" content="#782814">'
           '<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">')
    reg = "<script>if('serviceWorker' in navigator)window.addEventListener('load',()=>navigator.serviceWorker.register('sw.js'));</script>"
    t = t.replace("</head>", ins + "</head>", 1) if "</head>" in t else ins + t
    t = t.replace("</body>", reg + "</body>", 1) if "</body>" in t else t + reg
    open(p, "w", encoding="utf-8").write(t)
    shutil.rmtree(TMP, ignore_errors=True)
    print("OK: %d archivos en %s (version %s)" % (len(arch), SALIDA, ver))


if len(sys.argv) > 2 and sys.argv[1] == "--retoque":
    retoca_pagina(sys.argv[2])
    print("retocado", sys.argv[2])
else:
    main()
