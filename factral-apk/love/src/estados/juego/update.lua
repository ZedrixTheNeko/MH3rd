-- ============================================================
-- src/estados/juego/update.lua
-- Fixes: Slime Rey, gemas al morir, MP-KO, y actualizacion
--        de los estados de Lyra (circulo, combinacion, forma
--        sinfonica, notas infernales, charcos musicales).
-- ============================================================
local J          = require("src.estados.juego.estado")
local constantes = require("src.constantes")
local Estados    = require("src.sistemas.estados")
local textos     = require("src.datos.textos")
local sonidos    = require("src.datos.sonidos")
local Config     = require("src.datos.config")
local Enemigo    = require("src.entidades.enemigo")
local Autoapuntado = require("src.sistemas.autoapuntado")
local Guardado   = require("src.datos.guardado")
local HUD        = require("src.ui.hud")
local Juice      = require("src.sistemas.juice")
local Sangre     = require("src.sistemas.sangre")
local FX         = require("src.sistemas.fx_habilidades")
local Pets       = require("src.sistemas.mascotas_juego")
local Teclado    = require("src.sistemas.teclado")
local Gremio     = require("src.sistemas.gremio")
local Red        = require("src.red")
local Coop       = require("src.red.coop")
local Elementos  = require("src.sistemas.elementos")
local Misiones   = require("src.sistemas.misiones")
local Colisiones = require("src.sistemas.colisiones")
local Bend       = require("src.sistemas.bendiciones")

local _reviveTimerHost    = 0
local _reviveTimerCliente = 0
local REVIVE_TOQUE_TIEMPO = 2.0
local REVIVE_DISTANCIA    = 40
local _antX, _antY = 0, 0

-- ============================================================
-- HELPERS INTERNOS
-- ============================================================
local function jugadorLocalKO()
  return J.robin and J.robin.estaKO and J.robin:estaKO() or false
end

local function todosKO()
  if not Red.activo then return false end
  local hostKO = J.robin and J.robin.estaKO and J.robin:estaKO() or false
  if not hostKO then return false end
  for _, g in ipairs(J.remotos or {}) do
    if not ((g.ko == true) or ((g.hp or 0) <= 0)) then return false end
  end
  return true
end

local function estaCaido(g)
  return (g.ko == true) or ((g.hp or 0) <= 0)
end

-- companero caido mas cercano a mi
local function caidoCercano()
  local mejor, md
  for _, g in ipairs(J.remotos or {}) do
    if estaCaido(g) then
      local d = (J.robin.x - g.x)^2 + (J.robin.y - g.y)^2
      if not md or d < md then mejor, md = g, d end
    end
  end
  return mejor, md
end

local function hostRevivirA(id)
  if id == 1 and J.robin and J.robin.estaKO and J.robin:estaKO() then
    J.robin:revivir()
    J.agregarNotificacion("Host revivido!", J.robin.x, J.robin.y - 40, {0.5, 1.0, 0.55})
  elseif id ~= 1 then
    Red.pedirRevive(id)
    for _, g in ipairs(J.remotos or {}) do
      if g.id == id then
        J.agregarNotificacion((g.nombre or "Companero") .. " revivido!", g.x, g.y - 40, {0.5, 1.0, 0.55})
      end
    end
  end
end

-- ============================================================
-- BLINDAJE DE TABLAS (evita "length of nil" si estado.lua
-- no define alguna tabla o un modulo la borra)
-- ============================================================
local function asegurarTablas()
  if type(J.desintegraciones)       ~= "table" then J.desintegraciones = {} end
  if type(J.notificaciones)         ~= "table" then J.notificaciones = {} end
  if type(J.cortes)                 ~= "table" then J.cortes = {} end
  if type(J.drops)                  ~= "table" then J.drops = {} end
  if type(J.bufferFlechas)          ~= "table" then J.bufferFlechas = {} end
  if type(J.cooldownsHabilidad)     ~= "table" then J.cooldownsHabilidad = {0, 0, 0} end
  if type(J.torretas)               ~= "table" then J.torretas = {} end
  if type(J.granadas)               ~= "table" then J.granadas = {} end
  if type(J.remotos)                ~= "table" then J.remotos = {} end
  if type(J.remotosEnemigos)        ~= "table" then J.remotosEnemigos = {} end
  if type(J.remotosProyectiles)     ~= "table" then J.remotosProyectiles = {} end
  if type(J.remotosEProyectiles)    ~= "table" then J.remotosEProyectiles = {} end
  if type(J.remotosDrops)           ~= "table" then J.remotosDrops = {} end
  if type(J.charcosMusicales)       ~= "table" then J.charcosMusicales = {} end
end

-- ============================================================
-- ACTUALIZAR
-- ============================================================
function J.actualizar(dt)
  asegurarTablas()

  -- MP: que pasa si el otro se va en mitad de la mazmorra
  if Red.activo and J.estadoFinNivel ~= "derrota" then
    if Red.esHost and Red.eventoPeerDesconectado then
      -- el anfitrion sigue la partida en solitario
      Red.eventoPeerDesconectado = false
      if J.robin and J.robin.estaKO and J.robin:estaKO() then J.robin:revivir() end
      Red.detenerSala()
      J.remotos = {}
      J.agregarNotificacion("Tu companero se ha ido: sigues solo", J.robin.x, J.robin.y - 40, {1, 0.8, 0.4})
    elseif not Red.esHost and Red.eventoHostPerdido then
      -- sin anfitrion no hay mundo: fin de partida conservando el botin
      Red.eventoHostPerdido = false
      J.robin.vivo = false
    end
  end

  -- Cliente de MP: el host es quien simula de verdad enemigos, jefe y sus
  -- colisiones/danos; el cliente recibe todo eso por snapshot
  -- (J.remotosEnemigos, J.remotosJefe, etc., dibujados en dibujo/principal.lua).
  -- Antes el cliente TAMBIEN corria su propia copia local completa de esa
  -- simulacion con enemigos nunca sincronizados con el host, y se dibujaba
  -- encima de los enemigos de verdad: se veian duplicados, y el cliente le
  -- hacia dano a copias fantasma que el host ni conocia.
  local esClienteMP = Red.activo and not Red.esHost

  -- MP: proyectiles/cortes del companero; el invitado suaviza marionetas
  if Red.activo then
    Coop.actualizarVisuales(J, dt)
    if esClienteMP then
      Coop.actualizarInvitado(J, dt)
    else
      -- quitar a los que se fueron
      for i = #(J.remotos or {}), 1, -1 do
        local g = J.remotos[i]
        if #Red.peers > 0 and not Red.peerPorId(g.id) then
          J.agregarNotificacion((g.nombre or "Companero") .. " se fue", J.robin.x, J.robin.y - 40, {1, 0.6, 0.4})
          Coop.prPorId[g.id] = nil
          table.remove(J.remotos, i)
        end
      end
      for _, g in ipairs(J.remotos or {}) do Coop.prepararFantasma(g) end
    end
  end

  -- Feedback visual de curacion: cualquier ganancia de HP (robo de
  -- vida, curacion de ramas Blancas, pociones, etc.) muestra un "+N"
  -- verde flotando sobre el jugador, sin tener que tocar cada punto
  -- del codigo donde se cura (son decenas, repartidos entre los 14
  -- personajes y sus ramas del arbol de habilidades).
  if J.robin and J.robin.vivo and J.robin.hp then
    if J.robin._hpAnterior and J.robin.hp > J.robin._hpAnterior + 0.01 then
      local ganado = math.floor(J.robin.hp - J.robin._hpAnterior + 0.5)
      if ganado > 0 then
        pcall(function()
          Juice.numero(J.robin.x, J.robin.y - (J.robin.radio or 12) - 6, "+" .. ganado, {0.45, 1.0, 0.55}, 0.85)
        end)
      end
    end
    J.robin._hpAnterior = J.robin.hp
  end

  HUD.actualizar(dt, J.robin)
  pcall(function()
    require("src.ui.vitales").actualizar(dt, J.robin,
      J.pausado or J.bendicionUI or J.refugio or J.dialogoJoy or J.estadoFinNivel == "derrota")
  end)
  J.botonPausa:actualizar(dt)

  -- Notificaciones flotantes
  local iN = 1
  while iN <= #J.notificaciones do
    local n = J.notificaciones[iN]
    n.vida = n.vida - dt
    n.y = n.y - 20 * dt
    if n.vida <= 0 then
      table.remove(J.notificaciones, iN)
    else
      iN = iN + 1
    end
  end

  -- Seleccion de bendicion (mundo congelado)
  if J.bendicionUI then
    Juice.actualizar(dt)
    Bend.actualizarUI(dt, J)
    return
  end

  if J.pausado then return end
  if J.dialogoJoy then return end

  Juice.actualizar(dt)
  if Juice.hitStop > 0 then
    Juice.hitStop = Juice.hitStop - dt
    return
  end
  pcall(Sangre.actualizar, dt, J.robin)
  pcall(function() require("src.sistemas.corrupcion").actualizar(dt) end)
  if not J.pausado then
    pcall(Teclado.mover, J.joyMover, false)
    pcall(Teclado.apuntar, J.joyApuntar)
  end
  pcall(FX.actualizar, dt)
  pcall(Pets.actualizar, dt, J)

  -- Slow motion
  local slowActivo = (J.tiempoSlow and J.tiempoSlow > 0)
  local dtMundo = dt

  if slowActivo then
    J.tiempoSlow = J.tiempoSlow - dt
    if J.tiempoSlow <= 0 then
      J.tiempoSlow = 0
      J.factorSlow = 1
    end
    dtMundo = dt * (J.factorSlow or 0.3)
  end

  for i = 1, 3 do
    if J.cooldownsHabilidad[i] > 0 then
      J.cooldownsHabilidad[i] = J.cooldownsHabilidad[i] - dt
    end
  end

  for _, b in ipairs(J.botonesHabilidad or {}) do
    b:actualizar(dt)
  end
  if J.botonRodar then J.botonRodar:actualizar(dt) end
  if J.botonFrasco then J.botonFrasco:actualizar(dt) end

  if J.salaActual.joy then J.salaActual.joy:actualizar(dt) end

  local i = 1
  while i <= #J.cortes do
    local c = J.cortes[i]
    if not c.fxHecho then
      c.fxHecho = true
      pcall(FX.desdeCorte, c)
    end
    c.vida = c.vida - dt
    if c.vida <= 0 then table.remove(J.cortes, i) else i = i + 1 end
  end

  J.actualizarAccionEspecial(dt)

  -- ============================================================
  -- LYRA: actualizacion de los estados nuevos
  -- (solo corre si el jugador actual usa la lira)
  -- ============================================================
  if J.robin.tipoArma == "lira" then
    J.actualizarCirculoMusical(dt)
    J.actualizarCombinacion(dt)
    J.actualizarFormaSinfonica(dt)
    J.actualizarNotasInfernales(dt)
    J.actualizarCharcosMusicales(dt)
  end

   -- Zedrix: combo Kaneki (pasos + rafaga)
  if J.robin.tipoArma == "parasito" and J.actualizarComboZedrix then
    J.actualizarComboZedrix(dt)
  end

  if J.actualizarExtras then J.actualizarExtras(dt) end

  -- Dron Centinela (Nyx-7)
  if J.robin.dron and J.robin.dron.activo then
    local d = J.robin.dron
    d.timer = d.timer - dt
    d.angulo = d.angulo + dt * 2.5
    d.cooldownDisparo = d.cooldownDisparo - dt

    if d.timer <= 0 then
      d.activo = false
    elseif d.cooldownDisparo <= 0 then
      local mejor = nil
      local mejorD = 300 * 300
      for _, e in ipairs(J.salaActual.enemigos) do
        if e.vivo then
          local dx = e.x - J.robin.x
          local dy = e.y - J.robin.y
          local dd = dx * dx + dy * dy
          if dd < mejorD then mejorD = dd mejor = e end
        end
      end
      if J.salaActual.jefe and J.salaActual.jefe.vivo then
        local dx = J.salaActual.jefe.x - J.robin.x
        local dy = J.salaActual.jefe.y - J.robin.y
        local dd = dx * dx + dy * dy
        if dd < mejorD then mejorD = dd mejor = J.salaActual.jefe end
      end
      if mejor then
        local dx = mejor.x - J.robin.x
        local dy = mejor.y - J.robin.y
        local m = math.sqrt(dx * dx + dy * dy)
        if m > 0.001 then
          local p = J.poolFlechas:obtener()
          if p then
            p:lanzar(J.robin.x, J.robin.y, dx / m, dy / m, 400, d.dano, false, "bala_plasma")
            if d.sangrado then p.aplicaSangrado = d.sangrado end
            if d.lifesteal then p.lifestealPct = d.lifesteal end
            if d.cura then p.curaAliado = true; p.curaAliadoMonto = d.cura end
          end
        end
        d.cooldownDisparo = d.cadencia
      end
    end
  end

  -- Particulas de desintegracion
  local ides = 1
  while ides <= #J.desintegraciones do
    local p = J.desintegraciones[ides]
    p.x = p.x + p.vx * dt
    p.y = p.y + p.vy * dt
    p.vy = p.vy + 60 * dt
    p.vida = p.vida - dt
    if p.vida <= 0 then
      table.remove(J.desintegraciones, ides)
    else
      ides = ides + 1
    end
  end

  -- ============================================================
  -- FIN DE NIVEL
  -- ============================================================
  if J.estadoFinNivel then
    J.timerFinNivel = J.timerFinNivel + dt

    if J.estadoFinNivel == "derrota" then
      J.actualizarMuerte(dt)
    elseif J.timerFinNivel > 2.5 then
      Estados.cambiar("carga", J.nivel + 1)
    end
    return
  end

  -- MP-KO: todos KO + enemigos vivos = derrota MP
  if Red.activo and Red.esHost and todosKO() then
    local enemigosVivos = false
    for _, e in ipairs(J.salaActual.enemigos) do
      if e.vivo then enemigosVivos = true break end
    end
    if J.salaActual.jefe and J.salaActual.jefe.vivo then enemigosVivos = true end
    if (J.salaActual.oleadasRestantes or 0) > 0 then enemigosVivos = true end

    if enemigosVivos then
      -- derrota de equipo: mismas recompensas y pantalla de muerte que en solitario
      J.robin.vivo = false
    else
      -- caidos los dos sin enemigos: se levantan, para que la partida no se quede trabada
      hostRevivirA(1)
      for _, g in ipairs(J.remotos or {}) do Red.pedirRevive(g.id) end
    end
  end

  -- ============================================================
  -- GEMAS AL MORIR
  -- ============================================================
  if not J.robin.vivo then
    if J.estadoFinNivel ~= "derrota" then
      local monedas = J.robin.monedas or 0
      local gemasDrops = J.robin.gemas or 0
      local gemasPorMonedas = math.floor(monedas / 10)
      local ganadasRun = gemasDrops + gemasPorMonedas

      local gemasGuardadasAntes = Guardado.get("gemas") or 0

      if ganadasRun > 0 then
        Guardado.agregarGemas(ganadasRun)
      end

      local perdidas = math.floor(ganadasRun * 0.5)
      if perdidas > 0 then
        Guardado.datos.gemas = Guardado.datos.gemas - perdidas
        Guardado.marcarCambio()
        local mack = Guardado.get("mack")
        table.insert(mack.inventario, {
          tipo = "gema",
          cantidad = perdidas,
          nivel = J.nivel,
        })
      end

      J.gemasGanadas = ganadasRun
      J.gemasPerdidas = perdidas

      local stats = Guardado.get("estadisticas")
      stats.partidasJugadas = stats.partidasJugadas + 1
      stats.nivelesCompletados = stats.nivelesCompletados + (J.nivel - 1)

      local resGremio = Gremio.otorgarXP(monedas, J.robin.jefesDerrotadosRun or 0)
      J.gremioXPGanada = resGremio.xpGanada
      J.gremioSubioDeRango = resGremio.subioDeRango
      if resGremio.subioDeRango then
        J.agregarNotificacion(
          "Rango de Gremio: " .. resGremio.rango.nombre .. "!",
          J.robin.x, J.robin.y - 60, {1, 0.85, 0.30})
      end

      J.misionesCompletadasRun = Misiones.reportarProgresoRun({
        enemigos = J.robin.enemigosMatadosRun or 0,
        elites = J.robin.elitesMatadosRun or 0,
        jefesIds = J.robin.jefesMatadosIdsRun or {},
        monedas = monedas,
      })
      for _, mis in ipairs(J.misionesCompletadasRun) do
        J.agregarNotificacion("Mision cumplida: +" .. mis.recompensa .. " gemas",
          J.robin.x, J.robin.y - 75, {0.55, 1.0, 0.65})
      end

      Guardado.guardarFinal()

      -- Limpiar estados de Lyra al morir (se pierde el buff sinfonico)
      if J.limpiarEstadosLyra then J.limpiarEstadosLyra() end
      J.robin.buffSinfonicoPermanente = 0

      if Red.activo then
        Red.detenerSala()  -- avisa al companero (BYE) y cierra la sala
        J.remotos, J.remotosEnemigos, J.remotosJefe = {}, {}, nil
        J.remotosProyectiles, J.remotosEProyectiles, J.remotosDrops = {}, {}, {}
      end

      J.estadoFinNivel = "derrota"
      J.timerFinNivel = 0
      J.resetearMuerte()
    end
    return
  end

  -- ============================================================
  -- MOVIMIENTO DEL JUGADOR
  -- ============================================================
  local koLocal = jugadorLocalKO()
  local movimientoBloqueado = (J.accionEspecial.bloqueaMovimiento == true)
  if koLocal then movimientoBloqueado = true end

  local evento
  if J.joyMover.activo and not movimientoBloqueado then
    evento = J.robin:actualizar(dt,
      J.joyMover.dx * J.joyMover.magnitud,
      J.joyMover.dy * J.joyMover.magnitud,
      J.salaActual.mapa)
  else
    evento = J.robin:actualizar(dt, 0, 0, J.salaActual.mapa)
  end

  if J.joyApuntar.activo and J.joyApuntar.magnitud > 0.05
     and not movimientoBloqueado and not koLocal then
    J.robin.ultimaDirX, J.robin.ultimaDirY = J.joyApuntar.dx, J.joyApuntar.dy
  end

  if evento == "dashFin" then
    J.robin.buffVelocidad = J.robin.buffDuracion or 5
  end

  -- Disparo local
  if J.joyApuntar.disparando and J.robin:puedeDisparar()
     and J.robin.recurso >= J.robin.costeAtaque
     and not movimientoBloqueado then
    local dirX, dirY = J.joyApuntar.dx, J.joyApuntar.dy
    local ta = J.robin.tipoArma
    if ta ~= "espada" and ta ~= "dagas" and ta ~= "martillo" and ta ~= "katana" then
      if Config.get("autoAim") then
        local todos = J.obtenerTodosEnemigos()
        dirX, dirY = Autoapuntado.calcular(J.robin.x, J.robin.y, dirX, dirY, todos)
      end
    end
    J.dispararEnDireccion(dirX, dirY)
  end

  for i2 = #J.bufferFlechas, 1, -1 do J.bufferFlechas[i2] = nil end
  for p in J.poolFlechas:iterarActivos() do
    J.bufferFlechas[#J.bufferFlechas + 1] = p
  end

  -- Enemigos, jefe, sus ataques y todas las colisiones de combate: en un
  -- cliente de MP nada de esto es autoridad (ver nota de esClienteMP mas
  -- arriba), asi que se salta entero.
  if not esClienteMP then

  if not Red.activo then require("src.sistemas.bots").actualizar(J, dt) end

  -- Enemigos
  for _, e in ipairs(J.salaActual.enemigos) do
    e:actualizar(dtMundo, J.salaActual.mapa, Red.activo and Coop.objetivo(J, e) or J.robin, J.bufferFlechas)
  end

  -- Jefe
  if J.salaActual.jefe and J.salaActual.jefe.vivo then
    local jf = J.salaActual.jefe
    local presa = Red.activo and Coop.objetivo(J, jf) or J.robin
    if jf.tipo == "slime_rey" then
      jf:actualizar(dtMundo, J.salaActual.mapa, presa, J.salaActual.enemigos, {
        minion = function(tipo, x, y)
          local arx, ary = J.salaWorldPos(J.salaActual)
          local margen = 40
          x = math.max(arx + margen, math.min(arx + J.RW - margen, x))
          y = math.max(ary + margen, math.min(ary + J.RH - margen, y))
          local ex = x + (math.random() - 0.5) * 30
          local ey = y + (math.random() - 0.5) * 20
          ex = math.max(arx + margen, math.min(arx + J.RW - margen, ex))
          ey = math.max(ary + margen, math.min(ary + J.RH - margen, ey))
          table.insert(J.salaActual.enemigos, Enemigo.nuevoSlime(ex, ey))
        end,
        disparar = function(x, y, dx, dy, vel, dano, tipo)
          local p = J.poolFlechasEnemigas:obtener()
          if p then
            p:lanzar(x, y, dx, dy, vel or 130, dano or 1, true, tipo or "bola_slime")
          end
        end,
      })
    else
      jf:actualizar(dtMundo, J.salaActual.mapa, presa, J.salaActual.enemigos, J.ctxJefe())
    end
  end

  -- Ataques de enemigos
  for _, e in ipairs(J.salaActual.enemigos) do
    if e.disparos and #e.disparos > 0 then
      for _, sh in ipairs(e.disparos) do
        local pn = J.poolFlechasEnemigas:obtener()
        if pn then
          pn:lanzar(sh.x, sh.y, sh.dx, sh.dy, sh.vel, sh.dano, true, sh.tipo)
        end
      end
      e.disparos = {}
    end

    if e.quiereDisparar then
      e.quiereDisparar = false
      local p = J.poolFlechasEnemigas:obtener()
      if p then
        if e.tipo == "mago_oscuro" then
          p:lanzar(e.x, e.y, e.disparoDirX, e.disparoDirY,
            e.datos.velocidadProyectil or 140,
            (e.datos.danoProyectil or 2) * (e.danoMultiplicador or 1),
            true, "bola_oscura")
        else
          p:lanzar(e.x, e.y, e.disparoDirX, e.disparoDirY,
            e.datos.velocidadFlecha or 180,
            (e.datos.danoFlecha or 1) * (e.danoMultiplicador or 1),
            true, "flecha")
        end
      end
    end

    if e.quiereDispararAbanico then
      e.quiereDispararAbanico = false
      for k = -1, 1 do
        local key = "flecha_" .. (k + 2)
        local datos = e.habExtraData and e.habExtraData[key]
        if datos then
          local p = J.poolFlechasEnemigas:obtener()
          if p then
            p:lanzar(e.x, e.y, datos.dirX, datos.dirY,
              e.datos.velocidadFlecha or 180,
              (e.datos.danoFlecha or 1) * (e.danoMultiplicador or 1),
              true, "flecha")
          end
          e.habExtraData[key] = nil
        end
      end
    end

    if e.quiereDispararLluvia then
      e.quiereDispararLluvia = false
      if e.habExtraData and e.habExtraData.bolas then
        for _, bola in ipairs(e.habExtraData.bolas) do
          local p = J.poolFlechasEnemigas:obtener()
          if p then
            p:lanzar(bola.x, bola.y - 60, 0, 1, 200,
              (e.datos.danoProyectil or 2) * (e.danoMultiplicador or 1),
              true, "bola_oscura")
          end
        end
        e.habExtraData.bolas = nil
      end
    end
  end

  end -- not esClienteMP (IA y ataques de enemigos)

  -- Flechas del jugador vs enemigos (tambien el invitado, contra sus marionetas)
  for p in J.poolFlechas:iterarActivos() do
    local impacto = false

    for _, e in ipairs(J.salaActual.enemigos) do
      if e.vivo then
        local dx = e.x - p.x
        local dy = e.y - p.y
        local r = e.radio + p.radio
        if dx*dx + dy*dy < r*r and not (p.golpeados and p.golpeados[e]) then
          if p.golpeados then p.golpeados[e] = true end

          local dano = p.dano
          if e.marcadoMultiplicador and e.marcadoTimer and e.marcadoTimer > 0 then
            dano = dano * e.marcadoMultiplicador
          end

          if p.vx then pcall(Sangre.hint, p.vx, p.vy) end
          local murio = e:recibirDanio(dano, Elementos.deProyectil(p.tipo))
          if sonidos.impacto then sonidos.impacto:stop() sonidos.impacto:play() end
          if p.aplicaQuemadura then e:aplicarQuemadura(5.0) end
          if p.aplicaSangrado and e.aplicarSangrado then
            e:aplicarSangrado(p.aplicaSangrado.duracion, p.aplicaSangrado.dps)
          end
          if p.lifestealPct and p.lifestealPct > 0 and J.robin and J.robin.hp and J.robin.hp < (J.robin.hpMax or J.robin.hp) then
            J.robin.hp = math.min(J.robin.hpMax, J.robin.hp + dano * p.lifestealPct)
          end
          if p.curaAliado and J.robin and J.robin.hp and J.robin.hp < (J.robin.hpMax or J.robin.hp) then
            J.robin.hp = math.min(J.robin.hpMax, J.robin.hp + (p.curaAliadoMonto or 2))
          end

          if murio then
            if sonidos.muerte_enemigo then sonidos.muerte_enemigo:stop() sonidos.muerte_enemigo:play() end
            local cantidad = e.datos.monedasAlMorir
            if e.esElite then cantidad = cantidad * 2 end
            J.soltarDrop(e.x, e.y, "moneda", cantidad)
          end

          if p.tipo == "orbe_fuego" then
            J.explotarOrbeFuego(p.x, p.y, p.radioExplosion, p.danoExplosion)
          end

          if not p.perforante then impacto = true end
          if not p.perforante or not p.golpeados then break end
        end
      end
    end

    if not impacto and J.salaActual.jefe and J.salaActual.jefe.vivo then
      local jf = J.salaActual.jefe
      local dx = jf.x - p.x
      local dy = jf.y - p.y
      local r = jf.radio + p.radio
      if dx*dx + dy*dy < r*r and not (p.golpeados and p.golpeados[jf]) then
        if p.golpeados then p.golpeados[jf] = true end

        local dano = p.dano
        if jf.marcadoMultiplicador and jf.marcadoTimer and jf.marcadoTimer > 0 then
          dano = dano * jf.marcadoMultiplicador
        end
        jf:recibirDanio(dano, Elementos.deProyectil(p.tipo))
        if sonidos.impacto then sonidos.impacto:stop() sonidos.impacto:play() end
        if p.aplicaSangrado and jf.aplicarSangrado then
          jf:aplicarSangrado(p.aplicaSangrado.duracion, p.aplicaSangrado.dps)
        end
        if p.lifestealPct and p.lifestealPct > 0 and J.robin and J.robin.hp and J.robin.hp < (J.robin.hpMax or J.robin.hp) then
          J.robin.hp = math.min(J.robin.hpMax, J.robin.hp + dano * p.lifestealPct)
        end
        if p.curaAliado and J.robin and J.robin.hp and J.robin.hp < (J.robin.hpMax or J.robin.hp) then
          J.robin.hp = math.min(J.robin.hpMax, J.robin.hp + (p.curaAliadoMonto or 2))
        end
        if p.tipo == "orbe_fuego" then
          J.explotarOrbeFuego(p.x, p.y, p.radioExplosion, p.danoExplosion)
        end
        if not p.perforante then impacto = true end
      end
    end

    if impacto then J.poolFlechas:devolver(p) end
  end

  -- Orbes de Merlin
  if J.robin.orbsActivos then
    for _, o in ipairs(J.robin.orbs) do
      local ang = o.angulo + J.robin.orbsAngulo
      local ox = J.robin.x + math.cos(ang) * o.radioOrbita
      local oy = J.robin.y + math.sin(ang) * o.radioOrbita

      for _, e in ipairs(J.salaActual.enemigos) do
        if e.vivo and e.orbeCooldown <= 0 then
          local dx = e.x - ox
          local dy = e.y - oy
          local r = e.radio + o.radioBola
          if dx*dx + dy*dy < r*r then
            local murio = e:recibirDanio(o.dano)
            e:aplicarQuemadura(5.0)
            e.orbeCooldown = 0.5
            if sonidos.impacto then sonidos.impacto:stop() sonidos.impacto:play() end
            if murio then
              if sonidos.muerte_enemigo then sonidos.muerte_enemigo:stop() sonidos.muerte_enemigo:play() end
              local cantidad = e.datos.monedasAlMorir
              if e.esElite then cantidad = cantidad * 2 end
              J.soltarDrop(e.x, e.y, "moneda", cantidad)
            end
          end
        end
      end

      if J.salaActual.jefe and J.salaActual.jefe.vivo then
        local jf = J.salaActual.jefe
        local dx = jf.x - ox
        local dy = jf.y - oy
        local r = jf.radio + o.radioBola
        if dx*dx + dy*dy < r*r then
          jf:recibirDanio(o.dano * 0.5)
        end
      end
    end
  end

  -- Bendiciones: efectos pasivos por frame
  Bend.actualizar(dtMundo, J)

  if Red.activo and not esClienteMP then Coop.golpearFantasma(J, dtMundo) end

  -- Proyectiles enemigos vs jugador (al invitado el dano le llega del anfitrion)
  if not koLocal and not esClienteMP then
    for p in J.poolFlechasEnemigas:iterarActivos() do
      local dx = J.robin.x - p.x
      local dy = J.robin.y - p.y
      local r = J.robin.radio + p.radio
      if dx*dx + dy*dy < r*r then
        local recibio = J.robin:recibirDanio(p.dano)
        if recibio and sonidos.danio_jugador then
          sonidos.danio_jugador:stop()
          sonidos.danio_jugador:play()
        end
        if p.efecto == "slow" then J.robin:aplicarSlow(3.0) end
        J.poolFlechasEnemigas:devolver(p)
      end
    end

    for _, e in ipairs(J.salaActual.enemigos) do
      local dc = e.contactoDano
      if dc == nil then dc = e.datos.danoContacto end
      if e.vivo and dc and dc > 0 then
        local dx = e.x - J.robin.x
        local dy = e.y - J.robin.y
        local r = e.radio + J.robin.radio
        if dx*dx + dy*dy < r*r then
          local dano = dc * (e.danoMultiplicador or 1)
          local recibio = J.robin:recibirDanio(dano)
          if recibio and sonidos.danio_jugador then
            sonidos.danio_jugador:stop()
            sonidos.danio_jugador:play()
          end
        end
      end
    end

    if J.salaActual.jefe and J.salaActual.jefe:colisiona(J.robin.x, J.robin.y, J.robin.radio) then
      local recibio = J.robin:recibirDanio(J.salaActual.jefe.danoContacto or 1)
      if recibio and sonidos.danio_jugador then
        sonidos.danio_jugador:stop()
        sonidos.danio_jugador:play()
      end
    end

    if J.salaActual.jefe then
      for _, c in ipairs(J.salaActual.jefe.charcos) do
        local dx = J.robin.x - c.x
        local dy = J.robin.y - c.y
        if dx*dx + dy*dy < (c.radio * 0.7)^2 then
          if (c.dano or 1) > 0 then J.robin:recibirDanio(c.dano or 1) end
          if c.slow then J.robin:aplicarSlow(c.slow) end
        end
      end
    end
  end

  -- Actualizar proyectiles
  for p in J.poolFlechas:iterarActivos() do
    if not p:actualizar(dt, J.salaActual.mapa) then
      if p.tipo == "orbe_fuego" then
        J.explotarOrbeFuego(p.x, p.y, p.radioExplosion, p.danoExplosion)
      end
      J.poolFlechas:devolver(p)
    end
  end
  for p in J.poolFlechasEnemigas:iterarActivos() do
    if not p:actualizar(dtMundo, J.salaActual.mapa) then
      J.poolFlechasEnemigas:devolver(p)
    end
  end

  -- Drops
  local idx = 1
  while idx <= #J.drops do
    local d = J.drops[idx]
    local resultado = d:actualizar(dtMundo, J.robin, J.salaActual.mapa)
    if resultado == true then
      local cant = d.cantidad or 1
      if d.tipo == "moneda" then
        J.robin.monedas = J.robin.monedas + cant
      else
        J.robin.gemas = J.robin.gemas + cant
      end
      J.poolDrops:devolver(d)
      table.remove(J.drops, idx)
    elseif resultado == "expirado" then
      J.poolDrops:devolver(d)
      table.remove(J.drops, idx)
    else
      idx = idx + 1
    end
  end

  -- ============================================================
  -- LIMPIEZA DE SALA + AUTO-REVIVE MP
  -- ============================================================
  if not esClienteMP and not J.salaActual.limpiada then
    if J.salaActual.tipo == "jefe"
       and J.salaActual.jefe
       and not J.salaActual.jefe.vivo then
      for _, e in ipairs(J.salaActual.enemigos) do
        if e.vivo then
          e.vivo = false
          pcall(function()
            Juice.chispas(e.x, e.y, 8, { 0.55, 1.0, 0.55 }, 80, 0.4)
            Juice.humo(e.x, e.y, 3, { 0.4, 0.7, 0.4 }, 0.5)
          end)
        end
      end
    end

    local vivos = false
    for _, e in ipairs(J.salaActual.enemigos) do
      if e.vivo then vivos = true break end
    end
    if J.salaActual.jefe and J.salaActual.jefe.vivo then vivos = true end

    if not vivos and (J.salaActual.oleadasRestantes or 0) > 0 then
      J.salaActual.oleadasRestantes = J.salaActual.oleadasRestantes - 1
      J.spawnearOleada(J.salaActual, J.salaActual.cantidadOleada or 3)
      J.agregarNotificacion("Nueva oleada!", J.robin.x, J.robin.y - 40, {1, 0.6, 0.35})
      Juice.sacudir(2, 0.3)
      vivos = true
    end

    if not vivos then
      J.salaActual.limpiada = true
      J.actualizarPuertas(J.salaActual)
      Bend.alLimpiarSala(J.salaActual)
      if sonidos.nivel_completo then
        sonidos.nivel_completo:stop()
        sonidos.nivel_completo:play()
      end

      if Red.activo then
        if J.robin.estaKO and J.robin:estaKO() then
          J.robin:revivir()
          J.agregarNotificacion("Te has recuperado!", J.robin.x, J.robin.y - 40, {0.5, 1.0, 0.55})
        end

        if Red.esHost then
          for _, g in ipairs(J.remotos or {}) do
            if estaCaido(g) then Red.pedirRevive(g.id) end
          end
        end
      end

      if J.salaActual.tipo == "jefe" and J.salaActual.jefe and not J.salaActual.jefe.vivo then
        if not J.salaActual.jefeRecompensado then
          J.salaActual.jefeRecompensado = true

          local recompensa = J.salaActual.jefe.recompensa or 30
          Guardado.agregarGemas(recompensa)

          Juice.banners("JEFE DERROTADO", J.salaActual.jefe.nombre or "", 3.0, {1, 0.85, 0.30})
          J.robin.frascos = math.min(J.robin.frascosMax or 3, (J.robin.frascos or 0) + 1)

          J.agregarNotificacion("PORTADOR DERROTADO", J.robin.x, J.robin.y - 45, {1, 0.85, 0.30})
          J.agregarNotificacion("+" .. recompensa .. " gemas", J.robin.x, J.robin.y - 25, {0.30, 0.90, 0.95})

          local stats = Guardado.get("estadisticas")
          stats.jefesDerrotados = stats.jefesDerrotados + 1
          Guardado.guardar()

          J.robin.jefesDerrotadosRun = (J.robin.jefesDerrotadosRun or 0) + 1
          J.robin.jefesMatadosIdsRun = J.robin.jefesMatadosIdsRun or {}
          table.insert(J.robin.jefesMatadosIdsRun, J.salaActual.jefe.tipo or "slime_rey")

          local total = Guardado.get("gemas") or 0
          J.agregarNotificacion("Total: " .. total .. " gemas", J.robin.x, J.robin.y - 5, {0.85, 0.85, 0.90})
        end
      end

      -- Premio extra de las salas de reto
      if J.salaActual.esReto and not J.salaActual.retoPagado then
        J.salaActual.retoPagado = true
        local rx0, ry0 = J.salaWorldPos(J.salaActual)
        J.soltarDrop(rx0 + J.RW / 2, ry0 + J.RH / 2, "gema", 3 + math.floor(J.nivel / 3))
        J.soltarDrop(rx0 + J.RW / 2, ry0 + J.RH / 2, "moneda", 15 + J.nivel * 2)
        J.agregarNotificacion("Reto superado!", J.robin.x, J.robin.y - 40, {1.0, 0.6, 0.3})
      end

      if J.salaActual.tipo == "jefe" or J.salaActual.esSalida then
        local rx, ry = J.salaWorldPos(J.salaActual)
        J.salaActual.portalSalida = {
          x = rx + J.RW / 2,
          y = ry + J.RH / 2,
          timer = 0,
        }
      end
    end
  end

  -- Revive por proximidad (hay que estar quieto)
  J.reviveInfo = nil
  if Red.activo then
    local quieto = math.abs(J.robin.x - _antX) + math.abs(J.robin.y - _antY) < 0.6
    _antX, _antY = J.robin.x, J.robin.y
    local hostKO = J.robin.estaKO and J.robin:estaKO() or false
    local g, dist2 = caidoCercano()
    local cerca = g and not hostKO and dist2 < REVIVE_DISTANCIA * REVIVE_DISTANCIA

    if Red.esHost and cerca then
      _reviveTimerCliente = quieto and (_reviveTimerCliente + dt) or 0
      J.reviveInfo = _reviveTimerCliente / REVIVE_TOQUE_TIEMPO
      if _reviveTimerCliente >= REVIVE_TOQUE_TIEMPO then
        _reviveTimerCliente = 0
        hostRevivirA(g.id)
      end
    else
      _reviveTimerCliente = 0
    end

    if not Red.esHost and cerca then
      _reviveTimerHost = quieto and (_reviveTimerHost + dt) or 0
      J.reviveInfo = _reviveTimerHost / REVIVE_TOQUE_TIEMPO
      if _reviveTimerHost >= REVIVE_TOQUE_TIEMPO then
        _reviveTimerHost = 0
        Red.pedirRevive(g.id)
      end
    else
      _reviveTimerHost = 0
    end
  end

  -- Portal
  if J.salaActual.portalSalida then
    local p = J.salaActual.portalSalida
    p.timer = p.timer + dt
    -- En MP solo el host decide cuando se avanza de nivel (el cliente lo
    -- sigue automaticamente via la sincronizacion de sala/nivel, mas
    -- arriba); si no, cada jugador podria avanzar a un nivel distinto.
    if not koLocal and not esClienteMP then
      local dx = J.robin.x - p.x
      local dy = J.robin.y - p.y
      local invitado = false
      if Red.activo then
        for _, g in ipairs(J.remotos or {}) do
          if not g.ko and (g.hp or 0) > 0 and (g.x - p.x)^2 + (g.y - p.y)^2 < 30*30 then invitado = true end
        end
      end
      if dx*dx + dy*dy < 30*30 or (invitado and p.timer > 1) then
        if sonidos.portal_entrar then
          sonidos.portal_entrar:stop()
          sonidos.portal_entrar:play()
        end
        -- Bendiciones: elegir 1 de 3 cartas antes de pasar de nivel
        -- Tras un jefe se pasa por el Refugio (hoguera, tiendas, guardado)
        local siguiente = J.nivel + 1
        local Refugio = require("src.sistemas.refugio")
        if Bend.puedeOfrecer(J) then
          Bend.abrirUI(J, function()
            if not Refugio.alVencerJefe(J, siguiente) then Estados.cambiar("carga", siguiente) end
          end)
          return
        end
        if Refugio.alVencerJefe(J, siguiente) then return end
        Estados.cambiar("carga", J.nivel + 1)
        return
      end
    end
  end

  J.comprobarTransicion()

  -- Interaccion con Joy
  J.puedeInteractuar = false
  if J.salaActual.joy and not koLocal then
    local cerca = J.salaActual.joy:cerca(J.robin)
    J.puedeInteractuar = cerca and not J.dialogoJoy
    J.salaActual.joy.resaltado = cerca
  end
end

-- ============================================================
-- ACTUALIZAR PANTALLA DE MUERTE
-- ============================================================
function J.actualizarMuerte(dt)
  local m = J.muerte
  m.timer = m.timer + dt
  m.rojoPulso = m.rojoPulso + dt

  if m.fase == "mensaje" then
    if m.timer > 2.0 then
      m.puedeAvanzar = true
    end

  elseif m.fase == "lapida" then
    if not m.lapidaCayo then
      m.lapidaVY = m.lapidaVY + 1200 * dt
      m.lapidaY = m.lapidaY + m.lapidaVY * dt

      if m.lapidaY >= 0 then
        m.lapidaY = 0
        m.lapidaVY = 0
        m.lapidaCayo = true
        m.shakeTimer = 0.35
        m.shakeMag = 8

        for i = 1, 20 do
          local ang = (i / 20) * math.pi * 2
          local vel = 40 + math.random() * 60
          table.insert(m.particulas, {
            x = 320,
            y = 240,
            vx = math.cos(ang) * vel,
            vy = math.sin(ang) * vel - 30,
            vida = 0.8 + math.random() * 0.4,
            radio = 1.5 + math.random() * 2,
          })
        end
      end
    end

    if m.shakeTimer > 0 then
      m.shakeTimer = m.shakeTimer - dt
    end

    local i = 1
    while i <= #m.particulas do
      local p = m.particulas[i]
      p.x = p.x + p.vx * dt
      p.y = p.y + p.vy * dt
      p.vy = p.vy + 300 * dt
      p.vida = p.vida - dt
      if p.vida <= 0 then
        table.remove(m.particulas, i)
      else
        i = i + 1
      end
    end

    if m.lapidaCayo and m.timer > 4.5 then
      m.puedeAvanzar = true
    else
      m.puedeAvanzar = false
    end
  end
end

return J