local J          = require("src.estados.juego.estado")
local constantes = require("src.constantes")
local Estados    = require("src.sistemas.estados")
local Mazmorra   = require("src.datos.mazmorra")
local textos     = require("src.datos.textos")
local sonidos    = require("src.datos.sonidos")
local Config     = require("src.datos.config")
local Jugador    = require("src.entidades.jugador")
local Enemigo    = require("src.entidades.enemigo")
local Proyectil  = require("src.entidades.proyectil")
local Drop       = require("src.entidades.drop")
local NPC        = require("src.entidades.npc")
local Jefes      = require("src.entidades.jefes")
local Biomas     = require("src.datos.biomas")
local Juice      = require("src.sistemas.juice")
local Sangre     = require("src.sistemas.sangre")
local FX         = require("src.sistemas.fx_habilidades")
local Pets       = require("src.sistemas.mascotas_juego")
local Cocina     = require("src.datos.cocina")
local Joystick   = require("src.ui.joystick")
local BotonRedondo = require("src.ui.botonRedondo")
local Boton      = require("src.ui.boton")
local Colisiones = require("src.sistemas.colisiones")
local Pool       = require("src.utils.pool")
local Guardado   = require("src.datos.guardado")
local Red        = require("src.red")
local Gremio     = require("src.sistemas.gremio")
local Misiones   = require("src.sistemas.misiones")
local Bend       = require("src.sistemas.bendiciones")

local RW = J.RW
local RH = J.RH

function J.salaWorldPos(s)
  return s.mapa.offX or 0, s.mapa.offY or 0
end

local function estaCercaDePuerta(x, y, s)
  local rx, ry = s.mapa.offX, s.mapa.offY
  local t = 16
  local cx = math.floor(s.W / 2)
  local cy = math.floor(s.H / 2)
  local puertas = {}
  if s.puertas.arriba then
    table.insert(puertas, { x = rx + cx * t + t/2, y = ry + t / 2 })
  end
  if s.puertas.abajo then
    table.insert(puertas, { x = rx + cx * t + t/2, y = ry + s.H * t - t / 2 })
  end
  if s.puertas.izq then
    table.insert(puertas, { x = rx + t / 2, y = ry + cy * t + t/2 })
  end
  if s.puertas.der then
    table.insert(puertas, { x = rx + s.W * t - t / 2, y = ry + cy * t + t/2 })
  end
  for _, p in ipairs(puertas) do
    local dx = x - p.x
    local dy = y - p.y
    if dx * dx + dy * dy < 90 * 90 then return true end
  end
  return false
end

J.estaCercaDePuerta = estaCercaDePuerta

-- ============================================================
-- ENTRAR
-- ============================================================

function J.entrar(nivelInicial, nuevaPartida, continuar)
  if continuar then
    J.pausado = false
    return
  end

  J.nivel = nivelInicial or 1
  if nuevaPartida then
    Bend.reset()         -- las bendiciones duran solo una partida
    J.bendicionUI = nil
    J.semillaRun = nil   -- nueva partida = nueva semilla (o la fijada en Config)
    J.robin = nil
    pcall(Cocina.iniciarPartida)
    pcall(Pets.reiniciarPartida)
    Red.eventoPeerDesconectado = false
    Red.eventoHostPerdido = false
    require("src.red.coop").reiniciar()
  end
  J.iniciarNivel(J.nivel)
end

-- ============================================================
-- INICIAR NIVEL
-- ============================================================

function J.iniciarNivel(n)
  J.nivel = n
  -- MP: usar la semilla compartida para que host y cliente tengan el mismo mapa
  -- SEMILLAS: una por partida; cada nivel deriva de ella (misma semilla = mismo mapa).
  --   MP: la semilla compartida del host.
  --   Un jugador: Config "semillaMazmorra" (numero o texto) si esta fijada; si no, aleatoria.
  if Red.activo and Red.semilla then
    J.semillaRun = Red.semilla
  elseif not J.semillaRun then
    local fija = Config.get("semillaMazmorra")
    if fija and fija ~= "" and fija ~= 0 then
      J.semillaRun = Mazmorra.semillaDeTexto(fija)
    else
      J.semillaRun = Mazmorra.nuevaSemilla()
    end
  end
  J.semillaNivel = Mazmorra.semillaNivel(J.semillaRun, n)
  J.salas = Mazmorra.generar(n, J.semillaNivel)
  J.salaIndice = 1
  J.salaActual = J.salas[1]
  Bend.instalar()

  local rx, ry = J.salaWorldPos(J.salaActual)
  local spawnX = rx + RW / 2
  local spawnY = ry + RH / 2 + 50

  -- En MP: host a la izquierda, cliente (ghost) a la derecha
  if Red.activo then
    spawnX = rx + RW * 0.25
  end

  if not J.robin then
    J.robin = Jugador.nuevo(spawnX, spawnY)
  else
    J.robin.x, J.robin.y = spawnX, spawnY
    J.robin.vivo = true
    J.robin.invulnerable = 0
    J.robin.estado = "normal"
    J.robin.buffVelocidad = 0
    J.robin.slowTimer = 0
    J.robin.dashTimer = 0
    J.robin.cooldownDisparo = 0
    J.robin.tiempoSinDano = 0
    J.robin.tiempoRegenEscudo = 0
    J.robin:aplicarPersonaje()
  end

  J.robin.alientoUsado = false   -- Ultimo Aliento se renueva cada nivel
  Bend.alIniciarNivel(J.robin)
  pcall(function() require("src.sistemas.dialogo_jefe").limpiar() end)

  -- ============================================================
  -- MP: crear el "ghost" del jugador remoto si somos el host
  -- ============================================================
  J.remotos = J.remotos or {}
  J.remotosEnemigos = J.remotosEnemigos or {}
  J.remotosProyectiles = J.remotosProyectiles or {}
  J.remotosEProyectiles = J.remotosEProyectiles or {}
  J.remotosDrops = J.remotosDrops or {}
  J.remotosJefe = nil

  J.remotos = {}
  if Red.activo and Red.esHost then
    -- cada invitado juega con las estadisticas de SU personaje
    local offs = { 0.75, 0.25, 0.62 }
    for i, q in ipairs(Red.peers) do
      local st = {}
      for _, d in ipairs(require("src.datos.personajes").lista) do
        if d.id == q.pers then st = d break end
      end
      J.remotos[#J.remotos + 1] = {
        vel = st.velocidad, dano = st.danoAtaque, cadencia = st.cooldownAtaque,
        id = q.id, nombre = q.nombre or ("Jugador " .. q.id),
        x = rx + RW * (offs[i] or 0.5), y = spawnY,
        dir = 0, hp = st.hpMax or 6, hpMax = st.hpMax or 6,
        tipoArma = q.arma or "arco",
        personaje = q.pers or "robin",
        caminando = false, animTimer = 0,
        radio = 6, vivo = true,
        cooldownDisparo = 0, cooldownDanio = 0, tiempoAbajo = 0,
        -- Flag para saber que es un actor controlado por input remoto
        esRemoto = true,
      }
    end
  end

  -- ============================================================
  -- Reset de Juice y ambiente
  -- ============================================================
  Juice.reset()
  Juice.iniciarAmbiente(J.salaActual.bioma, rx, ry, RW, RH)
  Sangre.reset()
  FX.reset()
  Sangre.entrarSala(J.salaActual, rx, ry, RW, RH)
  if J.nivel == 1 or (J.nivel - 1) % 3 == 0 then
    Juice.banners(J.salaActual.bioma.nombre, "Nivel " .. J.nivel .. "   Semilla " .. tostring(J.semillaRun), 3.0, {0.85, 0.92, 1.0})
  end
  J.salaActual.vista = true

  -- ============================================================
  -- Reset de estado del juego
  -- ============================================================
  J.drops = {}
  J.cortes = {}
  J.designtegraciones = {}
  if J.robin then J.robin.dron = nil end
  J.cooldownsHabilidad = {0, 0, 0}
  J.notificaciones = {}
  J.accionEspecial = {
    tipo = nil, timer = 0, duracion = 0, fase = 1,
    objetivoX = 0, objetivoY = 0, enemigoObjetivo = nil,
    particulas = {}, golpeAplicado = {},
  }
  J.monedasConvertidas = 0
  J.gemasGanadas = 0
  J.gemasPerdidas = 0
  J.tiempoSlow = 0
  J.factorSlow = 1

  -- Torretas y granadas (Rex)
  if J.reiniciarExtras then J.reiniciarExtras() end

  -- Contador de elites para este nivel
  J.elitesRestantes = J.calcularElitesDelNivel(n)

  -- ============================================================
  -- Controles
  -- ============================================================
  local escala = Config.get("escalaControles") or 1.0

  local jx, jy = 70, constantes.ALTO_VIRTUAL - 70
  J.joyMover = Joystick.nuevo(jx, jy, 52 * escala, 14 * escala,
    0, constantes.ALTO_VIRTUAL / 2,
    constantes.ANCHO_VIRTUAL / 2,
    constantes.ALTO_VIRTUAL / 2, "mover")

  local dx0 = constantes.ANCHO_VIRTUAL - 70
  local dy0 = constantes.ALTO_VIRTUAL - 70
  J.joyApuntar = Joystick.nuevo(dx0, dy0, 60 * escala, 38 * escala,
    constantes.ANCHO_VIRTUAL / 2, constantes.ALTO_VIRTUAL / 2,
    constantes.ANCHO_VIRTUAL / 2, constantes.ALTO_VIRTUAL / 2, "apuntar")

  local r = 26 * escala
  local ax = constantes.ANCHO_VIRTUAL - 90
  local ay = constantes.ALTO_VIRTUAL - 90

  J.botonesHabilidad = {
    BotonRedondo.nuevo(ax,          ay - 90, r, "1", {0.35, 0.55, 0.85}),
    BotonRedondo.nuevo(ax - 90,     ay,      r, "2", {0.55, 0.35, 0.75}),
    BotonRedondo.nuevo(ax - 70,     ay - 70, r, "3", {0.75, 0.45, 0.35}),
  }

  J.botonPausa = BotonRedondo.nuevo(constantes.ANCHO_VIRTUAL / 2, 20, 16, "II", {0.40, 0.40, 0.45})

  -- Botones extra (roll, frasco) — definidos en habilidades/nuevos_heroes.lua
  if J.crearBotonesExtra then J.crearBotonesExtra() end
  pcall(Pets.crear, J.robin.x, J.robin.y)
  -- Resumen de comida y mascota al empezar la partida
  if J.nivel == 1 then
    pcall(function()
      local partes = {}
      for _, id in ipairs(Cocina.activos()) do
        local p = Cocina.porId[id]
        if p then partes[#partes + 1] = p.nombre end
      end
      if Pets.m then partes[#partes + 1] = "Mascota: " .. Pets.m.pet.nombre end
      if #partes > 0 then
        Juice.banners("Buffs activos", table.concat(partes, "  |  "), 3.2, {1.0, 0.85, 0.45})
      end
    end)
  end

  if J.robin.frascos then
    J.robin.frascos = math.min(J.robin.frascosMax or 3, J.robin.frascos + (J.nivel > 1 and 1 or 0))
  end

  J.botonInteractuar = BotonRedondo.nuevo(constantes.ANCHO_VIRTUAL - 130,
                                          constantes.ALTO_VIRTUAL - 220,
                                          30 * escala, "!", {0.95, 0.75, 0.30})

  -- ============================================================
  -- Pools
  -- ============================================================
  J.poolFlechas         = J.poolFlechas         or Pool.nuevo(60,  function() return Proyectil.nuevo() end)
  J.poolFlechasEnemigas = J.poolFlechasEnemigas or Pool.nuevo(220, function() return Proyectil.nuevo() end)
  J.poolDrops           = J.poolDrops           or Pool.nuevo(80,  function() return Drop.nuevo() end)

  -- ============================================================
  -- NPC Joy en la sala inicial (solo en partida individual)
  -- ============================================================
  if J.salaActual.tipo == "inicio" and not Red.activo then
    local rx2, ry2 = J.salaWorldPos(J.salaActual)
    J.salaActual.joy = NPC.nuevaJoy(rx2 + RW / 2 - 40, ry2 + RH / 2)
  end

  -- ============================================================
  -- Botones de dialogo con Joy
  -- ============================================================
  local bw, bh = 60, 22
  local cyD = constantes.ALTO_VIRTUAL / 2 + 30

  J.botonCuraSi = Boton.nuevo(constantes.ANCHO_VIRTUAL / 2 - bw - 6, cyD, bw, bh, "Si", function()
    if J.robin.monedas >= J.salaActual.joy.precioCura then
      J.robin.monedas = J.robin.monedas - J.salaActual.joy.precioCura
      J.robin.hp = J.robin.hpMax
      if sonidos.cura then sonidos.cura:stop() sonidos.cura:play() end
    end
    J.dialogoJoy = false
  end)

  J.botonCuraNo = Boton.nuevo(constantes.ANCHO_VIRTUAL / 2 + 6, cyD, bw, bh, "No", function()
    J.dialogoJoy = false
  end)

  -- ============================================================
  -- Botones del menu de pausa
  -- ============================================================
  local bw2, bh2 = 140, 26
  local cx2 = constantes.ANCHO_VIRTUAL / 2 - bw2 / 2
  local y02 = 100

  J.botonReanudar     = Boton.nuevo(cx2, y02,          bw2, bh2, textos.pausa.reanudar, function()
    J.pausado = false
  end)
  J.botonAjustesPausa = Boton.nuevo(cx2, y02 + 34,     bw2, bh2, textos.pausa.ajustes,  function()
    Estados.cambiar("ajustes")
  end)
  
  
 J.botonMenuPausa    = Boton.nuevo(cx2, y02 + 34 * 2, bw2, bh2, textos.pausa.menu,     function()
  -- FIX: guardar antes de volver al menu (por si cierran el juego ahi)
  pcall(function() require("src.datos.guardado").guardar() end)
  pcall(function() require("src.red").detenerSala() end)
  Estados.cambiar("menu")
end)

  J.botonGuardarSalir = Boton.nuevo(cx2, y02 + 34 * 3, bw2, bh2, "Guardar y salir",
    function()
      local monedas = J.robin.monedas
      local gemasConvertidas = math.floor(monedas / 10)
      if gemasConvertidas > 0 then
        Guardado.agregarGemas(gemasConvertidas)
      end
      if J.robin.gemas > 0 then
        Guardado.agregarGemas(J.robin.gemas)
      end

      local stats = Guardado.get("estadisticas")
      stats.partidasJugadas = stats.partidasJugadas + 1
      stats.nivelesCompletados = stats.nivelesCompletados + (J.nivel - 1)

      Gremio.otorgarXP(monedas, J.robin.jefesDerrotadosRun or 0)

      J.misionesCompletadasRun = Misiones.reportarProgresoRun({
        enemigos = J.robin.enemigosMatadosRun or 0,
        elites = J.robin.elitesMatadosRun or 0,
        jefesIds = J.robin.jefesMatadosIdsRun or {},
        monedas = monedas,
      })

      Guardado.guardarFinal()

      J.pausado = false
      pcall(function() require("src.red").detenerSala() end)
      Estados.cambiar("menu")
    end)

  J.pausado = false
  J.dialogoJoy = false
  J.estadoFinNivel = nil
  J.timerFinNivel = 0

  -- MP: el host puebla la sala con enemigos reales; el cliente los ve
  -- solo a traves del snapshot (J.remotosEnemigos), nunca simula los
  -- suyos propios (evita doble simulacion y enemigos "fantasma" quietos)
  if Red.activo and Red.esHost and J.salaActual.tipo == "combate" then
    J.poblarSala(J.salaActual)
  end
end

-- ============================================================
-- ELITES POR NIVEL
-- ============================================================

function J.calcularElitesDelNivel(n)
  if n <= 3 then return 1
  elseif n <= 6 then return 3
  elseif n <= 9 then return 5
  elseif n <= 12 then return 7
  else return 10 end
end

-- ============================================================
-- CREAR ENEMIGO POR TIPO (clasicos + biomas nuevos)
-- ============================================================

local function crearEnemigoDeTipo(tipo, x, y)
  if tipo == "slime" or tipo == "slime_pequeno" then return Enemigo.nuevoSlime(x, y)
  elseif tipo == "guardia" then return Enemigo.nuevoEsqueleto(x, y)
  elseif tipo == "arquero" then return Enemigo.nuevoEsqueletoArquero(x, y)
  elseif tipo == "rata" then return Enemigo.nuevoRata(x, y)
  elseif tipo == "murcielago" then return Enemigo.nuevoMurcielago(x, y)
  elseif tipo == "mago" then return Enemigo.nuevoMagoOscuro(x, y)
  end
  -- Enemigos nuevos de los biomas
  return Enemigo.nuevoDeBioma(tipo, x, y)
end

J.crearEnemigoDeTipo = crearEnemigoDeTipo

-- ============================================================
-- SPAWN DE UNA OLEADA
-- ============================================================

-- MP: +60% de vida a enemigos y jefes por cada invitado
function J.escalaCoop()
  if not (Red.activo and Red.esHost) then return 1 end
  return 1 + 0.6 * #(J.remotos or {})
end

function J.spawnearOleada(s, cantidad)
  local rx, ry = J.salaWorldPos(s)
  local bioma = s.bioma or Biomas.paraNivel(J.nivel)
  local escalaVida = Biomas.escalaVida(J.nivel)
  s.elitesEnSala = s.elitesEnSala or 0
  local maxElitesEnSala = 3

  for i = 1, cantidad do
    local tipo = Biomas.elegirEnemigo(bioma, J.nivel)

    local x, y, intentos = 0, 0, 0
    repeat
      x = rx + love.math.random(3, s.W - 3) * 16
      y = ry + love.math.random(3, s.H - 3) * 16
      intentos = intentos + 1
      local lejos = true
      if J.robin then
        local ddx, ddy = x - J.robin.x, y - J.robin.y
        lejos = (ddx * ddx + ddy * ddy) > 110 * 110
      end
    until (not Colisiones.circuloConMapa(x, y, 14, s.mapa)
           and not estaCercaDePuerta(x, y, s) and lejos)
       or intentos > 60

    local enemigo = crearEnemigoDeTipo(tipo, x, y)
    if enemigo then
      -- Escalado de dificultad por nivel
      enemigo.hpMax = math.floor(enemigo.hpMax * escalaVida * J.escalaCoop())
      enemigo.hp = enemigo.hpMax

      local puedeSerElite = J.elitesRestantes > 0
                        and s.elitesEnSala < maxElitesEnSala
      if puedeSerElite and math.random() < 0.75 then
        enemigo:hacerElite()
        J.elitesRestantes = J.elitesRestantes - 1
        s.elitesEnSala = s.elitesEnSala + 1
      end

      -- Pequeno destello de aparicion
      Juice.anillo(x, y, 18, {0.9, 0.9, 1.0}, 0.4)
      table.insert(s.enemigos, enemigo)
    end
  end

  -- Si todavia quedan elites, convertir uno aleatorio
  while J.elitesRestantes > 0 and s.elitesEnSala < maxElitesEnSala and #s.enemigos > 0 do
    local idx = love.math.random(1, #s.enemigos)
    local e = s.enemigos[idx]
    if e.vivo and not e.esElite then
      e:hacerElite()
      J.elitesRestantes = J.elitesRestantes - 1
      s.elitesEnSala = s.elitesEnSala + 1
    else
      break
    end
  end
end

-- ============================================================
-- CONTEXTO QUE RECIBEN LOS JEFES NUEVOS
-- ============================================================

function J.ctxJefe()
  if not J._ctxJefe then
    J._ctxJefe = {
      disparar = function(x, y, dx, dy, vel, dano, tipo)
        local p = J.poolFlechasEnemigas:obtener()
        if p then p:lanzar(x, y, dx, dy, vel, dano, true, tipo) end
      end,
      minion = function(tipo, x, y)
        local arx, ary = J.salaWorldPos(J.salaActual)
        x = math.max(arx + 40, math.min(arx + RW - 40, x))
        y = math.max(ary + 40, math.min(ary + RH - 40, y))
        local e = crearEnemigoDeTipo(tipo, x, y)
        if e then
          e.hpMax = math.floor(e.hpMax * J.escalaCoop())
          e.hp = e.hpMax
          Juice.explosion(x, y, {0.8, 0.8, 1.0}, 0.8)
          table.insert(J.salaActual.enemigos, e)
        end
      end,
      banner = function(titulo, sub)
        Juice.banners(titulo, sub, 3.2, {1, 0.45, 0.35})
      end,
    }
  end
  return J._ctxJefe
end

-- ============================================================
-- POBLAR SALA
-- ============================================================

-- Premio de las salas especiales (se cobra solo la primera vez que se entra)
local function premioSalaEspecial(s)
  local rx, ry = J.salaWorldPos(s)
  local cx, cy = rx + RW / 2, ry + RH / 2
  if s.tipo == "tesoro" then
    J.soltarDrop(cx - 20, cy, "gema", 2 + math.min(4, math.floor(J.nivel / 3)))
    J.soltarDrop(cx + 20, cy, "moneda", 12 + J.nivel * 2)
    if J.robin.frascos then
      J.robin.frascos = math.min(J.robin.frascosMax or 3, J.robin.frascos + 1)
    end
    J.agregarNotificacion("Sala del tesoro!", J.robin.x, J.robin.y - 40, {1.0, 0.85, 0.30})
    Juice.explosion(cx, cy, {1.0, 0.85, 0.30}, 1.2)
  elseif s.tipo == "cura" then
    local r = J.robin
    local cura = math.ceil((r.hpMax or 6) * 0.5)
    r.hp = math.min(r.hpMax or 6, (r.hp or 0) + cura)
    J.agregarNotificacion("Fuente de vida: +" .. cura, r.x, r.y - 40, {0.5, 1.0, 0.55})
    Juice.anillo(cx, cy, 60, {0.5, 1.0, 0.6}, 1.0)
  end
end

function J.poblarSala(s)
  s.vista = true
  if s.visitada or s.tipo == "inicio" then
    s.visitada = true
    return
  end
  if s.tipo == "tesoro" or s.tipo == "cura" then
    s.visitada = true
    s.limpiada = true
    if not (Red.activo and not Red.esHost) then premioSalaEspecial(s) end
    return
  end
  s.visitada = true
  s.limpiada = false

  local rx, ry = J.salaWorldPos(s)

  -- Sala de jefe
  if s.tipo == "jefe" then
    s.jefe = Jefes.crear(J.nivel, rx + RW/2, ry + RH/2 - 30)
    if s.jefe and s.jefe.hpMax then
      s.jefe.hpMax = math.floor(s.jefe.hpMax * J.escalaCoop())
      s.jefe.hp = s.jefe.hpMax
    end
    J.actualizarPuertas(s)
    return
  end

  -- Sala de combate: primera oleada + oleadas extra segun nivel
  local cantidad = 3 + math.min(3, math.floor(J.nivel / 4))
  s.oleadasRestantes = 0
  if J.nivel >= 10 then
    s.oleadasRestantes = 2
  elseif J.nivel >= 4 then
    s.oleadasRestantes = 1
  end
  s.cantidadOleada = math.max(2, cantidad - 1)

  -- Sala de reto: mas enemigos y mas oleadas, con premio extra al limpiarla
  if s.tipo == "reto" then
    cantidad = cantidad + 2
    s.oleadasRestantes = s.oleadasRestantes + 2
    s.cantidadOleada = s.cantidadOleada + 1
    s.esReto = true
  end

  J.spawnearOleada(s, cantidad)
  J.actualizarPuertas(s)
end

-- ============================================================
-- ENEMIGOS PARA AUTOAPUNTADO
-- ============================================================

function J.obtenerTodosEnemigos()
  local todos = {}
  for _, e in ipairs(J.salaActual.enemigos) do table.insert(todos, e) end
  if J.salaActual.jefe and J.salaActual.jefe.vivo then
    table.insert(todos, J.salaActual.jefe)
  end
  return todos
end

-- ============================================================
-- PUERTAS
-- ============================================================

function J.actualizarPuertas(s)
  local W, H = s.W, s.H
  local cx = math.floor(W/2)
  local cy = math.floor(H/2)
  local abierta = s.limpiada

  if s.puertas.arriba then
    s.mapa[1][cx]   = abierta and "D" or "#"
    s.mapa[1][cx+1] = abierta and "D" or "#"
  end
  if s.puertas.abajo then
    s.mapa[H][cx]   = abierta and "D" or "#"
    s.mapa[H][cx+1] = abierta and "D" or "#"
  end
  if s.puertas.izq then
    s.mapa[cy][1]   = abierta and "D" or "#"
    s.mapa[cy+1][1] = abierta and "D" or "#"
  end
  if s.puertas.der then
    s.mapa[cy][W]   = abierta and "D" or "#"
    s.mapa[cy+1][W] = abierta and "D" or "#"
  end
end

-- ============================================================
-- TRANSICION ENTRE SALAS
-- ============================================================

function J.comprobarTransicion()
  -- En MP solo el host decide los cambios de sala; el cliente los recibe
  -- indirectamente a traves de la posicion de J.robin que le manda el host
  if Red.activo and not Red.esHost then return end

  local rx, ry = J.salaWorldPos(J.salaActual)
  local dentro = J.robin.x > rx and J.robin.x < rx + RW
             and J.robin.y > ry and J.robin.y < ry + RH

  if dentro then return end

  -- Direccion por la que se ha salido de la sala
  local dir = nil
  if J.robin.y < ry then dir = "arriba"
  elseif J.robin.y > ry + RH then dir = "abajo"
  elseif J.robin.x < rx then dir = "izq"
  elseif J.robin.x > rx + RW then dir = "der" end

  local nuevaSala, nuevoIdx = nil, nil
  local vec = J.salaActual.vecinos
  if dir and vec and vec[dir] then
    -- las puertas cerradas son pared: si se llega aqui la sala esta abierta
    if J.salaActual.limpiada or J.salaActual.puertas[dir] then
      nuevoIdx = vec[dir]
      nuevaSala = J.salas[nuevoIdx]
    end
  end

  if nuevaSala then
    J.salaIndice = nuevoIdx
    J.salaActual = nuevaSala

    local arx, ary = J.salaWorldPos(J.salaActual)
    Juice.iniciarAmbiente(J.salaActual.bioma, arx, ary, RW, RH)
    Sangre.entrarSala(J.salaActual, arx, ary, RW, RH)

    -- Entrar por el lado opuesto al que se salio
    local nrx, nry = J.salaWorldPos(J.salaActual)
    local cxm, cym = nrx + RW / 2, nry + RH / 2
    if dir == "arriba" then
      J.robin.x, J.robin.y = cxm, nry + RH - 40
    elseif dir == "abajo" then
      J.robin.x, J.robin.y = cxm, nry + 40
    elseif dir == "izq" then
      J.robin.x, J.robin.y = nrx + RW - 40, cym
    elseif dir == "der" then
      J.robin.x, J.robin.y = nrx + 40, cym
    end

    -- Seguridad: si caes sobre un obstaculo, busca el hueco libre mas cercano
    do
      local mp, rad = J.salaActual.mapa, J.robin.radio or 6
      if Colisiones.circuloConMapa(J.robin.x, J.robin.y, rad, mp) then
        local bx, by = J.robin.x, J.robin.y
        local hallado = false
        for r2 = 8, 200, 8 do
          for k = 0, 11 do
            local a = k * math.pi / 6
            local px, py = bx + math.cos(a) * r2, by + math.sin(a) * r2
            if px > nrx + 20 and px < nrx + RW - 20 and py > nry + 20 and py < nry + RH - 20
               and not Colisiones.circuloConMapa(px, py, rad, mp) then
              J.robin.x, J.robin.y = px, py
              hallado = true
              break
            end
          end
          if hallado then break end
        end
      end
    end

    -- ============================================================
    -- MP: recolocar también al ghost (el jugador remoto) cuando
    -- cambiamos de sala, para que no quede "atascado" en la sala anterior
    -- ============================================================
    if Red.activo and Red.esHost and J.remotos then
      local lado = (dir == "izq" or dir == "der")
      local offs = { 24, -24, 46 }
      for i, g in ipairs(J.remotos) do
        g.x = J.robin.x + (lado and 0 or (offs[i] or 0))
        g.y = J.robin.y + (lado and (offs[i] or 0) or 0)
        g.ultimaDirX = 0
        g.ultimaDirY = 1
      end
    end

    J.drops = {}
    for p in J.poolFlechas:iterarActivos() do J.poolFlechas:devolver(p) end
    for p in J.poolFlechasEnemigas:iterarActivos() do J.poolFlechasEnemigas:devolver(p) end

    -- Poblar al final: ya estamos dentro (los enemigos aparecen lejos de ti
    -- y los premios no se borran con el reset de drops)
    J.poblarSala(J.salaActual)
    Bend.alEntrarSala(J.salaActual)
  else
    J.robin.x = math.max(rx + 20, math.min(rx + RW - 20, J.robin.x))
    J.robin.y = math.max(ry + 20, math.min(ry + RH - 20, J.robin.y))
  end
end

-- ============================================================
-- DROPS
-- ============================================================

function J.soltarDrop(x, y, tipo, cantidad)
  if Red.activo and not Red.esHost then return end   -- el botin lo lleva el anfitrion
  -- Botin (comida, mascotas, ...): bonus de monedas
  local okM, Mod = pcall(require, "src.sistemas.modificadores")
  if okM and Mod.botin and Mod.botin > 0 and tipo == "moneda" then
    local extra = cantidad * Mod.botin
    cantidad = math.floor(cantidad + extra)
    if math.random() < (cantidad ~= math.floor(cantidad) and 0 or (extra % 1)) then cantidad = cantidad + 1 end
  end
  for i = 1, cantidad do
    local d = J.poolDrops:obtener()
    if d then
      d:lanzar(x, y, tipo, 1)
      table.insert(J.drops, d)
    end
  end
end

return J