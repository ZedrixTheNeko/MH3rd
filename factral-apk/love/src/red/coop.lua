-- ============================================================
-- COOPERATIVO COMPLETO (2 jugadores)
--   * Cada movil controla SU personaje entero (habilidades, bendiciones, vida).
--   * El ANFITRION simula enemigos, jefe, salas y botin. Sus enemigos atacan a los dos.
--   * El INVITADO ve "marionetas" de los enemigos (misma clase, mismo dibujo): su codigo
--     de combate normal las golpea, y el dano hecho se envia al anfitrion.
--   Mensajes:  "W <tabla>" anfitrion -> invitado   |   "G <tabla>" invitado -> anfitrion
--   Los contadores de dano son ACUMULADOS, asi que perder un paquete no pierde dano.
-- ============================================================
local C = {}

-- ------------------------------------------------------------
-- Serializador seguro (sin load/loadstring: nunca se ejecuta lo que llega por la red)
-- ------------------------------------------------------------
local function ser(v, out, prof)
  local t = type(v)
  if t == "number" then
    if v ~= v or v == math.huge or v == -math.huge then v = 0 end
    if v == math.floor(v) then out[#out + 1] = string.format("%.0f", v)
    else out[#out + 1] = (string.format("%.2f", v):gsub("0+$", ""):gsub("%.$", "")) end
  elseif t == "boolean" then out[#out + 1] = v and "T" or "F"
  elseif t == "string" then
    out[#out + 1] = "'" .. v:gsub("\\", "\\\\"):gsub("'", "\\'") .. "'"
  elseif t == "table" then
    out[#out + 1] = "{"
    local n, primero = 0, true
    while v[n + 1] ~= nil do n = n + 1 end      -- solo la parte contigua va como lista
    for i = 1, n do
      if not primero then out[#out + 1] = "," end
      primero = false
      ser(v[i], out, prof + 1)
    end
    for k, x in pairs(v) do
      local tx = type(x)
      local valido = tx == "number" or tx == "boolean" or tx == "string"
        or (tx == "table" and prof < 6 and not getmetatable(x))
      if valido then
        local clave
        if type(k) == "string" and k:match("^[%a_][%w_]*$") then clave = k
        elseif type(k) == "number" and (k < 1 or k > n or k ~= math.floor(k)) then clave = "#" .. k end
        if clave then
          if not primero then out[#out + 1] = "," end
          primero = false
          out[#out + 1] = clave .. "="
          ser(x, out, prof + 1)
        end
      end
    end
    out[#out + 1] = "}"
  else
    out[#out + 1] = "F"
  end
end

function C.serializar(v)
  local out = {}
  ser(v, out, 0)
  return table.concat(out)
end

function C.deserializar(s)
  local i = 1
  local function valor(prof)
    if prof > 8 then error("demasiado profundo") end
    local c = s:sub(i, i)
    if c == "{" then
      i = i + 1
      local t = {}
      while true do
        c = s:sub(i, i)
        if c == "}" then i = i + 1; return t end
        if c == "," then i = i + 1
        else
          local k, fin = s:match("^([%a_][%w_]*)=()", i)
          if k then i = fin; t[k] = valor(prof + 1)
          else
            local nk, fin2 = s:match("^#(%-?[%d%.]+)=()", i)
            if nk then i = fin2; t[tonumber(nk)] = valor(prof + 1)
            elseif c == "" then error("incompleto")
            else t[#t + 1] = valor(prof + 1) end
          end
        end
      end
    elseif c == "'" then
      local partes = {}
      i = i + 1
      while true do
        local a = s:sub(i, i)
        if a == "" then error("cadena sin cerrar") end
        if a == "\\" then partes[#partes + 1] = s:sub(i + 1, i + 1); i = i + 2
        elseif a == "'" then i = i + 1; break
        else partes[#partes + 1] = a; i = i + 1 end
      end
      return table.concat(partes)
    elseif c == "T" then i = i + 1; return true
    elseif c == "F" then i = i + 1; return false
    else
      local num, fin = s:match("^(%-?[%d%.]+)()", i)
      if not num then error("valor no valido") end
      i = fin
      return tonumber(num)
    end
  end
  local ok, r = pcall(valor, 0)
  if ok then return r end
  return nil
end

-- Las fotos grandes viajan comprimidas ("z" + zlib): menos datos en online
local function empaquetar(tag, t)
  local s = C.serializar(t)
  if #s > 400 and love.data and love.data.compress then
    s = "z" .. love.data.compress("string", "zlib", s, 1)
  end
  return tag .. " " .. s
end
local function desempaquetar(str)
  local s = str:sub(3)
  if s:sub(1, 1) == "z" then
    local ok, r = pcall(love.data.decompress, "string", "zlib", s:sub(2))
    if not ok or #r > 200000 then return nil end
    s = r
  end
  return C.deserializar(s)
end

-- ------------------------------------------------------------
-- Estado
-- ------------------------------------------------------------
function C.reiniciar()
  C.sigId = 0
  C.seq, C.ultSeqW, C.ultSeqG = 0, 0, 0
  C.hitN, C.hitD, C.slowN, C.curas = 0, 0, 0, 0       -- anfitrion -> invitado (acumulados)
  C.vHitN, C.vHitD, C.vSlowN, C.vCuras = 0, 0, 0, 0   -- lo ya aplicado por el invitado
  C.aplicado = {}                                     -- anfitrion: dano ya aplicado por id
  C.total = {}                                        -- invitado: dano hecho por id
  C.marionetas = {}
  C.jefeKey = nil
  C.ajenos, C.cortesAjenos = {}, {}
  C.prPorId, C.relevo = {}, {}
  C.salasPremiadas = {}
end
C.reiniciar()

local PROY = require("src.entidades.proyectil")

local function proyectilVisual(d, hostil)
  local p = PROY.nuevo()
  local vx, vy = d[3] or 0, d[4] or 0
  local v = math.sqrt(vx * vx + vy * vy)
  local dx, dy = 1, 0
  if v > 0.01 then dx, dy = vx / v, vy / v end
  p:lanzar(d[1] or 0, d[2] or 0, dx, dy, v, d[6] or 1, hostil, d[5] or "flecha")
  return p
end

local function misProyectiles(J)
  local t = {}
  for p in J.poolFlechas:iterarActivos() do
    t[#t + 1] = { math.floor(p.x), math.floor(p.y), math.floor(p.vx or 0), math.floor(p.vy or 0), p.tipo }
    if #t >= 30 then break end
  end
  return t
end

local function cortesNuevos(J)
  local t = {}
  for _, c in ipairs(J.cortes) do
    if not c._env then
      c._env = true
      if #t < 8 then
        local copia = {}
        for k, v in pairs(c) do if k ~= "_env" and k ~= "fxHecho" then copia[k] = v end end
        t[#t + 1] = copia
      end
    end
  end
  return t
end

local function sumarCortes(lista)
  for _, c in ipairs(lista or {}) do
    if type(c) == "table" and type(c.vida) == "number" then C.cortesAjenos[#C.cortesAjenos + 1] = c end
  end
end
local function rehacerProyectiles()
  C.ajenos = {}
  for _, lista in pairs(C.prPorId) do
    for _, d in ipairs(lista) do C.ajenos[#C.ajenos + 1] = proyectilVisual(d, false) end
  end
end

-- Cada frame (ambos lados): mueve proyectiles y cortes del companero
function C.actualizarVisuales(J, dt)
  for _, p in ipairs(C.ajenos) do p.x, p.y = p.x + p.vx * dt, p.y + p.vy * dt end
  local i = 1
  while i <= #C.cortesAjenos do
    local c = C.cortesAjenos[i]
    if not c.fxHecho then
      c.fxHecho = true
      pcall(function() require("src.sistemas.fx_habilidades").desdeCorte(c) end)
    end
    c.vida = c.vida - dt
    if c.vida <= 0 then table.remove(C.cortesAjenos, i) else i = i + 1 end
  end
end

function C.dibujarAjenos(J)
  for _, p in ipairs(C.ajenos) do pcall(p.dibujar, p) end
  for _, c in ipairs(C.cortesAjenos) do pcall(J.dibujarCorte, c) end
end

-- ------------------------------------------------------------
-- ANFITRION: el "fantasma" del invitado es un objetivo valido para los enemigos
-- ------------------------------------------------------------
local Fantasma = {}
function Fantasma.estaKO(g) return g.ko == true or (g.hp or 0) <= 0 end
function Fantasma.recibirDanio(g, d)
  if Fantasma.estaKO(g) or (g.inmune or 0) > 0 then return false end
  g.inmune = 0.6
  g.hitN, g.hitD = g.hitN + 1, g.hitD + (d or 1)
  return true
end
function Fantasma.aplicarSlow(g) g.slowN = g.slowN + 1 end
function Fantasma.aplicarStun() end
function Fantasma.aplicarKnockback() end

function C.prepararFantasma(g)
  if not g or g.recibirDanio then return end
  for k, f in pairs(Fantasma) do g[k] = f end
  g.radio = g.radio or 6
  g.velActualX, g.velActualY = 0, 0
  g.inmune = 1.0
  g.hitN, g.hitD, g.slowN, g.curas, g.ultSeqG = 0, 0, 0, 0, 0
end

-- A quien persigue cada enemigo/jefe: el jugador en pie mas cercano
function C.objetivo(J, e)
  local mejor, dMejor = J.robin, math.huge
  local function mirar(q)
    local d = (q.x - e.x) ^ 2 + (q.y - e.y) ^ 2
    if e._victima == q then d = d * 0.75 end   -- no cambiar de victima por pocos pixeles
    if d < dMejor then mejor, dMejor = q, d end
  end
  if not (J.robin.estaKO and J.robin:estaKO()) then mirar(J.robin) end
  for _, g in ipairs(J.remotos or {}) do
    if g.recibirDanio and not g:estaKO() then mirar(g) end
  end
  e._victima = mejor
  return mejor
end

-- Proyectiles, contacto y charcos contra el invitado
local function golpearUno(J, g, dt)
  if not (g and g.recibirDanio) then return end
  g.inmune = math.max(0, (g.inmune or 0) - dt)
  if g:estaKO() then return end
  for p in J.poolFlechasEnemigas:iterarActivos() do
    local r = g.radio + p.radio
    if (g.x - p.x) ^ 2 + (g.y - p.y) ^ 2 < r * r then
      g:recibirDanio(p.dano)
      if p.efecto == "slow" then g:aplicarSlow() end
      J.poolFlechasEnemigas:devolver(p)
    end
  end
  for _, e in ipairs(J.salaActual.enemigos) do
    local dc = e.contactoDano
    if dc == nil then dc = e.datos.danoContacto end
    local r = e.radio + g.radio
    if e.vivo and dc and dc > 0 and (e.x - g.x) ^ 2 + (e.y - g.y) ^ 2 < r * r then
      g:recibirDanio(dc * (e.danoMultiplicador or 1))
    end
  end
  local jf = J.salaActual.jefe
  if jf then
    if jf.vivo and jf:colisiona(g.x, g.y, g.radio) then g:recibirDanio(jf.danoContacto or 1) end
    for _, c in ipairs(jf.charcos or {}) do
      if (g.x - c.x) ^ 2 + (g.y - c.y) ^ 2 < (c.radio * 0.7) ^ 2 then
        if (c.dano or 1) > 0 then g:recibirDanio(c.dano or 1) end
        if c.slow then g:aplicarSlow() end
      end
    end
  end
end

function C.golpearFantasma(J, dt)
  for _, g in ipairs(J.remotos or {}) do golpearUno(J, g, dt) end
end

-- ------------------------------------------------------------
-- ANFITRION -> INVITADO
-- ------------------------------------------------------------
local CAMPOS_ENEMIGO = {
  "tipo", "x", "y", "hp", "hpMax", "radio", "estado", "timer", "ultimaDirX", "ultimaDirY",
  "dirX", "dirY", "esElite", "alpha", "flashDanio", "quemaduraTimer", "sangradoTimer", "stunTimer",
  "slowTimer", "golpeActual", "habEstado",
}
local OMITIR_JEFE = { defBarrera = true, datos = true }

function C.mensajeHost(J)
  local r = J.robin
  if not (r and J.salaActual) then return nil end
  C.seq = C.seq + 1
  local s = J.salaActual
  local m = {
    n = C.seq, nivel = J.nivel, sala = J.salaIndice,
    limpia = s.limpiada and true or false, oleadas = s.oleadasRestantes or 0,
    yo = {
      x = math.floor(r.x), y = math.floor(r.y),
      dx = r.ultimaDirX or 0, dy = r.ultimaDirY or 1, mov = r.caminando and true or false,
      hp = r.hp or 0, hpMax = r.hpMax or 1, ko = (r.estaKO and r:estaKO()) and true or false,
      arma = r.tipoArma, pers = r.personaje and r.personaje.id,
    },
    botin = { r.monedas or 0, r.gemas or 0, r.jefesDerrotadosRun or 0, r.enemigosMatadosRun or 0 },
    golpes = {}, otros = {}, prg = {}, cog = {},
    en = {}, ep = {}, dr = {},
    pr = misProyectiles(J), co = cortesNuevos(J),
  }
  local Red = require("src.red")
  for _, g in ipairs(J.remotos or {}) do
    local q = Red.peerPorId(g.id)
    m.otros[#m.otros + 1] = {
      id = g.id, nombre = q and q.nombre or g.nombre, x = math.floor(g.x), y = math.floor(g.y),
      dx = g.ultimaDirX or 0, dy = g.ultimaDirY or 1, mov = g.caminando and true or false,
      hp = g.hp or 0, hpMax = g.hpMax or 1, ko = g.ko and true or false, arma = g.tipoArma, pers = g.personaje,
    }
    m.golpes[#m.golpes + 1] = { g.id, g.hitN or 0, g.hitD or 0, g.slowN or 0, g.curas or 0 }
    if C.prPorId[g.id] then m.prg[#m.prg + 1] = { g.id, C.prPorId[g.id] } end
    if C.relevo[g.id] then m.cog[#m.cog + 1] = { g.id, C.relevo[g.id] } end
  end
  C.relevo = {}
  for _, e in ipairs(s.enemigos) do
    if e.vivo and #m.en < 28 then
      if not e.netId then C.sigId = C.sigId + 1; e.netId = C.sigId end
      local d = { id = e.netId }
      for _, k in ipairs(CAMPOS_ENEMIGO) do d[k] = e[k] end
      m.en[#m.en + 1] = d
    end
  end
  for p in J.poolFlechasEnemigas:iterarActivos() do
    if #m.ep >= 40 then break end
    m.ep[#m.ep + 1] = { math.floor(p.x), math.floor(p.y), math.floor(p.vx or 0), math.floor(p.vy or 0), p.tipo }
  end
  for _, d in ipairs(J.drops) do
    if #m.dr >= 20 then break end
    m.dr[#m.dr + 1] = { math.floor(d.x), math.floor(d.y), d.tipo }
  end
  local jf = s.jefe
  if jf then
    local t = {}
    for k, v in pairs(jf) do
      if not OMITIR_JEFE[k] and type(k) == "string" and k:sub(1, 1) ~= "_" then t[k] = v end
    end
    m.jefe = t
  end
  if s.portalSalida then m.portal = { s.portalSalida.x, s.portalSalida.y } end
  return empaquetar("W", m)
end

-- ------------------------------------------------------------
-- INVITADO: aplicar el mundo
-- ------------------------------------------------------------
local TIPO_CORTO = {
  esqueleto_guardia = "guardia", esqueleto_arquero = "arquero",
  rata_gigante = "rata", mago_oscuro = "mago",
}

local function volcarDano(J)
  -- dano que mi codigo de combate ha hecho a las marionetas desde la ultima vez
  for id, e in pairs(C.marionetas) do
    local d = (e._hpBase or e.hp) - e.hp
    if d > 0 then
      local t = C.total[id] or { 0 }
      t[1] = t[1] + d
      C.total[id] = t
      e._hpBase = e.hp
    end
  end
  local jf = J.salaActual and J.salaActual.jefe
  if jf and jf._marioneta and C.jefeKey then
    local d = (jf._hpBase or jf.hp) - jf.hp
    if jf.barrera and jf._barreraBase then d = d + math.max(0, jf._barreraBase - jf.barrera.hp) end
    if d > 0 then
      C.jefeDano = (C.jefeDano or 0) + d
      jf._hpBase = jf.hp
      if jf.barrera then jf._barreraBase = jf.barrera.hp end
    end
  end
end

local function aplicarGolpes(J, g)
  local r = J.robin
  local n, d, slow, curas = g[1] or 0, g[2] or 0, g[3] or 0, g[4] or 0
  if n > C.vHitN then
    local medio = (d - C.vHitD) / (n - C.vHitN)
    C.vHitN, C.vHitD = n, d
    local eligiendo = J.bendicionUI or J.pausado   -- en menus no se recibe dano
    if not eligiendo and not (r.estaKO and r:estaKO()) and r:recibirDanio(medio) then
      local ok, sonidos = pcall(require, "src.datos.sonidos")
      if ok and sonidos.danio_jugador then sonidos.danio_jugador:stop(); sonidos.danio_jugador:play() end
    end
  end
  if slow > C.vSlowN then C.vSlowN = slow; if r.aplicarSlow then r:aplicarSlow(3.0) end end
  if curas > C.vCuras then
    r.hp = math.min(r.hpMax, r.hp + (curas - C.vCuras))
    C.vCuras = curas
  end
end

local function premiarSala(J, sala)
  local clave = J.nivel .. ":" .. J.salaIndice
  if C.salasPremiadas[clave] then return end
  C.salasPremiadas[clave] = true
  local r = J.robin
  pcall(function() require("src.sistemas.bendiciones").alLimpiarSala(sala) end)
  if r.estaKO and r:estaKO() then r:revivir() end
  if sala.jefe then
    local recompensa = sala.jefe.recompensa or 30
    local Guardado = require("src.datos.guardado")
    Guardado.agregarGemas(recompensa)
    local stats = Guardado.get("estadisticas")
    stats.jefesDerrotados = stats.jefesDerrotados + 1
    Guardado.guardar()
    r.frascos = math.min(r.frascosMax or 3, (r.frascos or 0) + 1)
    J.agregarNotificacion("+" .. recompensa .. " gemas", r.x, r.y - 30, { 0.3, 0.9, 0.95 })
  end
end

function C.recibirMundo(J, str)
  local Red = require("src.red")
  -- solo si ya estoy dentro de la misma mazmorra
  if not (J.robin and J.salas and J.salaActual and J.semillaRun == Red.semilla) then return end
  local m = desempaquetar(str)
  if not (m and m.n) then return end
  if m.n <= C.ultSeqW then return end
  C.ultSeqW = m.n

  volcarDano(J)

  if m.nivel ~= J.nivel then
    local subio = m.nivel > J.nivel
    J.iniciarNivel(m.nivel)
    C.marionetas, C.total, C.jefeDano = {}, {}, 0
    local Bend = require("src.sistemas.bendiciones")
    if subio and Bend.hayDisponibles() then Bend.abrirUI(J, function() end) end
  end

  local r = J.robin
  local cambioSala = false
  if m.sala ~= J.salaIndice and J.salas[m.sala] then
    J.salaIndice, J.salaActual = m.sala, J.salas[m.sala]
    cambioSala = true
    C.marionetas, C.ajenos, C.cortesAjenos = {}, {}, {}
    for p in J.poolFlechas:iterarActivos() do J.poolFlechas:devolver(p) end
    J.drops = {}
    local rx, ry = J.salaWorldPos(J.salaActual)
    pcall(function()
      require("src.sistemas.juice").iniciarAmbiente(J.salaActual.bioma, rx, ry, J.RW, J.RH)
      require("src.sistemas.sangre").entrarSala(J.salaActual, rx, ry, J.RW, J.RH)
    end)
    r.x, r.y = m.yo.x, m.yo.y
    pcall(function() require("src.sistemas.bendiciones").alEntrarSala(J.salaActual) end)
  end
  local s = J.salaActual
  s.visitada, s.vista = true, true

  -- marionetas de enemigos
  local lista, vivos = {}, {}
  for _, d in ipairs(m.en or {}) do
    local e = C.marionetas[d.id]
    if not e then
      e = J.crearEnemigoDeTipo(TIPO_CORTO[d.tipo] or d.tipo, d.x, d.y)
      if e then
        if d.esElite then e:hacerElite() end
        e.netId = d.id
        C.marionetas[d.id] = e
      end
    end
    if e then
      local ox, oy = e.x, e.y
      for k, v in pairs(d) do if k ~= "id" then e[k] = v end end
      if not cambioSala and (ox - d.x) ^ 2 + (oy - d.y) ^ 2 < 60 * 60 then e.x, e.y = ox, oy end
      e._tx, e._ty = d.x, d.y
      e.vivo = true
      e._hpBase = e.hp
      lista[#lista + 1] = e
      vivos[d.id] = true
    end
  end
  for id, e in pairs(C.marionetas) do
    if not vivos[id] then
      if e.vivo then pcall(function() require("src.sistemas.sangre").muerte(e, 1) end) end
      e.vivo = false
      C.marionetas[id] = nil
    end
  end
  s.enemigos = lista

  -- jefe
  if m.jefe then
    local key = J.nivel .. ":" .. J.salaIndice
    if C.jefeKey ~= key or not (s.jefe and s.jefe._marioneta) then
      C.jefeKey, C.jefeDano = key, 0
      s.jefe = require("src.entidades.jefes.init").crear(J.nivel, m.jefe.x, m.jefe.y)
      s.jefe._marioneta = true
    end
    for k, v in pairs(m.jefe) do s.jefe[k] = v end
    s.jefe._hpBase = s.jefe.hp
    s.jefe._barreraBase = s.jefe.barrera and s.jefe.barrera.hp
  else
    s.jefe = nil
  end

  local antes = s.limpiada
  s.limpiada, s.oleadasRestantes = m.limpia, m.oleadas
  if J.actualizarPuertas then J.actualizarPuertas(s) end
  if m.limpia and antes == false and not cambioSala then premiarSala(J, s) end

  s.portalSalida = m.portal and { x = m.portal[1], y = m.portal[2], timer = love.timer.getTime() } or nil

  -- companeros: el anfitrion y los otros invitados
  local previos = {}
  for _, g in ipairs(J.remotos or {}) do previos[g.id] = g end
  local function companero(h, id, nombre)
    local ant = previos[id]
    local c = {
      id = id, nombre = nombre,
      x = ant and ant.x or h.x, y = ant and ant.y or h.y, tx = h.x, ty = h.y,
      dir = math.atan2(h.dy or 1, h.dx or 0), caminando = h.mov,
      hp = h.hp, hpMax = h.hpMax, ko = h.ko, tipoArma = h.arma, personaje = h.pers or "robin",
      vivo = true,
    }
    if cambioSala then c.x, c.y = h.x, h.y end
    return c
  end
  local lista2 = { companero(m.yo, 1, Red.nombrePeer or "Anfitrion") }
  for _, o in ipairs(m.otros or {}) do
    if o.id ~= Red.miId then lista2[#lista2 + 1] = companero(o, o.id, o.nombre) end
  end
  J.remotos = lista2

  -- proyectiles enemigos (dibujo real del juego) y del companero
  for p in J.poolFlechasEnemigas:iterarActivos() do J.poolFlechasEnemigas:devolver(p) end
  for _, d in ipairs(m.ep or {}) do
    local p = J.poolFlechasEnemigas:obtener()
    if p then
      local vx, vy = d[3] or 0, d[4] or 0
      local v = math.sqrt(vx * vx + vy * vy)
      p:lanzar(d[1], d[2], v > 0 and vx / v or 1, v > 0 and vy / v or 0, v, 1, true, d[5])
    end
  end
  C.prPorId = { [1] = m.pr or {} }
  sumarCortes(m.co)
  for _, v in ipairs(m.prg or {}) do if v[1] ~= Red.miId then C.prPorId[v[1]] = v[2] end end
  for _, v in ipairs(m.cog or {}) do if v[1] ~= Red.miId then sumarCortes(v[2]) end end
  rehacerProyectiles()

  J.remotosDrops = {}
  for i, d in ipairs(m.dr or {}) do J.remotosDrops[i] = { x = d[1], y = d[2], tipo = d[3] } end

  local b = m.botin
  if b then r.monedas, r.gemas, r.jefesDerrotadosRun, r.enemigosMatadosRun = b[1], b[2], b[3], b[4] end
  for _, g in ipairs(m.golpes or {}) do
    if g[1] == Red.miId then aplicarGolpes(J, { g[2], g[3], g[4], g[5] }) end
  end
end

-- Invitado, cada frame: suavizar marionetas y no dejarle salir de la sala
function C.actualizarInvitado(J, dt)
  local k = math.min(1, dt * 14)
  local function baja(e, campo) if e[campo] and e[campo] > 0 then e[campo] = e[campo] - dt end end
  for _, e in pairs(C.marionetas) do
    if e._tx then e.x, e.y = e.x + (e._tx - e.x) * k, e.y + (e._ty - e.y) * k end
    e.animTimer = (e.animTimer or 0) + dt
    baja(e, "flashDanio"); baja(e, "orbeCooldown"); baja(e, "marcadoTimer")
  end
  for _, h in ipairs(J.remotos or {}) do
    if h.tx then h.x, h.y = h.x + (h.tx - h.x) * k, h.y + (h.ty - h.y) * k end
  end
  local rx, ry = J.salaWorldPos(J.salaActual)
  -- el invitado empuja contra una puerta: pedir al anfitrion cambiar de sala
  local x, y, s = J.robin.x, J.robin.y, J.salaActual
  local enX, enY = math.abs(x - (rx + J.RW / 2)) < 48, math.abs(y - (ry + J.RH / 2)) < 48
  local dir = (y < ry + 14 and enX and "arriba") or (y > ry + J.RH - 14 and enX and "abajo")
    or (x < rx + 14 and enY and "izq") or (x > rx + J.RW - 14 and enY and "der") or nil
  C.puerta = dir and s.vecinos and s.vecinos[dir] and dir or nil
  J.robin.x = math.max(rx + 14, math.min(rx + J.RW - 14, J.robin.x))
  J.robin.y = math.max(ry + 14, math.min(ry + J.RH - 14, J.robin.y))
end

function C.mensajeInvitado(J)
  local r = J.robin
  local Red = require("src.red")
  if not (r and J.salaActual and J.semillaRun == Red.semilla) then return nil end
  C.seq = C.seq + 1
  volcarDano(J)
  local estados = {}
  for id, e in pairs(C.marionetas) do
    local q, st, sl, sg, mc = e.quemaduraTimer or 0, e.stunTimer or 0, e.slowTimer or 0,
      e.sangradoTimer or 0, e.marcadoTimer or 0
    -- solo lo que YO he anadido (mayor que lo que dijo el anfitrion)
    if q > 0 or st > 0 or sl > 0 or sg > 0 or mc > 0 then
      estados[id] = { q, st, sl, e.factorSlow or 0.5, sg, e.sangradoDps or 0, mc, e.marcadoMultiplicador or 1 }
    end
  end
  local dano = {}
  for id, t in pairs(C.total) do dano[id] = t[1] end
  local m = {
    n = C.seq, nivel = J.nivel, sala = J.salaIndice,
    x = math.floor(r.x), y = math.floor(r.y),
    dx = r.ultimaDirX or 0, dy = r.ultimaDirY or 1, mov = r.caminando and true or false,
    hp = r.hp or 0, hpMax = r.hpMax or 1, ko = (r.estaKO and r:estaKO()) and true or false,
    arma = r.tipoArma,
    puerta = C.puerta, dano = dano, est = estados, jefe = C.jefeDano or 0,
    pr = misProyectiles(J), co = cortesNuevos(J),
  }
  return empaquetar("G", m)
end

-- ------------------------------------------------------------
-- ANFITRION: aplicar lo que llega del invitado
-- ------------------------------------------------------------
function C.recibirInvitado(J, str, id)
  local m = desempaquetar(str)
  local g
  for _, c in ipairs(J.remotos or {}) do if c.id == id then g = c end end
  if not (m and m.n and g and J.salaActual) then return end
  C.prepararFantasma(g)
  if m.n <= g.ultSeqG then return end
  g.ultSeqG = m.n
  C.aplicado[id] = C.aplicado[id] or {}
  local aplicado = C.aplicado[id]
  if m.nivel ~= J.nivel or m.sala ~= J.salaIndice then return end

  local dir, s = m.puerta, J.salaActual
  if dir and s.vecinos and s.vecinos[dir] and (s.limpiada or s.puertas[dir])
     and love.timer.getTime() - (C.tPuerta or 0) > 1.5 then
    C.tPuerta = love.timer.getTime()
    local rx, ry = J.salaWorldPos(s)
    local cx, cy = rx + J.RW / 2, ry + J.RH / 2
    if dir == "arriba" then J.robin.x, J.robin.y = cx, ry - 2
    elseif dir == "abajo" then J.robin.x, J.robin.y = cx, ry + J.RH + 2
    elseif dir == "izq" then J.robin.x, J.robin.y = rx - 2, cy
    else J.robin.x, J.robin.y = rx + J.RW + 2, cy end
    J.comprobarTransicion()
    return
  end

  g.velActualX, g.velActualY = (m.x - g.x) * 20, (m.y - g.y) * 20
  g.x, g.y = m.x, m.y
  g.ultimaDirX, g.ultimaDirY, g.dir = m.dx, m.dy, math.atan2(m.dy, m.dx)
  g.caminando = m.mov
  g.hp, g.hpMax, g.ko = m.hp, m.hpMax, m.ko
  g.tipoArma = m.arma or g.tipoArma
  local copia = {}
  for _, c in ipairs(m.co or {}) do
    local d = {}
    for k, v in pairs(c) do d[k] = v end
    copia[#copia + 1] = d
  end
  C.relevo[id] = C.relevo[id] or {}
  for _, d in ipairs(copia) do
    if #C.relevo[id] < 12 then table.insert(C.relevo[id], d) end
  end
  C.prPorId[id] = m.pr or {}
  sumarCortes(m.co)
  rehacerProyectiles()

  local porId = {}
  for _, e in ipairs(J.salaActual.enemigos) do if e.netId then porId[e.netId] = e end end

  for eid, total in pairs(m.dano or {}) do
    local d = total - (aplicado[eid] or 0)
    if d > 0 then
      aplicado[eid] = total
      local e = porId[eid]
      if e and e.vivo then
        e.hp = e.hp - d
        e.flashDanio = 0.12
        pcall(function() require("src.sistemas.juice").registrarDanio(e, d, false) end)
        if e.hp <= 0 then
          e.hp, e.reduccionDanio, e.intangible = 0.001, 0, false
          e:recibirDanio(999)     -- efectos de muerte del juego
          local n = e.datos.monedasAlMorir or 0
          if e.esElite then n = n * 2 end
          J.soltarDrop(e.x, e.y, "moneda", n)
        end
      end
    end
  end

  for id, v in pairs(m.est or {}) do
    local e = porId[id]
    if e and e.vivo then
      if v[1] > 0 then e.quemaduraTimer = math.max(e.quemaduraTimer or 0, v[1]) end
      if v[2] > 0 then e.stunTimer = math.max(e.stunTimer or 0, v[2]) end
      if v[3] > 0 then e.slowTimer, e.factorSlow = math.max(e.slowTimer or 0, v[3]), v[4] end
      if v[5] > 0 then e.sangradoTimer, e.sangradoDps = math.max(e.sangradoTimer or 0, v[5]), math.max(e.sangradoDps or 0, v[6]) end
      if v[7] > 0 then e.marcadoTimer, e.marcadoMultiplicador = v[7], v[8] end
    end
  end

  local jf = J.salaActual.jefe
  if jf and jf.vivo then
    local key = "B" .. J.nivel .. ":" .. J.salaIndice
    local d = (m.jefe or 0) - (aplicado[key] or 0)
    if d > 0 then
      aplicado[key] = m.jefe
      local red, mult = jf.reduccionDanio, jf.multDanioRecibido
      jf.reduccionDanio, jf.multDanioRecibido = 0, nil   -- ya se aplicaron en el invitado
      jf:recibirDanio(d)
      jf.reduccionDanio, jf.multDanioRecibido = red, mult
    end
  end
end

return C
