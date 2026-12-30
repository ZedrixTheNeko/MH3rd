// Salas online de Factral Codice: empareja 2 jugadores por clave de 4 digitos y reenvia sus mensajes.
// No guarda nada ni interpreta los mensajes del juego.
import { DurableObject } from "cloudflare:workers";

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    const quien = () => ({
      n: (url.searchParams.get("n") || "?").replace(/[^\w-]/g, "").slice(0, 16),
      d: (url.searchParams.get("d") || "?").replace(/[^\w]/g, "").slice(0, 10),
    });
    const registro = () => env.REGISTRO.get(env.REGISTRO.idFromName("global"));
    if (url.pathname === "/ping") {
      await registro().anotar("prueba de conexion", quien());
      return new Response("ok\n");
    }
    if (url.pathname === "/estado") {
      return new Response(await registro().informe(), { headers: { "content-type": "text/plain; charset=utf-8" } });
    }
    if (url.pathname !== "/sala") return new Response("Factral Codice: servidor de salas activo\n");
    if (request.headers.get("Upgrade") !== "websocket") return new Response("Falta WebSocket", { status: 426 });
    const clave = url.searchParams.get("c") || "";
    const rol = url.searchParams.get("r");
    if (!/^\d{4}$/.test(clave) || (rol !== "h" && rol !== "g")) return new Response("Peticion no valida", { status: 400 });
    return env.SALAS.get(env.SALAS.idFromName(clave)).fetch(request);
  },
};

// Guarda las ultimas 60 anotaciones y las salas abiertas. No guarda IP y oculta media clave.
export class Registro extends DurableObject {
  async anotar(que, quien, clave) {
    const sala = clave ? clave.slice(0, 2) + "**" : "";
    const lista = (await this.ctx.storage.get("log")) || [];
    lista.unshift({ t: Date.now(), que, quien: `${quien.n} (${quien.d})`, sala });
    await this.ctx.storage.put("log", lista.slice(0, 60));
  }

  async sala(clave, jugadores) {
    const salas = (await this.ctx.storage.get("salas")) || {};
    if (jugadores.length) salas[clave] = { t: Date.now(), jugadores };
    else delete salas[clave];
    for (const k in salas) if (Date.now() - salas[k].t > 6 * 3600e3) delete salas[k];
    await this.ctx.storage.put("salas", salas);
  }

  async informe() {
    const salas = (await this.ctx.storage.get("salas")) || {};
    const lista = (await this.ctx.storage.get("log")) || [];
    const hora = (t) => new Date(t).toLocaleString("es", { timeZone: "America/Havana" });
    const abiertas = Object.entries(salas).map(([k, s]) => `  Sala ${k.slice(0, 2)}**: ${s.jugadores.join(", ")}`);
    return ["SALAS ABIERTAS: " + abiertas.length, ...abiertas, "", "ULTIMOS EVENTOS",
      ...lista.map((e) => `  ${hora(e.t)}  ${e.que}  ${e.sala}  ${e.quien}`)].join("\n") + "\n";
  }
}

export class Sala extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    // responde los latidos sin despertar el objeto (no consume cuota)
    ctx.setWebSocketAutoResponse(new WebSocketRequestResponsePair("!p", "!P"));
  }

  async fetch(request) {
    const params = new URL(request.url).searchParams;
    const rol = params.get("r");
    const clave = params.get("c");
    const quien = {
      n: (params.get("n") || "?").replace(/[^\w-]/g, "").slice(0, 16),
      d: (params.get("d") || "?").replace(/[^\w]/g, "").slice(0, 10),
    };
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
      await this.registro().anotar("rechazado " + error, quien, clave);
    } else {
      this.ctx.acceptWebSocket(servidor, [rol]);
      servidor.serializeAttachment({ clave, quien });
      await this.registro().anotar(rol === "h" ? "sala creada" : "entra invitado", quien, clave);
      await this.actualizarRegistro(clave);
    }
    return new Response(null, { status: 101, webSocket: cliente });
  }

  registro() {
    return this.env.REGISTRO.get(this.env.REGISTRO.idFromName("global"));
  }

  async actualizarRegistro(clave, sale) {
    const jugadores = this.ctx.getWebSockets()
      .filter((s) => s !== sale && s.readyState === 1)
      .map((s) => s.deserializeAttachment())
      .filter(Boolean)
      .map((a) => `${a.quien.n} (${a.quien.d})`);
    await this.registro().sala(clave, jugadores);
  }

  async salida(ws) {
    const a = ws.deserializeAttachment();
    this.adios(ws);
    if (!a) return;
    await this.registro().anotar("se desconecta", a.quien, a.clave);
    await this.actualizarRegistro(a.clave, ws);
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

  async webSocketClose(ws) { await this.salida(ws); }
  async webSocketError(ws) { await this.salida(ws); }
}
