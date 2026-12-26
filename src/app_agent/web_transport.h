// SPDX-License-Identifier: AGPL-3.0-only
// Part of the WebAssembly port of construe (fork). See LICENSE.

#pragma once

// The connections of agents in a browser. A page cannot listen, so it looks for the local bridges
// (tools/wasm/bridge) on their ports and connects to them itself.

#ifdef __EMSCRIPTEN__

#include <functional>
#include <optional>
#include <string>

namespace construe::app {

struct WebEvent {
    enum class Kind { Opened = 1, Line = 2, Closed = 3 };
    Kind kind = Kind::Line;
    int connection = 0;
    std::string line;
};

// The key that a bridge must show, the same for every visit; the user copies it to the command of the bridge.
std::string webAgentKey();
// The folder of the page, "https://the.site/dir", and its origin.
std::string webPageFolder();
std::string webPageOrigin();

// `wake` is called when something has come: the timers of a hidden page run once a minute.
void startWebTransport(std::function<void()> wake);
void stopWebTransport();
std::optional<WebEvent> nextWebEvent();
void sendToWeb(int connection, const std::string& line);
void closeWeb(int connection);

}

#endif
