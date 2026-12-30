-- ============================================================
-- RED: sistema de multijugador local (WiFi / LAN) para 2 jugadores
-- ============================================================
-- Host autoritativo. El host simula TODO y envia snapshots por UDP.
--
-- PARCHE MP (visual + KO):
--   * El snapshot lleva el personaje de cada jugador (para sprites).
--   * Red.iniciarHost acepta personaje y arma.
--   * Red.koPermitido = true durante la partida MP: hp = 0 significa
--     "noqueado", no "muerto". El estado se sincroniza por INPUT.
--   * Mensaje REVIVE <id> <hp> del host al cliente.
--   * Red.pedirRevive(idObjetivo) para que un jugador pida revivir al otro.
-- ============================================================

local okSocket, socket = pcall(require, "socket")

local Red = {}

Red.disponible = okSocket
Red.PUERTO = 25565
Red.PUERTO_DESCUBRIMIENTO = 25566
Red.FREC_INPUT = 1 / 30
Red.FREC_SNAPSHOT = 1 / 20
Red.FREC_BEACON = 1.0
Red.FREC_WELCOME = 0.5
Red.DELAY_INTERP = 0.08
Red.TIMEOUT_PEER = 6.0

Red.activo = false
Red.esHost = false
Red.miId = 1
Red.miNombre = "Jugador"
Red.miIp = "?"
Red.miPersonaje = "robin"
Red.miArma = "arco"
Red.peerIp = nil
Red.peerPuerto = nil
Red.nombrePeer = nil
Red.udp = nil
Red.rtt = 0
Red.rttSuavizado = 0

-- Información del actor remoto
Red.personajePeer = "robin"
Red.armaPeer = "arco"

-- Handshake / inicio de partida
Red.iniciado = false
Red.semilla = nil
Red.nivelInicial = 1
Red.bienvenidaRecibida = false
Red.inicioRecibido = false

-- FIX KO: cuando esta en true, hp=0 = KO (no muerte). Solo en MP.
Red.koPermitido = false

-- Peticion de revive pendiente (la consume el host en su loop)
Red._revivePendiente = nil
-- Peticion de revive pendiente del host hacia el cliente
Red._reviveParaCliente = nil

Red._inicioPendiente = nil
Red._timerInicio = 0

Red.eventoPeerConectado = false
Red.eventoPeerDesconectado = false
Red.eventoHostPerdido = false

Red.inputLocal = { x = 0, y = 0, shoot = false, angle = 0, hab = false, hp = 1, ko = false }
Red.inputRemoto = {
  x = 0, y = 0, shoot = false, angle = 0, hab = false,
  hp = 1, ko = false,
  ultimoT = 0,
}

Red.bufferSnapshots = {}
Red.ultimoTickAplicado = -1
Red.ultimoSeqAplicado = -1

Red.logs = {}
local function log(msg)
  table.insert(Red.logs, msg)
  if #Red.logs > 6 then table.remove(Red.logs, 1) end
  print("[RED] " .. msg)
end

-- ============================================================
-- IP
-- ============================================================
local function esIpPrivada(ip)
  return ip:match("^192%.168%.") or ip:match("^10%.")
      or ip:match("^172%.1[6-9]%.") or ip:match("^172%.2[0-9]%.")
      or ip:match("^172%.3[01]%.")
end

local function ipValida(ip)
  if type(ip) ~= "string" or #ip < 7 then return false end
  if ip == "127.0.0.1" or ip == "0.0.0.0" then return false end
  if ip:find(":") then return false end
  if ip:match("^169%.254%.") then return false end
  return true
end

-- Todas las IP locales del telefono. No usa la ruta a internet: con datos moviles encendidos y una wifi
-- sin internet, esa ruta devuelve la IP de los datos. "connect" en UDP no envia nada: solo pregunta a
-- Android por que interfaz saldria, asi que se prueban las subredes una a una.
function Red.ipsLocales()
  local lista, visto = {}, {}
  if not okSocket then return lista end
  local function probar(destino, prefijo)
    local ok, s = pcall(socket.udp)
    if not ok or not s then return end
    local ip
    pcall(function()
      s:settimeout(0)
      if s:setpeername(destino, 9) then ip = s:getsockname() end
    end)
    pcall(function() s:close() end)
    if ip and ipValida(ip) and not visto[ip] and ip:sub(1, #prefijo) == prefijo then
      visto[ip] = true
      lista[#lista + 1] = ip
    end
  end
  for n = 0, 255 do probar("192.168." .. n .. ".254", "192.168." .. n .. ".") end
  probar("172.20.10.1", "172.20.10.")
  -- redes 10.x / 172.x solo si no hay ninguna 192.168 (suelen ser los datos moviles)
  if #lista == 0 then
    probar("10.0.0.1", "10.")
    probar("172.16.0.1", "172.")
  end
  return lista
end

function Red.detectarIp()
  if not okSocket then return "?" end
  if socket.getifaddrs then
    local ok, ifaddrs = pcall(socket.getifaddrs)
    if ok and ifaddrs then
      for _, iface in ipairs(ifaddrs) do
        local ip = iface.addr and iface.addr.ip
        if ip and ipValida(ip) and esIpPrivada(ip) then return ip end
      end
    end
  end
  return Red.ipsLocales()[1] or "?"
end

-- ============================================================
-- DESCUBRIMIENTO AUTOMATICO (LAN broadcast)
-- ============================================================
Red.descubrimientoActivo = false
Red.descubrimientoUdp = nil
Red.hostsEncontrados = {}

local function nombreSeguro(n)
  n = tostring(n or "")
  n = n:gsub("[^%w_%-]", "")
  if #n == 0 then n = "Partida" end
  return n:sub(1, 16)
end

-- Clave de sala (4 digitos). La etiqueta que viaja en los beacons es un hash de la clave (no la clave en claro).
function Red.etiquetaPin(pin)
  local n = tonumber(pin)
  if not n then return 0 end
  return (n * 7919 + 12345) % 99991 + 1
end

function Red.generarPin()
  return string.format("%04d", math.random(0, 9999))
end

function Red.iniciarDescubrimiento()
  if not okSocket then return false end
  if Red.descubrimientoUdp then return true end

  Red.hostsEncontrados = {}
  local ok, udp = pcall(socket.udp)
  if not ok or not udp then return false end

  udp:settimeout(0)
  pcall(function() udp:setoption("reuseaddr", true) end)
  local okBind = udp:setsockname("0.0.0.0", Red.PUERTO_DESCUBRIMIENTO)
  if not okBind then
    pcall(function() udp:close() end)
    return false
  end
  pcall(function() udp:setoption("broadcast", true) end)

  Red.descubrimientoUdp = udp
  Red.descubrimientoActivo = true
  return true
end

function Red.detenerDescubrimiento()
  if Red.descubrimientoUdp then
    pcall(function() Red.descubrimientoUdp:close() end)
  end
  Red.descubrimientoUdp = nil
  Red.descubrimientoActivo = false
  Red.hostsEncontrados = {}
end

function Red.actualizarDescubrimiento(dt)
  if not Red.descubrimientoActivo or not Red.descubrimientoUdp then return end

  while true do
    local data, ip = Red.descubrimientoUdp:receivefrom()
    if not data then break end
    local nombre, puerto, tok, tag = data:match("^LOVEMP_HOST ([%w_%-]+) (%d+) (%d+) (%d+)$")
    if not nombre then
      nombre, puerto, tok = data:match("^LOVEMP_HOST ([%w_%-]+) (%d+) ?(%d*)$")
    end
    if nombre and ip then
      Red.hostsEncontrados[ip] = {
        ip = ip,
        nombre = nombre,
        puerto = tonumber(puerto),
        token = tonumber(tok) or 0,
        tag = tonumber(tag) or 0,
        visto = love.timer.getTime(),
      }
    end
    -- Un movil que busca por clave pregunta "FIND etiqueta": la sala con esa clave responde directo.
    local ftag = data:match("^FIND (%d+)$")
    if ftag and ip and Red.udp and Red.esHost and #Red.peers < Red.MAX_PEERS and not Red.iniciado and Red.pinSala
       and tonumber(ftag) == Red.etiquetaPin(Red.pinSala) then
      local msg = "LOVEMP_HOST " .. nombreSeguro(Red.miNombre) .. " " .. Red.PUERTO .. " "
        .. tostring(Red.token or 0) .. " " .. Red.etiquetaPin(Red.pinSala)
      pcall(function() Red.udp:sendto(msg, ip, Red.PUERTO_DESCUBRIMIENTO) end)
    end
  end

  local ahora = love.timer.getTime()
  for ip, info in pairs(Red.hostsEncontrados) do
    if (ahora - info.visto) > 4.0 then
      Red.hostsEncontrados[ip] = nil
    end
  end
end

function Red.listaHostsEncontrados()
  local lista = {}
  for _, info in pairs(Red.hostsEncontrados) do
    table.insert(lista, info)
  end
  table.sort(lista, function(a, b) return a.ip < b.ip end)
  return lista
end

-- Subredes habituales (hotspot Android 192.168.43.x, iPhone 172.20.10.x, Windows 192.168.137.x...)
local SUBREDES_COMUNES = { "192.168.43", "192.168.0", "192.168.1", "192.168.137", "172.20.10", "192.168.2" }


-- Beacon: broadcast global + broadcast dirigido de la subred + barrido unicast (algunos routers/moviles
-- descartan 255.255.255.255). El barrido se reparte en varios frames (ver Red._barrido).
local function enviarBeacon()
  if not Red.udp or Red.online or #Red.peers >= Red.MAX_PEERS or Red.iniciado then return end
  local tag = Red.pinSala and Red.etiquetaPin(Red.pinSala) or 0
  local msg = "LOVEMP_HOST " .. nombreSeguro(Red.miNombre) .. " " .. Red.PUERTO .. " " .. tostring(Red.token or 0) .. " " .. tag
  Red._lanzarBarrido(Red.udp, msg)
end

-- Difusion + barrido unicast por la subred. sock = socket UDP desde el que se envia.
function Red._lanzarBarrido(sock, msg)
  if not sock then return end
  local function a(ip) pcall(function() sock:sendto(msg, ip, Red.PUERTO_DESCUBRIMIENTO) end) end
  a("255.255.255.255")
  Red.miIp = Red.miIp ~= "?" and Red.miIp or Red.detectarIp()
  local bases, visto = {}, {}
  local function sumar(ip)
    local base = ip and ip:match("^(%d+%.%d+%.%d+)%.%d+$")
    if base and not visto[base] then visto[base] = true; bases[#bases + 1] = base end
  end
  for _, ip in ipairs(Red.ipsLocales()) do sumar(ip) end
  sumar(Red.miIp)
  if #bases == 0 then bases = { unpack(SUBREDES_COMUNES) } end
  for _, base in ipairs(bases) do a(base .. ".255") end
  Red._barridoBases, Red._barridoNum = bases, 1
  Red._barridoBase, Red._barridoIdx = bases[1], 1
  Red._barridoMsg, Red._barridoSock = msg, sock
end

-- Barrido unicast a x.1 .. x.254, 12 paquetes por frame
function Red._barrido()
  local i = Red._barridoIdx
  local sock = Red._barridoSock
  if not i or not sock or #Red.peers >= Red.MAX_PEERS then Red._barridoIdx = nil return end
  for _ = 1, 12 do
    if i > 254 then
      Red._barridoNum = Red._barridoNum + 1
      Red._barridoBase = Red._barridoBases[Red._barridoNum]
      if not Red._barridoBase then Red._barridoIdx = nil return end
      i = 1
    end
    local ip = Red._barridoBase .. "." .. i
    if ip ~= Red.miIp then
      pcall(function() sock:sendto(Red._barridoMsg, ip, Red.PUERTO_DESCUBRIMIENTO) end)
    end
    i = i + 1
  end
  Red._barridoIdx = i
end

-- ============================================================
-- HOST
-- ============================================================
-- FIX: ahora acepta personaje y arma (antes siempre "robin"/"arco")
function Red.iniciarHost(nombre, personaje, arma)
  if not okSocket then
    log("ERROR: el modulo 'socket' (luasocket) no esta disponible")
    return false
  end

  Red.activo = true
  Red.esHost = true
  Red.miId = 1
  Red.miNombre = nombre or "Host"
  Red.miPersonaje = personaje or Red.miPersonaje or "robin"
  Red.miArma = arma or Red.miArma or "arco"
  Red.tick = 0
  Red.ultimoRecibidoPeer = nil
  Red.eventoPeerConectado = false
  Red.eventoPeerDesconectado = false
  Red.eventoHostPerdido = false

  if Red.online then
    Red.udp = require("src.red.ws").nuevo(Red.urlOnline(), "r=h&c=" .. tostring(Red.pinSala) .. "&" .. require("src.red.estado_online").datosDispositivo(Red.miNombre))
    Red.miIp = "online"
  else
    local okUdp, udp = pcall(require("src.red.tcp").nuevo)
    if not okUdp or not udp then
      log("ERROR al crear socket UDP")
      Red.detener()
      return false
    end
    Red.udp = udp
    Red.udp:settimeout(0)
    pcall(function() Red.udp:setoption("broadcast", true) end)

    local ok, err = Red.udp:setsockname("0.0.0.0", Red.PUERTO)
    if not ok then
      log("ERROR setsockname: " .. tostring(err))
      Red.detener()
      return false
    end
    pcall(function() Red.udp:setoption("broadcast", true) end)

    Red.miIp = Red.detectarIp()
  end
  Red.tiempoBeacon = 0
  log("HOST en " .. Red.miIp .. ":" .. Red.PUERTO ..
      " (" .. Red.miPersonaje .. "/" .. Red.miArma .. ")")
  return true
end

-- ============================================================
-- LOBBY COMPARTIDO: posicion/estado de cada jugador mientras esperan en el lobby (10 Hz, ambos sentidos)
--   LB x y fx fy mov listo personaje arma escala
-- ============================================================
Red.lobbyLocal = nil     -- lo rellena el lobby cada frame: {x,y,fx,fy,mov,listo,pers,arma,esc}

Red.MAX_PEERS = 3
Red.peers = {}          -- solo anfitrion: {id, ip, puerto, nombre, pers, arma, ultimo, startOk}
Red.lobbyOtros = {}     -- [id] = estado en la sala de cada uno de los demas

function Red.buscarPeer(ip, puerto)
  for i, q in ipairs(Red.peers) do
    if q.ip == ip and q.puerto == puerto then return q, i end
  end
end
function Red.peerPorId(id)
  for _, q in ipairs(Red.peers) do if q.id == id then return q end end
end
local function resumen()
  local q = Red.peers[1]
  Red.peerIp, Red.peerPuerto = q and q.ip, q and q.puerto
  local n = {}
  for _, c in ipairs(Red.peers) do n[#n + 1] = c.nombre end
  Red.nombrePeer = #n > 0 and table.concat(n, ", ") or nil
  if q then Red.personajePeer, Red.armaPeer = q.pers, q.arma end
end
local function aPeer(q, m) pcall(function() Red.udp:sendto(m, q.ip, q.puerto) end) end
function Red.aTodos(m) for _, q in ipairs(Red.peers) do aPeer(q, m) end end

local function nuevoPeer(ip, puerto)
  local id = 2
  while Red.peerPorId(id) do id = id + 1 end
  local q = { id = id, ip = ip, puerto = puerto, nombre = "Jugador" .. id, pers = "robin", arma = "arco",
    ultimo = love.timer.getTime() }
  Red.peers[#Red.peers + 1] = q
  table.sort(Red.peers, function(a, b) return a.id < b.id end)
  Red.eventoPeerConectado = true
  return q
end
local function quitarPeer(q)
  for i, c in ipairs(Red.peers) do
    if c == q then table.remove(Red.peers, i) break end
  end
  Red.lobbyOtros[q.id] = nil
  log(q.nombre .. " desconectado")
  resumen()
  if #Red.peers == 0 then Red.eventoPeerDesconectado = true end
end

local NUM = "(%-?[%d%.]+)"
local FORMATO = NUM.." "..NUM.." "..NUM.." "..NUM.." (%d) (%d) ([%w_]+) ([%w_]+) ([%d%.]+)"
local function leerLobby(id, nombre, x, y, fx, fy, mov, listo, pers, arma, esc)
  if not x then return nil end
  local e = {
    id = id, nombre = nombre, x = tonumber(x), y = tonumber(y), fx = tonumber(fx), fy = tonumber(fy),
    mov = (mov == "1"), listo = (listo == "1"), pers = pers, arma = arma, esc = tonumber(esc) or 1,
    t = love.timer.getTime(),
  }
  Red.lobbyOtros[id] = e
  return e
end
local function textoLobby(l, pers, arma)
  return string.format("%.1f %.1f %.2f %.2f %d %d %s %s %.2f",
    l.x or 0, l.y or 0, l.fx or 0, l.fy or 1, l.mov and 1 or 0, l.listo and 1 or 0,
    tostring(l.pers or pers or "robin"), tostring(l.arma or arma or "arco"), l.esc or 1)
end

local function enviarLB(dt)
  Red.tLB = (Red.tLB or 0) + dt
  if Red.tLB < 0.1 or Red.iniciado or not Red.lobbyLocal then return end
  Red.tLB = 0
  local mio = textoLobby(Red.lobbyLocal, Red.miPersonaje, Red.miArma)
  if not Red.esHost then
    pcall(function() Red.udp:send("LB " .. mio) end)
    return
  end
  -- el anfitrion reparte la posicion de todos
  local todos = { "LP 1 " .. nombreSeguro(Red.miNombre) .. " " .. mio }
  for _, q in ipairs(Red.peers) do
    local e = Red.lobbyOtros[q.id]
    if e then todos[#todos + 1] = "LP " .. q.id .. " " .. q.nombre .. " " .. textoLobby(e) end
  end
  for _, q in ipairs(Red.peers) do
    for _, m in ipairs(todos) do
      if tonumber(m:match("^LP (%d+)")) ~= q.id then aPeer(q, m) end
    end
  end
end

function Red.actualizarHost(dt)
  while true do
    local data, ip, puerto = Red.udp:receivefrom(65000)
    if not data then break end

    local q = Red.buscarPeer(ip, puerto)
    if not q and data:match("^HELLO ") then
      local hp = data:match("^HELLO [%w_%-]+ [%w_]+ [%w_]+ ?(%d*)$")
      if (Red.pinSala and hp ~= Red.pinSala) or #Red.peers >= Red.MAX_PEERS or Red.iniciado then
        pcall(function() Red.udp:sendto("DENY", ip, puerto) end)
      else
        q = nuevoPeer(ip, puerto)
        log("Cliente " .. q.id .. ": " .. ip)
      end
    end
    if not q then data = "" else q.ultimo = love.timer.getTime() end

    local nombreH, persH, armaH = data:match("^HELLO ([%w_%-]+) ([%w_]+) ([%w_]+) ?%d*$")
    if nombreH then
      q.nombre, q.pers, q.arma = nombreSeguro(nombreH), persH, armaH
      resumen()
      aPeer(q, "WELCOME " .. nombreSeguro(Red.miNombre) .. " 1 " .. q.id)
    end

    if data:sub(1, 3) == "LB " then
      local e = leerLobby(q.id, q.nombre, data:match("^LB " .. FORMATO .. "$"))
      if e then q.pers, q.arma = e.pers, e.arma; resumen() end
    end
    if data:sub(1, 2) == "G " and Red.iniciado then
      require("src.red.coop").recibirInvitado(require("src.estados.juego.estado"), data, q.id)
    end

    local oSeq, oTs = data:match("^PONG (%d+) ([%d%.]+)$")
    if oSeq then
      local rtt = (love.timer.getTime() - tonumber(oTs)) * 1000
      if rtt >= 0 and rtt < 5000 then
        Red.rtt = math.floor(rtt)
        Red.rttSuavizado = Red.rttSuavizado == 0 and Red.rtt or (Red.rttSuavizado * 0.7 + Red.rtt * 0.3)
      end
    end

    if data == "START_OK" then
      q.startOk = true
      log("Cliente confirmo el START")
    end

    -- INPUT extendido: seq dx dy shoot ang hab hp ko
    local seq, dxS, dyS, shS, angS, habS, hpS, koS = data:match(
      "^INPUT (%d+) (%-?[%d%.]+) (%-?[%d%.]+) (%d) (%-?[%d%.]+) (%d) (%d+) (%d)$")
    if not seq then
      -- Compatibilidad: si no llega hp/ko, usar valores neutros
      seq, dxS, dyS, shS, angS, habS = data:match(
        "^INPUT (%d+) (%-?[%d%.]+) (%-?[%d%.]+) (%d) (%-?[%d%.]+) (%d)$")
      hpS = nil
      koS = nil
    end
    if seq then
      seq = tonumber(seq)
      if Red.ultimoSeqAplicado < 0 or seq > Red.ultimoSeqAplicado or (Red.ultimoSeqAplicado - seq) > 1000 then
        Red.ultimoSeqAplicado = seq
        Red.inputRemoto.x = tonumber(dxS) or 0
        Red.inputRemoto.y = tonumber(dyS) or 0
        Red.inputRemoto.shoot = (shS == "1")
        Red.inputRemoto.angle = tonumber(angS) or 0
        Red.inputRemoto.hab = (habS == "1")
        if hpS then Red.inputRemoto.hp = tonumber(hpS) or 1 end
        if koS then Red.inputRemoto.ko = (koS == "1") end
        Red.inputRemoto.ultimoT = love.timer.getTime()
      end
    end

    -- El cliente pide revivir al host
    local revTarget = data:match("^TRY_REVIVE (%d+)$")
    if revTarget then
      local n = tonumber(revTarget)
      if n == 1 then Red._revivePendiente = 1
      elseif Red.peerPorId(n) then Red.pedirRevive(n) end
    end

    local pSeq, pTs = data:match("^PING (%d+) ([%d%.]+)$")
    if pSeq and pTs then
      Red.udp:sendto("PONG " .. pSeq .. " " .. pTs, ip, puerto)
    end

    if data == "BYE" and q then quitarPeer(q) end
  end

  local okJ, J = pcall(require, "src.estados.juego.estado")

  -- ============================================================
  -- PROCESAR REVIVE PEDIDO POR EL CLIENTE
  -- ============================================================
  if Red._revivePendiente then
    local target = Red._revivePendiente
    Red._revivePendiente = nil

    if target == 1 and okJ and J.robin then
      -- El cliente pide revivir al host (que esta KO)
      if J.robin.hp <= 0 then
        J.robin.hp = math.max(1, math.floor((J.robin.hpMax or 6) * 0.5))
        J.robin.vivo = true
        J.robin.ko = false
        J.robin.invulnerable = math.max(J.robin.invulnerable or 0, 2.0)
        pcall(function()
          local Juice = require("src.sistemas.juice")
          Juice.flash(1, 0.9, 0.5, 0.6, 0.6)
          Juice.explosion(J.robin.x, J.robin.y, { 1.0, 0.9, 0.5 }, 2.0)
        end)
        log("Host revivido por el cliente")
      end
    end
  end

  if (love.timer.getTime() - Red.inputRemoto.ultimoT) > 0.5 then
    Red.inputRemoto.x = 0
    Red.inputRemoto.y = 0
    Red.inputRemoto.shoot = false
    Red.inputRemoto.hab = false
  end

  for i = #Red.peers, 1, -1 do
    local q = Red.peers[i]
    if (love.timer.getTime() - q.ultimo) > Red.TIMEOUT_PEER then quitarPeer(q) end
  end

  Red.tiempoPing = (Red.tiempoPing or 0) + dt
  if Red.tiempoPing >= 0.5 then
    Red.tiempoPing = 0
    Red.aTodos("PING 0 " .. string.format("%.3f", love.timer.getTime()))
  end

  Red.tiempoBeacon = (Red.tiempoBeacon or 0) + dt
  if Red.tiempoBeacon >= Red.FREC_BEACON then
    Red.tiempoBeacon = 0
    enviarBeacon()
  end
  if Red._barridoIdx then Red._barrido() end

  -- Sala: repartir estados y arrancar cuando TODOS esten listos en el portal
  if #Red.peers > 0 then
    enviarLB(dt)
    local l = Red.lobbyLocal
    if not Red.iniciado and l and l.listo then
      local todos = true
      for _, q in ipairs(Red.peers) do
        local r = Red.lobbyOtros[q.id]
        if not (r and r.listo and (love.timer.getTime() - r.t) < 1.0) then todos = false end
      end
      if todos then Red.iniciarPartidaMP() end
    end
  end

  Red.tiempoSnapshot = (Red.tiempoSnapshot or 0) + dt
  if Red.tiempoSnapshot >= Red.FREC_SNAPSHOT and #Red.peers > 0 then
    Red.tiempoSnapshot = 0
    if Red.iniciado then
      local J = require("src.estados.juego.estado")
      local str = require("src.red.coop").mensajeHost(J)
      if str then Red.aTodos(str) end
    end
  end

  if Red._inicioPendiente then
    Red._timerInicio = (Red._timerInicio or 0) + dt
    if Red._timerInicio >= Red.FREC_WELCOME then
      Red._timerInicio = 0
      local falta = false
      for _, q in ipairs(Red.peers) do
        if not q.startOk then falta = true; aPeer(q, Red._inicioPendiente) end
      end
      if not falta then Red._inicioPendiente = nil end
    end
  end
end

-- ============================================================
-- HOST: iniciar partida MP
-- ============================================================
function Red.iniciarPartidaMP()
  if not Red.esHost then return false end
  if not Red.semilla then
    Red.semilla = love.timer.getTime() * 1000
    Red.semilla = math.floor(Red.semilla) + (Red.miId * 1000)
  end
  Red.iniciado = true
  Red.koPermitido = true    -- FIX: activar modo KO
  Red._inicioPendiente = string.format("START %d %d", Red.nivelInicial, Red.semilla)
  for _, q in ipairs(Red.peers) do q.startOk = false end
  Red._timerInicio = 0
  log("Iniciando partida MP: semilla " .. tostring(Red.semilla))
  return true
end

-- ============================================================
-- CLIENTE
-- ============================================================
-- ------------------------------------------------------------
-- Direccion del servidor online (guardada en el telefono)
-- ------------------------------------------------------------
local ARCHIVO_URL = "servidor_online.txt"
function Red.urlOnline()
  if Red._url == nil then
    local u
    if love.filesystem and love.filesystem.read then u = love.filesystem.read(ARCHIVO_URL) end
    if not u or u == "" then u = require("src.red.online_config").url end
    Red._url = u or ""
  end
  return Red._url
end

function Red.guardarUrlOnline(u)
  u = tostring(u or ""):gsub("%s+", ""):gsub("^%a+://", ""):gsub("/+$", "")
  if not require("src.red.ws").analizarUrl(u) then return false end
  Red._url = u
  if love.filesystem and love.filesystem.write then love.filesystem.write(ARCHIVO_URL, u) end
  return true
end

function Red._helloMsg()
  local m = "HELLO " .. nombreSeguro(Red.miNombre) .. " " .. tostring(Red.miPersonaje) .. " " .. tostring(Red.miArma)
  if Red.pinSala then m = m .. " " .. Red.pinSala end
  return m
end

function Red.conectar(ip, nombre, personaje, arma)
  if not okSocket then
    log("ERROR: el modulo 'socket' (luasocket) no esta disponible")
    return false
  end

  Red.activo = true
  Red.esHost = false
  Red.miId = 2
  Red.miNombre = nombre or "Cliente"
  Red.miPersonaje = personaje or Red.miPersonaje or "robin"
  Red.miArma = arma or Red.miArma or "arco"
  Red.ultimoRecibidoHost = love.timer.getTime()
  Red.ultimoTickAplicado = -1
  Red.eventoHostPerdido = false
  Red.bienvenidaRecibida = false
  Red.inicioRecibido = false
  Red.iniciado = false

  if Red.online then
    Red.udp = require("src.red.ws").nuevo(Red.urlOnline(), "r=g&c=" .. tostring(Red.pinSala) .. "&" .. require("src.red.estado_online").datosDispositivo(Red.miNombre))
  else
    local okUdp, udp = pcall(require("src.red.tcp").nuevo)
    if not okUdp or not udp then
      log("ERROR al crear socket UDP")
      Red.detener()
      return false
    end
    Red.udp = udp
    Red.udp:settimeout(0)

    local ok, err = Red.udp:setpeername(ip, Red.PUERTO)
    if not ok then
      log("ERROR: " .. tostring(err))
      Red.detener()
      return false
    end
  end

  Red.peerIp = ip
  Red.peerPuerto = Red.PUERTO
  Red.bufferSnapshots = {}

  Red.udp:send(Red._helloMsg())
  log("Conectado a " .. ip .. " (" .. tostring(Red.miPersonaje) .. "/" .. tostring(Red.miArma) .. ")")
  return true
end

function Red.actualizarCliente(dt)
  Red.tiempoSeq = (Red.tiempoSeq or 0) + dt
  if Red.iniciado and Red.tiempoSeq >= Red.FREC_SNAPSHOT then
    Red.tiempoSeq = 0
    local str = require("src.red.coop").mensajeInvitado(require("src.estados.juego.estado"))
    if str then pcall(function() Red.udp:send(str) end) end
  end

  if Red.bienvenidaRecibida then enviarLB(dt) end

  Red.tiempoPing = (Red.tiempoPing or 0) + dt
  if Red.tiempoPing >= 0.5 then
    Red.tiempoPing = 0
    Red.pingSeq = (Red.pingSeq or 0) + 1
    pcall(function()
      Red.udp:send("PING " .. Red.pingSeq .. " " .. string.format("%.3f", love.timer.getTime()))
    end)
  end

  if not Red.bienvenidaRecibida then
    Red._timerHello = (Red._timerHello or 0) + dt
    if Red._timerHello >= Red.FREC_WELCOME then
      Red._timerHello = 0
      pcall(function()
        Red.udp:send(Red._helloMsg())
      end)
    end
  end

  local ahora = love.timer.getTime()
  local recibioAlgo, mundo = false, nil
  while true do
    local data = Red.udp:receive(65000)
    if not data then break end
    recibioAlgo = true

    local pSeq, pTs = data:match("^PONG (%d+) ([%d%.]+)$")
    if pSeq and pTs then
      local rtt = (ahora - tonumber(pTs)) * 1000
      if rtt >= 0 and rtt < 5000 then
        Red.rtt = math.floor(rtt)
        Red.rttSuavizado = Red.rttSuavizado == 0 and Red.rtt
          or (Red.rttSuavizado * 0.7 + Red.rtt * 0.3)
      end
    elseif data:match("^PING ") then
      Red.udp:send((data:gsub("^PING", "PONG")))
    elseif data == "DENY" then
      Red.pinRechazado = true
    elseif data:match("^WELCOME") then
      Red.bienvenidaRecibida = true
      local nombreH = data:match("^WELCOME ([%w_]+)")
      if nombreH then Red.nombrePeer = nombreH end
      Red.miId = tonumber(data:match("^WELCOME [%w_%-]+ %d+ (%d+)$")) or 2
      log("Aceptado por el host: " .. tostring(Red.nombrePeer))
    elseif data:match("^START") then
      local nivelS, semillaS = data:match("^START (%d+) (%d+)$")
      if nivelS and semillaS then
        Red.nivelInicial = tonumber(nivelS)
        Red.semilla = tonumber(semillaS)
        Red.inicioRecibido = true
        Red.iniciado = true
        Red.koPermitido = true    -- FIX: activar modo KO en cliente
        log("START recibido: nivel " .. tostring(nivelS) .. " semilla " .. tostring(semillaS))
      end
    elseif data:sub(1, 3) == "LP " then
      local id, nombre, resto = data:match("^LP (%d+) ([%w_%-]+) (.*)$")
      if id then leerLobby(tonumber(id), nombre, resto:match("^" .. FORMATO .. "$")) end
    elseif data:sub(1, 2) == "W " then
      mundo = data
    elseif data:match("^REVIVE") then
      -- El host me revivio
      local id, hp = data:match("^REVIVE (%d+) (%d+)$")
      if tonumber(id) == Red.miId then
        local okJ2, J2 = pcall(require, "src.estados.juego.estado")
        if okJ2 and J2.robin then
          J2.robin.hp = tonumber(hp) or math.max(1, math.floor((J2.robin.hpMax or 6) * 0.5))
          J2.robin.vivo = true
          J2.robin.ko = false
          J2.robin.invulnerable = math.max(J2.robin.invulnerable or 0, 2.0)
          pcall(function()
            local Juice = require("src.sistemas.juice")
            Juice.flash(1, 0.9, 0.5, 0.6, 0.6)
            Juice.explosion(J2.robin.x, J2.robin.y, { 1.0, 0.9, 0.5 }, 2.0)
          end)
          log("Revivido por el host")
        end
      end
    elseif data == "BYE" then
      log("El host cerro la partida")
      Red.eventoHostPerdido = true
    end
  end

  if mundo then require("src.red.coop").recibirMundo(require("src.estados.juego.estado"), mundo) end

  if recibioAlgo then
    Red.ultimoRecibidoHost = ahora
  elseif Red.ultimoRecibidoHost and (ahora - Red.ultimoRecibidoHost) > Red.TIMEOUT_PEER then
    if not Red.eventoHostPerdido then
      log("Host perdido (timeout)")
    end
    Red.eventoHostPerdido = true
  end
end

-- ============================================================
-- API DE REVIVE
-- ============================================================
-- Cualquiera puede pedir revivir al otro:
--   - Cliente: Red.pedirRevive(1)  -> manda TRY_REVIVE 1 al host
--   - Host:    Red.pedirRevive(2)  -> manda REVIVE 2 <hp> al cliente y
--                                     actualiza su ghost localmente
function Red.pedirRevive(idObjetivo)
  local hpRevivir = 1
  local okJ, J = pcall(require, "src.estados.juego.estado")
  if okJ and J.robin then
    hpRevivir = math.max(1, math.floor((J.robin.hpMax or 6) * 0.5))
  end

  if Red.esHost then
    local q = Red.peerPorId(idObjetivo)
    if not q then return end
    for _, g in ipairs(okJ and J.remotos or {}) do
      if g.id == idObjetivo then g.hp, g.ko, g.vivo = hpRevivir, false, true end
    end
    aPeer(q, string.format("REVIVE %d %d", idObjetivo, hpRevivir))
    log("Revivido el jugador " .. idObjetivo)
  elseif Red.udp then
    pcall(function() Red.udp:send("TRY_REVIVE " .. idObjetivo) end)
  end
end

-- ============================================================
-- GENERAL
-- ============================================================
function Red.actualizar(dt)
  if Red.salaActiva then Red.actualizarSala(dt) end
  if not Red.activo or not Red.udp then return end
  if Red.esHost then
    Red.actualizarHost(dt)
  else
    Red.actualizarCliente(dt)
  end
end

function Red._cerrar()
  if Red.udp then
    pcall(function()
      if Red.esHost then
        Red.aTodos("BYE")
      elseif not Red.esHost then
        Red.udp:send("BYE")
      end
    end)
    pcall(function() Red.udp:close() end)
  end
  Red.detenerDescubrimiento()
  Red.activo = false
  Red.esHost = false
  Red.udp = nil
  Red.peerIp = nil
  Red.peerPuerto = nil
  Red.nombrePeer = nil
  Red.bufferSnapshots = {}
  Red.logs = {}
  Red.ultimoTickAplicado = -1
  Red.ultimoSeqAplicado = -1
  Red.eventoPeerConectado = false
  Red.eventoPeerDesconectado = false
  Red.eventoHostPerdido = false
  Red.bienvenidaRecibida = false
  Red.inicioRecibido = false
  Red.iniciado = false
  Red.semilla = nil
  Red.koPermitido = false
  Red._inicioPendiente = nil
  Red._timerInicio = 0
  Red._timerHello = 0
  Red._revivePendiente = nil
  Red._reviveParaCliente = nil
  Red.personajePeer = "robin"
  Red.armaPeer = "arco"
  Red.miPersonaje = "robin"
  Red.miArma = "arco"
  Red.lobbyOtros = {}
  Red.peers = {}
  Red.miId = 1
  Red.lobbyLocal = nil
end


-- ============================================================
-- SALA LOCAL AUTOMATICA (sin escribir IP)
--   1) Escucha beacons ~1 s (con un retraso aleatorio para evitar que dos moviles creen sala a la vez).
--   2) Si hay una sala -> se une sola. Si no -> crea la suya y emite beacons.
--   3) Si dos sin companero se ven, el de token menor es el anfitrion (el otro se une).
--   4) Al terminar una partida o perder al companero, vuelve a emparejarse sola.
-- ============================================================
Red.salaActiva = false
Red.salaFase = nil          -- "buscando" | "anfitrion" | "cliente"
Red.token = 0

function Red.detener()
  Red._cerrar()
  if Red.salaActiva then Red._salaBuscar() end
end

-- Modos de sala:
--   "auto"  : emparejamiento automatico (sin clave)
--   "crear" : yo soy anfitrion y muestro la clave de 4 digitos
--   "unir"  : busco la sala cuya clave escribi (sin escribir IP)
Red.salaModo = "auto"
Red.pinSala = nil

function Red.iniciarSalaLocal(nombre, personaje, arma, modo, pin, online)
  if not okSocket then return false end
  Red.online = online and true or false
  Red.avisoSala = nil
  Red.salaActiva = true
  Red.salaNombre = nombre or "Jugador"
  Red.salaPers = personaje or "robin"
  Red.salaArma = arma or "arco"
  Red.salaModo = modo or "auto"
  Red.pinSala = nil
  Red.pinRechazado = false
  if Red.salaModo == "crear" then
    Red.pinSala = pin or Red.generarPin()
  elseif Red.salaModo == "unir" then
    Red.pinSala = tostring(pin or "")
  end
  Red.token = math.random(1, 1000000000)
  Red._cerrar()
  Red._salaBuscar()
  return true
end

function Red.actualizarSalaIdentidad(personaje, arma)
  if not Red.salaActiva then return end
  Red.salaPers, Red.salaArma = personaje or Red.salaPers, arma or Red.salaArma
  Red.miPersonaje, Red.miArma = Red.salaPers, Red.salaArma
end

function Red.detenerSala()
  Red.salaActiva = false
  Red.salaFase = nil
  Red.pinSala = nil
  Red.salaModo = "auto"
  Red._cerrar()
  Red.online = false
end

function Red._salaBuscar()
  Red.salaT = 0
  Red.salaFind = 0
  Red.pinRechazado = false
  if Red.salaModo == "crear" then
    -- anfitrion inmediato: no hay que esperar ni buscar a nadie
    if Red.iniciarHost(Red.salaNombre, Red.salaPers, Red.salaArma) then
      if not Red.online then Red.iniciarDescubrimiento() end
      Red.salaFase = "anfitrion"
    else
      Red.salaFase = "error"
    end
    return
  end
  Red.salaFase = "buscando"
  Red.salaEspera = 0.8 + math.random() * 1.4
  if Red.online then
    Red.salaFase = "cliente"
    Red.salaTHello = 0
    Red.conectar("online", Red.salaNombre, Red.salaPers, Red.salaArma)
  else
    Red.iniciarDescubrimiento()
  end
end

local function mejorHostEncontrado()
  local mejor
  local tagBuscada = (Red.salaModo == "unir") and Red.etiquetaPin(Red.pinSala) or nil
  for ip, info in pairs(Red.hostsEncontrados) do
    if info.token ~= Red.token and ip ~= Red.miIp then
      if tagBuscada then
        if info.tag == tagBuscada then mejor = info end
      elseif (info.tag or 0) == 0 then      -- el emparejamiento automatico ignora salas con clave
        if not mejor or info.token < mejor.token then mejor = info end
      end
    end
  end
  return mejor
end

function Red.actualizarSala(dt)
  if not Red.salaActiva then return end
  -- en mitad de una partida no se re-empareja (lo gestiona el juego)
  if Red.iniciado or Red.inicioRecibido then return end
  local fase = Red.salaFase
  -- avisos del servidor online
  if Red.online and Red.udp and Red.udp.esWs then
    local ws = Red.udp
    if ws.motivo then Red.avisoSala = ws.motivo elseif ws.estado == "abierto" then Red.avisoSala = nil end
    if ws.estado == "error" then
      if Red.salaModo == "crear" and ws.motivo == "OCUPADA" then Red.pinSala = Red.generarPin() end
      Red.salaReintento = (Red.salaReintento or 0) + dt
      if Red.salaReintento > (ws.motivo == "OCUPADA" and 0.3 or 3) then
        Red.salaReintento = 0
        Red._cerrar()
        Red._salaBuscar()
      end
      return
    end
  end
  if fase == "error" then
    Red.salaT = Red.salaT + dt
    if Red.salaT > 2 then Red._cerrar(); Red._salaBuscar() end
    return
  end
  Red.actualizarDescubrimiento(dt)
  if Red._barridoIdx and fase ~= "anfitrion" then Red._barrido() end
  if fase == "buscando" then
    Red.salaT = Red.salaT + dt
    local h = mejorHostEncontrado()
    if h then
      Red.salaFase = "cliente"
      Red.salaTHello = 0
      Red.conectar(h.ip, Red.salaNombre, Red.salaPers, Red.salaArma)
    elseif Red.salaModo == "unir" then
      -- preguntar activamente por la sala con esta clave (cada ~1.2 s)
      Red.salaFind = (Red.salaFind or 0) - dt
      if Red.salaFind <= 0 and Red.descubrimientoUdp then
        Red.salaFind = 1.2
        Red._lanzarBarrido(Red.descubrimientoUdp, "FIND " .. Red.etiquetaPin(Red.pinSala))
      end
    elseif Red.salaT >= Red.salaEspera then
      if Red.iniciarHost(Red.salaNombre, Red.salaPers, Red.salaArma) then
        Red.salaFase = "anfitrion"
      else
        Red.salaT = 0   -- reintentar
      end
    end
  elseif fase == "anfitrion" then
    if Red.salaModo == "auto" and not Red.peerIp then
      local h = mejorHostEncontrado()
      if h and h.token < Red.token then
        Red._cerrar()
        Red.salaFase = "cliente"
        Red.conectar(h.ip, Red.salaNombre, Red.salaPers, Red.salaArma)
      end
    end
  elseif fase == "cliente" then
    Red.salaTHello = (Red.salaTHello or 0) + dt
    -- clave rechazada o sin respuesta en 5 s: volver a buscar
    if Red.eventoHostPerdido or Red.pinRechazado
       or (not Red.bienvenidaRecibida and Red.salaTHello > (Red.online and 12 or 5)) then
      local rechazo = Red.pinRechazado
      Red.eventoHostPerdido = false
      Red._cerrar()
      Red._salaBuscar()
      Red.pinRechazado = rechazo
    end
  end
end

-- Estado resumido para la interfaz: "off" | "buscando" | "esperando" | "conectado"
function Red.estadoSala()
  if not Red.salaActiva then return "off" end
  if Red.salaFase == "buscando" or Red.salaFase == "error" then return "buscando" end
  if Red.salaFase == "anfitrion" then return Red.peerIp and "conectado" or "esperando" end
  return Red.bienvenidaRecibida and "conectado" or "buscando"
end

function Red.enviarInput(x, y, shoot, angle, hab)
  Red.inputLocal.x = x or 0
  Red.inputLocal.y = y or 0
  Red.inputLocal.shoot = shoot or false
  Red.inputLocal.angle = angle or 0
  Red.inputLocal.hab = hab or false
end

return Red