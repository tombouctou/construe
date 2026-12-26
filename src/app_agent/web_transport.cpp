// SPDX-License-Identifier: AGPL-3.0-only
// Part of the WebAssembly port of construe (fork). See LICENSE.

#include "app_agent/web_transport.h"

#ifdef __EMSCRIPTEN__

#include <emscripten/em_js.h>
#include <emscripten/val.h>

#include <QScopeGuard>
#include <QtCore/private/qwasmsuspendresumecontrol_p.h>

#include <cstdlib>
#include <utility>

// clang-format off
// The text goes through the C preprocessor: a backslash outside quotes is lost.
EM_JS_DEPS(construe_agents, "$stringToNewUTF8,$UTF8ToString");

EM_JS(char*, construe_agents_text, (int what), {
    if (what === 1) return stringToNewUTF8(location.origin);
    if (what === 2) return stringToNewUTF8(new URL('.', location.href).href.slice(0, -1));
    let key = null;
    try { key = localStorage.getItem('construe.agentKey'); } catch (e) {}
    if (!/^[0-9a-f]{32}$/.test(key || "")) {
        key = Array.from(crypto.getRandomValues(new Uint8Array(16)), b => b.toString(16).padStart(2, '0')).join("");
        try { localStorage.setItem('construe.agentKey', key); } catch (e) {}
    }
    return stringToNewUTF8(key);
});

EM_JS(void, construe_agents_start, (int firstPort, int ports, int everyMs, int waker), {
    if (globalThis.construeAgents) return;
    const a = globalThis.construeAgents = { next: 0, open: new Map(), busy: new Set(), events: [], timer: 0 };
    const wake = Module.qtSuspendResumeControl.eventHandlers[waker];
    const push = (kind, id, line) => { a.events.push({ kind, id, line }); wake(); };
    const look = () => {
        for (let port = firstPort; port < firstPort + ports; ++port) {
            if (a.busy.has(port)) continue;
            a.busy.add(port);
            let id = 0;
            const ws = new WebSocket('ws://127.0.0.1:' + port);
            ws.onopen = () => { id = ++a.next; a.open.set(id, ws); push(1, id, ""); };
            ws.onmessage = e => {
                if (typeof e.data !== 'string') return;
                if (e.data) push(2, id, e.data); else wake();
            };
            ws.onclose = () => { a.busy.delete(port); if (id && a.open.delete(id)) push(3, id, ""); };
        }
    };
    a.timer = setInterval(look, everyMs);
    look();
});

EM_JS(void, construe_agents_stop, (), {
    const a = globalThis.construeAgents;
    if (!a) return;
    clearInterval(a.timer);
    globalThis.construeAgents = undefined;
    for (const ws of a.open.values()) { ws.onclose = ws.onmessage = null; ws.close(); }
});

EM_JS(char*, construe_agents_next, (int* kind, int* id), {
    const e = globalThis.construeAgents && globalThis.construeAgents.events.shift();
    if (!e) return 0;
    HEAP32[kind >> 2] = e.kind;
    HEAP32[id >> 2] = e.id;
    return stringToNewUTF8(e.line);
});

EM_JS(void, construe_agents_send, (int id, const char* line), {
    const ws = globalThis.construeAgents && globalThis.construeAgents.open.get(id);
    if (ws && ws.readyState === 1) ws.send(UTF8ToString(line));
});

EM_JS(void, construe_agents_close, (int id), {
    const ws = globalThis.construeAgents && globalThis.construeAgents.open.get(id);
    if (ws) ws.close();
});
// clang-format on

namespace {

constexpr int FIRST_PORT = 47610, PORTS = 8;  // the same numbers are in tools/wasm/bridge/construe-bridge.mjs
constexpr int LOOK_MS = 3000;

// The browser calls JavaScript while the program is suspended inside exec(), where C++ code must not wait. A handler of
// Qt resumes the program and runs inside its event loop, where the commands of agents may wait for anything.
uint32_t g_waker = 0;

std::string taken(char* text) {
    std::string s = text ? text : "";
    std::free(text);
    return s;
}

}

namespace construe::app {

std::string webAgentKey() { return taken(construe_agents_text(0)); }
std::string webPageOrigin() { return taken(construe_agents_text(1)); }
std::string webPageFolder() { return taken(construe_agents_text(2)); }

void startWebTransport(std::function<void()> wake) {
    g_waker = QWasmSuspendResumeControl::get()->registerEventHandler([wake = std::move(wake), inside = false](emscripten::val) mutable {
        if (inside) return;
        inside = true;
        const auto leave = qScopeGuard([&inside] { inside = false; });
        wake();
    });
    construe_agents_start(FIRST_PORT, PORTS, LOOK_MS, int(g_waker));
}

void stopWebTransport() {
    construe_agents_stop();
    if (g_waker) QWasmSuspendResumeControl::get()->removeEventHandler(std::exchange(g_waker, 0));
}

std::optional<WebEvent> nextWebEvent() {
    int kind = 0, id = 0;
    char* text = construe_agents_next(&kind, &id);
    if (!text) return std::nullopt;
    return WebEvent{WebEvent::Kind(kind), id, taken(text)};
}

void sendToWeb(int connection, const std::string& line) { construe_agents_send(connection, line.c_str()); }
void closeWeb(int connection) { construe_agents_close(connection); }

}

#endif
