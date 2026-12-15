#!/usr/bin/env node
/* Installs VikFrimware (bin/kernel.bin + bin/userland.bin) into Slot B of a NumWorks N0120 in rescue mode.
 *   node tools/install.mjs                  install (backs up Slot B first, into backups/)
 *   node tools/install.mjs --restore FILE   write a Slot B backup back
 * Only Slot B's kernel (0x90400000) and userland (0x90420000..0x90580000) sectors are touched: Slot A,
 * the EADK sector (0x90410000), games, saves and the device name stay as they are. */
import usb from 'usb';
import { createHash } from 'node:crypto';
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { EpsilonDfu } from './dfu.mjs';

const ROOT = join(dirname(fileURLToPath(import.meta.url)), '..');
const SECTOR = 0x10000, KERNEL = 0x90400000, USERLAND = 0x90420000, APPS = 0x90580000;
const fail = (message) => { console.error(`\n✗ ${message}`); process.exit(1); };

// Rescue mode (6 + RESET) exposes both slots; the normal firmware exposes only its apps zone (.../0x90?30000/...).
async function inRescue() {
  const device = usb.findByIds(0x0483, 0xa291);
  if (!device) fail('No calculator found. Plug it in, hold 6, press RESET on the back, release 6, then retry.');
  device.open();
  try {
    const names = [];
    for (const group of device.configDescriptor.interfaces)
      for (const alt of group)
        names.push(await new Promise((ok) => device.getStringDescriptor(alt.iInterface, (e, v) => ok(e ? '' : v))));
    return names.some((n) => n.includes('@Flash/0x90000000')) && !names.some((n) => /\/0x90[04]30000\//.test(n));
  } finally { device.close(); }
}

function checked(name) {
  const bytes = readFileSync(join(ROOT, 'bin', name));
  const sums = readFileSync(join(ROOT, 'bin', 'SHA256SUMS'), 'utf8');
  const sha = createHash('sha256').update(bytes).digest('hex');
  if (!sums.includes(`${sha}  ${name}`)) fail(`bin/${name} does not match bin/SHA256SUMS (corrupt download?)`);
  return bytes;
}

const pad = (bytes) => Buffer.concat([bytes, Buffer.alloc(-bytes.length % SECTOR, 0xff)]);

// Writes `bytes` at `address` sector by sector: skips equal sectors, verifies every write by reading it back.
async function writeRegion(dfu, address, bytes, label) {
  for (let offset = 0; offset < bytes.length; offset += SECTOR) {
    const want = bytes.subarray(offset, offset + SECTOR), at = address + offset;
    process.stdout.write(`\r  ${label}: sector ${offset / SECTOR + 1}/${bytes.length / SECTOR}   `);
    if ((await dfu.read(at, SECTOR)).equals(want)) continue;
    await dfu.erase(at);
    await dfu.write(at, want);
    if (!(await dfu.read(at, SECTOR)).equals(want)) fail(`verify failed at 0x${at.toString(16)}`);
  }
  console.log('✓');
}

const restore = process.argv[2] === '--restore' ? process.argv[3] : null;
if (process.argv[2] && !restore) fail('usage: node tools/install.mjs [--restore backups/slotB-....bin]');

console.log('Looking for the calculator…');
if (!(await inRescue())) fail('The calculator is not in rescue mode. Hold 6, press RESET on the back, release 6.');

const dfu = new EpsilonDfu();
try {
  await dfu.select(0);
  if (restore) {
    const backup = readFileSync(restore);
    if (backup.length !== APPS - KERNEL) fail(`${restore} is not a Slot B backup (${APPS - KERNEL} bytes expected)`);
    await writeRegion(dfu, KERNEL, backup.subarray(0, SECTOR), 'kernel  ');
    await writeRegion(dfu, USERLAND, backup.subarray(USERLAND - KERNEL), 'userland');
  } else {
    const kernel = checked('kernel.bin'), userland = pad(checked('userland.bin'));
    if (kernel.length > SECTOR) fail('kernel.bin is larger than its 64 KiB sector');
    if (userland.readUInt32LE(0) !== 0xdec0edfe) fail('userland.bin is not a userland image');
    if (USERLAND + userland.length > APPS) fail('userland.bin runs into the games area');

    mkdirSync(join(ROOT, 'backups'), { recursive: true });
    const file = join(ROOT, 'backups', `slotB-${new Date().toISOString().replace(/[:.]/g, '-')}.bin`);
    console.log('Backing up Slot B (1.5 MiB)…');
    writeFileSync(file, await dfu.read(KERNEL, APPS - KERNEL));
    console.log(`  saved ${file}`);

    await writeRegion(dfu, KERNEL, pad(kernel), 'kernel  ');
    await writeRegion(dfu, USERLAND, userland, 'userland');
  }
  console.log('\n✓ Done. Press RESET on the back of the calculator.');
} catch (error) {
  fail(`${error.message}\n  Nothing is lost: retry, or restore with --restore and the file in backups/.`);
} finally {
  dfu.close();
}
