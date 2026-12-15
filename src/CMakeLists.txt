# MIT License
#
# Copyright (c) 2027 Cabbagelang Studio
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

cmake_minimum_required(VERSION 3.10)

project(Cabbagelang C CXX)

string(TIMESTAMP COMPILE_DATE "%Y-%m-%d")
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/configure/CompileDate.h.in
    ${CMAKE_CURRENT_SOURCE_DIR}/configure/CompileDate.h
    NEWLINE_STYLE LF
)

set(LLVM_TARGET_COMPONENTS
    AArch64
    ARM
    BPF
    NVPTX
    RISCV
    WebAssembly
    X86
    M68k
    Xtensa
)

if(WIN32)
    list(REMOVE_ITEM LLVM_TARGET_COMPONENTS M68k Xtensa)
    set(LLVM_TARGET_COMPONENTS X86)
    add_definitions(-DCBG_HOST_TARGET_ONLY)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED True)

set(LLVM_USE_STATIC_LIBS ON)
if(NOT WIN32)
    set(CMAKE_FIND_LIBRARY_SUFFIXES ".a")
endif()
if(WIN32 AND NOT TARGET LibXml2::LibXml2)
    find_package(LibXml2 QUIET)
    if(NOT TARGET LibXml2::LibXml2)
        add_library(LibXml2::LibXml2 INTERFACE IMPORTED)
    endif()
endif()

find_package(LLVM REQUIRED CONFIG)
find_package(LLD REQUIRED CONFIG)

if(WIN32)
    set(CBG_MINGW_PREFIX "" CACHE PATH "MinGW-w64 prefix: the directory that holds bin/gcc.exe")
    if(NOT CBG_MINGW_PREFIX AND DEFINED ENV{CABBAGELANG_MINGW})
        set(CBG_MINGW_PREFIX "$ENV{CABBAGELANG_MINGW}")
    endif()
    if(NOT CBG_MINGW_PREFIX)
        foreach(candidate "C:/msys64/mingw64" "C:/MinGW64" "C:/mingw64" "C:/mingw" "D:/MinGW64" "D:/msys64/mingw64" "D:/mingw64")
            if(NOT CBG_MINGW_PREFIX AND EXISTS "${candidate}/bin/gcc.exe")
                set(CBG_MINGW_PREFIX "${candidate}")
            endif()
        endforeach()
    endif()
    if(NOT CBG_MINGW_PREFIX OR NOT EXISTS "${CBG_MINGW_PREFIX}/bin/gcc.exe")
        message(FATAL_ERROR "MinGW-w64 is required on Windows: it builds libcabbagelang_gc.a and links every generated program. Set CBG_MINGW_PREFIX to the prefix that holds bin/gcc.exe (or the CABBAGELANG_MINGW environment variable).")
    endif()
    set(CBG_CC "${CBG_MINGW_PREFIX}/bin/gcc.exe")
    set(CBG_AR "${CBG_MINGW_PREFIX}/bin/ar.exe")
    find_path(FFI_INCLUDE_DIR ffi.h PATHS "${CBG_MINGW_PREFIX}/opt/include" "${CBG_MINGW_PREFIX}/include" NO_DEFAULT_PATH)
    find_file(FFI_LIBRARY NAMES libffi.dll.a libffi.a PATHS "${CBG_MINGW_PREFIX}/opt/lib" "${CBG_MINGW_PREFIX}/lib" NO_DEFAULT_PATH)
else()
    find_path(FFI_INCLUDE_DIR ffi.h PATH_SUFFIXES x86_64-linux-gnu aarch64-linux-gnu)
    find_library(FFI_LIBRARY NAMES ffi)
endif()
if(NOT FFI_INCLUDE_DIR OR NOT FFI_LIBRARY)
    message(FATAL_ERROR "libffi development files are required (ffi.h and libffi). Install libffi-dev, or on Windows set CBG_MINGW_PREFIX / CABBAGELANG_FFI_DIR to the prefix that holds include/ffi.h and lib/libffi.dll.a. FFI_INCLUDE_DIR and FFI_LIBRARY can also be set by hand.")
endif()
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/configure/UnsafeFFI.h.in
    ${CMAKE_CURRENT_SOURCE_DIR}/configure/UnsafeFFI.h
    @ONLY
    NEWLINE_STYLE LF
)

if(MSVC)
    set(CMAKE_CXX_FLAGS_RELEASE "/O2 /MT /GL /W0")
    set(CMAKE_EXE_LINKER_FLAGS "/LTCG /INCREMENTAL:NO /DEBUG:NONE")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(CMAKE_CXX_FLAGS_RELEASE "-O3")
    set(CMAKE_EXE_LINKER_FLAGS "")
    set(CMAKE_BUILD_TYPE Release)
endif()

message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
message(STATUS "LLVM include dir: ${LLVM_INCLUDE_DIRS}")
message(STATUS "LLVM definitions: ${LLVM_DEFINITIONS}")
message(STATUS "Release Compiler flags: ${CMAKE_CXX_FLAGS_RELEASE}")
message(STATUS "Release Linker flags: ${CMAKE_EXE_LINKER_FLAGS}")

include_directories(${CMAKE_SOURCE_DIR}/include)
include_directories(${CMAKE_SOURCE_DIR}/lib/include)
include_directories(${CMAKE_SOURCE_DIR}/configure)

include_directories(${LLVM_INCLUDE_DIRS} SYSTEM)
include_directories(${LLD_INCLUDE_DIRS} SYSTEM)
llvm_map_components_to_libnames(llvm_libs core support irreader passes ipo ${LLVM_TARGET_COMPONENTS})
message(STATUS "llvm_libs: ${llvm_libs}")
if(WIN32)
    list(REMOVE_ITEM LLD_EXPORTED_TARGETS lld)
endif()
message(STATUS "lld_libs:" ${LLD_EXPORTED_TARGETS})

set(SOURCES
    Main.cc
    cache/Cache.cc
    log/log.cc
    log/colorize.cc
    utils/exceptions.cc
    utils/str_handle.cc
    utils/debug.cc
    utils/init.cc
    utils/ini.cc
    utils/options.cc
    utils/paths.cc
    symbols/ClassNames.cc
    symbols/Value.cc
    lexer/Token.cc
    lexer/Lexer.cc
    parser/Ast.cc
    parser/Parser.cc
    codegen/CodeGen.cc
    codegen/ClassMem.cc
    codegen/Function.cc
    codegen/WriteBarrier.cc
    args/Args.cc
    compiler/Compiler.cc
    linker/LibcDetector.cc
    linker/Linker.cc

    Cabbagelang/Class.cc
    Cabbagelang/cast.cc
    Cabbagelang/Exception.cc
    Cabbagelang/String.cc
    Cabbagelang/Unsafe.cc
    Cabbagelang/Refer.cc
    Cabbagelang/Array.cc
    Cabbagelang/Iterator.cc
    Cabbagelang/Generic.cc
    Cabbagelang/Function.cc
    Cabbagelang/Types.cc
    Cabbagelang/System.cc
)

set(GC_SOURCE
    Cabbagelang/gc.c
    Cabbagelang/SystemRuntime.c
    Cabbagelang/UnsafeRuntime.c
)

add_executable(cabbage ${SOURCES})

if(WIN32)
    set(GC_OBJECTS "")
    foreach(gc_source ${GC_SOURCE})
        get_filename_component(gc_name ${gc_source} NAME_WE)
        set(gc_object "${CMAKE_BINARY_DIR}/gcobj/${gc_name}.o")
        add_custom_command(
            OUTPUT "${gc_object}"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/gcobj"
            COMMAND "${CBG_CC}" -c -std=gnu11 -O2 -pthread
                    -I "${CMAKE_SOURCE_DIR}/include" -I "${FFI_INCLUDE_DIR}"
                    -o "${gc_object}" "${CMAKE_CURRENT_SOURCE_DIR}/${gc_source}"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${gc_source}"
            COMMENT "Building ${gc_name}.o with MinGW-w64"
            VERBATIM)
        list(APPEND GC_OBJECTS "${gc_object}")
    endforeach()
    add_custom_command(
        OUTPUT "${CMAKE_BINARY_DIR}/libcabbagelang_gc.a"
        COMMAND "${CBG_AR}" rcs "${CMAKE_BINARY_DIR}/libcabbagelang_gc.a" ${GC_OBJECTS}
        DEPENDS ${GC_OBJECTS}
        COMMENT "Archiving libcabbagelang_gc.a"
        VERBATIM)
    add_custom_target(cabbagelang_gc ALL DEPENDS "${CMAKE_BINARY_DIR}/libcabbagelang_gc.a")
    add_dependencies(cabbage cabbagelang_gc)
else()
    add_library(cabbagelang_gc STATIC ${GC_SOURCE})
    target_include_directories(cabbagelang_gc PRIVATE ${FFI_INCLUDE_DIR} ${CMAKE_SOURCE_DIR}/include)
    target_link_libraries(cabbagelang_gc PUBLIC ${FFI_LIBRARY})
    add_dependencies(cabbage cabbagelang_gc)
endif()

target_link_libraries(cabbage ${llvm_libs})
target_link_libraries(cabbage ${LLD_EXPORTED_TARGETS})
if(WIN32)
    target_link_libraries(cabbage shell32)
endif()
add_definitions(${LLVM_DEFINITIONS})

add_custom_command(TARGET cabbage POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
    $<TARGET_FILE:cabbage>
    ${CMAKE_BINARY_DIR}/../${OUTPUT_NAME}
)

if(WIN32)
    add_custom_command(TARGET cabbage POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy
        "${CMAKE_BINARY_DIR}/libcabbagelang_gc.a"
        ${CMAKE_BINARY_DIR}/../
    )
else()
    add_custom_command(TARGET cabbage POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy
        $<TARGET_FILE:cabbagelang_gc>
        ${CMAKE_BINARY_DIR}/../
    )
endif()
