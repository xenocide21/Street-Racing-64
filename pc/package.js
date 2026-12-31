#!/usr/bin/env node
/* Makes the downloads: node package.js [win] [win-old] [linux] [mac]    (all of them without a name). Run node ../web/build.js --pc --release before it.
   They come out as .zip, .tar.gz and .dmg in build/out. Works on Linux for all systems; RCODESIGN names the program that signs the Mac version there, and LIBDMG the tools for its disk image (dmg.js); without them it is a .zip. See README.md. */
'use strict';
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process'), run = (c, a, o) => execFileSync(c, a, { stdio: ['ignore', 'ignore', 'inherit'], ...o });
const out = path.join(__dirname, 'build'), dist = process.env.DIST || path.join(out, 'dist'), info = require('./package.json'), NAME = info.productName, FILE = 'street-racer-64';
/* 22 is the last Electron that runs on Windows 7 and 8, and 43 the last with a 32-bit Windows version, for Windows 10 */
const KINDS = {
  win: { platform: 'win32', arch: 'x64', electron: '43.10.1', as: 'windows', icon: 'page/icon.ico' },
  'win-old': { platform: 'win32', arch: 'ia32', electron: '22.3.27', as: 'windows-7-and-32-bit', icon: 'page/icon.ico' },
  linux: { platform: 'linux', arch: 'x64', electron: '43.10.1', as: 'linux' },
  mac: { platform: 'darwin', arch: 'x64', electron: '43.10.1', as: 'mac', icon: 'icon.icns' }
};
const PLACE = { win32: '%APPDATA%\\Street Racer 64', linux: '~/.config/Street Racer 64', darwin: '~/Library/Application Support/Street Racer 64' };
const WINDOWS = `Open "Street Racer 64.exe". The game has no paid signature, so Windows may say
"Windows protected your PC" the first time: click More info, then Run anyway.
`;
const START = {
  win: WINDOWS + `This one is for 64-bit Windows 10 and 11. There is another download for
Windows 7 and 8, and for 32 bit.
`,
  'win-old': WINDOWS + `This one is for Windows 7 and 8, and for 32-bit Windows. It has not been tried
on those yet, so please tell us how it runs. On 64-bit Windows 10 or 11
take the other download, it is faster and newer.
`,
  linux: `Run ./street-racer-64 (64-bit PCs). If your file manager does not start it,
open a terminal in this folder. It starts Chromium's part of the program with
--no-sandbox, because Ubuntu 24.04 and later block that sandbox for programs
that no package manager installed. The game opens only its own files.
`,
  mac: `Drag "Street Racer 64" onto Applications, then open it there. If macOS refuses because it does not know the
developer: right-click it, choose Open, then Open again. From macOS 15 on:
System Settings, Privacy & Security, Open Anyway.
macOS 12 or later. Made for Intel Macs; on Apple's own chips it needs Rosetta,
which is untested. So far it has only been started on one old Mac, so please
tell us how it runs on yours.
`
};
const SYSTEM = { win: 'Windows', 'win-old': 'older Windows', linux: 'Linux', mac: 'Mac' };
const LANGUAGES = /^(en-US|en-GB|de|es|es-419|fr|it|ja|pt-BR|pt-PT)\.pak(\.info)?$/;       /* only file windows and dates use them */
(async () => {
  const { packager } = await import('@electron/packager'), app = path.join(out, 'app'); fs.rmSync(app, { recursive: true, force: true }); fs.mkdirSync(app, { recursive: true });
  for (const f of ['main.js', 'preload.js', 'recordings.js', 'net']) fs.cpSync(path.join(__dirname, f), path.join(app, f), { recursive: true }); fs.cpSync(dist, path.join(app, 'dist'), { recursive: true });
  const { scripts, devDependencies, ...rest } = info; fs.writeFileSync(path.join(app, 'package.json'), JSON.stringify(rest, null, 2)); fs.copyFileSync(path.join(__dirname, '..', 'LICENSE'), path.join(app, 'LICENSE'));
  if (process.argv.includes('--app')) return;
  const asked = process.argv.slice(2).filter(a => KINDS[a]); fs.mkdirSync(path.join(out, 'out'), { recursive: true });
  for (const k of asked.length ? asked : Object.keys(KINDS)) {
    const t = KINDS[k], [made] = await packager({ dir: app, out: path.join(out, 'packed', k), overwrite: true, quiet: true, platform: t.platform, arch: t.arch, electronVersion: t.electron, name: NAME, executableName: t.platform === 'linux' ? FILE : undefined, appBundleId: 'io.itch.xenocide21.streetracer64', appCategoryType: 'public.app-category.racing-games', icon: t.icon && path.join(__dirname, t.icon), asar: false, prune: false,
      extendInfo: { NSLocalNetworkUsageDescription: 'To play with others over NetCart.' }, win32metadata: { CompanyName: 'xenocide21', FileDescription: NAME, ProductName: NAME } });
    const locales = path.join(made, 'locales'); if (fs.existsSync(locales)) for (const f of fs.readdirSync(locales)) if (!LANGUAGES.test(f)) fs.rmSync(path.join(locales, f));
    const base = `StreetRacer64-PC-${info.version.replace(/\.0$/, '')}-${t.as}`, folder = path.join(path.dirname(made), NAME); fs.rmSync(folder, { recursive: true, force: true }); fs.renameSync(made, folder); const disk = t.platform === 'darwin' && (process.platform === 'darwin' || process.env.LIBDMG), to = path.join(out, 'out', base + (t.platform === 'linux' ? '.tar.gz' : disk ? '.dmg' : '.zip')); fs.rmSync(to, { force: true });
    if (t.platform === 'darwin') { if (process.env.RCODESIGN) run(process.env.RCODESIGN, ['sign', path.join(folder, `${NAME}.app`)]); else if (process.platform === 'darwin') run('codesign', ['--force', '--deep', '--sign', '-', path.join(folder, `${NAME}.app`)]); else console.warn('mac: not signed; set RCODESIGN'); }
    if (t.platform === 'linux') { const exe = path.join(folder, FILE); fs.renameSync(exe, exe + '.bin'); fs.writeFileSync(exe, `#!/bin/sh\nexec "$(dirname "$(readlink -f "$0")")/${FILE}.bin" --no-sandbox "$@"\n`, { mode: 0o755 }); }
    const words = fs.readFileSync(path.join(__dirname, 'README-players.txt'), 'utf8').replace('@VERSION@', info.version.replace(/\.0$/, '')).replace('@SYSTEM@', SYSTEM[k]).replace('@START@', () => START[k]).replace('@DATA@', () => PLACE[t.platform]);
    fs.writeFileSync(path.join(folder, 'README.txt'), t.platform === 'win32' ? words.replace(/\n/g, '\r\n') : words); fs.copyFileSync(path.join(__dirname, '..', 'manual', 'StreetRacer64-Manual.pdf'), path.join(folder, 'Manual.pdf'));
    if (t.platform === 'linux') run('tar', ['czf', to, NAME], { cwd: path.dirname(folder) }); else if (disk) require('./dmg.js')(folder, to, NAME); else run('zip', ['-qry', to, NAME], { cwd: path.dirname(folder) });
    console.log(String((fs.statSync(to).size / 1e6).toFixed(0)).padStart(5), 'MB', path.basename(to));
  }
})().catch(e => { console.error(e); process.exit(1); });
