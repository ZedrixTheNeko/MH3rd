-- Parche solo para la version web: no hay LuaSocket en el navegador, asi que el modo online
-- se desactiva limpiamente (el resto del juego queda igual).
if love.system.getOS() == "Web" then
  package.preload["src.red.ws"] = function()
    return { analizarUrl = function() return nil end, nuevo = function() return nil, "no disponible en web" end }
  end
end
