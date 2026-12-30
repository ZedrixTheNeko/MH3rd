local J        = require("src.estados.juego.estado")
local sonidos  = require("src.datos.sonidos")
local Colisiones = require("src.sistemas.colisiones")

-- ============================================================
-- HELPERS LOCALES
-- ============================================================

local function snd(nombre)
  local s = sonidos[nombre]
  if s then s:stop() s:play() end
end

local function cerrarAtaque(coste, cooldown, sonido)
  J.robin:gastarResistencia(coste)
  J.robin.cooldownDisparo = cooldown
  if sonido then snd(sonido) end
end

local function danioCono(x, y, ang, rango, apertura, dano, empuje, stun)
  local hits = 0
  for _, e in ipairs(J.salaActual.enemigos) do
    if e.vivo then
      local dx, dy = e.x - x, e.y - y
      local d = math.sqrt(dx * dx + dy * dy)
      if d < rango + e.radio then
        local a = math.atan2(dy, dx)
        local dif = math.abs(((a - ang + math.pi) % (math.pi * 2)) - math.pi)
        if dif < apertura then
          local murio = e:recibirDanio(dano)
          hits = hits + 1
          if murio then
            J.soltarDrop(e.x, e.y, "moneda", e.datos.monedasAlMorir)
          elseif empuje and e.aplicarKnockback then
            e:aplicarKnockback(math.cos(ang), math.sin(ang), empuje)
            if stun and e.aplicarStun then e:aplicarStun(stun) end
          end
        end
      end
    end
  end

  if J.salaActual.jefe and J.salaActual.jefe.vivo then
    local jf = J.salaActual.jefe
    local dx, dy = jf.x - x, jf.y - y
    local d = math.sqrt(dx * dx + dy * dy)
    if d < rango + jf.radio then
      local a = math.atan2(dy, dx)
      local dif = math.abs(((a - ang + math.pi) % (math.pi * 2)) - math.pi)
      if dif < apertura then
        jf:recibirDanio(dano)
        hits = hits + 1
      end
    end
  end
  return hits
end

local function danioCirculo(x, y, radio, dano, empuje)
  local hits = 0
  for _, e in ipairs(J.salaActual.enemigos) do
    if e.vivo then
      local dx, dy = e.x - x, e.y - y
      local d = math.sqrt(dx * dx + dy * dy)
      if d < radio + e.radio then
        local murio = e:recibirDanio(dano)
        hits = hits + 1
        if murio then
          J.soltarDrop(e.x, e.y, "moneda", e.datos.monedasAlMorir)
        elseif empuje and e.aplicarKnockback and d > 0.01 then
          e:aplicarKnockback(dx / d, dy / d, empuje)
        end
      end
    end
  end
  if J.salaActual.jefe and J.salaActual.jefe.vivo then
    local jf = J.salaActual.jefe
    local dx, dy = jf.x - x, jf.y - y
    if math.sqrt(dx * dx + dy * dy) < radio + jf.radio then
      jf:recibirDanio(dano)
      hits = hits + 1
    end
  end
  return hits
end

local function avanzarJugador(dist, dx, dy)
  local r = J.robin
  local paso = 4
  local recorrido = 0
  while recorrido < dist do
    local nx, ny = r.x + dx * paso, r.y + dy * paso
    if Colisiones.circuloConMapa(nx, ny, r.radio, J.salaActual.mapa) then break end
    r.x, r.y = nx, ny
    recorrido = recorrido + paso
  end
  return recorrido
end

-- ============================================================
-- 1) ARQUERO (Robin) - arco
-- ============================================================
function J.atacarArquero(dirX, dirY)
  local p = J.poolFlechas:obtener()
  if not p then return end
  p:lanzar(J.robin.x, J.robin.y, dirX, dirY, 220, J.robin.danoAtaque, false, "flecha")
  cerrarAtaque(J.robin.costeAtaque, J.robin.cooldownAtaque, "disparo")
end

-- ============================================================
-- 2) MAGO (Merlin) - grimorio
-- ============================================================
function J.atacarMago(dirX, dirY)
  local p = J.poolFlechas:obtener()
  if not p then return end
  p:lanzar(J.robin.x, J.robin.y, dirX, dirY, 200, J.robin.danoAtaque, false, "fuego")
  J.robin:gastarResistencia(J.robin.costeAtaque)
  J.robin.cooldownDisparo = J.robin.cooldownAtaque
  if sonidos.fuego then sonidos.fuego:stop() sonidos.fuego:play()
  elseif sonidos.disparo then sonidos.disparo:stop() sonidos.disparo:play() end
end

-- ============================================================
-- 3) GUERRERO (Conan) - espada, combo de 3
-- ============================================================
function J.atacarGuerrero(dirX, dirY)
  local paso = J.robin.comboPaso
  J.robin.comboPaso = paso + 1
  if J.robin.comboPaso > 3 then J.robin.comboPaso = 1 end
  J.robin.comboTimer = 1.2

  local dano = J.robin.danoAtaque
  local esEstocada = false
  local rango, apertura, tipoCorte

  if paso == 1 then
    tipoCorte = "corte_izq"; rango = 34 * (J.robin.alcanceMult or 1); apertura = math.rad(80)
  elseif paso == 2 then
    tipoCorte = "corte_der"; rango = 34 * (J.robin.alcanceMult or 1); apertura = math.rad(80)
  else
    tipoCorte = "estocada"; dano = dano * 1.6; esEstocada = true
    rango = 50 * (J.robin.alcanceMult or 1); apertura = math.rad(35)
  end

  local anguloBase = math.atan2(dirY, dirX)

  J.robin.swingLado = (paso == 1) and 1 or -1
  J.robin.swingDur = 0.2
  J.robin.swingT = 0.2

  table.insert(J.cortes, {
    x = J.robin.x, y = J.robin.y,
    angulo = anguloBase, tipo = tipoCorte,
    vida = 0.25, duracion = 0.25,
  })

  local empuje = esEstocada and 220 or nil
  danioCono(J.robin.x, J.robin.y, anguloBase, rango, apertura, dano, empuje, nil)

  J.robin:gastarResistencia(J.robin.costeAtaque)
  J.robin.cooldownDisparo = J.robin.cooldownAtaque
  if sonidos.corte then sonidos.corte:stop() sonidos.corte:play()
  elseif sonidos.disparo then sonidos.disparo:stop() sonidos.disparo:play() end
end

-- ============================================================
-- 4) CAZADOR (Kael) - bumeran
-- ============================================================
function J.atacarCazador(dirX, dirY)
  local p = J.poolFlechas:obtener()
  if not p then return end
  p:lanzar(J.robin.x, J.robin.y, dirX, dirY, 260, J.robin.danoAtaque, false, "bumeran", J.robin)
  cerrarAtaque(J.robin.costeAtaque, J.robin.cooldownAtaque, "disparo")
end

-- ============================================================
-- 5) SHADOW - dagas gemelas, combo de 3 con bonus por la espalda
-- ============================================================
function J.atacarShadow(dirX, dirY)
  local r = J.robin
  local ang = math.atan2(dirY, dirX)
  local paso = r.comboPaso
  r.comboPaso = paso + 1
  if r.comboPaso > 3 then r.comboPaso = 1 end
  r.comboTimer = 0.9

  r.swingLado = -(r.swingLado or 1)
  r.swingDur = 0.14
  r.swingT = 0.14

  local dano = r.danoAtaque
  if paso == 3 then
    dano = dano * 1.5
    avanzarJugador(10, dirX, dirY)
  end

  table.insert(J.cortes, {
    x = r.x, y = r.y,
    angulo = ang, tipo = "tajo_dagas",
    lado = r.swingLado,
    vida = 0.16, duracion = 0.16,
  })

  for _, e in ipairs(J.salaActual.enemigos) do
    if e.vivo then
      local dx, dy = e.x - r.x, e.y - r.y
      local d = math.sqrt(dx * dx + dy * dy)
      if d < 30 + e.radio then
        local a = math.atan2(dy, dx)
        local dif = math.abs(((a - ang + math.pi) % (math.pi * 2)) - math.pi)
        if dif < math.rad(65) then
          local dm = dano
          if e.ultimaDirX and e.ultimaDirY then
            if e.ultimaDirX * dirX + e.ultimaDirY * dirY > 0.25 then
              dm = dano * 1.6
              J.agregarNotificacion("ESPALDA!", e.x, e.y - e.radio - 14, {1.0, 0.75, 0.25})
            end
          end
          local murio = e:recibirDanio(dm)
          if murio then
            J.soltarDrop(e.x, e.y, "moneda", e.datos.monedasAlMorir)
          elseif e.aplicarKnockback then
            e:aplicarKnockback(dirX, dirY, 60)
          end
        end
      end
    end
  end

  if J.salaActual.jefe and J.salaActual.jefe.vivo then
    local jf = J.salaActual.jefe
    local dx, dy = jf.x - r.x, jf.y - r.y
    local d = math.sqrt(dx * dx + dy * dy)
    if d < 30 + jf.radio then
      local a = math.atan2(dy, dx)
      local dif = math.abs(((a - ang + math.pi) % (math.pi * 2)) - math.pi)
      if dif < math.rad(65) then
        jf:recibirDanio(dano)
      end
    end
  end

  cerrarAtaque(r.costeAtaque, r.cooldownAtaque, "corte")
end

-- ============================================================
-- 6) VALQUIRIA (Brunilda) - lanza, combo de 3
-- ============================================================
function J.atacarValquiria(dirX, dirY)
  local paso = J.robin.comboPaso
  J.robin.comboPaso = paso + 1
  if J.robin.comboPaso > 3 then J.robin.comboPaso = 1 end
  J.robin.comboTimer = 1.5

  local anguloBase = math.atan2(dirY, dirX)
  local dano = J.robin.danoAtaque
  local rango, apertura
  local costeExtra = 1.0

  if paso == 3 then
    rango = 62 * (J.robin.alcanceMult or 1)
    apertura = math.rad(20)
    dano = dano * 1.25
    costeExtra = 1.3

    local dispersiones = { -15, 0, 15 }
    for _, grados in ipairs(dispersiones) do
      local ang = anguloBase + math.rad(grados)
      table.insert(J.cortes, {
        x = J.robin.x, y = J.robin.y,
        angulo = ang, tipo = "estocada_lanza",
        vida = 0.28, duracion = 0.28, rango = rango,
      })
      danioCono(J.robin.x, J.robin.y, ang, rango, apertura, dano, 200, nil)
    end
  else
    rango = 55 * (J.robin.alcanceMult or 1)
    apertura = math.rad(25)

    table.insert(J.cortes, {
      x = J.robin.x, y = J.robin.y,
      angulo = anguloBase, tipo = "estocada_lanza",
      vida = 0.22, duracion = 0.22, rango = rango,
    })

    local dirFinalX = math.cos(anguloBase)
    local dirFinalY = math.sin(anguloBase)

    for _, e in ipairs(J.salaActual.enemigos) do
      if e.vivo then
        local dx = e.x - J.robin.x
        local dy = e.y - J.robin.y
        local d = math.sqrt(dx * dx + dy * dy)
        if d < rango + e.radio then
          local angE = math.atan2(dy, dx)
          local dif = math.abs(((angE - anguloBase + math.pi) % (math.pi * 2)) - math.pi)
          if dif < apertura then
            local murio = e:recibirDanio(dano)
            if murio then
              J.soltarDrop(e.x, e.y, "moneda", e.datos.monedasAlMorir)
            elseif e.aplicarKnockback then
              e:aplicarKnockback(dirFinalX, dirFinalY, 150)
            end
          end
        end
      end
    end

    if J.salaActual.jefe and J.salaActual.jefe.vivo then
      local jf = J.salaActual.jefe
      local dx = jf.x - J.robin.x
      local dy = jf.y - J.robin.y
      local d = math.sqrt(dx * dx + dy * dy)
      if d < rango + jf.radio then
        local angE = math.atan2(dy, dx)
        local dif = math.abs(((angE - anguloBase + math.pi) % (math.pi * 2)) - math.pi)
        if dif < apertura then
          jf:recibirDanio(dano)
        end
      end
    end
  end

  J.robin:gastarResistencia(J.robin.costeAtaque * costeExtra)
  J.robin.cooldownDisparo = J.robin.cooldownAtaque
  if sonidos.corte then sonidos.corte:stop() sonidos.corte:play()
  elseif sonidos.disparo then sonidos.disparo:stop() sonidos.disparo:play() end
end

-- ============================================================
-- 7) PISTOLERO (Coyote) - revolver
-- ============================================================
function J.atacarPistolero(dirX, dirY)
  if J.robin.recargando then return end
  if J.robin.recurso <= 0 then return end

  local dualActivo = (J.robin.dualWield or 0) > 0
  local anguloBase = math.atan2(dirY, dirX)

  table.insert(J.cortes, {
    x = J.robin.x + dirX * 8,
    y = J.robin.y + dirY * 8,
    angulo = anguloBase,
    tipo = "disparo_revolver",
    vida = 0.1, duracion = 0.1,
  })

  if dualActivo and J.robin.recurso >= 2 then
    local perpX = math.cos(anguloBase + math.pi / 2) * 5
    local perpY = math.sin(anguloBase + math.pi / 2) * 5

    for i = -1, 1, 2 do
      local p = J.poolFlechas:obtener()
      if p then
        p:lanzar(J.robin.x + perpX * i, J.robin.y + perpY * i,
          dirX, dirY, 480, J.robin.danoAtaque, false, "bala")
      end
    end

    J.robin:gastarResistencia(2)
    J.robin.cooldownDisparo = J.robin.cooldownAtaque

    table.insert(J.cortes, {
      x = J.robin.x, y = J.robin.y,
      angulo = anguloBase, tipo = "disparo_doble",
      vida = 0.15, duracion = 0.15,
    })
  else
    local p = J.poolFlechas:obtener()
    if not p then return end
    p:lanzar(J.robin.x, J.robin.y, dirX, dirY, 480, J.robin.danoAtaque, false, "bala")
    J.robin:gastarResistencia(1)
    J.robin.cooldownDisparo = J.robin.cooldownAtaque
  end

  if sonidos.disparo then sonidos.disparo:stop() sonidos.disparo:play() end
end

-- ============================================================
-- 8) SAMURAI (Shen y Sable) - katana, combo de 3
-- ============================================================
function J.atacarSamurai(dirX, dirY)
  local paso = J.robin.comboPaso
  J.robin.comboPaso = paso + 1
  if J.robin.comboPaso > 3 then J.robin.comboPaso = 1 end
  J.robin.comboTimer = 0.9

  local anguloBase = math.atan2(dirY, dirX)
  local dano = J.robin.danoAtaque
  local rango, apertura, tipoCorte, avance

  if paso == 1 then
    tipoCorte = "corte_izq"; rango = 32 * (J.robin.alcanceMult or 1); apertura = math.rad(70); avance = 10
  elseif paso == 2 then
    tipoCorte = "corte_der"; rango = 32 * (J.robin.alcanceMult or 1); apertura = math.rad(70); avance = 10
  else
    tipoCorte = "corte_samurai"
    dano = dano * 1.5
    rango = 46 * (J.robin.alcanceMult or 1); apertura = math.rad(60); avance = 15
  end

  local nx = J.robin.x + dirX * avance
  local ny = J.robin.y + dirY * avance
  if not Colisiones.circuloConMapa(nx, J.robin.y, J.robin.radio, J.salaActual.mapa) then
    J.robin.x = nx
  end
  if not Colisiones.circuloConMapa(J.robin.x, ny, J.robin.radio, J.salaActual.mapa) then
    J.robin.y = ny
  end

  J.robin.swingLado = -(J.robin.swingLado or 1)
  J.robin.swingDur = 0.17
  J.robin.swingT = 0.17

  table.insert(J.cortes, {
    x = J.robin.x, y = J.robin.y,
    angulo = anguloBase, tipo = tipoCorte,
    vida = 0.20, duracion = 0.20,
  })

  local dirFinalX = math.cos(anguloBase)
  local dirFinalY = math.sin(anguloBase)

  for _, e in ipairs(J.salaActual.enemigos) do
    if e.vivo then
      local dx = e.x - J.robin.x
      local dy = e.y - J.robin.y
      local d = math.sqrt(dx * dx + dy * dy)
      if d < rango + e.radio then
        local angE = math.atan2(dy, dx)
        local dif = math.abs(((angE - anguloBase + math.pi) % (math.pi * 2)) - math.pi)
        if dif < apertura then
          local murio = e:recibirDanio(dano)
          if murio then
            J.soltarDrop(e.x, e.y, "moneda", e.datos.monedasAlMorir)
          else
            if paso == 3 and e.aplicarKnockback then
              e:aplicarKnockback(dirFinalX, dirFinalY, 120)
            end
          end
        end
      end
    end
  end

  if J.salaActual.jefe and J.salaActual.jefe.vivo then
    local jf = J.salaActual.jefe
    local dx = jf.x - J.robin.x
    local dy = jf.y - J.robin.y
    local d = math.sqrt(dx * dx + dy * dy)
    if d < rango + jf.radio then
      local angE = math.atan2(dy, dx)
      local dif = math.abs(((angE - anguloBase + math.pi) % (math.pi * 2)) - math.pi)
      if dif < apertura then
        jf:recibirDanio(dano)
      end
    end
  end

  J.robin:gastarResistencia(J.robin.costeAtaque)
  J.robin.cooldownDisparo = J.robin.cooldownAtaque
  if sonidos.corte then sonidos.corte:stop() sonidos.corte:play()
  elseif sonidos.disparo then sonidos.disparo:stop() sonidos.disparo:play() end
end

-- ============================================================
-- 9) NYX-7 - ballesta de plasma
-- ============================================================
function J.atacarNyx(dirX, dirY)
  local p = J.poolFlechas:obtener()
  if not p then return end
  p:lanzar(J.robin.x, J.robin.y, dirX, dirY,
    340, J.robin.danoAtaque, false, "bala_plasma")
  cerrarAtaque(J.robin.costeAtaque, J.robin.cooldownAtaque, "disparo")
end

-- ============================================================
-- 10) LYRA - lira [v2: con Combinacion Musical + Forma Sinfonica]
-- ============================================================
function J.atacarLyra(dirX, dirY)
  local p = J.poolFlechas:obtener()
  if not p then return end

  local r = J.robin

  -- ============================================================
  -- Multiplicadores de Combinacion Musical
  -- ============================================================
  local multDano = 1.0
  local multCadencia = 1.0
  if (r.combinacionT or 0) > 0 then
    multDano = r.combinacionDano or 1.35
    -- combinacionVel afecta a velocidad, no a cadencia directamente
    -- pero si queremos que sea consistente, subimos un poco la cadencia
    multCadencia = 1 + ((r.combinacionVel or 1.45) - 1) * 0.4
  end

  -- ============================================================
  -- Bonus de Forma Sinfonica (notas +dano)
  -- ============================================================
  local multForma = 1.0
  if r.formaSinfonica then
    multForma = 1.5  -- +50% dano de las notas
  end

  local dano = r.danoAtaque * multDano * multForma

  -- ============================================================
  -- Tipo de proyectil cambia con la forma
  -- ============================================================
  local tipoProy = "nota_musical"
  if r.formaSinfonica then
    tipoProy = "nota_sinfonica"
  end

  p:lanzar(r.x, r.y, dirX, dirY, 240, dano, false, tipoProy)

  -- Artes Blancas: Resonancia Celestial, parte del dano se convierte
  -- en curacion para Lyra en cada disparo mientras dura el buff.
  if (r.combinacionLifesteal or 0) > 0 and r.hp < r.hpMax then
    local cura = dano * r.combinacionLifesteal
    r.hp = math.min(r.hpMax, r.hp + cura)
  end

  r:gastarResistencia(r.costeAtaque)
  r.cooldownDisparo = r.cooldownAtaque / multCadencia
  if sonidos.disparo then sonidos.disparo:stop() sonidos.disparo:play() end
end

-- ============================================================
-- ACTUALIZACIONES POR FRAME (llamadas desde update.lua)
-- ============================================================

-- ------------------------------------------------------------
-- CIRCULO MUSICAL (hab 1)
-- Cura 1 HP cada N segundos a Lyra y aliados cercanos.
-- ------------------------------------------------------------
function J.actualizarCirculoMusical(dt)
  local r = J.robin
  local c = r.circuloMusical
  if not c then return end

  c.t = (c.t or 0) + dt
  c.fase = (c.fase or 0) + dt * 2.5

  -- Tick de curacion
  c.ultimaCuraT = (c.ultimaCuraT or 0) + dt
  if c.ultimaCuraT >= c.curaIntervalo then
    c.ultimaCuraT = 0

    local curaMonto = 1 + (c.curaExtra or 0)

    -- Curar a Lyra
    if r.hp < r.hpMax then
      r.hp = math.min(r.hpMax, r.hp + curaMonto)
      r.flashTimer = 0.2
      r.flashColor = {0.5, 1.0, 0.7}
      pcall(function()
        local Juice = require("src.sistemas.juice")
        Juice.chispas(r.x, r.y, 6, {0.5, 1.0, 0.7}, 60, 0.5)
        Juice.anillo(r.x, r.y, 20, {0.5, 1.0, 0.7}, 0.4)
      end)
    end

    -- Artes Blancas: pulso de escudo breve junto a la curacion
    if c.curaEscudo then
      r.escudo = math.min(r.escudoMax or r.escudo, (r.escudo or 0) + 1)
      pcall(function()
        local Juice = require("src.sistemas.juice")
        Juice.anillo(r.x, r.y, 26, {0.85, 0.95, 1.0}, 0.35)
      end)
    end

    -- Artes Negras: Campo de Agonia, dana y sangra a los enemigos
    -- dentro del circulo mientras sigue curando a los aliados.
    if c.agonia and J.salaActual and J.salaActual.enemigos then
      local dano = (1 + (c.curaExtra or 0)) * 2 * (c.agoniaDanoMult or 1.0)
      local hits = 0
      for _, e in ipairs(J.salaActual.enemigos) do
        if e.vivo then
          local dx, dy = e.x - r.x, e.y - r.y
          if dx * dx + dy * dy <= c.radio * c.radio then
            local murio = e:recibirDanio(dano)
            if e.aplicarSangrado then e:aplicarSangrado(3.0, math.max(1, dano * 0.4)) end
            hits = hits + 1
            if murio then
              J.soltarDrop(e.x, e.y, "moneda", e.datos and e.datos.monedasAlMorir or 1)
            end
          end
        end
      end
      if hits > 0 then
        pcall(function()
          local Juice = require("src.sistemas.juice")
          Juice.anillo(r.x, r.y, c.radio, {0.75, 0.10, 0.20}, 0.4)
        end)
      end
    end

    -- Curar aliados (compañero MP si lo hay)
    local okR, Red = pcall(require, "src.red")
    if okR and Red.activo and Red.esHost then
      for _, g in ipairs(J.remotos or {}) do
        local dx = g.x - r.x
        local dy = g.y - r.y
        if dx * dx + dy * dy < c.radio * c.radio and (g.hp or 0) < (g.hpMax or 6) then
          g.curas = (g.curas or 0) + 1
          pcall(function()
            local Juice = require("src.sistemas.juice")
            Juice.chispas(g.x, g.y, 6, {0.5, 1.0, 0.7}, 60, 0.5)
          end)
        end
      end
    end
  end

  -- Terminar
  if c.t >= c.duracion then
    r.circuloMusical = nil
  end
end

-- ------------------------------------------------------------
-- COMBINACION MUSICAL (hab 2)
-- Solo lleva el timer; los multiplicadores se aplican en
-- atacarLyra y en recibirDanio (para reduccion de dano).
-- ------------------------------------------------------------
function J.actualizarCombinacion(dt)
  local r = J.robin
  if (r.combinacionT or 0) > 0 then
    r.combinacionT = r.combinacionT - dt

    -- Artes Negras: Sinfonia del Abismo / Pacto de Sangre drenan
    -- vida cada segundo mientras el buff sigue activo.
    if (r.combinacionDrenVida or 0) > 0 then
      r.combinacionDrenAcum = (r.combinacionDrenAcum or 0) + r.combinacionDrenVida * dt
      if r.combinacionDrenAcum >= 1 then
        local costo = math.floor(r.combinacionDrenAcum)
        r.combinacionDrenAcum = r.combinacionDrenAcum - costo
        r.hp = math.max(1, r.hp - costo)
        pcall(function()
          require("src.sistemas.sangre").herida(r, costo, "jugador", false)
        end)
      end
    end

    if r.combinacionT <= 0 then
      r.combinacionT = 0
      r.combinacionDano = nil
      r.combinacionVel = nil
      r.combinacionDefensa = nil
      r.combinacionCrit = nil
      r.combinacionDrenVida = nil
      r.combinacionDrenAcum = nil
      r.combinacionLifesteal = nil
    end
  end
end

-- ------------------------------------------------------------
-- FORMA SINFONICA (hab 3)
-- ------------------------------------------------------------
function J.actualizarFormaSinfonica(dt)
  local r = J.robin
  if r.formaSinfonicaT and r.formaSinfonicaT > 0 then
    r.formaSinfonicaT = r.formaSinfonicaT - dt
    if r.formaSinfonicaT <= 0 then
      r.formaSinfonicaT = 0
      r.formaSinfonica = false
      r.formaSinfonicaSenda = nil
    end
  end
end

-- ------------------------------------------------------------
-- NOTAS INFERNALES (hab 3)
-- Cada nota cae desde arriba, hace dano al impactar, y deja
-- un charco musical que aplica slow + aumento de dano recibido.
-- ------------------------------------------------------------
function J.actualizarNotasInfernales(dt)
  local i = 1
  while i <= #J.cortes do
    local c = J.cortes[i]
    if c.tipo == "nota_infernal" then
      c.delay = (c.delay or 0) - dt
      if c.delay <= 0 and not c.impactado then
        c.impactado = true

        -- Dano en area
        local dano = c.dano or 12
        local hitsNota = 0
        for _, e in ipairs(J.salaActual.enemigos) do
          if e.vivo then
            local dx = e.x - c.x
            local dy = e.y - c.y
            if dx * dx + dy * dy < (c.radioCharco or 26) ^ 2 then
              local murio = e:recibirDanio(dano)
              hitsNota = hitsNota + 1
              -- Requiem Corrupto (Artes Negras): la nota sangra el oido
              if c.sangrado and e.aplicarSangrado then
                e:aplicarSangrado(c.sangrado.duracion, c.sangrado.dps)
              end
              if murio then
                J.soltarDrop(e.x, e.y, "moneda", e.datos.monedasAlMorir)
              end
            end
          end
        end

        if J.salaActual.jefe and J.salaActual.jefe.vivo then
          local jf = J.salaActual.jefe
          local dx = jf.x - c.x
          local dy = jf.y - c.y
          if dx * dx + dy * dy < (c.radioCharco or 26) ^ 2 then
            jf:recibirDanio(dano)
            hitsNota = hitsNota + 1
            if c.sangrado and jf.aplicarSangrado then
              jf:aplicarSangrado(c.sangrado.duracion, c.sangrado.dps)
            end
          end
        end

        -- Serafin Prismatico (Artes Blancas): la nota cura a Lyra y a
        -- su aliado si cae cerca de ellos, en vez de solo danar.
        if c.curaAliados then
          local r = J.robin
          if r then
            local dx, dy = r.x - c.x, r.y - c.y
            if dx * dx + dy * dy < ((c.radioCharco or 26) * 1.6) ^ 2 and r.hp < r.hpMax then
              r.hp = math.min(r.hpMax, r.hp + 1)
              pcall(function()
                local Juice = require("src.sistemas.juice")
                Juice.chispas(r.x, r.y, 3, {1.0, 0.95, 0.75}, 40, 0.3)
              end)
            end
          end
        end

        -- Crear charco musical
        J.charcosMusicales = J.charcosMusicales or {}
        J.charcosMusicales[#J.charcosMusicales + 1] = {
          x = c.x, y = c.y,
          radio = c.radioCharco or 26,
          vida = c.duracionCharco or 6.0,
          vidaMax = c.duracionCharco or 6.0,
          dano = c.danoCharco or 4,
          slow = c.slowCharco or 0.10,
          aumentoDano = c.aumentoDanoCharco or 0.05,
          fase = math.random() * math.pi * 2,
          tickT = 0,
        }

        pcall(function()
          local Juice = require("src.sistemas.juice")
          Juice.chispas(c.x, c.y, 8, {0.85, 0.55, 1.0}, 90, 0.5)
          Juice.anillo(c.x, c.y, c.radioCharco or 26, {0.85, 0.55, 1.0}, 0.4)
        end)
      end
    end
    i = i + 1
  end
end

-- ------------------------------------------------------------
-- CHARCOS MUSICALES (hab 3)
-- Aplican slow y +5% dano recibido a enemigos que los pisen.
-- Ademas hacen dano periodico.
-- ------------------------------------------------------------
function J.actualizarCharcosMusicales(dt)
  if not J.charcosMusicales then return end

  local i = 1
  while i <= #J.charcosMusicales do
    local c = J.charcosMusicales[i]
    c.vida = c.vida - dt
    c.fase = c.fase + dt * 3
    c.tickT = c.tickT + dt

    -- Tick de dano cada 0.5s
    local hacerTick = false
    if c.tickT >= 0.5 then
      c.tickT = 0
      hacerTick = true
    end

    -- Aplicar efectos a enemigos dentro
    local function afectar(e)
      if not e.vivo then return end
      local dx = e.x - c.x
      local dy = e.y - c.y
      if dx * dx + dy * dy < c.radio * c.radio then
        -- Slow
        if e.aplicarSlow then
          e:aplicarSlow(0.3, 1 - c.slow)
        end
        -- Marca de dano aumentado (usa el sistema existente)
        if c.aumentoDano and c.aumentoDano > 0 then
          e.marcadoTimer = math.max(e.marcadoTimer or 0, 0.5)
          e.marcadoMultiplicador = 1 + c.aumentoDano
        end
        -- Dano periodico
        if hacerTick then
          local murio = e:recibirDanio(c.dano)
          if murio then
            J.soltarDrop(e.x, e.y, "moneda", e.datos.monedasAlMorir)
          end
        end
      end
    end

    for _, e in ipairs(J.salaActual.enemigos) do afectar(e) end
    if J.salaActual.jefe then afectar(J.salaActual.jefe) end

    -- Terminar
    if c.vida <= 0 then
      table.remove(J.charcosMusicales, i)
    else
      i = i + 1
    end
  end
end

-- ------------------------------------------------------------
-- LIMPIEZA DE ESTADOS DE LYRA (por si acaso)
-- ------------------------------------------------------------
function J.limpiarEstadosLyra()
  local r = J.robin
  r.circuloMusical = nil
  r.combinacionT = 0
  r.combinacionDano = nil
  r.combinacionVel = nil
  r.combinacionDefensa = nil
  r.combinacionCrit = nil
  r.formaSinfonica = false
  r.formaSinfonicaT = 0
  r.formaSinfonicaSenda = nil
  J.charcosMusicales = {}
end

-- ============================================================
-- 11) THORIN - martillo sagrado
-- ============================================================
function J.atacarMartillo(dirX, dirY)
  local r = J.robin
  local ang = math.atan2(dirY, dirX)

  r.swingLado = -(r.swingLado or 1)
  r.swingDur = 0.26
  r.swingT = 0.26

  local ix, iy = r.x + dirX * 34, r.y + dirY * 34

  table.insert(J.cortes, {
    x = ix, y = iy, angulo = 0,
    tipo = "impacto_martillo",
    radio = 30, vida = 0.32, duracion = 0.32,
  })

  danioCono(r.x, r.y, ang, 42, math.rad(70), r.danoAtaque, 190, 0.4)
  danioCirculo(ix, iy, 24, r.danoAtaque * 0.5, 120)

  cerrarAtaque(r.costeAtaque, r.cooldownAtaque, "corte")
end

-- ============================================================
-- 12) REX - rifle de plasma (auto + sobrecarga)
-- ============================================================
function J.atacarRifle(dirX, dirY)
  local r = J.robin
  local ang = math.atan2(dirY, dirX)
  local sobre = (r.sobrecargaT or 0) > 0
  local n = sobre and 3 or 1
  local spread = sobre and math.rad(9) or math.rad(2.5)

  for i = 1, n do
    local p = J.poolFlechas:obtener()
    if p then
      local a = ang
      if sobre then
        a = ang + (i - 2) * spread
      else
        a = ang + (math.random() - 0.5) * spread
      end
      p:lanzar(r.x + math.cos(a) * 10, r.y + math.sin(a) * 10,
        math.cos(a), math.sin(a),
        340, r.danoAtaque, false, "bala")
    end
  end

  if not sobre then
    r:gastarResistencia(r.costeAtaque)
  else
    r.tiempoDesdeAtaque = 0
  end
  r.cooldownDisparo = r.cooldownAtaque * (sobre and 0.55 or 1)
  snd("disparo")
end

-- ============================================================
-- 13) ZEDRIX - parasito (ELITE v4 - combo rediseñado)
-- ============================================================
-- Combo nuevo:
--   paso 1: CORTE ASCENDENTE  (tajo diagonal rapido, barato)
--   paso 2: TAJO GIRATORIO    (arco de 180 grados alrededor)
--   paso 3: ESTOCADA DEL VACIO (dash + empuje + stun)
--   paso 4: TORMENTA UMBRIA   (rafaga infinita que MARCA enemigos)
--
--   Cuando un enemigo marcado muere, explota en un pequeno AoE.
--   Al quedarte sin stamina durante la Tormenta: ANIQUILACION.

-- Helpers de Zedrix
local function zedrixGolpeCono(j, ang, alcance, apertura, dano, empuje)
  if not J.salaActual or not J.salaActual.enemigos then return 0 end
  local cx, cy = j.x, j.y
  local hits = 0
  for _, e in ipairs(J.salaActual.enemigos) do
    if e.vivo then
      local dx = e.x - cx
      local dy = e.y - cy
      local d = math.sqrt(dx * dx + dy * dy)
      if d <= alcance + e.radio and d > 0.001 then
        local ea = math.atan2(dy, dx)
        local diff = math.abs(((ea - ang + math.pi) % (math.pi * 2)) - math.pi)
        if diff <= apertura * 0.5 then
          local murio = e:recibirDanio(dano)
          hits = hits + 1
          if murio then
            J.soltarDrop(e.x, e.y, "moneda", e.datos.monedasAlMorir)
          elseif empuje and empuje > 0 and e.aplicarKnockback then
            e:aplicarKnockback(dx / d, dy / d, empuje)
          end
        end
      end
    end
  end
  local jf = J.salaActual.jefe
  if jf and jf.vivo then
    local dx, dy = jf.x - cx, jf.y - cy
    local d = math.sqrt(dx * dx + dy * dy)
    if d <= alcance + jf.radio and d > 0.001 then
      local ea = math.atan2(dy, dx)
      local diff = math.abs(((ea - ang + math.pi) % (math.pi * 2)) - math.pi)
      if diff <= apertura * 0.5 then
        jf:recibirDanio(dano)
        hits = hits + 1
      end
    end
  end
  return hits
end

local function zedrixCorteVisual(j, ang, alcance, apertura, grosor, subtipo, color)
  if not J.cortes then J.cortes = {} end
  table.insert(J.cortes, {
    tipo = "zedrix_arco",
    subtipo = subtipo or "arco",
    x = j.x, y = j.y,
    angulo = ang,
    alcance = alcance,
    apertura = apertura,
    grosor = grosor,
    vida = 0.25, duracion = 0.25,
    color = color or { 0.95, 0.10, 0.18 },
  })
end

-- Estocada individual de la Tormenta (aplica MARCA)
local function zedrixEstocadaTormenta(j, ang, dano)
  if not J.salaActual or not J.salaActual.enemigos then return 0 end
  if not J.cortes then J.cortes = {} end
  local ang2 = ang + (math.random() - 0.5) * 0.55
  local alcance = 80
  local cx, cy = j.x, j.y
  local robo = 0

  local function aplicar(e)
    if not e.vivo then return end
    local dx = e.x - cx
    local dy = e.y - cy
    local d = math.sqrt(dx * dx + dy * dy)
    if d > alcance + e.radio or d <= 0.001 then return end
    local ea = math.atan2(dy, dx)
    local diff = math.abs(((ea - ang2 + math.pi) % (math.pi * 2)) - math.pi)
    if diff > 0.40 then return end

    -- Aplicar MARCA UMBRIA (dura 3s, es visual + explosion al morir)
    e.zedrixMarca = 3.0

    local murio = e:recibirDanio(dano)
    robo = robo + 0.06
    if murio then
      J.soltarDrop(e.x, e.y, "moneda", e.datos.monedasAlMorir)
      -- Explosion de marca
      pcall(function()
        local Juice = require("src.sistemas.juice")
        Juice.explosion(e.x, e.y, { 0.85, 0.10, 0.20 }, 1.4)
        Juice.sacudir(2, 0.15)
      end)
      -- Danio AoE a los cercanos
      for _, vecino in ipairs(J.salaActual.enemigos) do
        if vecino.vivo and vecino ~= e then
          local vdx = vecino.x - e.x
          local vdy = vecino.y - e.y
          if vdx * vdx + vdy * vdy < 40 * 40 then
            vecino:recibirDanio(4)
          end
        end
      end
    end
  end

  for _, e in ipairs(J.salaActual.enemigos) do aplicar(e) end
  if J.salaActual.jefe and J.salaActual.jefe.vivo then
    local jf = J.salaActual.jefe
    local dx = jf.x - cx
    local dy = jf.y - cy
    local d = math.sqrt(dx * dx + dy * dy)
    if d <= alcance + jf.radio and d > 0.001 then
      local ea = math.atan2(dy, dx)
      local diff = math.abs(((ea - ang2 + math.pi) % (math.pi * 2)) - math.pi)
      if diff <= 0.40 then
        jf.zedrixMarca = 3.0
        jf:recibirDanio(dano)
        robo = robo + 0.03
      end
    end
  end

  table.insert(J.cortes, {
    tipo = "zedrix_estocada",
    x = cx, y = cy,
    angulo = ang2,
    alcance = alcance,
    vida = 0.16, duracion = 0.16,
    color = { 1.00, 0.20, 0.25 },
  })
  return robo
end

-- ============================================================
-- ANIQUILACION UMBRIA
-- ============================================================
local function zedrixIniciarAniquilacion(j, angulo)
  local c = j.comboZedrix
  c.fusionEstado = "cargando"
  c.fusionTimer = 0
  c.fusionDuracion = 0.65
  c.fusionAngulo = angulo or 0
  c.fusionDanio = (j.danoAtaque or 8) * 5.0

  j.invulnerable = math.max(j.invulnerable or 0, 1.5)
  j.kaguneActivo = 2.5
  j.kaguneDefensivosActivo = 2.5
  j.zedrixFusion = "cargando"

  pcall(function()
    local Juice = require("src.sistemas.juice")
    Juice.flash(1.0, 0.15, 0.20, 0.55, 0.5)
    Juice.sacudir(6, 0.5)
  end)
  if J.agregarNotificacion then
    J.agregarNotificacion("ANIQUILACION!", j.x, j.y - 45, {1.0, 0.20, 0.30})
  end
  if sonidos.portal_entrar then sonidos.portal_entrar:stop() sonidos.portal_entrar:play() end
end

local function zedrixAniquilacionDanio(j, angulo, dano)
  local alcance = 140
  local apertura = math.rad(60)
  local hits = zedrixGolpeCono(j, angulo, alcance, apertura, dano, 500)

  if J.salaActual and J.salaActual.enemigos then
    for _, e in ipairs(J.salaActual.enemigos) do
      if e.vivo then
        local dx = e.x - j.x
        local dy = e.y - j.y
        local d = math.sqrt(dx * dx + dy * dy)
        if d <= alcance + e.radio and d > 0.001 then
          local ea = math.atan2(dy, dx)
          local diff = math.abs(((ea - angulo + math.pi) % (math.pi * 2)) - math.pi)
          if diff <= apertura * 0.5 then
            if e.aplicarStun then e:aplicarStun(2.0) end
          end
        end
      end
    end
  end
  if J.salaActual and J.salaActual.jefe and J.salaActual.jefe.vivo then
    local jf = J.salaActual.jefe
    local dx, dy = jf.x - j.x, jf.y - j.y
    local d = math.sqrt(dx * dx + dy * dy)
    if d <= alcance + jf.radio and d > 0.001 then
      local ea = math.atan2(dy, dx)
      local diff = math.abs(((ea - angulo + math.pi) % (math.pi * 2)) - math.pi)
      if diff <= apertura * 0.5 then
        if jf.aplicarStun then jf:aplicarStun(2.0) end
      end
    end
  end

  zedrixCorteVisual(j, angulo, alcance, apertura, 3.5, "aniquilacion", { 1.00, 0.10, 0.20 })

  pcall(function()
    local Sangre = require("src.sistemas.sangre")
    Sangre.linea(j.x, j.y, j.x + math.cos(angulo) * alcance,
                  j.y + math.sin(angulo) * alcance, "sangre", 30)
    Sangre.onda(j.x, j.y, 90, 1.5)
  end)
  pcall(function()
    local Juice = require("src.sistemas.juice")
    Juice.explosion(j.x + math.cos(angulo) * 40,
                    j.y + math.sin(angulo) * 40, { 0.9, 0.05, 0.15 }, 2.5)
    Juice.sacudir(10, 0.6)
    Juice.golpe(0.12)
  end)

  return hits
end

local function zedrixAniquilacionExplosion(j, angulo)
  local radio = 90
  local dano = (j.danoAtaque or 8) * 2.5
  if J.salaActual and J.salaActual.enemigos then
    for _, e in ipairs(J.salaActual.enemigos) do
      if e.vivo then
        local dx = e.x - j.x
        local dy = e.y - j.y
        local d = math.sqrt(dx * dx + dy * dy)
        if d <= radio + e.radio then
          local murio = e:recibirDanio(dano)
          if murio then
            J.soltarDrop(e.x, e.y, "moneda", e.datos.monedasAlMorir)
          elseif e.aplicarKnockback then
            local ang = math.atan2(dy, dx)
            e:aplicarKnockback(math.cos(ang), math.sin(ang), 400)
          end
        end
      end
    end
  end
  if J.salaActual and J.salaActual.jefe and J.salaActual.jefe.vivo then
    local jf = J.salaActual.jefe
    local dx, dy = jf.x - j.x, jf.y - j.y
    if math.sqrt(dx * dx + dy * dy) <= radio + jf.radio then
      jf:recibirDanio(dano)
    end
  end

  zedrixCorteVisual(j, 0, radio, math.pi * 2, 2.5, "explosion", { 1.00, 0.20, 0.30 })

  pcall(function()
    local Juice = require("src.sistemas.juice")
    Juice.explosion(j.x, j.y, { 1.0, 0.15, 0.25 }, 3.0)
    Juice.sacudir(8, 0.5)
  end)
  pcall(function()
    local Sangre = require("src.sistemas.sangre")
    Sangre.onda(j.x, j.y, radio, 2.0)
  end)
end

-- ============================================================
-- ROUTER PRINCIPAL DE ZEDRIX
-- ============================================================
function J.atacarZedrix(dirX, dirY)
  local j = J.robin
  if not j then return end

  -- No atacar mientras dura un canal corto (Metralla Infernal, Time
  -- Breaker cargando el snap). El Templo de Cristal y el resto del
  -- Time Breaker son "modos" de larga duracion: ahi SI se puede seguir
  -- atacando con normalidad, si no serian 10-15s sin poder golpear.
  if J.accionEspecial and J.accionEspecial.tipo == "zedrix_metralla" then return end
  if J.accionEspecial and J.accionEspecial.tipo == "zedrix_time_breaker" and J.accionEspecial.fase == "snap" then return end

  if not j.comboZedrix then
    j.comboZedrix = {
      paso = 0, tiempoReset = 0,
      rafagaActiva = false, rafagaTimer = 0, rafagaAngulo = 0,
      roboAcumulado = 0,
      fusionEstado = nil, fusionTimer = 0,
    }
  end
  local c = j.comboZedrix

  if c.fusionEstado then return end
  if c.rafagaActiva then return end

  c.paso = (c.paso % 4) + 1
  c.tiempoReset = 0

  j.kaguneActivo = 1.0
  j.kaguneDefensivosActivo = 1.0

  local ang = math.atan2(dirY, dirX)

  j.swingT = 0.20
  j.swingDur = 0.20
  j.swingLado = -(j.swingLado or 1)

  -- ============================================================
  -- PASO 1: CORTE ASCENDENTE (rapido, barato, diagonal)
  -- ============================================================
  if c.paso == 1 then
    zedrixGolpeCono(j, ang, 60, 0.85, j.danoAtaque * 1.0, 30)
    zedrixCorteVisual(j, ang, 60, 0.85, 1.0, "ascendente", { 1.00, 0.20, 0.25 })

    -- Corte visual curvo hacia arriba
    table.insert(J.cortes, {
      tipo = "zedrix_corte_ascendente",
      x = j.x, y = j.y,
      angulo = ang,
      alcance = 60,
      vida = 0.25, duracion = 0.25,
      color = { 1.00, 0.25, 0.30 },
    })

    j:gastarResistencia(5)
    j.cooldownDisparo = j.cooldownAtaque * 0.70
    if sonidos.corte then sonidos.corte:stop() sonidos.corte:play() end

  -- ============================================================
  -- PASO 2: TAJO GIRATORIO (arco 180 grados alrededor)
  -- ============================================================
  elseif c.paso == 2 then
    -- Golpea en un arco amplio (180 grados) alrededor del jugador
    local hits = 0
    local rangoTajo = 70

    for _, e in ipairs(J.salaActual.enemigos) do
      if e.vivo then
        local dx = e.x - j.x
        local dy = e.y - j.y
        local d = math.sqrt(dx * dx + dy * dy)
        if d <= rangoTajo + e.radio then
          local murio = e:recibirDanio(j.danoAtaque * 1.2)
          hits = hits + 1
          if murio then
            J.soltarDrop(e.x, e.y, "moneda", e.datos.monedasAlMorir)
          elseif e.aplicarKnockback and d > 0.001 then
            e:aplicarKnockback(dx / d, dy / d, 90)
          end
        end
      end
    end
    if J.salaActual.jefe and J.salaActual.jefe.vivo then
      local jf = J.salaActual.jefe
      local dx = jf.x - j.x
      local dy = jf.y - j.y
      local d = math.sqrt(dx * dx + dy * dy)
      if d <= rangoTajo + jf.radio then
        jf:recibirDanio(j.danoAtaque * 1.2)
        hits = hits + 1
      end
    end

    -- Visual del tajo giratorio: dos arcos cruzados
    table.insert(J.cortes, {
      tipo = "zedrix_tajo_giratorio",
      x = j.x, y = j.y,
      angulo = ang,
      alcance = rangoTajo,
      vida = 0.30, duracion = 0.30,
      color = { 1.00, 0.15, 0.25 },
    })

    j:gastarResistencia(6)
    j.cooldownDisparo = j.cooldownAtaque * 0.80
    if sonidos.corte then sonidos.corte:stop() sonidos.corte:play() end

    if hits > 0 then
      pcall(function()
        local Juice = require("src.sistemas.juice")
        Juice.sacudir(2, 0.15)
      end)
    end

  -- ============================================================
  -- PASO 3: ESTOCADA DEL VACIO (dash + empuje + stun)
  -- ============================================================
  elseif c.paso == 3 then
    -- Dash corto hacia adelante
    local avance = 34
    avanzarJugador(avance, dirX, dirY)

    -- Deja estela oscura
    table.insert(J.cortes, {
      tipo = "zedrix_estela_vacio",
      x = j.x - dirX * 20, y = j.y - dirY * 20,
      angulo = ang,
      alcance = 50,
      vida = 0.30, duracion = 0.30,
      color = { 0.60, 0.05, 0.15 },
    })

    local hits = zedrixGolpeCono(j, ang, 100, 0.75, j.danoAtaque * 2.0, 260)

    -- Stun 0.5s a los golpeados
    if hits > 0 then
      for _, e in ipairs(J.salaActual.enemigos) do
        if e.vivo then
          local dx = e.x - j.x
          local dy = e.y - j.y
          local d = math.sqrt(dx * dx + dy * dy)
          if d <= 100 + e.radio and d > 0.001 then
            local ea = math.atan2(dy, dx)
            local diff = math.abs(((ea - ang + math.pi) % (math.pi * 2)) - math.pi)
            if diff <= 0.375 then
              if e.aplicarStun then e:aplicarStun(0.5) end
            end
          end
        end
      end
    end

    zedrixCorteVisual(j, ang, 100, 0.75, 1.5, "estocada_vacio", { 1.00, 0.10, 0.20 })

    table.insert(J.cortes, {
      tipo = "zedrix_estocada_vacio",
      x = j.x, y = j.y,
      angulo = ang,
      alcance = 100,
      vida = 0.35, duracion = 0.35,
      color = { 1.00, 0.15, 0.25 },
    })

    j:gastarResistencia(10)
    j.cooldownDisparo = j.cooldownAtaque * 1.1
    if sonidos.corte then sonidos.corte:stop() sonidos.corte:play() end

    if hits > 0 then
      pcall(function()
        local Juice = require("src.sistemas.juice")
        Juice.golpe(0.07)
        Juice.sacudir(3, 0.18)
      end)
    end

  -- ============================================================
  -- PASO 4: TORMENTA UMBRIA (rafaga infinita con marca)
  -- ============================================================
  elseif c.paso == 4 then
    c.rafagaActiva = true
    c.rafagaTimer = 0
    c.rafagaAngulo = ang
    c.roboAcumulado = 0

    pcall(function()
      local Juice = require("src.sistemas.juice")
      Juice.flash(1.0, 0.15, 0.20, 0.30, 0.25)
      Juice.sacudir(4, 0.20)
    end)
    if J.agregarNotificacion then
      J.agregarNotificacion("TORMENTA!", j.x, j.y - 40, {1.0, 0.30, 0.40})
    end
    if sonidos.corte then sonidos.corte:stop() sonidos.corte:play() end
  end
end

-- ============================================================
-- ACTUALIZACION DEL COMBO DE ZEDRIX
-- ============================================================
function J.actualizarComboZedrix(dt)
  local j = J.robin
  if not j or not j.comboZedrix then return end
  local c = j.comboZedrix

  -- WATCHDOG: ni la rafaga (Tormenta Umbria) ni la fusion (Aniquilacion)
  -- deberian durar mas de unos pocos segundos. Si una bandera de input
  -- se queda pegada y el estado nunca sale por su camino normal, esto
  -- lo libera a la fuerza para que Zedrix nunca quede inutilizado.
  if c.rafagaActiva then
    c._rafagaWatchdog = (c._rafagaWatchdog or 0) + dt
    if c._rafagaWatchdog > 8 then
      c.rafagaActiva = false
      c.paso = 0
      c._rafagaWatchdog = 0
      j.kaguneActivo = 0
      j.kaguneDefensivosActivo = 0
    end
  else
    c._rafagaWatchdog = 0
  end
  if c.fusionEstado then
    c._fusionWatchdog = (c._fusionWatchdog or 0) + dt
    if c._fusionWatchdog > 4 then
      c.fusionEstado = nil
      c.fusionTimer = 0
      c.paso = 0
      c.rafagaActiva = false
      c._fusionWatchdog = 0
      j.zedrixFusion = nil
      j.kaguneActivo = 0
      j.kaguneDefensivosActivo = 0
    end
  else
    c._fusionWatchdog = 0
  end

  -- ============================================================
  -- ANIQUILACION (fusion activa)
  -- ============================================================
  if c.fusionEstado then
    c.fusionTimer = c.fusionTimer + dt
    j.kaguneActivo = 2.5
    j.kaguneDefensivosActivo = 2.5

    if c.fusionEstado == "cargando" then
      j.zedrixFusion = "cargando"
      if c.fusionTimer >= c.fusionDuracion then
        c.fusionEstado = "estocando"
        c.fusionTimer = 0
        c.fusionDuracion = 0.30
        j.zedrixFusion = "estocando"
        zedrixAniquilacionDanio(j, c.fusionAngulo, c.fusionDanio)
      end
      return

    elseif c.fusionEstado == "estocando" then
      j.zedrixFusion = "estocando"
      if c.fusionTimer >= c.fusionDuracion then
        c.fusionEstado = "explotando"
        c.fusionTimer = 0
        c.fusionDuracion = 0.55
        j.zedrixFusion = "explotando"
        zedrixAniquilacionExplosion(j, c.fusionAngulo)
      end
      return

    elseif c.fusionEstado == "explotando" then
      j.zedrixFusion = "explotando"
      if c.fusionTimer >= c.fusionDuracion then
        c.fusionEstado = nil
        c.fusionTimer = 0
        c.paso = 0
        c.rafagaActiva = false
        j.zedrixFusion = nil
        j.kaguneActivo = 0
        j.kaguneDefensivosActivo = 0
        j.cooldownDisparo = j.cooldownAtaque * 1.5
      end
      return
    end
  end

  -- Reset por inactividad
  if c.paso > 0 and not c.rafagaActiva then
    c.tiempoReset = c.tiempoReset + dt
    if c.tiempoReset > 1.0 then
      c.paso = 0
      c.tiempoReset = 0
    end
  end

  -- ============================================================
  -- TORMENTA UMBRIA (rafaga infinita)
  -- ============================================================
  if c.rafagaActiva then
    j.kaguneActivo = 1.0
    j.kaguneDefensivosActivo = 1.0

    local disparando = false
    if J.joyApuntar and J.joyApuntar.activo then
      disparando = J.joyApuntar.disparando or false
    end

    local sinStamina = (j.recurso or 0) <= 2
    local sinVida = (j.hp or 0) <= 0

    if sinVida then
      c.rafagaActiva = false
      c.paso = 0
      return
    end

    if sinStamina then
      c.rafagaActiva = false
      zedrixIniciarAniquilacion(j, c.rafagaAngulo)
      return
    end

    if not disparando then
      c.rafagaActiva = false
      c.paso = 0
      local dev = 8
      j.recurso = math.min(j.recursoMax, j.recurso + dev)
      if J.agregarNotificacion and dev > 0 then
        J.agregarNotificacion("+" .. dev .. " SP", j.x, j.y - 40, {1.0, 0.85, 0.35})
      end
      j.cooldownDisparo = j.cooldownAtaque * 1.2
      return
    end

    c.rafagaTimer = c.rafagaTimer + dt
    while c.rafagaTimer >= 0.055 do
      c.rafagaTimer = c.rafagaTimer - 0.055
      local dano = j.danoAtaque * 0.55
      local robo = zedrixEstocadaTormenta(j, c.rafagaAngulo or 0, dano)
      c.roboAcumulado = (c.roboAcumulado or 0) + robo
      j:gastarResistencia(2)
      if (j.recurso or 0) <= 0 then break end
    end

    if (c.roboAcumulado or 0) >= 1 then
      local curas = math.floor(c.roboAcumulado)
      if curas > 0 and j.hp < j.hpMax then
        j.hp = math.min(j.hpMax, j.hp + curas)
        j.flashTimer = 0.15
        j.flashColor = { 1.0, 0.35, 0.40 }
      end
      c.roboAcumulado = c.roboAcumulado - curas
    end

    if (j.recurso or 0) <= 0 then
      c.rafagaActiva = false
      zedrixIniciarAniquilacion(j, c.rafagaAngulo)
      return
    end
  end
end

-- ============================================================
-- ROUTER PRINCIPAL
-- ============================================================
function J.dispararEnDireccion(dirX, dirY)
  local tipo = J.robin.tipoArma
  if tipo == "arco" then
    J.atacarArquero(dirX, dirY)
  elseif tipo == "grimorio" then
    J.atacarMago(dirX, dirY)
  elseif tipo == "espada" then
    J.atacarGuerrero(dirX, dirY)
  elseif tipo == "bumeran" then
    J.atacarCazador(dirX, dirY)
  elseif tipo == "dagas" then
    J.atacarShadow(dirX, dirY)
  elseif tipo == "lanza" then
    J.atacarValquiria(dirX, dirY)
  elseif tipo == "revolver" then
    J.atacarPistolero(dirX, dirY)
  elseif tipo == "katana" then
    J.atacarSamurai(dirX, dirY)
  elseif tipo == "ballesta_plasma" then
    J.atacarNyx(dirX, dirY)
  elseif tipo == "lira" then
    J.atacarLyra(dirX, dirY)
  elseif tipo == "martillo" then
    J.atacarMartillo(dirX, dirY)
  elseif tipo == "rifle" then
    J.atacarRifle(dirX, dirY)
  elseif tipo == "parasito" then
    J.atacarZedrix(dirX, dirY)
  end
end

return J