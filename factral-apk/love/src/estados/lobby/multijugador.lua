-- ============================================================
-- LOBBY COMPARTIDO (multijugador local WiFi, estilo "sala" de Monster Hunter)
--   * El Cronista activa la sala: se empareja SOLO (sin IP) con otro movil en la misma red.
--   * Ambos jugadores se ven y se mueven en el mismo lobby (src/red: mensajes LB a 10 Hz).
--   * Para partir, AMBOS entran al portal y pulsan "Si": el host lanza la partida cuando los dos estan listos.
-- Si no hay companero conectado, el portal funciona como siempre (partida en solitario).
-- ============================================================
local L          = require("src.estados.lobby.estado")
local constantes = require("src.constantes")
local Boton      = require("src.ui.boton")

local okR, Red = pcall(require, "src.red")
if not okR then Red = nil end

local W, H = constantes.ANCHO_VIRTUAL, constantes.ALTO_VIRTUAL
local remotos = {}     -- [id] = avatar suavizado de cada companero
local proxyCache = {}

L.mpListo = false

-- ---------- helpers ----------
local function personajeActual()
  local P = require("src.datos.personajes")
  return P.actualData()
end

function L.mpConectado()
  return Red and Red.salaActiva and Red.estadoSala() == "conectado"
end

function L.mpSalaActiva() return Red and Red.salaActiva end

function L.mpActivar()
  if not Red then return false end
  local p = personajeActual() or {}
  return Red.iniciarSalaLocal(p.nombre or "Jugador", p.id or "robin", p.tipoArma or "arco")
end

function L.mpDesactivar()
  L.mpListo = false
  remotos = {}
  if Red and Red.salaActiva then Red.detenerSala() end
  if L.estado == "esperando_mp" then L.estado = "explorando" end
end

function L.mpPonerListo(v)
  L.mpListo = v and true or false
  if Red and Red.lobbyLocal then Red.lobbyLocal.listo = L.mpListo end
end

-- Boton cancelar de la espera
function L.mpCrearBotones()
  L.botonCancelarMP = Boton.nuevo(W / 2 - 60, H / 2 + 36, 120, 26, "Cancelar", function()
    L.mpPonerListo(false)
    L.estado = "explorando"
  end)
end

-- Llamado por el boton "Si" del portal. Devuelve true si el MP se encarga.
function L.mpPortalSi()
  if not (Red and Red.salaActiva) then return false end
  if not L.mpConectado() then
    -- sala abierta pero sin companero: se juega solo y se cierra la sala
    Red.detenerSala()
    return false
  end
  L.mpPonerListo(true)
  L.estado = "esperando_mp"
  return true
end

-- ============================================================
-- PANEL DE SALA: "crear" (clave de 4 digitos) y "unir" (teclado numerico)
-- ============================================================
local PW, PH = 520, 300
local PX, PY = (W - PW) / 2, (H - PH) / 2
local digitos = ""          -- clave que se esta escribiendo (unir)
local tBusqueda = 0
local online = false        -- false = WiFi, true = servidor de Cloudflare
local escribiendo = false   -- campo "servidor"
local borrador = ""
local avisoUrl
local botones = {}

local construir

local Estado = require("src.red.estado_online")
local function probarServidor()
  if online and Red.urlOnline() ~= "" then Estado.probar(Red.urlOnline(), Red.nombreJugador) end
end

local function terminarEdicion()
  escribiendo = false
  if love.keyboard then love.keyboard.setTextInput(false) end
end

local function cerrarPanel()
  terminarEdicion()
  if L.estado == "mp_panel" then L.estado = "explorando" end
  botones = {}
end

local function cancelarSala()
  L.mpDesactivar()
  digitos = ""
  cerrarPanel()
end

local function datosSala()
  local p = personajeActual() or {}
  return Red.nombreJugador or p.nombre or "Jugador", p.id or "robin", p.tipoArma or "arco"
end

local function faltaServidor() return online and Red.urlOnline() == "" end

local function abrirSala()
  local n, pers, arma = datosSala()
  if faltaServidor() then return end
  if L.mpModo == "crear" then
    Red.iniciarSalaLocal(n, pers, arma, "crear", nil, online)
  elseif #digitos == 4 then
    Red.iniciarSalaLocal(n, pers, arma, "unir", digitos, online)
  end
  tBusqueda = 0
end

local function teclear(d)
  if L.mpModo ~= "unir" or #digitos >= 4 or escribiendo then return end
  digitos = digitos .. d
  if #digitos == 4 then abrirSala() end
end

local function borrar()
  if escribiendo then borrador = borrador:sub(1, -2); return end
  if L.mpModo ~= "unir" or #digitos == 0 then return end
  digitos = digitos:sub(1, -2)
  if Red.salaActiva then Red.detenerSala() end
end

local function fijarOnline(v)
  if online == v then return end
  online, avisoUrl = v, nil
  terminarEdicion()
  if Red.salaActiva then Red.detenerSala() end
  digitos = ""
  construir()
  probarServidor()
  if L.mpModo == "crear" then abrirSala() end
end
L.mpFijarOnline = fijarOnline

local function guardarUrl(u)
  if Red.guardarUrlOnline(u) then
    avisoUrl = nil
    terminarEdicion()
    construir()
    if Red.salaActiva then Red.detenerSala() end
    probarServidor()
    abrirSala()
  else
    avisoUrl = "Direccion no valida (ej: nombre.usuario.workers.dev)"
  end
end

local function editarServidor()
  escribiendo, borrador, avisoUrl = true, Red.urlOnline(), nil
  if love.keyboard then love.keyboard.setTextInput(true, PX, PY + 100, PW, 40) end
  construir()
end

construir = function()
  botones = {}
  local function add(x, y, w, h, t, fn) botones[#botones + 1] = Boton.nuevo(x, y, w, h, t, fn) end
  if escribiendo then
    add(PX + 40, PY + 190, 130, 34, "Pegar", function()
      local c = love.system and love.system.getClipboardText() or ""
      if c ~= "" then borrador = c:gsub("%s+", "") end
    end)
    add(PX + 195, PY + 190, 130, 34, "Guardar", function() guardarUrl(borrador) end)
    add(PX + 350, PY + 190, 130, 34, "Volver", function() terminarEdicion(); construir() end)
    return
  end
  add(PX + 12, PY + 34, 120, 26, online and "WiFi" or "[ WiFi ]", function() fijarOnline(false) end)
  add(PX + 138, PY + 34, 120, 26, online and "[ Online ]" or "Online", function() fijarOnline(true) end)
  if online then
    add(PX + 12, PY + PH - 36, 110, 28, "Servidor", editarServidor)
    add(PX + 128, PY + PH - 36, 100, 28, "Probar", probarServidor)
  end
  if L.mpModo == "crear" then
    add(PX + 268, PY + PH - 36, 120, 28, "Seguir aqui", cerrarPanel)
    add(PX + 396, PY + PH - 36, 112, 28, "Cerrar sala", cancelarSala)
  else
    local bx, by, bw, bh, sep = PX + 300, PY + 66, 60, 40, 7
    for i, t in ipairs({ "1", "2", "3", "4", "5", "6", "7", "8", "9", "<", "0", "X" }) do
      local col, fila = (i - 1) % 3, math.floor((i - 1) / 3)
      local fn
      if t == "<" then fn = borrar elseif t == "X" then fn = cancelarSala
      else fn = function() teclear(t) end end
      add(bx + col * (bw + sep), by + fila * (bh + sep), bw, bh, t, fn)
    end
  end
end

function L.mpAbrirPanel(modo)
  if not Red then return end
  L.mpDesactivar()
  L.mpModo, digitos, tBusqueda, escribiendo = modo, "", 0, false
  construir()
  L.estado = "mp_panel"
  probarServidor()
  if modo == "crear" then abrirSala() end
end

function L.mpPanelTouch(fase, id, x, y)
  local lista = botones
  for _, b in ipairs(lista) do
    if fase == "pressed" then b:touchpressed(id, x, y) else b:touchreleased(id, x, y) end
    if L.estado ~= "mp_panel" or botones ~= lista then return end
  end
end

function L.mpTexto(t)
  if L.estado == "mp_panel" and escribiendo and #borrador < 90 and t:match("^[%w%.%-:/]+$") then
    borrador = borrador .. t
  end
end

function L.mpPanelTecla(key)
  local d = key:match("^(%d)$") or key:match("^kp(%d)$")
  if escribiendo then
    if key == "backspace" then borrar()
    elseif key == "return" then guardarUrl(borrador)
    elseif key == "escape" then terminarEdicion(); construir() end
    return
  end
  if d then teclear(d)
  elseif key == "backspace" then borrar()
  elseif key == "escape" then
    if L.mpModo == "crear" then cerrarPanel() else cancelarSala() end
  end
end

local function centrado(txt, cx, y, esc)
  local f = love.graphics.getFont()
  love.graphics.print(txt, math.floor(cx - f:getWidth(txt) * esc / 2), y, 0, esc, esc)
end

local AVISOS = {
  NOSALA = "No hay ninguna sala con esa clave", LLENA = "Esa sala ya esta llena",
  RED = "Sin conexion a internet o direccion erronea", TIEMPO = "El servidor no responde",
  URL = "La direccion del servidor no es valida", CERRADO = "Se corto la conexion",
}

local function casillas(cx, y, texto, ancho, alto, esc)
  for i = 1, 4 do
    local x = cx - (ancho * 4 + 18) / 2 + (i - 1) * (ancho + 6)
    love.graphics.setColor(0.13, 0.17, 0.30); love.graphics.rectangle("fill", x, y, ancho, alto, 7)
    love.graphics.setColor(1, 0.85, 0.35); love.graphics.rectangle("line", x, y, ancho, alto, 7)
    centrado(texto:sub(i, i), x + ancho / 2, y + alto / 2 - 6 * esc, esc)
  end
end

local function dibujarPanel()
  love.graphics.setColor(0, 0, 0, 0.75); love.graphics.rectangle("fill", 0, 0, W, H)
  love.graphics.setColor(0.07, 0.09, 0.16, 0.98); love.graphics.rectangle("fill", PX, PY, PW, PH, 10)
  love.graphics.setColor(0.14, 0.19, 0.34, 1); love.graphics.rectangle("fill", PX, PY, PW, 28, 10)
  love.graphics.setColor(0.55, 0.85, 1.0); love.graphics.rectangle("line", PX, PY, PW, PH, 10)
  local puntos = string.rep(".", math.floor(love.timer.getTime() * 2) % 4)
  local aviso = Red.avisoSala and (AVISOS[Red.avisoSala] or ("Error: " .. Red.avisoSala))
  love.graphics.setColor(1, 1, 1)
  centrado(L.mpModo == "crear" and "CREAR SALA" or "UNIRSE A UNA SALA", W / 2, PY + 6, 1.3)

  if escribiendo then
    love.graphics.setColor(0.8, 0.85, 1); centrado("Direccion de tu servidor de Cloudflare", W / 2, PY + 70, 1)
    love.graphics.setColor(0.02, 0.03, 0.06); love.graphics.rectangle("fill", PX + 30, PY + 100, PW - 60, 40, 6)
    love.graphics.setColor(0.55, 0.85, 1); love.graphics.rectangle("line", PX + 30, PY + 100, PW - 60, 40, 6)
    love.graphics.setColor(1, 1, 1); centrado(borrador .. (love.timer.getTime() % 1 < 0.5 and "_" or " "), W / 2, PY + 114, 0.95)
    if avisoUrl then love.graphics.setColor(1, 0.55, 0.45); centrado(avisoUrl, W / 2, PY + 152, 0.85)
    else love.graphics.setColor(0.6, 0.65, 0.75); centrado("Copiala y toca Pegar", W / 2, PY + 152, 0.85) end
  elseif L.mpModo == "crear" then
    local cx = W / 2
    love.graphics.setColor(0.7, 0.8, 1); centrado("CLAVE DE TU SALA", cx, PY + 74, 1.1)
    if faltaServidor() then
      love.graphics.setColor(1, 0.7, 0.4); centrado("Toca 'Servidor' y pega la direccion de Cloudflare", cx, PY + 140, 1)
    else
      casillas(cx, PY + 96, tostring(Red.pinSala or ""), 58, 70, 3.2)
      love.graphics.setColor(1, 1, 1)
      centrado("En el otro telefono: El Cronista > Unirse con clave", cx, PY + 182, 0.95)
      love.graphics.setColor(0.65, 0.7, 0.8)
      centrado(online and "Online: cada uno puede usar su propia red" or "WiFi: los dos en la misma red o en el hotspot de uno", cx, PY + 200, 0.85)
      if aviso then love.graphics.setColor(1, 0.55, 0.45); centrado(aviso, cx, PY + 224, 0.95)
      else love.graphics.setColor(1, 0.85, 0.4); centrado("Esperando al companero" .. puntos, cx, PY + 224, 1) end
    end
  else
    local cx = PX + 145
    love.graphics.setColor(0.7, 0.8, 1); centrado("Clave de 4 digitos", cx, PY + 74, 1)
    casillas(cx, PY + 96, digitos, 52, 62, 3)
    if faltaServidor() then
      love.graphics.setColor(1, 0.7, 0.4); centrado("Toca 'Servidor' y pega la direccion", cx, PY + 176, 0.9)
    elseif #digitos == 4 then
      love.graphics.setColor(1, 0.85, 0.4); centrado("Buscando la sala " .. digitos .. puntos, cx, PY + 174, 0.95)
      if aviso then love.graphics.setColor(1, 0.55, 0.45); centrado(aviso, cx, PY + 200, 0.85)
      elseif tBusqueda > 8 then
        love.graphics.setColor(1, 0.6, 0.45)
        centrado("No aparece. Revisa la clave", cx, PY + 200, 0.85)
        centrado(online and "y la conexion a internet." or "y que esten en la misma WiFi.", cx, PY + 214, 0.85)
      end
    else
      love.graphics.setColor(0.65, 0.7, 0.8); centrado("La muestra quien crea la sala", cx, PY + 176, 0.85)
    end
  end
  if online and not escribiendo then
    Estado.actualizar()
    local c = Estado.estado == "ok" and { 0.5, 1, 0.6 } or Estado.estado == "error" and { 1, 0.55, 0.45 } or { 1, 0.85, 0.4 }
    love.graphics.setColor(c[1], c[2], c[3])
    love.graphics.circle("fill", PX + 272, PY + 47, 4)
    love.graphics.print(Estado.texto or "Sin probar", PX + 282, PY + 41, 0, 0.75, 0.75)
  end
  love.graphics.setColor(1, 1, 1)
  for _, b in ipairs(botones) do b:dibujar() end
end

-- ---------- actualizar (cada frame) ----------
function L.mpActualizar(dt)
  if not (Red and Red.salaActiva) then remotos = {}; return end
  if L.estado == "mp_panel" then
    tBusqueda = tBusqueda + dt
    if L.mpConectado() then cerrarPanel() end
  end
  local p = personajeActual()
  if p then Red.actualizarSalaIdentidad(p.id, p.tipoArma) end

  -- mi estado -> red
  if L.robin then
    local l = Red.lobbyLocal or {}
    l.x, l.y = L.robin.x, L.robin.y
    l.fx, l.fy = L.robin.ultimaDirX or 0, L.robin.ultimaDirY or 1
    l.mov = L.robin.caminando and true or false
    l.listo = L.mpListo
    l.pers = (p and p.id) or "robin"
    l.arma = (p and p.tipoArma) or "arco"
    l.esc = L.escalaRobin or 1
    Red.lobbyLocal = l
  end

  -- companeros: suavizado
  local ahora, k = love.timer.getTime(), math.min(1, dt * 12)
  local vivos = 0
  if Red.estadoSala() == "conectado" then
    for id, r in pairs(Red.lobbyOtros) do
      if (ahora - r.t) < 3 then
        local m = remotos[id]
        if not m then m = { x = r.x, y = r.y }; remotos[id] = m end
        m.x = m.x + (r.x - m.x) * k
        m.y = m.y + (r.y - m.y) * k
        m.fx, m.fy, m.mov, m.pers, m.arma = r.fx, r.fy, r.mov, r.pers, r.arma
        m.listo, m.nombre, m.t = r.listo, r.nombre, r.t
        vivos = vivos + 1
      end
    end
  end
  for id, m in pairs(remotos) do
    local r = Red.lobbyOtros[id]
    if not r or (ahora - r.t) >= 3 then remotos[id] = nil end
  end
  if vivos == 0 then
    if L.mpListo then L.mpPonerListo(false) end
    if L.estado == "esperando_mp" then L.estado = "explorando" end
  end

  -- arranque
  if not L.saliendo then
    if Red.activo and Red.esHost and Red.iniciado then
      L.estado = "explorando"; L.saliendo = true; L.timerSalida = 0; L.destinoSalida = "juego"
    elseif Red.activo and not Red.esHost and Red.inicioRecibido and Red.semilla then
      pcall(function() Red.udp:send("START_OK") end)
      L.estado = "explorando"; L.saliendo = true; L.timerSalida = 0; L.destinoSalida = "juego"
    end
  end
end

-- ---------- dibujo ----------
local function proxyDe(pers, arma)
  local J = require("src.estados.juego.estado")
  local key = tostring(pers)
  local px = proxyCache[key]
  if not px then
    px = J.crearProxyRemoto({ personaje = pers, tipoArma = arma, x = 0, y = 0, dir = 0 })
    proxyCache[key] = px
  end
  px.tipoArma = arma or px.tipoArma
  return px
end

local function dibujarUno(remoto)
  local ok, err = pcall(function()
    local px = proxyDe(remoto.pers, remoto.arma)
    px.ultimaDirX, px.ultimaDirY = remoto.fx or 0, remoto.fy or 1
    px.caminando = remoto.mov
    px.animTimer = love.timer.getTime()
    local pulso = 0.5 + 0.5 * math.sin(love.timer.getTime() * 3)
    local c = Red.esHost and { 1.0, 0.65, 0.35 } or { 0.55, 0.85, 1.0 }
    love.graphics.setColor(c[1], c[2], c[3], 0.35 + pulso * 0.25)
    love.graphics.setLineWidth(2)
    love.graphics.ellipse("line", remoto.x, remoto.y + 10, 12, 4)
    love.graphics.setLineWidth(1)
    love.graphics.setColor(0, 0, 0, 0.55); love.graphics.ellipse("fill", remoto.x, remoto.y + 9, 8, 3)
    love.graphics.setColor(1, 1, 1, 1)
    px:dibujarSinArma(remoto.x, remoto.y, 1)
    -- nombre + marca de "listo"
    local nombre = remoto.nombre or "Compañero"
    local f = love.graphics.getFont()
    local tw = f:getWidth(nombre) * 0.75
    local nx, ny = remoto.x - tw / 2, remoto.y - 34
    love.graphics.setColor(0, 0, 0, 0.85); love.graphics.rectangle("fill", nx - 3, ny - 1, tw + 6, 11, 2)
    love.graphics.setColor(c[1], c[2], c[3], 0.9); love.graphics.rectangle("line", nx - 3, ny - 1, tw + 6, 11, 2)
    love.graphics.setColor(1, 1, 1); love.graphics.print(nombre, nx, ny, 0, 0.75, 0.75)
    if remoto.listo then
      love.graphics.setColor(0.5, 1, 0.6); love.graphics.print("LISTO", remoto.x - 12, ny - 11, 0, 0.75, 0.75)
    end
  end)
  if not ok and not L._errMP then L._errMP = true; print("[LOBBY-MP] " .. tostring(err)) end
end

-- entradas para el orden de dibujo por profundidad
function L.mpLista()
  local t = {}
  for _, m in pairs(remotos) do
    t[#t + 1] = { y = m.y + 8, fn = function() dibujarUno(m) end }
  end
  return t
end

-- Indicador superior + pantalla de espera
function L.mpDibujarHUD()
  if L.estado == "mp_panel" then dibujarPanel(); return end
  if not (Red and Red.salaActiva) then return end
  local est = Red.estadoSala()
  local txt, col
  if est == "buscando" then txt, col = "Buscando sala " .. tostring(Red.pinSala or "") .. string.rep(".", math.floor(love.timer.getTime() * 2) % 4), { 0.8, 0.85, 1 }
  elseif est == "esperando" then txt, col = "Sala abierta  -  clave " .. tostring(Red.pinSala or "?") .. "  -  esperando...", { 1, 0.85, 0.4 }
  else txt, col = "En sala con " .. (Red.nombrePeer or "?") .. (Red.esHost and ("  [" .. (#Red.peers + 1) .. "/4]") or "") .. "  (ping " .. tostring(math.floor(Red.rttSuavizado or 0)) .. " ms)", { 0.5, 1, 0.6 } end
  local f = love.graphics.getFont()
  local tw = f:getWidth(txt) * 0.85
  love.graphics.setColor(0, 0, 0, 0.65); love.graphics.rectangle("fill", W / 2 - tw / 2 - 8, 4, tw + 16, 16, 6)
  love.graphics.setColor(col[1], col[2], col[3]); love.graphics.print(txt, W / 2 - tw / 2, 6, 0, 0.85, 0.85)

  if L.estado == "esperando_mp" then
    love.graphics.setColor(0, 0, 0, 0.7); love.graphics.rectangle("fill", 0, 0, W, H)
    local pw, ph = 320, 130
    local x, y = (W - pw) / 2, (H - ph) / 2
    love.graphics.setColor(0.08, 0.10, 0.18, 0.98); love.graphics.rectangle("fill", x, y, pw, ph, 8)
    love.graphics.setColor(0.55, 0.85, 1.0); love.graphics.rectangle("line", x, y, pw, ph, 8)
    love.graphics.setColor(1, 1, 1)
    local t1 = "Listo para la mazmorra"
    love.graphics.print(t1, (W - f:getWidth(t1)) / 2, y + 14)
    local yo, el = "Tu: LISTO", (remoto and remoto.listo) and "Companero: LISTO" or "Companero: esperando..."
    love.graphics.setColor(0.5, 1, 0.6); love.graphics.print(yo, x + 30, y + 44)
    if remoto and remoto.listo then love.graphics.setColor(0.5, 1, 0.6) else love.graphics.setColor(1, 0.85, 0.4) end
    love.graphics.print(el, x + 30, y + 62)
    L.botonCancelarMP:dibujar()
  end
end

L.mpCrearBotones()

-- al (re)entrar al lobby: sin "listo" ni avatar remoto viejo
do
  local entrarOriginal = L.entrar
  L.entrar = function(...)
    L.mpListo = false
    remotos = {}
    if Red and Red.lobbyLocal then Red.lobbyLocal.listo = false end
    local res = entrarOriginal(...)
    if Red and Red.panelPendiente then
      local modo = Red.panelPendiente
      Red.panelPendiente = nil
      L.mpAbrirPanel(modo)
    end
    return res
  end
end

return L
