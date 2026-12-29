// Salas online de Factral Codice: empareja 2 jugadores por clave de 4 digitos y reenvia sus mensajes.
// No guarda nada ni interpreta los mensajes del juego.
import { DurableObject } from "cloudflare:workers";

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (url.pathname !== "/sala") return new Response("Factral Codice: servidor de salas activo\n");
    if (request.headers.get("Upgrade") !== "websocket") return new Response("Falta WebSocket", { status: 426 });
    const clave = url.searchParams.get("c") || "";
    const rol = url.searchParams.get("r");
    if (!/^\d{4}$/.test(clave) || (rol !== "h" && rol !== "g")) return new Response("Peticion no valida", { status: 400 });
    return env.SALAS.get(env.SALAS.idFromName(clave)).fetch(request);
  },
};

export class Sala extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    // responde los latidos sin despertar el objeto (no consume cuota)
    ctx.setWebSocketAutoResponse(new WebSocketRequestResponsePair("!p", "!P"));
  }

  async fetch(request) {
    const rol = new URL(request.url).searchParams.get("r");
    const par = new WebSocketPair();
    const [cliente, servidor] = Object.values(par);
    let error = null;
    if (rol === "h" && this.ctx.getWebSockets("h").length) error = "OCUPADA";
    if (rol === "g" && !this.ctx.getWebSockets("h").length) error = "NOSALA";
    else if (rol === "g" && this.ctx.getWebSockets("g").length) error = "LLENA";
    if (error) {
      servidor.accept();
      servidor.send("!" + error);
      servidor.close(1000, error);
    } else {
      this.ctx.acceptWebSocket(servidor, [rol]);
    }
    return new Response(null, { status: 101, webSocket: cliente });
  }

  otros(ws) {
    const mio = this.ctx.getTags(ws)[0];
    return this.ctx.getWebSockets(mio === "h" ? "g" : "h");
  }

  webSocketMessage(ws, mensaje) {
    const tam = typeof mensaje === "string" ? mensaje.length : mensaje.byteLength;
    if (tam > 65536) return ws.close(1009, "demasiado grande");
    for (const o of this.otros(ws)) {
      try { o.send(mensaje); } catch (e) { /* el otro se esta cerrando */ }
    }
  }

  adios(ws) {
    for (const o of this.otros(ws)) {
      try { o.send("BYE"); } catch (e) {}
    }
    try { ws.close(1000, "adios"); } catch (e) {}
  }

  webSocketClose(ws) { this.adios(ws); }
  webSocketError(ws) { this.adios(ws); }
}
