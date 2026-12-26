// SPDX-License-Identifier: AGPL-3.0-only
// Part of the WebAssembly port of construe (fork). See LICENSE.

// api_mcp::Bridge for construe-bridge.mjs: every call takes and returns JSON text.

#include "api_mcp/mcp_bridge.h"

#include <emscripten/emscripten.h>

#include <memory>
#include <string>
#include <vector>

using construe::Json;
namespace mcp = construe::api_mcp;

namespace {

std::unique_ptr<mcp::Bridge> bridge;
std::string answer;

const char* kindName(mcp::Out::Kind k) {
    switch (k) {
        case mcp::Out::Kind::Client: return "client";
        case mcp::Out::Kind::Server: return "server";
        case mcp::Out::Kind::Connect: return "connect";
        case mcp::Out::Kind::Start: return "start";
        case mcp::Out::Kind::WaitExit: return "waitExit";
        case mcp::Out::Kind::Report: return "report";
    }
    return "";
}

std::vector<mcp::Out> run(const std::string& op, const Json& a, std::int64_t now) {
    const std::string line = a.value("line", std::string());
    const long long page = a.value("page", 0LL);
    if (op == "client") return bridge->fromClient(line, now);
    if (op == "server") return bridge->fromServer(page, line, now);
    if (op == "connected") return bridge->connected(page, a.value("ok", false), line, now);
    if (op == "disconnected") return bridge->disconnected(page, now);
    if (op == "tick") return bridge->tick(now);
    if (op == "started") return bridge->startFinished(a.value("ok", false), line, now);
    if (op == "exited") return bridge->exited(page, a.value("ok", false), now);
    if (op == "reported") return bridge->reportFinished(a.value("id", Json()), a.value("answer", Json::object()), false, now);
    return {};
}

}

extern "C" {

EMSCRIPTEN_KEEPALIVE const char* bridge_call(const char* text) {
    Json out = Json::array();
    try {
        const Json a = Json::parse(text);
        const std::string op = a.at("op").get<std::string>();
        if (op == "create") {
            bridge = std::make_unique<mcp::Bridge>(a.at("clientId").get<std::string>(), a.at("version").get<std::string>());
        } else if (op == "pages") {
            std::vector<mcp::Program> pages;
            for (const auto& p : a.at("pages")) pages.push_back({p.get<long long>(), 1, a.at("key").get<std::string>(), true});
            bridge->setPrograms(std::move(pages));
        } else {
            for (const auto& o : run(op, a, a.at("now").get<std::int64_t>()))
                out.push_back({{"kind", kindName(o.kind)}, {"line", o.line}, {"page", o.pid}});
        }
    } catch (const std::exception& e) {
        out = {{"error", e.what()}};
    }
    answer = out.dump(-1, ' ', false, Json::error_handler_t::replace);
    return answer.c_str();
}

}
