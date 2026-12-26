#!/usr/bin/env node
// SPDX-License-Identifier: AGPL-3.0-only
// Part of the WebAssembly port of construe (fork). See LICENSE.

// Joins an MCP client (stdio) with the page of construe that is open in a browser on this computer.
// A page cannot listen, so this program does, on 127.0.0.1 only, and the page connects to it:
//   - only a page of the site given by --origin is let in;
//   - the page takes commands only from a program that knows its key (--key), which the user copied from the page.

import crypto from 'node:crypto';
import fs from 'node:fs';
import http from 'node:http';
import os from 'node:os';
import path from 'node:path';
import readline from 'node:readline';
import createCore from './construe_bridge_core.mjs';
import { WebSocketPeer, acceptKey } from './websocket.mjs';

const FIRST_PORT = 47610, PORTS = 8;  // the same numbers are in src/app_agent/web_transport.cpp
const TICK_MS = 250, PAGE_WAIT_MS = 6000;

const options = {};
for (let i = 2; i + 1 < process.argv.length; i += 2) options[process.argv[i].replace(/^--/, '')] = process.argv[i + 1];
const { origin, key } = options;
if (!origin || !key) {
  console.error('usage: construe-bridge --origin https://the.site --key KEY   (construe: File > Agents > Connect to Claude Code)');
  process.exit(2);
}
const version = JSON.parse(fs.readFileSync(new URL('./package.json', import.meta.url))).version;

// The same agent must keep its name between sessions: the permissions given to it in construe are tied to the name.
function clientId() {
  const file = path.join(os.homedir(), '.construe-bridge-id');
  try {
    const id = fs.readFileSync(file, 'utf8').trim();
    if (/^[0-9a-f]{32}$/.test(id)) return id;
  } catch {}
  const id = crypto.randomBytes(16).toString('hex');
  try { fs.writeFileSync(file, id + '\n', { mode: 0o600 }); } catch {}
  return id;
}

const core = await createCore({ print: console.error, printErr: console.error });
function call(op, args = {}) {
  const text = core.stringToNewUTF8(JSON.stringify({ op, now: Date.now(), ...args }));
  try {
    const out = JSON.parse(core.UTF8ToString(core._bridge_call(text)));
    if (!Array.isArray(out)) { console.error(`construe-bridge: ${op}: ${out.error}`); return; }
    out.forEach(perform);
  } finally {
    core._free(text);
  }
}

const idOf = line => { try { return JSON.stringify(JSON.parse(line).id); } catch { return undefined; } };
const asked = new Set();  // the requests of the client without an answer yet
const pages = new Map();
let nextPage = 0, waitingForPage = null;

function perform({ kind, line, page }) {
  const peer = pages.get(page);
  if (kind === 'client') { asked.delete(idOf(line)); process.stdout.write(line + '\n'); }
  else if (kind === 'server') peer?.send(line);
  else if (kind === 'connect') queueMicrotask(() => call('connected', { page, ok: !!peer, line: 'the page of construe is closed' }));
  else if (kind === 'start') start();
  else if (kind === 'waitExit') call('exited', { page, ok: false });
  else if (kind === 'report')
    call('reported', { id: JSON.parse(line).id ?? null, answer: { error: { code: 'MCP_REPORT_FAILED', message: 'The page cannot send reports yet.' } } });
}

function start() {
  if (pages.size) return call('started', { ok: true });
  if (waitingForPage) return;
  waitingForPage = setTimeout(() => {
    waitingForPage = null;
    call('started', { ok: false, line: `no page of construe is connected: open ${origin} in a browser on this computer and allow it to reach programs on this device` });
  }, PAGE_WAIT_MS);
}

function pagesChanged() { call('pages', { pages: [...pages.keys()], key }); }

const server = http.createServer((request, response) => { response.writeHead(404); response.end(); });
server.on('upgrade', (request, socket) => {
  const wsKey = request.headers['sec-websocket-key'];
  if (request.headers.origin !== origin || !wsKey) {
    console.error(`construe-bridge: refused a connection from ${request.headers.origin}`);
    return socket.end('HTTP/1.1 403 Forbidden\r\nConnection: close\r\n\r\n');
  }
  socket.write('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n' +
    `Sec-WebSocket-Accept: ${acceptKey(wsKey)}\r\n\r\n`);
  const page = ++nextPage;
  const peer = new WebSocketPeer(socket, {
    message: line => call('server', { page, line }),
    close: () => { if (pages.delete(page)) { pagesChanged(); call('disconnected', { page }); } },
  });
  pages.set(page, peer);
  pagesChanged();
  if (waitingForPage) {
    clearTimeout(waitingForPage);
    waitingForPage = null;
    call('started', { ok: true });
  }
});

let port = FIRST_PORT;
server.on('error', e => {
  if (e.code === 'EADDRINUSE' && ++port < FIRST_PORT + PORTS) return server.listen(port, '127.0.0.1');
  console.error(`construe-bridge: cannot listen: ${e.message}`);
  process.exit(1);
});

call('create', { clientId: clientId(), version });
server.listen(port, '127.0.0.1');
setInterval(() => {
  call('tick');
  // A browser slows the timers of a hidden tab down to one a minute; a message wakes it at once.
  if (asked.size) for (const peer of pages.values()) peer.send('');
}, TICK_MS);

const input = readline.createInterface({ input: process.stdin, crlfDelay: Infinity });
input.on('line', line => {
  if (!line) return;
  const id = idOf(line);
  if (id !== undefined) asked.add(id);
  call('client', { line });
});
input.on('close', () => process.exit(0));
