// SPDX-License-Identifier: AGPL-3.0-only
// Part of the WebAssembly port of construe (fork). See LICENSE.

// A page has no processes and no local sockets: instead of mcp_bridge.cpp and mcp_replay.cpp.

#include "app_agent/mcp_bridge.h"
#include "app_agent/mcp_replay.h"

namespace construe::app {

std::string mcpClientId(const QString&) { return {}; }

int runMcpBridge(int, char**) { return 2; }

int runMcpReplay(int, char**) { return 2; }

}
