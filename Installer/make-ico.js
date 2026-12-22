// Packs PNG files into one Windows icon. node Installer/make-ico.js out.ico a.png b.png ...
const fs = require('fs'), [out, ...files] = process.argv.slice(2);
const pngs = files.map(f => fs.readFileSync(f)); let offset = 6 + 16 * pngs.length;
const head = Buffer.alloc(offset); head.writeUInt16LE(1, 2); head.writeUInt16LE(pngs.length, 4);
pngs.forEach((p, i) => { const at = 6 + 16 * i, w = p.readUInt32BE(16), h = p.readUInt32BE(20);
  head[at] = w & 255; head[at + 1] = h & 255; head.writeUInt16LE(1, at + 4); head.writeUInt16LE(32, at + 6);
  head.writeUInt32LE(p.length, at + 8); head.writeUInt32LE(offset, at + 12); offset += p.length; });
fs.writeFileSync(out, Buffer.concat([head, ...pngs]));
