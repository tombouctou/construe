// SPDX-License-Identifier: AGPL-3.0-only
// Part of the WebAssembly port of construe (fork). See LICENSE.

// The server side of WebSocket (RFC 6455) for text messages. Node has only the client side.

import crypto from 'node:crypto';

const MAX_MESSAGE = 64 << 20;  // api_net::MAX_MESSAGE_BYTES
const TEXT = 1, CLOSE = 8, PING = 9, PONG = 10;

export function acceptKey(key) {
  return crypto.createHash('sha1').update(key + '258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64');
}

export class WebSocketPeer {
  constructor(socket, { message, close }) {
    this.socket = socket;
    this.message = message;
    this.chunks = [];
    this.size = 0;
    this.need = 2;
    this.parts = [];
    this.partsSize = 0;
    socket.setNoDelay(true);
    socket.on('data', data => {
      this.chunks.push(data);
      this.size += data.length;
      if (this.size >= this.need) this.read();
    });
    socket.on('error', () => {});
    socket.on('close', close);
  }

  send(text) { this.frame(TEXT, Buffer.from(text, 'utf8')); }

  frame(opcode, body) {
    if (this.socket.destroyed || !this.socket.writable) return;
    let head;
    if (body.length < 126) head = Buffer.from([0x80 | opcode, body.length]);
    else if (body.length < 65536) { head = Buffer.alloc(4); head[1] = 126; head.writeUInt16BE(body.length, 2); }
    else { head = Buffer.alloc(10); head[1] = 127; head.writeBigUInt64BE(BigInt(body.length), 2); }
    head[0] = 0x80 | opcode;
    this.socket.write(Buffer.concat([head, body]));
  }

  fail() { this.socket.destroy(); }

  read() {
    let buf = this.chunks.length === 1 ? this.chunks[0] : Buffer.concat(this.chunks);
    this.need = 2;
    while (buf.length >= 2) {
      let length = buf[1] & 127, at = 2;
      if (length === 126) { if (buf.length < 4) { this.need = 4; break; } length = buf.readUInt16BE(2); at = 4; }
      else if (length === 127) { if (buf.length < 10) { this.need = 10; break; } length = Number(buf.readBigUInt64BE(2)); at = 10; }
      if (!(buf[1] & 128) || length + this.partsSize > MAX_MESSAGE) return this.fail();
      if (buf.length < at + 4 + length) { this.need = at + 4 + length; break; }
      const mask = buf.subarray(at, at + 4), body = Buffer.from(buf.subarray(at + 4, at + 4 + length));
      for (let i = 0; i < length; ++i) body[i] ^= mask[i & 3];
      const final = buf[0] & 128, opcode = buf[0] & 15;
      buf = buf.subarray(at + 4 + length);
      if (opcode === CLOSE) { this.frame(CLOSE, body.subarray(0, 2)); this.socket.end(); return; }
      if (opcode === PING) { this.frame(PONG, body); continue; }
      if (opcode === PONG) continue;
      this.parts.push(body);
      this.partsSize += length;
      if (!final) continue;
      const text = Buffer.concat(this.parts).toString('utf8');
      this.parts = [];
      this.partsSize = 0;
      this.message(text);
    }
    this.chunks = [buf];
    this.size = buf.length;
  }
}
