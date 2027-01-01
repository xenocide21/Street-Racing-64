// What the page may ask of the computer: its settings and save files, the
// window, the connection for NetCart, and the recordings on the disk.
"use strict";
const { contextBridge, ipcRenderer } = require("electron");
const { UdpMedium } = require("./net/udp-medium");

const ask = (name) => (...a) => ipcRenderer.invoke(name, ...a);
let medium = null, heard = null;

contextBridge.exposeInMainWorld("host", {
  start: ipcRenderer.sendSync("start"),                    // { settings, save, platform, version, test }
  // Some Electron builds reject file: fetches of the packed game.
  // Only expose these two bundled assets, never a caller-supplied path.
  async bundledGame() {
    const read = async file => new Uint8Array(await require("fs").promises.readFile(require("path").join(__dirname, "dist", file)));
    const [pack, wasm] = await Promise.all([read("game.pack"), read("game.wasm")]);
    return { pack, wasm };
  },
  saveSettings: ask("settings:set"),
  storeGame: (bytes) => ipcRenderer.send("game:store", bytes),
  importGame: ask("game:import"), exportGame: ask("game:export"),
  fullscreen: ask("window:fullscreen"), quit: ask("app:quit"), restart: ask("app:restart"),
  onFullscreen: (f) => ipcRenderer.on("fullscreen", (e, on) => f(on)),
  log: (text) => ipcRenderer.send("log", String(text).slice(0, 2000)),

  // the NetCart's radio: datagrams to and from the hub of whoever hosts
  net: {
    host: ask("net:host"), stopHost: ask("net:stop"), addresses: ask("net:addresses"),
    async open(address, port) {
      if (medium) medium.close();
      const m = medium = new UdpMedium({ host: address, port, log: (t) => ipcRenderer.send("log", t) });
      await m.open();
      if (medium !== m) m.close();
    },
    close() { if (medium) medium.close(); medium = null; },
    state: () => (medium ? { connected: medium.connected, full: medium.full, rtt: medium.rtt, sent: medium.stats.sent, received: medium.stats.received } : null),
    attach: (addr, f) => { heard = f; if (medium) medium.attach(addr, { onDatagram: (from, bytes, now) => heard(from, bytes, now) }); },
    advertise: (addr, record) => { if (medium) medium.advertise(addr, record); },
    scan: (self) => (medium ? medium.scan(self) : []),
    send: (from, to, bytes) => { if (medium) medium.send(from, to, bytes); },
  },

  recordDir: ask("record:dir"), chooseRecordDir: ask("record:choose"), openRecordDir: ask("record:open"),
  recordings: ask("recordings:list"), renameRecording: ask("recordings:rename"), trashRecording: ask("recordings:trash"), showRecording: ask("recordings:show"),
});
