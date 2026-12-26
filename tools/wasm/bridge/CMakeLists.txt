# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.

# The logic of the MCP bridge as a module for Node; construe-bridge.mjs moves its lines. No threads are started.
add_executable(construe_bridge_core main.cpp)
target_link_libraries(construe_bridge_core PRIVATE construe::api_mcp construe::base_json)
set_target_properties(construe_bridge_core PROPERTIES SUFFIX .mjs)
target_link_options(construe_bridge_core PRIVATE
  --no-entry -O2 -sENVIRONMENT=node,worker -sMODULARIZE=1 -sEXPORT_ES6=1 -sSINGLE_FILE=1 -sNODERAWFS=1
  -sALLOW_MEMORY_GROWTH=1 -sSTACK_SIZE=4MB -sEXPORTED_FUNCTIONS=_malloc,_free
  -sEXPORTED_RUNTIME_METHODS=stringToNewUTF8,UTF8ToString)
