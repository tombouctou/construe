# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.

# The same flags must be used for the vcpkg libraries (tools/wasm/triplets) and for Qt for WebAssembly.
add_compile_options(-pthread -fexceptions -ffp-contract=off)
add_link_options(-pthread -fexceptions)

# A console program run by Node: files of the host, main() outside the event loop thread.
function(construe_wasm_node_program target)
  target_link_options(${target} PRIVATE
    -sENVIRONMENT=node,worker -sNODERAWFS=1 -sEXIT_RUNTIME=1 -sPROXY_TO_PTHREAD=1
    -sALLOW_MEMORY_GROWTH=1 -sMAXIMUM_MEMORY=4GB -sSTACK_SIZE=8MB -sDEFAULT_PTHREAD_STACK_SIZE=8MB
    -sPTHREAD_POOL_SIZE=4)
endfunction()
