/* The DFU service of Epsilon running on the calculator (0483:a291), over USB: what is needed to read, erase and
 * write its external flash. Read-only unless erase or write is called.
 *
 * The requests are those of WireHax's src/dfu.rs and of the project's installer (deploy/installer/nwa-dfu.js):
 * the address is set with a five-byte command (0x21), a sector is erased with a five-byte command (0x41 and an
 * address), data goes in 2048-byte downloads numbered from 2, and comes back in uploads numbered the same.
 * The address is set again before every block: Epsilon may forget it after a write.
 *
 * An erase command is never sent with one byte only: that one asks for erasing everything that is not
 * protected. */

import usb from 'usb';

export const BLOCK = 2048;
const TIMEOUT = 4000;

export class EpsilonDfu {
  constructor() {
    this.device = usb.findByIds(0x0483, 0xa291);
    if (!this.device) throw new Error('no NumWorks calculator on USB');
    this.device.open();
    this.device.timeout = TIMEOUT;
    if (!this.device.configDescriptor) this.device.setConfiguration(1);
    this.interface = this.device.interface(0);
    this.interface.claim();
  }

  close() {
    try { this.interface.release(true); } catch (error) { /* nothing more to do */ }
    try { this.device.close(); } catch (error) { /* nothing more to do */ }
  }

  control(requestType, request, value, dataOrLength) {
    return new Promise((done, reject) =>
      this.device.controlTransfer(requestType, request, value, 0, dataOrLength, (error, data) => error ? reject(error) : done(data)));
  }

  /* What the calculator answers about its last request: the status (0 when all is well, 1 when it refused:
   * errTARGET) and its state (2 idle, 5 download done, 9 upload done, 10 error). Waits while it is busy. */
  async settle() {
    for (let poll = 0; poll < 200; poll++) {
      const raw = Buffer.from(await this.control(0xa1, 3, 0, 6));
      if (raw[0] !== 0) return { status: raw[0], state: raw[4] };
      const delay = raw[1] | (raw[2] << 8) | (raw[3] << 16);
      if (delay) await new Promise((done) => setTimeout(done, delay));
      if (raw[4] !== 3 && raw[4] !== 4) return { status: 0, state: raw[4] };
    }
    throw new Error('the calculator stayed busy');
  }

  async idle() {
    let state = await this.settle();
    if (state.status !== 0) throw new Error(`DFU error ${state.status} (state ${state.state})`);
    if (state.state === 5 || state.state === 9) {           // a transfer is over: back to idle
      await this.control(0x21, 6, 0, Buffer.alloc(0));
      state = await this.settle();
    }
    if (state.status !== 0 || state.state !== 2) throw new Error(`DFU is not idle: status ${state.status}, state ${state.state}`);
  }

  async select(alternate) {
    await this.control(0x01, 11, alternate, Buffer.alloc(0));
    await this.idle();
  }

  async setAddress(address) {
    await this.idle();
    const command = Buffer.alloc(5);
    command[0] = 0x21;
    command.writeUInt32LE(address >>> 0, 1);
    await this.control(0x21, 1, 0, command);
    await this.settle();
  }

  /* `length` bytes at `address`, in memory as the calculator sees it. Only ask for addresses that hold
   * something: on the real calculator, reading where nothing is can crash it. */
  async read(address, length) {
    await this.setAddress(address);
    await this.control(0x21, 6, 0, Buffer.alloc(0));
    await this.settle();
    const parts = [];
    for (let offset = 0; offset < length; offset += BLOCK) {
      const size = Math.min(BLOCK, length - offset);
      const bytes = Buffer.from(await this.control(0xa1, 2, 2 + offset / BLOCK, size));
      if (bytes.length !== size) throw new Error(`short read at 0x${(address + offset).toString(16)}`);
      parts.push(bytes);
    }
    await this.control(0x21, 6, 0, Buffer.alloc(0));
    await this.settle();
    return Buffer.concat(parts);
  }

  /* Erases the sector that contains `address`. Throws when the calculator refuses. */
  async erase(address) {
    await this.idle();
    const command = Buffer.alloc(5);
    command[0] = 0x41;
    command.writeUInt32LE(address >>> 0, 1);
    await this.control(0x21, 1, 0, command);
    const answer = await this.settle();
    if (answer.status !== 0) throw new Error(`the erase of 0x${address.toString(16)} was refused (DFU status ${answer.status})`);
  }

  /* Writes `bytes` (a multiple of 2048) at `address`, on erased flash. */
  async write(address, bytes) {
    if (bytes.length % BLOCK !== 0) throw new Error('writes go in whole 2048-byte blocks');
    for (let offset = 0; offset < bytes.length; offset += BLOCK) {
      await this.setAddress(address + offset);
      await this.control(0x21, 1, 2, bytes.subarray(offset, offset + BLOCK));
      const answer = await this.settle();
      if (answer.status !== 0) throw new Error(`the write at 0x${(address + offset).toString(16)} was refused (DFU status ${answer.status})`);
    }
    await this.idle();
  }
}

/* Slot A of the external flash: 4 MiB, as its sectors really are. Eight of 4 KiB, one of 32 KiB, then 63 of
 * 64 KiB (the first 128 KiB of a slot are cut finely: that is where a kernel and its extra data live). */
export const SLOT_A = 0x90000000;
export const slotASectors = [
  ...Array.from({ length: 8 }, (_, i) => ({ address: SLOT_A + i * 0x1000, size: 0x1000 })),
  { address: SLOT_A + 0x8000, size: 0x8000 },
  ...Array.from({ length: 63 }, (_, i) => ({ address: SLOT_A + 0x10000 + i * 0x10000, size: 0x10000 })),
];
