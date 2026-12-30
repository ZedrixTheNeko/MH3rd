-- Prueba de conexion con el servidor online, sin bloquear el juego.
local socket = require("socket")
local E = { estado = "nada" }   -- "nada" | "conectando" | "ok" | "error"

function E.datosDispositivo(nombre)
  local n = tostring(nombre or "Jugador"):gsub("[^%w_%-]", ""):sub(1, 16)
  local so = (love.system and love.system.getOS and love.system.getOS() or "?"):gsub("[^%w]", "")
  return "n=" .. n .. "&d=" .. so
end

local function fin(estado, texto)
  if E.tcp then pcall(E.tcp.close, E.tcp); E.tcp = nil end
  E.estado, E.texto = estado, texto
end

function E.probar(url, nombre)
  fin("conectando", "Conectando...")
  local host, puerto = require("src.red.ws").analizarUrl(url)
  if not host then return fin("error", "Direccion no valida") end
  E.t0, E.buf, E.enviado = socket.gettime(), "", false
  E.pet = "GET /ping?" .. E.datosDispositivo(nombre) .. " HTTP/1.1\r\nHost: " .. host
    .. "\r\nConnection: close\r\n\r\n"
  E.tcp = socket.tcp()
  E.tcp:settimeout(0)
  local ok, err = E.tcp:connect(host, puerto)
  if not ok and err ~= "timeout" and err ~= "Operation already in progress" then
    fin("error", "Sin red (" .. tostring(err) .. ")")
  end
end

function E.actualizar()
  if E.estado ~= "conectando" or not E.tcp then return end
  if socket.gettime() - E.t0 > 10 then
    return fin("error", E.enviado and "El servidor no responde" or "No se llega al servidor")
  end
  if not E.enviado then
    local _, listos = socket.select(nil, { E.tcp }, 0)
    if listos and #listos > 0 and E.tcp:getpeername() then
      E.enviado = E.tcp:send(E.pet) and true or false
    end
    return
  end
  local d, err, parcial = E.tcp:receive(1024)
  E.buf = E.buf .. (d or parcial or "")
  local codigo = E.buf:match("^HTTP/1%.%d (%d+)")
  if codigo == "200" then
    fin("ok", "Conectado (" .. math.floor((socket.gettime() - E.t0) * 1000) .. " ms)")
  elseif codigo then fin("error", "El servidor respondio HTTP " .. codigo)
  elseif err == "closed" then fin("error", "Conexion cortada") end
end

return E
