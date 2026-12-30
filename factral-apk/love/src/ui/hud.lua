-- Se carga al arrancar (no en mitad de la partida). Si fallara, el HUD sigue sin esos efectos.
local okVit, Vit = pcall(require, "src.ui.vitales")
if not okVit then
  print("[HUD] sin vitales: " .. tostring(Vit))
  local nada = function() return 0 end
  Vit = setmetatable({}, { __index = function() return nada end })
end

local constantes = require("src.constantes")
local Config     = require("src.datos.config")

local HUD = {}

-- ============================================================
-- PALETA
-- ============================================================
local AZUL_MEDIO     = {0.15, 0.35, 0.75}
local AZUL_BRILLO    = {0.55, 0.85, 1.00}
local AZUL_CLARO     = {0.85, 0.95, 1.00}
local DORADO         = {1.00, 0.80, 0.30}
local DORADO_CLARO   = {1.00, 0.95, 0.65}
local ROJO_VIDA      = {0.90, 0.25, 0.35}
local ROJO_VIDA_OSC  = {0.35, 0.08, 0.12}
local CIAN_ESCUDO    = {0.35, 0.85, 1.00}
local CIAN_ESCUDO_OS = {0.10, 0.30, 0.50}
local AMARILLO_STAM  = {1.00, 0.85, 0.30}
local AZUL_MANA      = {0.35, 0.55, 1.00}
local BALA_ACTIVA    = {1.00, 0.85, 0.30}
local BALA_GASTADA   = {0.30, 0.25, 0.15}

-- ============================================================
-- ESTADO INTERNO
-- ============================================================
local tGlobal = 0
local hpFlash = 0
local escudoFlash = 0
local ultimoHp = -1
local ultimoEscudo = -1

local nivelMostrado = nil
local nivelTimer = 0
local NIVEL_DURACION = 3.0
local NIVEL_FADE_IN = 0.3
local NIVEL_FADE_OUT = 0.8

-- ============================================================
-- HELPERS
-- ============================================================

local function esquina(x, y, ox, oy, color, alpha, s)
  s = s or 6
  love.graphics.setColor(color[1], color[2], color[3], alpha)
  love.graphics.setLineWidth(1.8)
  love.graphics.line(x, y, x + s * ox, y)
  love.graphics.line(x, y, x, y + s * oy)
  love.graphics.setLineWidth(1)
end

-- ============================================================
-- CORAZONES
-- ============================================================

local function dibujarCorazon(cx, cy, tamano, hpParcial, flash)
  local w = tamano
  local colorLleno
  local colorSombra
  if hpParcial >= 2 then
    colorLleno = ROJO_VIDA
    colorSombra = ROJO_VIDA_OSC
  elseif hpParcial >= 1 then
    colorLleno = {0.65, 0.20, 0.28}
    colorSombra = ROJO_VIDA_OSC
  else
    colorLleno = {0.20, 0.10, 0.15}
    colorSombra = {0.10, 0.05, 0.08}
  end

  if flash > 0 then
    colorLleno = {
      colorLleno[1] + (1 - colorLleno[1]) * flash,
      colorLleno[2] + (1 - colorLleno[2]) * flash,
      colorLleno[3] + (1 - colorLleno[3]) * flash,
    }
  end

  love.graphics.setColor(0, 0, 0, 0.6)
  love.graphics.circle("fill", cx, cy + 2, w * 0.55)

  love.graphics.setColor(colorLleno)
  love.graphics.circle("fill", cx - w * 0.22, cy - w * 0.10, w * 0.32)
  love.graphics.circle("fill", cx + w * 0.22, cy - w * 0.10, w * 0.32)
  love.graphics.polygon("fill",
    cx - w * 0.52, cy - w * 0.02,
    cx + w * 0.52, cy - w * 0.02,
    cx, cy + w * 0.52)

  if hpParcial >= 1 then
    love.graphics.setColor(1, 1, 1, 0.35 + flash * 0.4)
    love.graphics.circle("fill", cx - w * 0.24, cy - w * 0.18, w * 0.10)
    love.graphics.circle("fill", cx + w * 0.20, cy - w * 0.18, w * 0.08)
  end

  love.graphics.setColor(colorSombra[1], colorSombra[2], colorSombra[3], 0.9)
  love.graphics.setLineWidth(1)
  love.graphics.circle("line", cx - w * 0.22, cy - w * 0.10, w * 0.32)
  love.graphics.circle("line", cx + w * 0.22, cy - w * 0.10, w * 0.32)
end

-- ============================================================
-- ESCUDOS
-- ============================================================

local function dibujarEscudo(cx, cy, radio, lleno, flash)
  local colorBorde
  local colorRelleno
  if lleno then
    colorBorde = CIAN_ESCUDO
    colorRelleno = {0.20, 0.55, 0.80}
  else
    colorBorde = {0.25, 0.35, 0.45}
    colorRelleno = {0.10, 0.15, 0.22}
  end

  if flash > 0 then
    colorBorde = {
      colorBorde[1] + (1 - colorBorde[1]) * flash,
      colorBorde[2] + (1 - colorBorde[2]) * flash,
      colorBorde[3] + (1 - colorBorde[3]) * flash,
    }
  end

  love.graphics.setColor(0, 0, 0, 0.5)
  love.graphics.circle("fill", cx, cy + 1.5, radio)

  love.graphics.setColor(colorRelleno[1], colorRelleno[2], colorRelleno[3], 0.9)
  love.graphics.circle("fill", cx, cy, radio - 1)

  if lleno then
    love.graphics.setColor(0.75, 0.95, 1.00, 0.6 + flash * 0.4)
    love.graphics.circle("fill", cx - radio * 0.25, cy - radio * 0.30, radio * 0.35)
  end

  love.graphics.setColor(colorBorde[1], colorBorde[2], colorBorde[3], 1)
  love.graphics.setLineWidth(1.5)
  love.graphics.circle("line", cx, cy, radio)
  love.graphics.setLineWidth(1)

  if lleno then
    love.graphics.setColor(1, 1, 1, 0.9)
    love.graphics.circle("fill", cx, cy, radio * 0.25)
  end
end

-- ============================================================
-- BARRA DE RECURSO (estamina / mana)
-- ============================================================

local function dibujarBarraRecurso(x, y, w, h, fraccion, tipo)
  local colorBase
  local colorBrillo
  if tipo == "mana" then
    colorBase = AZUL_MANA
    colorBrillo = {0.65, 0.80, 1.00}
  else
    colorBase = AMARILLO_STAM
    colorBrillo = {1.00, 0.95, 0.55}
  end

  love.graphics.setColor(0, 0, 0, 0.7)
  love.graphics.rectangle("fill", x - 3, y - 3, w + 6, h + 6, 4)
  love.graphics.setColor(0.08, 0.10, 0.18, 0.95)
  love.graphics.rectangle("fill", x, y, w, h, 3)

  local anchoLleno = w * fraccion
  if anchoLleno > 1 then
    love.graphics.setColor(colorBase[1] * 0.6, colorBase[2] * 0.6, colorBase[3] * 0.6)
    love.graphics.rectangle("fill", x, y, anchoLleno, h, 3)

    love.graphics.setColor(colorBase[1], colorBase[2], colorBase[3])
    love.graphics.rectangle("fill", x + 1, y + 1, anchoLleno - 2, h - 2, 2)

    love.graphics.setColor(colorBrillo[1], colorBrillo[2], colorBrillo[3], 0.7)
    love.graphics.rectangle("fill", x + 2, y + 1.5, anchoLleno - 4, 1.5)
  end

  love.graphics.setColor(AZUL_BRILLO[1], AZUL_BRILLO[2], AZUL_BRILLO[3], 0.75)
  love.graphics.rectangle("line", x, y, w, h, 3)

  esquina(x + 1, y + 1, 1, 1, DORADO, 0.85, 4)
  esquina(x + w - 1, y + 1, -1, 1, DORADO, 0.85, 4)
  esquina(x + 1, y + h - 1, 1, -1, DORADO, 0.85, 4)
  esquina(x + w - 1, y + h - 1, -1, -1, DORADO, 0.85, 4)

  if fraccion >= 0.99 then
    local pulso = 0.5 + 0.5 * math.sin(tGlobal * 4)
    love.graphics.setColor(colorBrillo[1], colorBrillo[2], colorBrillo[3], 0.4 + pulso * 0.3)
    love.graphics.setLineWidth(2)
    love.graphics.rectangle("line", x - 1, y - 1, w + 2, h + 2, 4)
    love.graphics.setLineWidth(1)
  end
end

-- ============================================================
-- BALAS (Coyote)
-- ============================================================
-- Muestra el recurso tipo "balas" como fila de puntitos (uno por bala).

local function dibujarBalas(x, y, cantidadMax, cantidadActual, recargando, timerRecarga)
  local radio = 6
  local espacio = 16

  -- Panel de fondo
  local anchoTotal = cantidadMax * espacio
  love.graphics.setColor(0, 0, 0, 0.6)
  love.graphics.rectangle("fill", x - 4, y - 4, anchoTotal + 4, radio * 2 + 8, 4)

  -- Borde
  love.graphics.setColor(AZUL_BRILLO[1], AZUL_BRILLO[2], AZUL_BRILLO[3], 0.5)
  love.graphics.rectangle("line", x - 4, y - 4, anchoTotal + 4, radio * 2 + 8, 4)

  -- Esquinas
  esquina(x - 3, y - 3, 1, 1, DORADO, 0.75, 4)
  esquina(x + anchoTotal, y - 3, -1, 1, DORADO, 0.75, 4)
  esquina(x - 3, y + radio * 2 + 3, 1, -1, DORADO, 0.75, 4)
  esquina(x + anchoTotal, y + radio * 2 + 3, -1, -1, DORADO, 0.75, 4)

  -- Puntitos
  for i = 1, cantidadMax do
    local cx = x + (i - 1) * espacio + radio / 2
    local cy = y + radio
    local lleno = i <= cantidadActual

    if lleno then
      -- Bala cargada: circulo dorado con brillo
      local pulso = 0.5 + 0.5 * math.sin(tGlobal * 6 + i * 0.5)
      love.graphics.setColor(BALA_ACTIVA[1], BALA_ACTIVA[2], BALA_ACTIVA[3], 0.25 + pulso * 0.15)
      love.graphics.circle("fill", cx, cy, radio + 2)

      love.graphics.setColor(0.85, 0.65, 0.20)
      love.graphics.circle("fill", cx, cy, radio)

      love.graphics.setColor(1, 0.90, 0.40)
      love.graphics.circle("fill", cx, cy, radio - 1.5)

      love.graphics.setColor(1, 1, 0.85, 0.9)
      love.graphics.circle("fill", cx - 1.5, cy - 1.5, 1.5)
    else
      -- Bala gastada: circulo vacio oscuro
      love.graphics.setColor(0.10, 0.08, 0.12, 0.9)
      love.graphics.circle("fill", cx, cy, radio)

      love.graphics.setColor(BALA_GASTADA[1], BALA_GASTADA[2], BALA_GASTADA[3], 0.85)
      love.graphics.setLineWidth(1.5)
      love.graphics.circle("line", cx, cy, radio)
      love.graphics.setLineWidth(1)
    end
  end

  -- Texto de recarga encima si esta recargando
  if recargando then
    local f = love.graphics.getFont()
    local txt = string.format("RECARGANDO %.1fs", timerRecarga)
    local tw = f:getWidth(txt) * 0.85
    local tx = x + anchoTotal / 2 - tw / 2
    local ty = y + radio * 2 + 8

    love.graphics.setColor(0, 0, 0, 0.7)
    love.graphics.print(txt, tx + 1, ty + 1, 0, 0.85, 0.85)
    love.graphics.setColor(1, 0.65, 0.30)
    love.graphics.print(txt, tx, ty, 0, 0.85, 0.85)
  end
end

-- ============================================================
-- PANEL CON ESQUINAS
-- ============================================================

local function dibujarPanelArcano(x, y, w, h)
  love.graphics.setColor(0.05, 0.08, 0.15, 0.85)
  love.graphics.rectangle("fill", x, y, w, h, 5)
  love.graphics.setColor(0.10, 0.15, 0.25, 0.4)
  love.graphics.rectangle("fill", x, y, w, h * 0.5, 5)

  love.graphics.setColor(AZUL_BRILLO[1], AZUL_BRILLO[2], AZUL_BRILLO[3], 0.7)
  love.graphics.rectangle("line", x, y, w, h, 5)

  esquina(x + 2, y + 2, 1, 1, DORADO, 0.9, 5)
  esquina(x + w - 2, y + 2, -1, 1, DORADO, 0.9, 5)
  esquina(x + 2, y + h - 2, 1, -1, DORADO, 0.9, 5)
  esquina(x + w - 2, y + h - 2, -1, -1, DORADO, 0.9, 5)
end

-- ============================================================
-- ICONOS
-- ============================================================

local function dibujarMoneda(cx, cy, radio)
  love.graphics.setColor(0, 0, 0, 0.6)
  love.graphics.circle("fill", cx, cy + 1, radio)

  love.graphics.setColor(0.85, 0.65, 0.15)
  love.graphics.circle("fill", cx, cy, radio)
  love.graphics.setColor(1, 0.90, 0.35)
  love.graphics.circle("fill", cx, cy, radio - 1)
  love.graphics.setColor(1, 0.98, 0.75, 0.9)
  love.graphics.circle("fill", cx - radio * 0.30, cy - radio * 0.30, radio * 0.30)

  love.graphics.setColor(0.55, 0.40, 0.08)
  love.graphics.setLineWidth(1)
  love.graphics.circle("line", cx, cy, radio)
end

local function dibujarGema(cx, cy, radio)
  love.graphics.setColor(0, 0, 0, 0.6)
  love.graphics.circle("fill", cx, cy + 1, radio * 0.8)

  love.graphics.setColor(0.20, 0.70, 0.85)
  love.graphics.polygon("fill",
    cx, cy - radio,
    cx + radio * 0.85, cy,
    cx, cy + radio,
    cx - radio * 0.85, cy)

  love.graphics.setColor(0.40, 0.90, 1.00)
  love.graphics.polygon("fill",
    cx, cy - radio * 0.7,
    cx + radio * 0.55, cy,
    cx, cy + radio * 0.7,
    cx - radio * 0.55, cy)

  love.graphics.setColor(1, 1, 1, 0.9)
  love.graphics.polygon("fill",
    cx, cy - radio * 0.4,
    cx + radio * 0.25, cy - radio * 0.05,
    cx, cy + radio * 0.15,
    cx - radio * 0.25, cy - radio * 0.05)

  love.graphics.setColor(0.10, 0.40, 0.55)
  love.graphics.setLineWidth(1)
  love.graphics.polygon("line",
    cx, cy - radio,
    cx + radio * 0.85, cy,
    cx, cy + radio,
    cx - radio * 0.85, cy)
end

-- Estrella de 5 puntas: icono de los Puntos de Arbol (SP del arbol
-- de habilidades, distintos del recurso "SP" de stamina/mana).
local function dibujarEstrellaArbol(cx, cy, radio)
  love.graphics.setColor(0, 0, 0, 0.6)
  love.graphics.circle("fill", cx, cy + 1, radio * 0.9)

  local function estrella(r1, r2)
    local pts = {}
    for i = 0, 9 do
      local ang = -math.pi / 2 + i * math.pi / 5
      local r = (i % 2 == 0) and r1 or r2
      table.insert(pts, cx + math.cos(ang) * r)
      table.insert(pts, cy + math.sin(ang) * r)
    end
    return pts
  end

  love.graphics.setColor(0.75, 0.35, 0.90)
  love.graphics.polygon("fill", estrella(radio, radio * 0.42))
  love.graphics.setColor(0.92, 0.70, 1.00)
  love.graphics.polygon("fill", estrella(radio * 0.6, radio * 0.25))
  love.graphics.setColor(0.35, 0.10, 0.45)
  love.graphics.setLineWidth(1)
  love.graphics.polygon("line", estrella(radio, radio * 0.42))
end

-- ============================================================
-- ACTUALIZAR
-- ============================================================

function HUD.actualizar(dt, jugador)
  tGlobal = tGlobal + dt

  if jugador then
    if ultimoHp == -1 then
      ultimoHp = jugador.hp
    elseif jugador.hp < ultimoHp then
      hpFlash = 1.0
      ultimoHp = jugador.hp
    elseif jugador.hp > ultimoHp then
      ultimoHp = jugador.hp
    end

    if ultimoEscudo == -1 then
      ultimoEscudo = jugador.escudo
    elseif jugador.escudo < ultimoEscudo then
      escudoFlash = 1.0
      ultimoEscudo = jugador.escudo
    elseif jugador.escudo > ultimoEscudo then
      ultimoEscudo = jugador.escudo
    end
  end

  if hpFlash > 0 then
    hpFlash = math.max(0, hpFlash - dt * 3)
  end
  if escudoFlash > 0 then
    escudoFlash = math.max(0, escudoFlash - dt * 3)
  end

  if nivelTimer > 0 then
    nivelTimer = math.max(0, nivelTimer - dt)
  end
end

function HUD.mostrarNivel(nivel)
  nivelMostrado = nivel
  nivelTimer = NIVEL_DURACION
end

-- ============================================================
-- DIBUJAR PRINCIPAL
-- ============================================================

function HUD.dibujar(jugador, nivel)
  local escala = Config.get("escalaHUD") or 1.0

  if nivel and nivel ~= nivelMostrado then
    nivelMostrado = nivel
    nivelTimer = NIVEL_DURACION
  end

  love.graphics.push()
  love.graphics.translate(10, 10)
  love.graphics.scale(escala, escala)

  -- ============================================================
  -- PLACA DE VIDA "CRISTAL": gema que late + barra segmentada con
  -- rastro de dano + barra de escudo. Se enciende al estar en peligro.
  -- ============================================================
  local lg = love.graphics
  local hpMax = math.max(1, jugador.hpMax or 6)
  local hp = jugador.hp or 0
  local frac = math.max(0, math.min(1, hp / hpMax))
  local pul = Vit.pulso()
  local peligro = Vit.peligro()
  local idle = 0.5 + 0.5 * math.sin(tGlobal * 2.2)

  -- placa
  lg.setColor(0.04, 0.03, 0.07, 0.90)
  lg.rectangle("fill", 0, 0, 160, 58, 7)
  lg.setColor(0.30 + 0.4 * peligro * pul, 0.07, 0.12, 0.55)
  lg.rectangle("fill", 0, 0, 160, 14, 7)
  lg.setColor(DORADO[1], DORADO[2], DORADO[3], 0.75)
  lg.rectangle("line", 0, 0, 160, 58, 7)
  esquina(2, 2, 1, 1, DORADO_CLARO, 0.95, 6)
  esquina(158, 2, -1, 1, DORADO_CLARO, 0.95, 6)
  esquina(2, 56, 1, -1, DORADO_CLARO, 0.95, 6)
  esquina(158, 56, -1, -1, DORADO_CLARO, 0.95, 6)

  -- gema latiendo
  local ex, ey = 22, 29
  local er = 11 + pul * 3 + hpFlash * 2 + idle * 0.6
  lg.setBlendMode("add")
  lg.setColor(1, 0.15, 0.2, 0.12 + 0.22 * pul + 0.10 * peligro)
  lg.circle("fill", ex, ey, er + 9)
  lg.setBlendMode("alpha")
  local gr = 0.25 + 0.65 * frac
  lg.setColor(gr, 0.05 + 0.1 * frac, 0.10 + 0.12 * frac, 1)
  lg.polygon("fill", ex, ey - er, ex + er * 0.82, ey, ex, ey + er, ex - er * 0.82, ey)
  lg.setColor(1, 0.45 + 0.4 * hpFlash, 0.5 + 0.4 * hpFlash, 0.55)
  lg.polygon("fill", ex, ey - er, ex + er * 0.82, ey, ex, ey - er * 0.1, ex - er * 0.2, ey - er * 0.45)
  lg.setColor(1, 1, 1, 0.65)
  lg.polygon("fill", ex - er * 0.35, ey - er * 0.35, ex - er * 0.05, ey - er * 0.62, ex - er * 0.02, ey - er * 0.2)
  lg.setColor(DORADO[1], DORADO[2], DORADO[3], 0.9)
  lg.polygon("line", ex, ey - er, ex + er * 0.82, ey, ex, ey + er, ex - er * 0.82, ey)

  -- barra segmentada de vida
  local bx, byy, bw, bh = 42, 7, 110, 12
  local n = math.min(40, math.max(1, math.floor(hpMax + 0.5)))
  local gap = n > 20 and 0 or 1
  local sw = (bw - gap * (n - 1)) / n
  local fantasma = Vit.fantasma()
  lg.setColor(0, 0, 0, 0.8)
  lg.rectangle("fill", bx - 1, byy - 1, bw + 2, bh + 2, 3)
  for i = 1, n do
    local sx = bx + (i - 1) * (sw + gap)
    local escala = hpMax / n
    local lleno = math.max(0, math.min(1, (hp - (i - 1) * escala) / escala))
    local rastro = math.max(0, math.min(1, (fantasma - (i - 1) * escala) / escala))
    lg.setColor(0.20, 0.05, 0.08, 1)
    lg.rectangle("fill", sx, byy, sw, bh)
    if rastro > lleno then
      lg.setColor(1.0, 0.75, 0.45, 0.9)
      lg.rectangle("fill", sx, byy, sw * rastro, bh)
    end
    if lleno > 0 then
      local br = 0.78 + 0.22 * pul * peligro + 0.25 * hpFlash
      lg.setColor(math.min(1, 0.92 * br), 0.16 + 0.3 * hpFlash, 0.26 + 0.3 * hpFlash, 1)
      lg.rectangle("fill", sx, byy, sw * lleno, bh)
      lg.setColor(1, 1, 1, 0.22)
      lg.rectangle("fill", sx, byy, sw * lleno, bh * 0.35)
    end
  end

  -- barra de escudo (cian)
  local escMax = jugador.escudoMax or 0
  local esc = jugador.escudo or 0
  if escMax > 0 then
    local m = math.min(escMax, 20)
    local ew = (bw - (m - 1)) / m
    for i = 1, m do
      local sx = bx + (i - 1) * (ew + 1)
      lg.setColor(CIAN_ESCUDO_OS[1], CIAN_ESCUDO_OS[2], CIAN_ESCUDO_OS[3], 0.95)
      lg.rectangle("fill", sx, byy + bh + 3, ew, 5)
      if i <= esc then
        local f = escudoFlash > 0 and 1 or 0.9
        lg.setColor(CIAN_ESCUDO[1] * f + escudoFlash * 0.3, CIAN_ESCUDO[2], CIAN_ESCUDO[3], 1)
        lg.rectangle("fill", sx, byy + bh + 3, ew, 5)
      end
    end
  end

  -- texto HP + Ultimo Aliento
  lg.setColor(0, 0, 0, 0.85)
  lg.print(math.ceil(hp) .. "/" .. math.floor(hpMax), bx + 1, byy + bh + 10, 0, 0.8, 0.8)
  lg.setColor(1, 0.88, 0.9)
  lg.print(math.ceil(hp) .. "/" .. math.floor(hpMax), bx, byy + bh + 9, 0, 0.8, 0.8)
  local disp = not jugador.alientoUsado
  local ax, ay = bx + bw - 6, byy + bh + 15
  lg.setColor(disp and 1 or 0.3, disp and 0.75 or 0.3, disp and 0.25 or 0.35, disp and (0.75 + 0.25 * idle) or 0.6)
  lg.polygon("fill", ax, ay - 5, ax + 4, ay + 1, ax, ay + 5, ax - 4, ay + 1)
  lg.setColor(0, 0, 0, 0.7)
  lg.polygon("line", ax, ay - 5, ax + 4, ay + 1, ax, ay + 5, ax - 4, ay + 1)
  -- ============================================================
  -- RECURSO (dentro de la placa): barra de SP/MP o balas
  -- ============================================================
  if jugador.recursoTipo == "balas" then
    dibujarBalas(42, 45, jugador.recursoMax or 6, jugador.recurso or 0,
      jugador.recargando or false, jugador.timerRecarga or 0)
  else
    local recursoMax = jugador.recursoMax or 100
    local fr = recursoMax > 0 and math.min(1, (jugador.recurso or 0) / recursoMax) or 0
    dibujarBarraRecurso(42, 44, 92, 9, fr, jugador.recursoTipo)
    local label = (jugador.recursoTipo == "mana") and "MP" or "SP"
    love.graphics.setColor(AZUL_CLARO[1], AZUL_CLARO[2], AZUL_CLARO[3], 0.95)
    love.graphics.print(label, 138, 42, 0, 0.8, 0.8)
  end

  -- ============================================================
  -- MONEDAS / GEMAS / PUNTOS DE ARBOL en una sola fila
  -- ============================================================
  local okArbol, puntosArbol = pcall(function()
    local Arbol = require("src.sistemas.arbolHabilidades")
    local id = jugador.personaje and jugador.personaje.id
    return id and Arbol.sp(id) or 0
  end)
  local fy, fw, fh = 62, 52, 20
  local function ficha(x, icono, radio, valor, r, g, b)
    dibujarPanelArcano(x, fy, fw, fh)
    icono(x + 11, fy + fh / 2, radio)
    local txt = tostring(valor)
    local ancho = love.graphics.getFont():getWidth(txt)
    local k = math.min(0.85, (fw - 24) / math.max(1, ancho))
    love.graphics.setColor(r, g, b)
    love.graphics.print(txt, x + 20, fy + 4, 0, k, k)
  end
  ficha(0, dibujarMoneda, 6, jugador.monedas or 0, 1, 0.95, 0.75)
  ficha(54, dibujarGema, 7, jugador.gemas or 0, 0.85, 0.95, 1.00)
  ficha(108, dibujarEstrellaArbol, 7, okArbol and puntosArbol or 0, 0.90, 0.75, 1.00)

  -- Buffs
  local buffY = fy + fh + 4

  local buffVel = jugador.buffVelocidad or 0
  if buffVel > 0 then
    local pulso = 0.5 + 0.5 * math.sin(tGlobal * 6)
    local pw, ph = 60, 16

    love.graphics.setColor(0, 0, 0, 0.7)
    love.graphics.rectangle("fill", 0, buffY, pw, ph, 4)
    love.graphics.setColor(0.35, 0.90, 0.50, 0.5 + pulso * 0.3)
    love.graphics.rectangle("fill", 0, buffY, pw, ph, 4)
    love.graphics.setColor(0.55, 1.00, 0.70)
    love.graphics.rectangle("line", 0, buffY, pw, ph, 4)

    esquina(1, buffY + 1, 1, 1, DORADO, 0.9, 4)
    esquina(pw - 1, buffY + 1, -1, 1, DORADO, 0.9, 4)

    love.graphics.setColor(0.05, 0.10, 0.05)
    love.graphics.print("SPD+", 8, buffY + 1)

    buffY = buffY + ph + 4
  end

  local slow = jugador.slowTimer or 0
  if slow > 0 then
    local pw, ph = 60, 16
    love.graphics.setColor(0, 0, 0, 0.7)
    love.graphics.rectangle("fill", 0, buffY, pw, ph, 4)
    love.graphics.setColor(0.55, 0.85, 0.30, 0.5)
    love.graphics.rectangle("fill", 0, buffY, pw, ph, 4)
    love.graphics.setColor(0.75, 1.00, 0.45)
    love.graphics.rectangle("line", 0, buffY, pw, ph, 4)

    esquina(1, buffY + 1, 1, 1, DORADO, 0.9, 4)
    esquina(pw - 1, buffY + 1, -1, 1, DORADO, 0.9, 4)

    love.graphics.setColor(0.10, 0.05, 0.02)
    love.graphics.print("SLOW", 8, buffY + 1)

    buffY = buffY + ph + 4
  end

  love.graphics.pop()
  HUD.fondo = 10 + buffY * escala   -- donde termina el panel (para colocar al companero debajo)
  HUD.escalaActual = escala

  -- ============================================================
  -- INDICADOR DE NIVEL TEMPORAL
  -- ============================================================
  if nivel and nivelTimer > 0 then
    local alpha = 1
    local transcurrido = NIVEL_DURACION - nivelTimer
    if transcurrido < NIVEL_FADE_IN then
      alpha = transcurrido / NIVEL_FADE_IN
    elseif nivelTimer < NIVEL_FADE_OUT then
      alpha = nivelTimer / NIVEL_FADE_OUT
    end
    alpha = math.max(0, math.min(1, alpha))

    local cx = constantes.ANCHO_VIRTUAL / 2
    local txt = "Nivel " .. tostring(nivel)
    local f2 = love.graphics.getFont()
    local tw = f2:getWidth(txt)
    local th = f2:getHeight()
    local pw = tw + 40
    local ph = th + 14
    local px = cx - pw / 2
    local py = 55

    love.graphics.setColor(0.05, 0.08, 0.15, 0.85 * alpha)
    love.graphics.rectangle("fill", px, py, pw, ph, 6)
    love.graphics.setColor(0.10, 0.18, 0.30, 0.4 * alpha)
    love.graphics.rectangle("fill", px, py, pw, ph * 0.5, 6)

    love.graphics.setColor(AZUL_BRILLO[1], AZUL_BRILLO[2], AZUL_BRILLO[3], 0.7 * alpha)
    love.graphics.rectangle("line", px, py, pw, ph, 6)

    esquina(px + 2, py + 2, 1, 1, DORADO, 0.9 * alpha, 6)
    esquina(px + pw - 2, py + 2, -1, 1, DORADO, 0.9 * alpha, 6)
    esquina(px + 2, py + ph - 2, 1, -1, DORADO, 0.9 * alpha, 6)
    esquina(px + pw - 2, py + ph - 2, -1, -1, DORADO, 0.9 * alpha, 6)

    local tx = cx - tw / 2
    local ty = py + (ph - th) / 2

    love.graphics.setColor(0, 0, 0, 0.75 * alpha)
    love.graphics.print(txt, tx + 1, ty + 1)

    love.graphics.setColor(AZUL_BRILLO[1], AZUL_BRILLO[2], AZUL_BRILLO[3], 0.7 * alpha)
    love.graphics.print(txt, tx - 1, ty)
    love.graphics.print(txt, tx + 1, ty)
    love.graphics.print(txt, tx, ty - 1)
    love.graphics.print(txt, tx, ty + 1)

    love.graphics.setColor(1, 1, 1, alpha)
    love.graphics.print(txt, tx, ty)
  end
end

return HUD