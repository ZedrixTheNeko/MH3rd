local J          = require("src.estados.juego.estado")
local constantes = require("src.constantes")
local textos     = require("src.datos.textos")
local Config     = require("src.datos.config")
local HUD        = require("src.ui.hud")
local Minimapa   = require("src.ui.minimapa")
local Bend       = require("src.sistemas.bendiciones")
local Juice      = require("src.sistemas.juice")
local Sangre     = require("src.sistemas.sangre")
local FX         = require("src.sistemas.fx_habilidades")
local Pets       = require("src.sistemas.mascotas_juego")
local Red        = require("src.red")

-- ============================================================
-- MP: helpers para dibujar el jugador remoto con su sprite real
-- ============================================================
local Personajes    = require("src.datos.personajes")
local DibujoJugador = require("src.entidades.jugador.dibujo")

local _cachePersonaje = {}
local function personajePorId(id)
  if not id then return Personajes.lista[1] end
  if _cachePersonaje[id] then return _cachePersonaje[id] end
  for _, p in ipairs(Personajes.lista) do
    if p.id == id then
      _cachePersonaje[id] = p
      return p
    end
  end
  _cachePersonaje[id] = Personajes.lista[1]
  return _cachePersonaje[id]
end

-- Proxy dibujable: reutiliza los métodos del Dibujo del jugador sin
-- necesitar una instancia real.
local function crearProxyRemoto(remote)
  local pj = personajePorId(remote.personaje)
  local proxy = {
    x = remote.x, y = remote.y,
    ultimaDirX = math.cos(remote.dir or 0),
    ultimaDirY = math.sin(remote.dir or 0),
    colorTunica = pj.colorTunica,
    colorCapa   = pj.colorCapa,
    colorPelo   = pj.colorPelo,
    colorPiel   = pj.colorPiel,
    genero      = pj.genero or "M",
    peinado     = pj.peinado or "corto",
    barba       = pj.barba or false,
    accesorio   = pj.accesorio,
    tipoArma    = remote.tipoArma or pj.tipoArma or "arco",
    armaTier    = 0,
    swingT      = 0, swingDur = 0.2, swingLado = 1,
    cooldownDisparo = 0, cooldownDisparoMax = 0.3,
    animTimer   = love.timer.getTime(),
    caminando   = false,
  }
  proxy.dibujarSinArma    = DibujoJugador.dibujarSinArma
  proxy.dibujarArmaRotada = DibujoJugador.dibujarArmaRotada
  return proxy
end

J.crearProxyRemoto = crearProxyRemoto   -- lo reutiliza el lobby compartido

-- Colores por tipo de enemigo (para el placeholder del cliente)
local COLORES_ENEMIGO = {
  slime_pequeno     = {0.40, 0.85, 0.55},
  slime_rey         = {0.60, 0.88, 0.45},
  esqueleto_guardia = {0.95, 0.92, 0.82},
  esqueleto_arquero = {0.90, 0.88, 0.80},
  rata_gigante      = {0.45, 0.35, 0.28},
  murcielago        = {0.30, 0.22, 0.40},
  mago_oscuro       = {0.35, 0.15, 0.45},
  lobo_sombra       = {0.25, 0.22, 0.35},
  hongo_toxico      = {0.55, 0.78, 0.25},
  arana_venenosa    = {0.20, 0.30, 0.15},
  salamandra        = {0.85, 0.35, 0.15},
  golem_menor       = {0.35, 0.22, 0.18},
  espiritu_fuego    = {1.00, 0.55, 0.15},
  yeti              = {0.85, 0.90, 0.95},
  cristal_helado    = {0.55, 0.80, 0.95},
  fantasma_escarcha = {0.70, 0.85, 1.00},
  acechador_vacio   = {0.35, 0.20, 0.45},
  ojo_del_vacio     = {0.65, 0.30, 0.95},
  caballero_vacio   = {0.40, 0.35, 0.55},
}
local function colorEnemigo(tipo)
  return COLORES_ENEMIGO[tipo] or {0.85, 0.30, 0.30}
end

-- ============================================================
-- PALETA
-- ============================================================
local AZUL_PROFUNDO = {0.05, 0.08, 0.20}
local AZUL_MEDIO    = {0.15, 0.35, 0.75}
local AZUL_BRILLO   = {0.55, 0.85, 1.00}
local AZUL_CLARO    = {0.85, 0.95, 1.00}
local DORADO        = {1.00, 0.80, 0.30}
local DORADO_CLARO  = {1.00, 0.95, 0.65}
local ROJO_KO       = {1.00, 0.35, 0.35}

-- ============================================================
-- HELPERS DE UI
-- ============================================================

local function esquina(x, y, ox, oy, color, alpha, s)
  s = s or 8
  love.graphics.setColor(color[1], color[2], color[3], alpha)
  love.graphics.setLineWidth(2)
  love.graphics.line(x, y, x + s * ox, y)
  love.graphics.line(x, y, x, y + s * oy)
  love.graphics.setLineWidth(1)
end

local function dibujarBotonArcano(b, esHover, colorBase)
  local x, y, w, h = b.x, b.y, b.w, b.h

  love.graphics.setColor(0.08, 0.12, 0.24, 0.92)
  love.graphics.rectangle("fill", x, y, w, h, 4)
  love.graphics.setColor(0.20, 0.32, 0.58, 0.45)
  love.graphics.rectangle("fill", x, y, w, h * 0.5, 4)
  love.graphics.setColor(0.02, 0.04, 0.10, 0.5)
  love.graphics.rectangle("fill", x, y + h * 0.6, w, h * 0.4, 4)

  if esHover then
    love.graphics.setColor(DORADO[1], DORADO[2], DORADO[3], 0.95)
  else
    love.graphics.setColor(colorBase[1], colorBase[2], colorBase[3], 0.75)
  end
  love.graphics.rectangle("line", x, y, w, h, 4)

  if esHover then
    love.graphics.setColor(DORADO_CLARO[1], DORADO_CLARO[2], DORADO_CLARO[3], 0.9)
  else
    love.graphics.setColor(colorBase[1], colorBase[2], colorBase[3], 0.7)
  end
  love.graphics.rectangle("fill", x + 10, y + 1.5, w - 20, 1.5)

  local colEsq = esHover and DORADO or colorBase
  local aEsq = esHover and 1.0 or 0.75
  esquina(x + 3, y + 3, 1, 1, colEsq, aEsq, 6)
  esquina(x + w - 3, y + 3, -1, 1, colEsq, aEsq, 6)
  esquina(x + 3, y + h - 3, 1, -1, colEsq, aEsq, 6)
  esquina(x + w - 3, y + h - 3, -1, -1, colEsq, aEsq, 6)

  local f = love.graphics.getFont()
  local texto = b.texto or ""
  local tw = f:getWidth(texto)
  local th = f:getHeight()
  local tx = x + (w - tw) / 2
  local ty = y + (h - th) / 2

  love.graphics.setColor(0, 0, 0, 0.75)
  love.graphics.print(texto, tx + 1, ty + 1)

  if esHover then
    love.graphics.setColor(DORADO[1], DORADO[2], DORADO[3], 0.7)
  else
    love.graphics.setColor(colorBase[1], colorBase[2], colorBase[3], 0.55)
  end
  love.graphics.print(texto, tx - 1, ty)
  love.graphics.print(texto, tx + 1, ty)
  love.graphics.print(texto, tx, ty - 1)
  love.graphics.print(texto, tx, ty + 1)

  if esHover then
    love.graphics.setColor(1, 0.98, 0.85)
  else
    love.graphics.setColor(1, 1, 1)
  end
  love.graphics.print(texto, tx, ty)
end

-- ============================================================
-- MENU DE PAUSA ARCANO
-- ============================================================

local function dibujarMenuPausa()
  local cx = constantes.ANCHO_VIRTUAL / 2

  love.graphics.setColor(0, 0, 0, 0.85)
  love.graphics.rectangle("fill", 0, 0, constantes.ANCHO_VIRTUAL, constantes.ALTO_VIRTUAL)

  local pw = 340
  local ph = 320
  local px = cx - pw / 2
  local py = (constantes.ALTO_VIRTUAL - ph) / 2 + 10

  love.graphics.setColor(0.05, 0.08, 0.18, 0.98)
  love.graphics.rectangle("fill", px, py, pw, ph, 10)
  love.graphics.setColor(0.10, 0.15, 0.30, 0.6)
  love.graphics.rectangle("fill", px + 4, py + 4, pw - 8, ph * 0.4, 8)

  love.graphics.setColor(AZUL_BRILLO[1], AZUL_BRILLO[2], AZUL_BRILLO[3], 0.85)
  love.graphics.setLineWidth(2)
  love.graphics.rectangle("line", px, py, pw, ph, 10)
  love.graphics.setLineWidth(1)

  esquina(px + 6, py + 6, 1, 1, DORADO, 1.0, 12)
  esquina(px + pw - 6, py + 6, -1, 1, DORADO, 1.0, 12)
  esquina(px + 6, py + ph - 6, 1, -1, DORADO, 1.0, 12)
  esquina(px + pw - 6, py + ph - 6, -1, -1, DORADO, 1.0, 12)

  love.graphics.setColor(AZUL_BRILLO[1], AZUL_BRILLO[2], AZUL_BRILLO[3], 0.5)
  love.graphics.rectangle("fill", px + 30, py + 6, pw - 60, 1)

  local pulso = 0.5 + 0.5 * math.sin(love.timer.getTime() * 1.5)
  local titulo = "PAUSA"
  local f = love.graphics.getFont()
  local escalaTitulo = 1.8
  local twTitulo = f:getWidth(titulo) * escalaTitulo
  local txTitulo = cx - twTitulo / 2
  local tyTitulo = py + 24

  love.graphics.setColor(AZUL_MEDIO[1], AZUL_MEDIO[2], AZUL_MEDIO[3], 0.4 + pulso * 0.15)
  love.graphics.circle("fill", cx, tyTitulo + 14, 60 + pulso * 4)

  love.graphics.setColor(0, 0, 0, 0.7)
  love.graphics.print(titulo, txTitulo + 3, tyTitulo + 3, 0, escalaTitulo, escalaTitulo)

  love.graphics.setColor(AZUL_BRILLO[1], AZUL_BRILLO[2], AZUL_BRILLO[3], 0.7 + pulso * 0.2)
  love.graphics.print(titulo, txTitulo - 2, tyTitulo, 0, escalaTitulo, escalaTitulo)
  love.graphics.print(titulo, txTitulo + 2, tyTitulo, 0, escalaTitulo, escalaTitulo)
  love.graphics.print(titulo, txTitulo, tyTitulo - 2, 0, escalaTitulo, escalaTitulo)
  love.graphics.print(titulo, txTitulo, tyTitulo + 2, 0, escalaTitulo, escalaTitulo)

  love.graphics.setColor(1, 1, 1)
  love.graphics.print(titulo, txTitulo, tyTitulo, 0, escalaTitulo, escalaTitulo)

  love.graphics.setColor(AZUL_BRILLO[1], AZUL_BRILLO[2], AZUL_BRILLO[3], 0.5)
  love.graphics.rectangle("fill", px + 40, tyTitulo + 40, pw - 80, 1)
  love.graphics.setColor(DORADO[1], DORADO[2], DORADO[3], 0.9)
  love.graphics.circle("fill", px + 40, tyTitulo + 40.5, 3)
  love.graphics.circle("fill", px + pw - 40, tyTitulo + 40.5, 3)

  local botones = {
    J.botonReanudar,
    J.botonAjustesPausa,
    J.botonMenuPausa,
    J.botonGuardarSalir,
  }
  for _, b in ipairs(botones) do
    dibujarBotonArcano(b, b.presionado, AZUL_BRILLO)
  end
end

-- ============================================================
-- MP: DIBUJAR JUGADOR REMOTO CON SPRITE REAL
-- ============================================================
local function dibujarJugadorRemoto(r)
  local proxy = crearProxyRemoto(r)
  proxy.x, proxy.y = r.x, r.y
  proxy.ultimaDirX = math.cos(r.dir or 0)
  proxy.ultimaDirY = math.sin(r.dir or 0)

  local ko = (r.hp or 1) <= 0

  -- Anillo de identificacion bajo los pies
  local colorAnillo
  if Red.esHost then
    colorAnillo = {1.00, 0.65, 0.35}      -- el otro es el cliente -> naranja
  else
    colorAnillo = {0.55, 0.85, 1.00}      -- el otro es el host   -> azul
  end
  if ko then colorAnillo = ROJO_KO end
  local pulso = 0.5 + 0.5 * math.sin(love.timer.getTime() * 3)
  love.graphics.setColor(colorAnillo[1], colorAnillo[2], colorAnillo[3], 0.35 + pulso * 0.25)
  love.graphics.setLineWidth(2)
  love.graphics.ellipse("line", r.x, r.y + 10, 12, 4)
  love.graphics.setLineWidth(1)

  -- Cuerpo y arma reales (o semitransparente si KO)
  if ko then
    love.graphics.setColor(1, 1, 1, 0.55)
  else
    love.graphics.setColor(1, 1, 1, 1)
  end
  proxy:dibujarSinArma(r.x, r.y, 1)
  if not ko then
    proxy:dibujarArmaRotada()
  end
  love.graphics.setColor(1, 1, 1, 1)

  -- Nombre flotante
  local nombre = r.nombre or (Red.esHost and "Jugador 2" or "Host")
  local f = love.graphics.getFont()
  local tw = f:getWidth(nombre) * 0.75
  local nx = r.x - tw / 2
  local ny = r.y - 34

  love.graphics.setColor(0, 0, 0, 0.85)
  love.graphics.rectangle("fill", nx - 3, ny - 1, tw + 6, 11, 2)
  love.graphics.setColor(colorAnillo[1], colorAnillo[2], colorAnillo[3], 0.85)
  love.graphics.rectangle("line", nx - 3, ny - 1, tw + 6, 11, 2)
  love.graphics.setColor(0, 0, 0, 0.9)
  love.graphics.print(nombre, nx + 1, ny + 1, 0, 0.75, 0.75)
  love.graphics.setColor(1, 1, 1)
  love.graphics.print(nombre, nx, ny, 0, 0.75, 0.75)

  -- Estado KO debajo del nombre
  if ko then
    local txt2 = "KO - REVIVIR"
    local tw2 = f:getWidth(txt2) * 0.75
    local blink = 0.55 + 0.45 * math.sin(love.timer.getTime() * 6)
    love.graphics.setColor(0, 0, 0, 0.85)
    love.graphics.print(txt2, r.x - tw2 / 2 + 1, r.y - 48 + 1, 0, 0.75, 0.75)
    love.graphics.setColor(1, 0.35, 0.35, blink)
    love.graphics.print(txt2, r.x - tw2 / 2, r.y - 48, 0, 0.75, 0.75)
  end
end

-- ============================================================
-- MP: ENEMIGOS Y JEFE EN EL CLIENTE
-- ============================================================
local function dibujarEnemigosRemotos()
  if not J.remotosEnemigos then return end
  for _, e in pairs(J.remotosEnemigos) do
    local color = colorEnemigo(e.tipo)
    local radio = 10

    love.graphics.setColor(0, 0, 0, 0.35)
    love.graphics.ellipse("fill", e.x, e.y + radio * 0.8, radio * 0.9, 3)

    love.graphics.setColor(color[1], color[2], color[3], 1)
    love.graphics.circle("fill", e.x, e.y, radio)

    love.graphics.setColor(1, 1, 1, 0.30)
    love.graphics.circle("fill", e.x - radio * 0.3, e.y - radio * 0.3, radio * 0.35)

    love.graphics.setColor(color[1] * 0.55, color[2] * 0.55, color[3] * 0.55, 0.9)
    love.graphics.circle("line", e.x, e.y, radio)

    if e.hp and e.hpMax and e.hpMax > 0 then
      local bw, bh = 22, 3
      local bx = e.x - bw / 2
      local by = e.y - radio - 7
      love.graphics.setColor(0, 0, 0, 0.7)
      love.graphics.rectangle("fill", bx - 1, by - 1, bw + 2, bh + 2)
      local frac = math.max(0, math.min(1, e.hp / e.hpMax))
      love.graphics.setColor(0.85, 0.25, 0.30)
      love.graphics.rectangle("fill", bx, by, bw * frac, bh)
    end
  end
end

local function dibujarJefeRemoto()
  if not J.remotosJefe then return end
  local jf = J.remotosJefe
  local t = love.timer.getTime()
  local pulso = 0.5 + 0.5 * math.sin(t * 4)

  love.graphics.setColor(0.85, 0.20, 0.25, 0.12 + pulso * 0.10)
  love.graphics.circle("fill", jf.x, jf.y, 40 + pulso * 4)
  love.graphics.setColor(1, 0.6, 0.6, 0.5 + pulso * 0.3)
  love.graphics.setLineWidth(2)
  love.graphics.circle("line", jf.x, jf.y, 34 + pulso * 2)
  love.graphics.setLineWidth(1)

  love.graphics.setColor(0.15, 0.10, 0.15, 0.9)
  love.graphics.ellipse("fill", jf.x, jf.y + 8, 20, 6)

  love.graphics.setColor(0.85, 0.20, 0.25)
  love.graphics.circle("fill", jf.x, jf.y, 22)

  love.graphics.setColor(1, 0.55, 0.55, 0.85)
  love.graphics.circle("fill", jf.x - 7, jf.y - 7, 8)
  love.graphics.setColor(1, 0.9, 0.9, 0.7)
  love.graphics.circle("fill", jf.x - 7, jf.y - 7, 3)

  love.graphics.setColor(1, 0.95, 0.5)
  love.graphics.circle("fill", jf.x - 6, jf.y - 3, 2.4)
  love.graphics.circle("fill", jf.x + 6, jf.y - 3, 2.4)

  -- Corona
  love.graphics.setColor(1, 0.80, 0.25, 0.9)
  love.graphics.polygon("fill",
    jf.x - 14, jf.y - 22,
    jf.x - 8,  jf.y - 30,
    jf.x,     jf.y - 22,
    jf.x + 8, jf.y - 30,
    jf.x + 14, jf.y - 22)

  if jf.hp and jf.hpMax and jf.hpMax > 0 then
    local bw, bh = 90, 6
    local bx = jf.x - bw / 2
    local by = jf.y - 46
    love.graphics.setColor(0, 0, 0, 0.75)
    love.graphics.rectangle("fill", bx - 2, by - 2, bw + 4, bh + 4, 2)
    love.graphics.setColor(0.22, 0.08, 0.10)
    love.graphics.rectangle("fill", bx, by, bw, bh)
    local frac = math.max(0, math.min(1, jf.hp / jf.hpMax))
    love.graphics.setColor(0.85, 0.18, 0.22)
    love.graphics.rectangle("fill", bx, by, bw * frac, bh)
    love.graphics.setColor(1, 0.85, 0.40, 0.9)
    love.graphics.rectangle("line", bx - 2, by - 2, bw + 4, bh + 4, 2)
  end
end

-- ============================================================
-- MP: OVERLAY DE JUGADOR LOCAL NOQUEADO
-- ============================================================
local function dibujarOverlayKO()
  -- Solo se muestra si el jugador local esta KO (hp <= 0 pero sigue vivo
  -- porque estamos en MP). La logica se pone en update.lua; aqui solo
  -- reaccionamos al flag que ya expone J.robin.
  if not Red.activo then return end
  if not J.robin or J.robin.hp > 0 then return end
  if J.estadoFinNivel then return end

  local W, H = constantes.ANCHO_VIRTUAL, constantes.ALTO_VIRTUAL
  local t = love.timer.getTime()
  local pulso = 0.5 + 0.5 * math.sin(t * 2)

  -- Tinte rojo tenue pulsante
  love.graphics.setColor(0.55, 0.02, 0.02, 0.28 + pulso * 0.10)
  love.graphics.rectangle("fill", 0, 0, W, H)

  -- Vineta roja en los bordes
  for i = 0, 9 do
    local a = (1 - i / 10) * 0.22
    love.graphics.setColor(0, 0, 0, a)
    local g = i * 5
    love.graphics.rectangle("fill", 0, g, W, 5)
    love.graphics.rectangle("fill", 0, H - g - 5, W, 5)
    love.graphics.rectangle("fill", g, 0, 5, H)
    love.graphics.rectangle("fill", W - g - 5, 0, 5, H)
  end

  -- Panel central
  local pw, ph = 320, 90
  local px = (W - pw) / 2
  local py = (H - ph) / 2

  love.graphics.setColor(0.10, 0.03, 0.05, 0.92)
  love.graphics.rectangle("fill", px, py, pw, ph, 8)
  love.graphics.setColor(1, 0.35, 0.35, 0.9)
  love.graphics.setLineWidth(2)
  love.graphics.rectangle("line", px, py, pw, ph, 8)
  love.graphics.setLineWidth(1)

  esquina(px + 6, py + 6, 1, 1, ROJO_KO, 1.0, 10)
  esquina(px + pw - 6, py + 6, -1, 1, ROJO_KO, 1.0, 10)
  esquina(px + 6, py + ph - 6, 1, -1, ROJO_KO, 1.0, 10)
  esquina(px + pw - 6, py + ph - 6, -1, -1, ROJO_KO, 1.0, 10)

  local f = love.graphics.getFont()
  local txt1 = "ESTAS NOQUEADO"
  local esc1 = 1.6
  local tw1 = f:getWidth(txt1) * esc1
  love.graphics.setColor(0, 0, 0, 0.85)
  love.graphics.print(txt1, W / 2 - tw1 / 2 + 2, py + 14 + 2, 0, esc1, esc1)
  love.graphics.setColor(1, 0.55, 0.55, 0.85 + pulso * 0.15)
  love.graphics.print(txt1, W / 2 - tw1 / 2, py + 14, 0, esc1, esc1)

  local txt2 = "Tu companero puede revivirte"
  local txt3 = "o limpiar la sala para levantarte"
  local tw2 = f:getWidth(txt2)
  love.graphics.setColor(0.90, 0.85, 0.90)
  love.graphics.print(txt2, W / 2 - tw2 / 2, py + 48)
  love.graphics.setColor(0.75, 0.70, 0.80)
  love.graphics.print(txt3, W / 2 - f:getWidth(txt3) / 2, py + 64)
end

-- Panel del companero: nombre, vida y flecha hacia el si sale de pantalla
function J.dibujarCompanero(c, i)
  local W, H = constantes.ANCHO_VIRTUAL, constantes.ALTO_VIRTUAL
  local frac = math.max(0, math.min(1, (c.hp or 0) / math.max(1, c.hpMax or 1)))
  local HUD = require("src.ui.hud")
  local k, w = HUD.escalaActual or 1, 160
  local lg = love.graphics
  lg.push()
  lg.translate(10, (HUD.fondo or 100) + 2 + ((i or 1) - 1) * 27 * k)
  lg.scale(k, k)
  lg.setColor(0.04, 0.05, 0.10, 0.82); lg.rectangle("fill", 0, 0, w, 24, 6)
  lg.setColor(0.55, 0.85, 1.0, 0.8); lg.rectangle("line", 0, 0, w, 24, 6)
  lg.setColor(0.55, 0.85, 1.0); lg.circle("fill", 10, 8, 3.5)
  lg.setColor(1, 1, 1); lg.print(c.nombre or Red.nombrePeer or "Companero", 18, 2, 0, 0.75, 0.75)
  local estado = frac <= 0 and "CAIDO" or (math.ceil(c.hp or 0) .. "/" .. math.floor(c.hpMax or 0))
  lg.setColor(1, frac <= 0 and 0.4 or 1, frac <= 0 and 0.4 or 1)
  lg.print(estado, w - 8 - lg.getFont():getWidth(estado) * 0.7, 3, 0, 0.7, 0.7)
  lg.setColor(0.18, 0.06, 0.08); lg.rectangle("fill", 8, 15, w - 16, 5, 2)
  lg.setColor(1 - frac * 0.7, 0.25 + frac * 0.65, 0.30)
  lg.rectangle("fill", 8, 15, (w - 16) * frac, 5, 2)
  lg.pop()
  local Z = J.zoomActual or 1
  local sx, sy = (c.x - (J.camXActual or 0)) * Z, (c.y - (J.camYActual or 0)) * Z
  if sx < 0 or sx > W or sy < 0 or sy > H then
    local a = math.atan2(sy - H / 2, sx - W / 2)
    local px = math.max(16, math.min(W - 16, sx))
    local py = math.max(16, math.min(H - 16, sy))
    love.graphics.setColor(0.55, 0.85, 1.0)
    love.graphics.polygon("fill", px + math.cos(a) * 9, py + math.sin(a) * 9,
      px + math.cos(a + 2.5) * 7, py + math.sin(a + 2.5) * 7,
      px + math.cos(a - 2.5) * 7, py + math.sin(a - 2.5) * 7)
  end
  love.graphics.setColor(1, 1, 1, 1)
end

-- ============================================================
-- DIBUJO PRINCIPAL
-- ============================================================

function J.dibujar()
  love.graphics.setColor(0, 0, 0)
  love.graphics.rectangle("fill", 0, 0, constantes.ANCHO_VIRTUAL, constantes.ALTO_VIRTUAL)

  local rx, ry = J.salaWorldPos(J.salaActual)
  local Z = Config.get("zoom") or constantes.ZOOM
  local anchoVis = constantes.ANCHO_VIRTUAL / Z
  local altoVis  = constantes.ALTO_VIRTUAL  / Z

  local camX = J.robin.x - anchoVis / 2
  local camY = J.robin.y - altoVis  / 2

  local maxX = rx + J.RW - anchoVis
  local maxY = ry + J.RH - altoVis

  if maxX < rx then
    camX = rx + (J.RW - anchoVis) / 2
  else
    camX = math.max(rx, math.min(camX, maxX))
  end
  if maxY < ry then
    camY = ry + (J.RH - altoVis) / 2
  else
    camY = math.max(ry, math.min(camY, maxY))
  end

  local shx, shy = Juice.offsetCamara()
  camX = camX + shx
  camY = camY + shy

  J.camXActual, J.camYActual, J.zoomActual = camX, camY, Z

  love.graphics.push()
  love.graphics.scale(Z, Z)
  love.graphics.translate(-camX, -camY)

  -- ============================================================
  -- PASADA 1
  -- ============================================================
  J.dibujarSuelo(rx, ry)
  pcall(Sangre.dibujarSuelo, rx, ry)
  J.dibujarEfectosMundo()
  Juice.dibujarAmbiente()
  J.dibujarDecoracionesSuelo(rx, ry)

  -- ============================================================
  -- PASADA 2
  -- ============================================================
  if J.salaActual.joy then J.salaActual.joy:dibujar() end

  -- Altar de las salas especiales (tesoro / fuente de vida)
  if J.salaActual.tipo == "tesoro" or J.salaActual.tipo == "cura" then
    local ax, ay = rx + J.RW / 2, ry + J.RH / 2
    local pul = 0.5 + 0.5 * math.sin(love.timer.getTime() * 3)
    local c = (J.salaActual.tipo == "tesoro") and {1.0, 0.85, 0.30} or {0.45, 1.0, 0.60}
    love.graphics.setColor(0, 0, 0, 0.35)
    love.graphics.ellipse("fill", ax, ay + 6, 18, 6)
    love.graphics.setColor(c[1], c[2], c[3], 0.25 + 0.25 * pul)
    love.graphics.circle("fill", ax, ay, 16 + pul * 3)
    love.graphics.setColor(c[1], c[2], c[3], 0.9)
    love.graphics.circle("line", ax, ay, 12)
    love.graphics.setColor(1, 1, 1, 0.8)
    love.graphics.circle("fill", ax, ay, 3)
  end

  if J.salaActual.portalSalida then
    local p = J.salaActual.portalSalida
    local pulso = 0.5 + 0.5 * math.sin(p.timer * 4)
    love.graphics.setColor(0.20, 0.55, 0.95, 0.35 + pulso * 0.25)
    love.graphics.ellipse("fill", p.x, p.y, 30 * (1 + pulso * 0.1), 12 * (1 + pulso * 0.1))
    love.graphics.setColor(0.60, 0.90, 1.0, 0.85)
    love.graphics.ellipse("line", p.x, p.y, 26, 10)
    love.graphics.setColor(0.90, 0.98, 1.0, 0.95)
    love.graphics.ellipse("fill", p.x, p.y, 14, 6)
  end

  -- ============================================================
  -- PASADA 3: entidades
  -- ============================================================
  for _, d in ipairs(J.drops) do d:dibujar() end
  for p in J.poolFlechas:iterarActivos() do p:dibujar() end
  for p in J.poolFlechasEnemigas:iterarActivos() do p:dibujar() end

  -- En un cliente de MP los enemigos/jefe locales nunca se simulan de
  -- verdad (el host es la autoridad); dibujarlos aqui ademas de los
  -- "remotos" de mas abajo los duplicaba en pantalla, quietos en su
  -- posicion de spawn, encima de los de verdad.
  if J.salaActual.jefe then J.salaActual.jefe:dibujar() end
  for _, e in ipairs(J.salaActual.enemigos) do e:dibujar() end

  Bend.dibujarMundo(J)

  for _, c in ipairs(J.cortes) do J.dibujarCorte(c) end

  if J.dibujarExtrasMundo then J.dibujarExtrasMundo() end

  pcall(Pets.dibujar)
  J.robin:dibujar()
  if not Red.activo then
    for _, b in ipairs(require("src.sistemas.bots").lista) do dibujarJugadorRemoto(b) end
  end

  -- ============================================================
  -- MP: jugador remoto, enemigos, jefe, proyectiles
  -- ============================================================
  if Red.activo then
    if J.remotos then
      for _, r in pairs(J.remotos) do
        dibujarJugadorRemoto(r)
      end
    end

    require("src.red.coop").dibujarAjenos(J)

    if not Red.esHost and J.remotosDrops then
      for _, d in pairs(J.remotosDrops) do
        if d.tipo == "gema" then love.graphics.setColor(0.30, 0.90, 0.95)
        else love.graphics.setColor(1.00, 0.85, 0.30) end
        love.graphics.circle("fill", d.x, d.y, 4)
        love.graphics.setColor(1, 1, 1, 0.9)
        love.graphics.circle("fill", d.x - 1, d.y - 1, 1.5)
      end
    end
  end

  -- ============================================================
  -- PASADA 4: paredes
  -- ============================================================
  J.dibujarParedes(rx, ry)

  -- ============================================================
  -- PASADA 5: FX por encima
  -- ============================================================
  pcall(Sangre.dibujarAire)
  pcall(FX.dibujar)
  Juice.dibujarMundo()
  J.dibujarNotificaciones()

  love.graphics.pop()

  if J.dibujarIluminacion then pcall(J.dibujarIluminacion) end

  Juice.dibujarPantalla(constantes.ANCHO_VIRTUAL, constantes.ALTO_VIRTUAL, J.salaActual.bioma)

  -- ============================================================
  -- UI
  -- ============================================================
  pcall(function() require("src.ui.vitales").dibujarPantalla() end)
  if Red.activo then
    for i, c in ipairs(J.remotos or {}) do J.dibujarCompanero(c, i) end
  end
  J.joyMover:dibujar()
  J.joyApuntar:dibujar()

  for i, b in ipairs(J.botonesHabilidad or {}) do
    local cd = J.cooldownsHabilidad[i] or 0
    do -- sincroniza el boton con el cooldown real (arco dorado y destello "listo")
      local hh = J.robin.personaje and J.robin.personaje.habilidades and J.robin.personaje.habilidades[i]
      b.cooldown = cd
      b.cooldownTotal = (hh and hh.cooldown) or cd
    end
    b:dibujar()
  end

  if J.dibujarBotonesExtra then J.dibujarBotonesExtra() end

  pcall(function() require("src.sistemas.corrupcion").dibujar() end)

  J.botonPausa:dibujar()
  HUD.dibujar(J.robin, J.nivel)
  if J.dibujarBarraJefe then J.dibujarBarraJefe() end
  pcall(function() require("src.sistemas.dialogo_jefe").dibujar(constantes.ANCHO_VIRTUAL) end)
  Minimapa.dibujar(J.nivel, 15)
  Minimapa.dibujarSalas(J.salas, J.salaActual, constantes.ANCHO_VIRTUAL - 8, 26)

  if J.puedeInteractuar then J.botonInteractuar:dibujar() end

  if J.dialogoJoy then
    love.graphics.setColor(0, 0, 0, 0.80)
    love.graphics.rectangle("fill",
      constantes.ANCHO_VIRTUAL / 2 - 100, constantes.ALTO_VIRTUAL / 2 - 40, 200, 95, 4)
    love.graphics.setColor(0.9, 0.55, 0.75)
    love.graphics.rectangle("line",
      constantes.ANCHO_VIRTUAL / 2 - 100, constantes.ALTO_VIRTUAL / 2 - 40, 200, 95, 4)
    love.graphics.setColor(1, 1, 1)
    local txt = "Joy: Te curo por 15 monedas?"
    local f = love.graphics.getFont()
    local tw = f:getWidth(txt)
    love.graphics.print(txt, (constantes.ANCHO_VIRTUAL - tw) / 2, constantes.ALTO_VIRTUAL / 2 - 25)
    love.graphics.setColor(0.85, 0.85, 0.85)
    local txt2 = "Monedas: " .. J.robin.monedas .. "  HP: " .. J.robin.hp .. "/" .. J.robin.hpMax
    local tw2 = f:getWidth(txt2)
    love.graphics.print(txt2, (constantes.ANCHO_VIRTUAL - tw2) / 2, constantes.ALTO_VIRTUAL / 2 - 5)
    J.botonCuraSi:dibujar()
    J.botonCuraNo:dibujar()
  end

  local MuerteUI = require("src.estados.juego.muerte_ui")
  MuerteUI.dibujar()

  -- ============================================================
  -- MP: overlay de jugador KO (por encima de todo menos pausa)
  -- ============================================================
  dibujarOverlayKO()

  if J.salaActual.portalSalida then
    love.graphics.setColor(1, 0.9, 0.3)
    local f = love.graphics.getFont()
    local txt = "Entra al portal para continuar"
    local tw = f:getWidth(txt)
    love.graphics.print(txt, (constantes.ANCHO_VIRTUAL - tw) / 2, 70)
  end

  Bend.dibujarHUD()

  if J.pausado then
    dibujarMenuPausa()
  end

  -- Seleccion de bendiciones (por encima de todo)
  if J.bendicionUI then Bend.dibujarUI(J) end
end

-- ============================================================
-- BARRA DE VIDA DEL JEFE (HUD superior)
-- ============================================================
function J.dibujarBarraJefe()
  local jf = J.salaActual and J.salaActual.jefe
  if not jf or not jf.vivo or not jf.barraSuperior then return end
  if jf.estado == "intro" then return end
  local lg = love.graphics

  local N = jf.barras or 1
  local w, h = 280, 10
  local x = (constantes.ANCHO_VIRTUAL - w) / 2
  local y = 30

  -- colores por barra (la ultima siempre es roja intensa)
  local PAL = {
    { 0.85, 0.18, 0.22 }, { 0.95, 0.50, 0.15 }, { 0.95, 0.80, 0.20 },
    { 0.55, 0.85, 0.30 }, { 0.30, 0.75, 0.95 }, { 0.75, 0.40, 0.95 },
  }
  local idx = (jf.barraIdx or 0)           -- barras ya rotas
  local seg = jf.hpMax / N
  local baseSeg = jf.hpMax - seg * (idx + 1)       -- hp donde acaba la barra actual
  local fracBarra = math.max(0, math.min(1, (jf.hp - baseSeg) / seg))
  local fracFant = math.max(0, math.min(1, ((jf.hpFantasma or jf.hp) - baseSeg) / seg))
  local c = PAL[((N - 1 - idx) % #PAL) + 1]
  local cSig = PAL[((N - 2 - idx) % #PAL) + 1]

  lg.setColor(0, 0, 0, 0.78)
  lg.rectangle("fill", x - 3, y - 3, w + 6, h + 6, 3)
  -- fondo = color de la barra siguiente (asi se ve "debajo" de la actual)
  if idx < N - 1 then
    lg.setColor(cSig[1] * 0.55, cSig[2] * 0.55, cSig[3] * 0.55)
  else
    lg.setColor(0.22, 0.08, 0.10)
  end
  lg.rectangle("fill", x, y, w, h)
  -- estela de dano
  lg.setColor(1, 0.95, 0.85, 0.85)
  lg.rectangle("fill", x, y, w * fracFant, h)
  -- barra actual
  local pulso = (jf.estado == "quebrado") and (0.6 + 0.4 * math.sin(love.timer.getTime() * 18)) or 1
  lg.setColor(c[1] * pulso, c[2] * pulso, c[3] * pulso)
  lg.rectangle("fill", x, y, w * fracBarra, h)
  lg.setColor(1, 1, 1, 0.25)
  lg.rectangle("fill", x, y, w * fracBarra, h * 0.4)

  if N == 1 then
    lg.setColor(1, 1, 1, 0.55)
    for _, u in ipairs(jf.umbrales or {}) do
      lg.rectangle("fill", x + w * u - 0.5, y - 2, 1, h + 4)
    end
  end
  lg.setColor(1, 0.85, 0.40, 0.9)
  lg.rectangle("line", x - 3, y - 3, w + 6, h + 6, 3)

  -- barras restantes (pips)
  if N > 1 then
    for i = 1, N do
      local px = x + w + 10 + (i - 1) * 8
      local viva = (i > idx + 0) and (i - 1 >= idx)
      local roto = (i - 1) < idx
      if roto then lg.setColor(0.18, 0.18, 0.2, 0.9)
      else
        local cc = PAL[((N - i) % #PAL) + 1]
        lg.setColor(cc[1], cc[2], cc[3], 0.95)
      end
      lg.rectangle("fill", px, y + 1, 6, h - 2, 1)
      lg.setColor(0, 0, 0, 0.8)
      lg.rectangle("line", px, y + 1, 6, h - 2, 1)
    end
  end

  -- barrera
  local br = jf.barrera
  local yb = y + h + 5
  if br and br.hp > 0 then
    lg.setColor(0, 0, 0, 0.7)
    lg.rectangle("fill", x - 2, yb - 1, w + 4, 7, 2)
    lg.setColor(br.color[1] * 0.35, br.color[2] * 0.35, br.color[3] * 0.35)
    lg.rectangle("fill", x, yb, w, 5)
    lg.setColor(br.color[1], br.color[2], br.color[3])
    lg.rectangle("fill", x, yb, w * math.max(0, br.hp / br.hpMax), 5)
    lg.setColor(1, 1, 1, 0.3)
    lg.rectangle("fill", x, yb, w * math.max(0, br.hp / br.hpMax), 2)
    lg.setColor(1, 1, 1, 0.9)
    lg.print(br.nombre, x + w + 10, yb - 4, 0, 0.7, 0.7)
  end

  local f = lg.getFont()
  local txt = jf.nombre or "Jefe"
  if jf.subtitulo and jf.subtitulo ~= "" then txt = txt .. ", " .. jf.subtitulo end
  local tw = f:getWidth(txt)
  lg.setColor(0, 0, 0, 0.9)
  lg.print(txt, (constantes.ANCHO_VIRTUAL - tw) / 2 + 1, y - 17)
  lg.setColor(1, 0.92, 0.75)
  lg.print(txt, (constantes.ANCHO_VIRTUAL - tw) / 2, y - 18)

  local t2
  if jf.invulnerableT and jf.invulnerableT > 0 then
    lg.setColor(0.7, 0.9, 1.0, 0.8)
    t2 = "INVULNERABLE"
  elseif jf.estado == "quebrado" then
    lg.setColor(1, 0.85, 0.25, 0.7 + 0.3 * math.sin(love.timer.getTime() * 14))
    t2 = "QUEBRADO!  GOLPEA AHORA"
  end
  if t2 then
    lg.print(t2, (constantes.ANCHO_VIRTUAL - f:getWidth(t2)) / 2, yb + ((br and br.hp > 0) and 8 or 3))
  end
end

local dibujarBase = J.dibujar
function J.dibujar(...)
  dibujarBase(...)
  local p = J.reviveInfo
  if not p then return end
  local w = require("src.constantes").ANCHO_VIRTUAL
  love.graphics.setColor(0, 0, 0, 0.7)
  love.graphics.rectangle("fill", w / 2 - 90, 60, 180, 34, 6)
  love.graphics.setColor(0.4, 1, 0.55)
  love.graphics.rectangle("fill", w / 2 - 80, 82, 160 * math.min(1, p), 6)
  love.graphics.setColor(1, 1, 1)
  love.graphics.printf(p > 0 and "Reviviendo..." or "Quedate quieto para revivir", w / 2 - 90, 64, 180, "center")
end
return J
