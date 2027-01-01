// Street Racer 64 for computers: the Electron main process. It owns the window,
// the settings and save files, the hub that a hosting player runs, and the
// folder of recordings. The game itself runs in the page (page/main.js).
//
// Written so that it runs in old Electrons too: the 32-bit package has version
// 22, the last one for Windows 7 and 8 (see README.md).
"use strict";
const { app, BrowserWindow, ipcMain, dialog, Menu, shell } = require("electron");
const fs = require("fs"), path = require("path"), os = require("os");
const recordings = require("./recordings");
const { Hub } = require("./net/hub");

const NAME = "Street Racer 64", GAME = "street_racing_64.srm";
if (process.env.SR64_USER_DATA) app.setPath("userData", path.resolve(process.env.SR64_USER_DATA));      // for tests, and to run two on one computer
else app.setPath("userData", path.join(app.getPath("appData"), NAME));
const own = (f) => path.join(app.getPath("userData"), f);

// ---- settings
const DEFAULTS = {
  nightLighting: true, roundWheels: true, edgeFilter: true,
  quality: "auto", lines: 0, ss: 1, aa: 4, fps: 60, wide: "fill", detail: 100, aniso: 8, smooth: true, hdTextures: true, original: false, sharp: false, level: null,
  volume: 1, quiet: false, full: true, size: null, draw: "auto", software: false,
  name: "", port: 6464, address: "", recent: [], mac: null,
  keep: null, dir: "", keys: {},
};
function load() { try { return { ...DEFAULTS, ...JSON.parse(fs.readFileSync(own("settings.json"), "utf8")) }; } catch (e) { return { ...DEFAULTS }; } }
// in one step, so that a crash in the middle leaves the old file
function write(file, data) { fs.mkdirSync(path.dirname(file), { recursive: true }); fs.writeFileSync(`${file}.new`, data); fs.renameSync(`${file}.new`, file); }
let settings = load();
function keepSettings(s) { settings = { ...settings, ...s }; try { write(own("settings.json"), JSON.stringify(settings, null, 2)); } catch (e) { log(`settings: ${e.message}`); } return settings; }

// ---- who draws. Without a graphics card that Chromium can use, the processor
// does (SwiftShader), which newer versions only allow when told to.
app.commandLine.appendSwitch("enable-unsafe-swiftshader");
app.commandLine.appendSwitch("ignore-gpu-blocklist");               // old graphics cards draw this game better than any processor
app.commandLine.appendSwitch("force_high_performance_gpu");         // a laptop's fast one
app.commandLine.appendSwitch("autoplay-policy", "no-user-gesture-required");
if (settings.draw === "processor" || settings.software) { app.commandLine.appendSwitch("use-gl", "angle"); app.commandLine.appendSwitch("use-angle", process.platform === "darwin" || process.versions.electron.split(".")[0] > 30 ? "swiftshader" : "swiftshader-webgl"); }
else if (settings.draw === "opengl") { app.commandLine.appendSwitch("use-gl", "angle"); app.commandLine.appendSwitch("use-angle", "gl"); }

// ---- log.txt next to the settings: what happened since the start, for reports
let lines = 0;
const log = (text) => { if (lines++ > 3000) return; try { fs.appendFileSync(own("log.txt"), `${new Date().toLocaleTimeString("en-GB")} ${text}\n`); } catch (e) {} };
function startLog() {
  try { fs.mkdirSync(app.getPath("userData"), { recursive: true }); fs.rmSync(own("log.txt"), { force: true }); } catch (e) {}
  log(`${NAME} ${app.getVersion()}, Electron ${process.versions.electron}, ${process.platform} ${process.getSystemVersion()} ${process.arch}`);
  log(`${(os.cpus()[0] || {}).model}, ${os.cpus().length} threads, ${Math.round(os.totalmem() / 2 ** 30)} GB memory`);
}

// ---- the save chip's 32 KB. The file is NetCart Desktop's: one block with every kind of save memory a cartridge
// can have, the chip at 0x20800 and each word of four bytes turned round. So a save goes from the one to the other.
const CHIP = 32768, BLOCK = 0x48800, AT = 0x20800;
const fromFile = (b) => {
  const chip = Buffer.alloc(CHIP);
  if (b.length === BLOCK) for (let k = 0; k < CHIP; k++) chip[k] = b[AT + (k ^ 3)];
  else if (b.length === CHIP) b.copy(chip);
  else return null;
  return [4096, 8192, 12288, 20480].some((k) => (chip[k] === 0x53 && chip[k + 1] === 0x52) || (chip[k + 3] === 0x53 && chip[k + 2] === 0x52)) ? chip : null;
};
const toFile = (chip) => { const b = Buffer.alloc(BLOCK); for (let k = 0; k < CHIP; k++) b[AT + (k ^ 3)] = chip[k]; return b; };
const saved = () => own(path.join("saves", GAME));
const readSave = (f) => { try { return fromFile(fs.readFileSync(f)); } catch (e) { return null; } };

// ---- the window
let win, hub = null;
function open() {
  const [w, h] = Array.isArray(settings.size) ? settings.size : [1280, 760];
  win = new BrowserWindow({
    width: w, height: h, minWidth: 480, minHeight: 360, backgroundColor: "#000000", title: NAME, fullscreen: settings.full && !process.env.SR64_TEST, autoHideMenuBar: true,
    icon: path.join(__dirname, "dist", process.platform === "win32" ? "icon.ico" : "icon.png"),
    webPreferences: { preload: path.join(__dirname, "preload.js"), contextIsolation: true, nodeIntegration: false, sandbox: false, nodeIntegrationInWorker: true, backgroundThrottling: false },
  });
  // a Mac app without a menu has no Cmd+Q, and no copy and paste in text boxes
  Menu.setApplicationMenu(process.platform !== "darwin" ? null : Menu.buildFromTemplate([{ role: "appMenu" }, { role: "editMenu" }, { label: "Window", submenu: [{ role: "minimize" }, { role: "togglefullscreen" }, { role: "close" }] }]));
  win.webContents.on("console-message", (e, level, message) => log(typeof message === "string" ? message : e.message));
  win.webContents.session.setDevicePermissionHandler((d) => d.deviceType === "usb" && d.origin.startsWith("file:"));        // controllers without a driver (page/xid.js)
  win.webContents.on("render-process-gone", (e, d) => log(`the page is gone: ${d.reason}`));
  win.webContents.setWindowOpenHandler(({ url }) => { if (/^https:/.test(url)) shell.openExternal(url); return { action: "deny" }; });
  win.webContents.on("will-navigate", (e) => e.preventDefault());
  win.on("enter-full-screen", () => win.webContents.send("fullscreen", true));
  win.on("leave-full-screen", () => win.webContents.send("fullscreen", false));
  win.on("resize", () => { if (!win.isFullScreen() && !win.isMaximized()) settings.size = win.getSize(); });
  win.on("close", () => keepSettings({}));
  win.loadFile(path.join(__dirname, "dist", "index.html"), process.env.SR64_TEST ? { search: process.env.SR64_TEST } : {});
}

ipcMain.on("start", (e) => {
  const save = readSave(saved()), other = path.join(app.getPath("appData"), "NetCart Desktop", "saves", GAME);
  e.returnValue = { settings, save, other: !save && !!readSave(other), platform: process.platform, version: app.getVersion(), old: +process.versions.electron.split(".")[0] < 30 };
});
ipcMain.on("log", (e, t) => log(t));
ipcMain.handle("settings:set", (e, s) => keepSettings(s));
ipcMain.on("game:store", (e, chip) => { try { if (chip.length === CHIP) write(saved(), toFile(Buffer.from(chip))); } catch (err) { log(`save: ${err.message}`); } });
// brings in the save of NetCart Desktop (or any .srm); the one there is kept beside it
ipcMain.handle("game:import", async () => {
  const other = path.join(app.getPath("appData"), "NetCart Desktop", "saves", GAME);
  const r = await dialog.showOpenDialog(win, { title: "Choose a Street Racer 64 save", defaultPath: fs.existsSync(other) ? other : undefined, properties: ["openFile"], filters: [{ name: "N64 saves", extensions: ["srm", "sra", "ram"] }, { name: "All files", extensions: ["*"] }] });
  if (r.canceled) return null;
  const chip = readSave(r.filePaths[0]);
  if (!chip) return { error: "This is not a Street Racer 64 save." };
  try { if (fs.existsSync(saved())) fs.copyFileSync(saved(), `${saved()}.before`); write(saved(), toFile(chip)); } catch (err) { return { error: err.message }; }
  return { file: r.filePaths[0] };
});
ipcMain.handle("game:export", async () => {
  if (!fs.existsSync(saved())) return { error: "There is no save yet." };
  const r = await dialog.showSaveDialog(win, { title: "Save a copy", defaultPath: path.join(app.getPath("documents"), GAME) });
  if (r.canceled) return null;
  try { fs.copyFileSync(saved(), r.filePath); return { file: r.filePath }; } catch (err) { return { error: err.message }; }
});
ipcMain.handle("window:fullscreen", (e, on) => { const to = on === undefined ? !win.isFullScreen() : !!on; win.setFullScreen(to); keepSettings({ full: to }); return to; });
ipcMain.handle("app:quit", () => app.quit());
ipcMain.handle("app:restart", (e, s) => { if (s) keepSettings(s); app.relaunch(); app.quit(); });

// ---- NetCart: the hub of whoever hosts
ipcMain.handle("net:host", async (e, port) => {
  if (hub && hub.port === port) return { port };
  if (hub) { hub.stop(); hub = null; }
  const h = new Hub({ port, log });
  try { await h.start(); hub = h; return { port: h.port }; } catch (err) { return { error: err.code === "EADDRINUSE" ? `Port ${port} is in use. Is another game or NetCart Desktop hosting here?` : err.message }; }
});
ipcMain.handle("net:stop", () => { if (hub) hub.stop(); hub = null; });
ipcMain.handle("net:addresses", () => { const out = []; for (const [name, list] of Object.entries(os.networkInterfaces())) for (const a of list || []) if ((a.family === "IPv4" || a.family === 4) && !a.internal) out.push({ name, address: a.address }); return out; });

// ---- recordings
const folder = (d) => d || path.join(app.getPath("videos"), NAME);
ipcMain.handle("record:dir", (e, d) => folder(d));
ipcMain.handle("record:choose", async (e, d) => { const r = await dialog.showOpenDialog(win, { title: "Choose a folder for recordings", defaultPath: folder(d), properties: ["openDirectory", "createDirectory"] }); return r.canceled ? null : r.filePaths[0]; });
ipcMain.handle("record:open", (e, d) => { fs.mkdirSync(folder(d), { recursive: true }); return shell.openPath(folder(d)); });
ipcMain.handle("recordings:list", (e, d) => recordings.list(folder(d)));
ipcMain.handle("recordings:rename", (e, d, file, name) => recordings.rename(folder(d), file, String(name)));
ipcMain.handle("recordings:trash", (e, d, file) => recordings.trash(folder(d), file, (f) => shell.trashItem(f)));
ipcMain.handle("recordings:show", (e, d, file) => shell.showItemInFolder(recordings.own(folder(d), file)));

// one at a time: two would write the same save
if (!process.env.SR64_USER_DATA && !app.requestSingleInstanceLock()) app.quit();
else {
  app.on("second-instance", () => { if (win) { if (win.isMinimized()) win.restore(); win.focus(); } });
  app.whenReady().then(() => { startLog(); open(); app.getGPUInfo("basic").then((g) => log(`graphics: ${JSON.stringify(g.gpuDevice)}`)).catch(() => {}); });
  app.on("window-all-closed", () => { if (hub) hub.stop(); app.quit(); });
}
