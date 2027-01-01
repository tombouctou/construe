# SPDX-License-Identifier: AGPL-3.0-only
# Part of the WebAssembly port of construe (fork). See LICENSE.

# The same flags must be used for the vcpkg libraries (tools/wasm/triplets) and for Qt for WebAssembly.
add_compile_options(-pthread -fwasm-exceptions -ffp-contract=off)
add_link_options(-pthread -fwasm-exceptions)

# The link optimises the whole program again, which is most of the time of a build after an edit. For daily work it can be
# cheaper; the objects are compiled as always. Empty: as the build type says (the presets of a release).
set(CONSTRUE_WASM_LINK "" CACHE STRING "Optimisation of the WebAssembly link only: O0, O1, O2, O3; empty - of the build type")
if(CONSTRUE_WASM_LINK)
  if(NOT CONSTRUE_WASM_LINK MATCHES "^O[0-3]$")
    message(FATAL_ERROR "CONSTRUE_WASM_LINK: O0, O1, O2 or O3, not ${CONSTRUE_WASM_LINK}")
  endif()
  add_link_options(-${CONSTRUE_WASM_LINK} --profiling-funcs)  # the last -O counts; names of functions in stacks
endif()

# A console program run by Node: files of the host, main() outside the event loop thread.
function(construe_wasm_node_program target)
  target_link_options(${target} PRIVATE
    -sENVIRONMENT=node,worker -sNODERAWFS=1 -sEXIT_RUNTIME=1 -sPROXY_TO_PTHREAD=1
    -sALLOW_MEMORY_GROWTH=1 -sMAXIMUM_MEMORY=4GB -sSTACK_SIZE=8MB -sDEFAULT_PTHREAD_STACK_SIZE=8MB
    -sPTHREAD_POOL_SIZE=4)
endfunction()

# The api_* modules add their commands to the catalog of the agents when they are loaded. As static libraries they would
# lose this code, because nothing refers to it: they are linked whole.
set(CMAKE_LINK_LIBRARY_USING_construe_whole "LINKER:--whole-archive" "<LINK_ITEM>" "LINKER:--no-whole-archive")
set(CMAKE_LINK_LIBRARY_USING_construe_whole_SUPPORTED TRUE)
function(construe_whole_modules target)
  get_property(_modules GLOBAL PROPERTY CONSTRUE_WHOLE_MODULES)
  foreach(_module IN LISTS _modules)
    set_property(TARGET ${target} PROPERTY LINK_LIBRARY_OVERRIDE_${_module} construe_whole)
  endforeach()
endfunction()

# The program with the Qt interface: a page. The files of the program (cmake/../tools/program_files.cmake) are packed
# into construe.data and are in the root of the file system there, see executableDirectory().
function(construe_wasm_page target)
  construe_whole_modules(${target})
  # A new thread needs the event loop of the page, which may be waiting for that thread: they are made in advance.
  set_target_properties(${target} PROPERTIES QT_WASM_PTHREAD_POOL_SIZE 32 QT_WASM_INITIAL_MEMORY 256MB)
  target_link_options(${target} PRIVATE -sDEFAULT_PTHREAD_STACK_SIZE=8MB -sSTACK_SIZE=8MB
    "SHELL:--pre-js ${PROJECT_SOURCE_DIR}/tools/wasm/page_pre.js" -lidbfs.js
    "SHELL:--preload-file ${PROJECT_SOURCE_DIR}/assets@/assets")
endfunction()
