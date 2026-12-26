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

# The program with the Qt interface: a page. The files of the program (cmake/../tools/program_files.cmake) are packed
# into construe.data and are in the root of the file system there, see executableDirectory().
function(construe_wasm_page target)
  # A new thread needs the event loop of the page, which may be waiting for that thread: they are made in advance.
  set_target_properties(${target} PROPERTIES QT_WASM_PTHREAD_POOL_SIZE 16 QT_WASM_INITIAL_MEMORY 256MB)
  target_link_options(${target} PRIVATE -sDEFAULT_PTHREAD_STACK_SIZE=8MB -sSTACK_SIZE=8MB
    "SHELL:--preload-file ${PROJECT_SOURCE_DIR}/assets@/assets")
endfunction()
