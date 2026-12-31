/* A disk image for the Mac, with the app and a link to Applications: makeDmg(folder, file, name). On a Mac hdiutil does it. On Linux it takes mkfs.hfsplus
   (package hfsprogs) and the tools of github.com/mozilla/libdmg-hfsplus, whose folder LIBDMG names. Their own "addall" follows links and forgets what is executable,
   and then the signature is broken: so every file is put in by itself. */
'use strict';
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
module.exports = function makeDmg(folder, file, name) {
  const run = (c, ...a) => { const said = execFileSync(c, a, { encoding: 'utf8', maxBuffer: 1 << 26 }); if (/ASSERT|error|failed/i.test(said)) throw new Error(`${path.basename(c)}: ${said.slice(-300)}`); return said; };
  fs.rmSync(file, { force: true });
  if (process.platform === 'darwin') { fs.symlinkSync('/Applications', path.join(folder, 'Applications')); run('hdiutil', 'create', '-volname', name, '-srcfolder', folder, '-fs', 'HFS+', '-format', 'UDZO', file); return; }
  const hfs = path.join(process.env.LIBDMG, 'hfs', 'hfsplus'), dmg = path.join(process.env.LIBDMG, 'dmg', 'dmg'), image = file + '.hfs', all = []; let size = 0;
  (function walk(at) { for (const n of fs.readdirSync(path.join(folder, at)).sort()) { const p = at + '/' + n, s = fs.lstatSync(path.join(folder, p)); all.push([p, s]); size += Math.ceil(s.size / 4096) * 4096; if (s.isDirectory()) walk(p); } })('');
  fs.writeFileSync(image, ''); fs.truncateSync(image, Math.ceil((size * 1.02 + (24 << 20)) / 1048576) * 1048576); run('mkfs.hfsplus', '-v', name, image);
  for (const [p, s] of all) {
    const from = path.join(folder, p);
    if (s.isSymbolicLink()) run(hfs, image, 'symlink', p, fs.readlinkSync(from)); else if (s.isDirectory()) { run(hfs, image, 'mkdir', p); run(hfs, image, 'chmod', '755', p); }
    else { run(hfs, image, 'add', from, p); run(hfs, image, 'chmod', s.mode & 0o111 ? '755' : '644', p); }
  }
  run(hfs, image, 'symlink', '/Applications', '/Applications'); run(dmg, 'dmg', image, file); if (!process.env.KEEP_HFS) fs.rmSync(image);
};
