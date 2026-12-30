-- ============================================================
-- HABILIDADES DE LYRA (v2 - Reescritura completa)
-- ============================================================
-- 1. Circulo Musical
--    Crea un circulo alrededor del jugador. Dura 10s y cura
--    1 HP cada 2s a Lyra y a sus aliados (MP). Visual: notas
--    arcoiris girando.
--
-- 2. Combinacion Musical
--    Activa un campo arcoiris durante 12s:
--      -50% dano recibido
--      +35% dano
--      +45% velocidad
--      +10% probabilidad de critico
--
-- 3. Sinfonia Infernal
--    Lluvia de notas que hacen dano. Al impactar dejan charcos
--    musicales que aplican slow (10%) y +5% dano recibido.
--    Al activarla, Lyra entra en FORMA SINFONICA durante 30s:
--      * apariencia de angel musical (visual en dibujo.lua)
--      * sus notas hacen mas dano
--      * el dash NO gasta resistencia
--      * aliados cercanos reciben +5% a TODAS sus stats de forma
--        PERMANENTE durante la run (acumulable hasta +50%)
--      * al morir, ganar o salir se PIERDE el buff
-- ============================================================

local J       = require("src.estados.juego.estado")
local Helpers = require("src.estados.juego.habilidades.helpers")
local Juice   = require("src.sistemas.juice")
local Sangre  = require("src.sistemas.sangre")

-- ============================================================
-- HABILIDAD 1: CIRCULO MUSICAL
-- ============================================================
-- Crea J.robin.circuloMusical que se actualiza en combate.lua /
-- update.lua. Aqui solo se inicializa y se disparan las particulas.

function J.habilidadLyra1()
  local h = J.robin.personaje.habilidades[1]
  local j = J.robin

  local radio = (h.radio or 90) * (h.radioMult or 1.0)

  J.robin.circuloMusical = {
    radio        = radio,
    duracion     = h.duracion or 10.0,
    t            = 0,
    curaIntervalo = (h.curaCadaSegundos or 2.0) * (h.curaIntervaloMult or 1.0),
    ultimaCuraT  = 0,
    fase         = 0,
    curaExtra    = h.curaExtra or 0,
    agonia       = h.agonia or false,
    agoniaDanoMult = h.agoniaDanoMult or 1.0,
    curaEscudo   = h.curaEscudo or false,
  }

  -- Artes Negras: el Campo de Agonia cuesta vida al activarse
  Helpers.aplicarCosteVida(j, h)

  J.robin.invulnerable = math.max(J.robin.invulnerable, h.invulnerableDurante or 0.5)
  local colorAnillo = h.agonia and {0.75, 0.10, 0.20} or (h.curaEscudo and {0.85, 0.95, 1.0} or {0.75, 0.55, 1.0})
  pcall(function() Juice.anillo(J.robin.x, J.robin.y, radio, colorAnillo, 0.5) end)
  Helpers.reproducirDisparo()
end

-- ============================================================
-- HABILIDAD 2: COMBINACION MUSICAL
-- ============================================================
-- Buff de 12s aplicado a Lyra. Los aliados en MP se benefician
-- desde el lado del host cuando este autoriza.

function J.habilidadLyra2()
  local h = J.robin.personaje.habilidades[2]
  local r = J.robin

  r.combinacionT        = h.duracion or 12.0
  r.combinacionDano     = h.multiplicadorDano or 1.35
  r.combinacionVel      = h.multiplicadorVelocidad or 1.45
  r.combinacionDefensa  = h.reduccionDano or 0.50
  r.combinacionCrit     = h.critBonus or 0.10
  r.combinacionDrenVida   = h.drenVidaPorSeg or 0
  r.combinacionDrenAcum   = 0
  r.combinacionLifesteal  = h.lifestealBuff or 0

  -- Notificacion visual inmediata
  table.insert(J.cortes, {
    x = r.x, y = r.y,
    angulo = 0,
    tipo = "combinacion_musical",
    vida = 0.9,
    duracion = 0.9,
    radio = 90,
  })

  J.robin.invulnerable = math.max(J.robin.invulnerable, h.invulnerableDurante or 0.5)
  pcall(function()
    Juice.flash(1.0, 0.85, 0.95, 0.25, 0.3)
    Juice.chispas(J.robin.x, J.robin.y, 7, {1.0, 0.85, 0.95}, 70, 0.35)
  end)
  Helpers.reproducirDisparo()
end

-- ============================================================
-- HABILIDAD 3: SINFONIA INFERNAL (+ FORMA SINFONICA)
-- ============================================================
-- 1) Lluvia de notas musicales alrededor de Lyra.
-- 2) Al impactar dejan "charco_musical" (corte que persiste).
-- 3) Entra en FORMA SINFONICA 30s:
--    - dash gratis
--    - notas +dano (se aplica en atacarLyra)
--    - aliados ganan buff permanente acumulable

function J.habilidadLyra3()
  local h = J.robin.personaje.habilidades[3]
  local r = J.robin

  -- ============================================================
  -- LLUVIA DE NOTAS
  -- ============================================================
  local cantidad = 22 + (h.notasExtra or 0)
  local radioLluvia = h.radioLluvia or 140
  local velMult = h.notaVelMult or 1.0
  local sangradoNotas = h.sangradoNotas and {
    duracion = h.sangradoDuracion or 3.5,
    dps = h.sangradoDps or 2,
  } or nil

  for i = 1, cantidad do
    local ang = math.random() * math.pi * 2
    local dist = math.random() * radioLluvia
    local px = r.x + math.cos(ang) * dist
    local py = r.y + math.sin(ang) * dist

    -- Cada nota cae con un pequeño retraso escalonado
    table.insert(J.cortes, {
      x = px, y = py,
      angulo = 0,
      tipo = "nota_infernal",
      vida = 1.2,
      duracion = 1.2,
      delay = (i * 0.04) / velMult,
      dano = h.danoNota or 12,
      radioCharco = h.radioCharco or 26,
      duracionCharco = h.charcoDuracion or 6.0,
      danoCharco = h.danoCharco or 4,
      slowCharco = h.slowCharco or 0.10,
      aumentoDanoCharco = h.danoAumentoCharco or 0.05,
      impactado = false,
      sangrado = sangradoNotas,
      curaAliados = h.notaCuraAliados or false,
      corrupta = h.formaNegra or false,
    })
  end

  -- ============================================================
  -- FORMA SINFONICA
  -- ============================================================
  r.formaSinfonica  = true
  r.formaSinfonicaT = h.formaDuracion or 30.0
  r.formaSinfonicaSenda = h.formaNegra and "negra" or (h.formaBlanca and "blanca" or nil)

  -- Artes Negras: el Requiem Corrupto cuesta vida al activarse
  Helpers.aplicarCosteVida(r, h)

  -- Aplicar buff permanente a Lyra y aliados
  J.aplicarBuffSinfonicoAliados(
    h.buffAliado or 0.05,
    h.buffAliadoMaximo or 0.50
  )

  -- Visual de activacion
  table.insert(J.cortes, {
    x = r.x, y = r.y,
    angulo = 0,
    tipo = "forma_sinfonica_activada",
    vida = 1.2,
    duracion = 1.2,
    radio = 80,
  })

  J.robin.invulnerable = math.max(J.robin.invulnerable, h.invulnerableDurante or 1.0)
  pcall(function()
    Juice.flash(1.0, 0.95, 0.5, 0.4, 0.4)
    Juice.sacudir(5, 0.3)
    Juice.explosion(r.x, r.y, {0.85, 0.65, 1.0}, 1.8)
  end)
  Helpers.reproducirDisparo()
end

-- ============================================================
-- BUFF PERMANENTE DE ALIADOS (acumulable con maximo)
-- ============================================================
-- Aplica +cantidad a TODAS las stats base del jugador y del
-- companero (si hay MP). Acumulable hasta `maximo`. Se pierde
-- al morir/terminar run (lo limpia resetearVida en stats.lua).

function J.aplicarBuffSinfonicoAliados(cantidad, maximo)
  local r = J.robin
  local actual = r.buffSinfonicoPermanente or 0
  local nuevo = math.min(maximo, actual + cantidad)
  local delta = nuevo - actual
  r.buffSinfonicoPermanente = nuevo

  if delta > 0 then
    -- HP maximo
    local hpExtra = math.max(1, math.floor((r.hpMax or 6) * delta))
    r.hpMax = (r.hpMax or 6) + hpExtra
    r.hp    = math.min(r.hpMax, (r.hp or 0) + hpExtra)  -- tambien cura

    -- Escudo maximo
    local escExtra = math.max(0, math.floor((r.escudoMax or 3) * delta))
    r.escudoMax = (r.escudoMax or 3) + escExtra

    -- Velocidad
    r.velocidad = (r.velocidad or 90) * (1 + delta)

    -- Dano
    r.danoAtaque = (r.danoAtaque or 4) * (1 + delta)

    -- Cooldown de ataque (reduce a la mitad del porcentaje, para no romper el juego)
    r.cooldownAtaque = (r.cooldownAtaque or 0.3) * (1 - delta * 0.5)
    r.cooldownDisparoMax = r.cooldownAtaque

    -- Recurso maximo
    r.recursoMax = (r.recursoMax or 100) * (1 + delta)
    r.recurso = math.min(r.recursoMax, (r.recurso or 0) * (1 + delta))

    -- Notificacion
    J.agregarNotificacion(
      "+" .. math.floor(delta * 100) .. "% stats (Sinfonia)",
      r.x, r.y - 55, {1.0, 0.85, 0.40}
    )
  end

  -- Aliado MP (si existe)
  local okR, Red = pcall(require, "src.red")
  if okR and Red.activo then
    -- El buff visual se sincroniza por el snapshot
    for _, g in ipairs(J.remotos or {}) do
      local gActual = g.buffSinfonicoPermanente or 0
      g.buffSinfonicoPermanente = math.min(maximo, gActual + cantidad)
    end
  end
end

return true