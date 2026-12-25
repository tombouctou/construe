# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.

add_executable(construe_wasm_check main.cpp)
target_link_libraries(construe_wasm_check PRIVATE
  construe::api construe::api_local construe::api_elements construe::regen construe::kernel
  construe::base_error construe::base_json construe::base_geom)
construe_wasm_node_program(construe_wasm_check)
