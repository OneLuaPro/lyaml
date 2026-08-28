# MIT License
#
# Copyright (c) 2026 The OneLuaPro project authors
#
# Permission is hereby granted, free of charge, to any person obtaining a copy of
# this software and associated documentation files (the "Software"), to deal in 
# the Software without restriction, including without limitation the rights to 
# use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
# the Software, and to permit persons to whom the Software is furnished to do so,
# subject to the following conditions:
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
#
# ------------------------------------------------------------------------------
# CMake for lyaml
# ------------------------------------------------------------------------------

# ------------------------------------------------------------------------------
# General definitions
cmake_minimum_required(VERSION 3.23 FATAL_ERROR)

# ------------------------------------------------------------------------------
# find liblua installation and version info
if(NOT LUA_HINTS)
  if(WIN32)
    set(LUA_HINTS "c:/Apps")
  endif()
endif()
find_package(liblua REQUIRED CONFIG HINTS ${LUA_HINTS})
if(liblua_FOUND)
  message(STATUS "liblua version        : ${liblua_VERSION}")
  message(STATUS "liblua install prefix : ${LIBLUA_INSTALLDIR}")
  message(STATUS "liblua include dir    : ${LIBLUA_INCLUDEDIR}")
  message(STATUS "liblua lib dir        : ${LIBLUA_LIBDIR}")
else()
  message(FATAL_ERROR "Unable to find liblua version ${liblua_VERSION}.")
endif()
# Note: liblua_VERSION is set by find_package() directly. LIBLUA_INSTALLDIR,
# LIBLUA_INCLUDEDIR and LIBLUA_LIBDIR are set by libluaConfigVersion.cmake in
# <prefix>/share/cmake/liblua.

# ------------------------------------------------------------------------------
# Installation prefix directory - automatically set from find_package()
# Needs to be defined before project definition statement - for whatever reason
if(NOT CMAKE_INSTALL_PREFIX)
  set(CMAKE_INSTALL_PREFIX ${LIBLUA_INSTALLDIR})
endif()

# ------------------------------------------------------------------------------
# Project defintion
project(lyaml C)

# ------------------------------------------------------------------------------
# Other settings
set(CMAKE_VERBOSE_MAKEFILE ON)

# ------------------------------------------------------------------------------
# Setup GNU-alike installatin directories
include (GNUInstallDirs)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/${CMAKE_INSTALL_BINDIR})
set(INSTALL_LIBDIR
  ${CMAKE_INSTALL_LIBDIR} CACHE PATH "Installation directory for libraries")
set(INSTALL_BINDIR
  ${CMAKE_INSTALL_BINDIR} CACHE PATH "Installation directory for executables")
set(INSTALL_INCLUDEDIR
  ${CMAKE_INSTALL_INCLUDEDIR} CACHE PATH "Installation directory for header files")
set(INSTALL_DOCDIR
  ${CMAKE_INSTALL_DOCDIR} CACHE PATH "Installation directory for documentation")
set(INSTALL_MANDIR
  ${CMAKE_INSTALL_MANDIR} CACHE PATH "Installation directory for manpages")
set(INSTALL_DATAROOTDIR
  ${CMAKE_INSTALL_DATAROOTDIR} CACHE PATH "Installation directory for data")
# Lua-specific installation dirs
set(INSTALL_TOP_CDIR
  ${INSTALL_LIBDIR}/lua/${liblua_VERSION_MAJOR}.${liblua_VERSION_MINOR})
set(INSTALL_TOP_LDIR
  ${INSTALL_DATAROOTDIR}/lua/${liblua_VERSION_MAJOR}.${liblua_VERSION_MINOR})

# ------------------------------------------------------------------------------
# Extract version info from ext/yaml/yaml.c
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/ext/yaml/yaml.c" YAML_C_CONTENT)
if(YAML_C_CONTENT MATCHES
    "#define[ \t]+MYVERSION[ \t]+MYNAME[ \t]+\"([ \t]*([0-9]+\\.[0-9]+\\.[0-9]+))\"")
  set(version "${CMAKE_MATCH_2}")
  set(package ${PROJECT_NAME})
  message(STATUS "Extracted lyaml version from yaml.c: ${version}")
else()
  message(FATAL_ERROR "Could not extract version from yaml.c!")
endif()

# ------------------------------------------------------------------------------
# Create config file for ldoc
configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/build-aux/config.ld.in"
  "${CMAKE_CURRENT_BINARY_DIR}/config.ld"
)

# ------------------------------------------------------------------------------
# lyaml core DLL
add_library(lyaml SHARED)
# setup lua include directory
target_include_directories(lyaml PRIVATE ${LIBLUA_INCLUDEDIR})
# plattform-independend sources
target_sources(lyaml PRIVATE
  "ext/yaml/emitter.c"
  "ext/yaml/parser.c"
  "ext/yaml/scanner.c"
  "ext/yaml/yaml.c"
)
# setup platform-specific sources, compile and linker options
if(WIN32 AND NOT MinGW)
  # Important definitions for DLL and symbol export
  target_compile_definitions(lyaml PRIVATE
    LUA_BUILD_AS_DLL LUA_LIB
    _WINDLL _WIN32 _CRT_SECURE_NO_WARNINGS
    _CRT_NONSTDC_NO_DEPRECATE
    YAML_DECLARE_STATIC
  )
  if(CMAKE_C_COMPILER_ID MATCHES "IntelLLVM")
    target_compile_options(lyaml PRIVATE "/clang:-Wno-string-plus-int")
  endif()
  # set deviating library output name
  set_target_properties(lyaml PROPERTIES PREFIX "")
  set_target_properties(lyaml PROPERTIES OUTPUT_NAME yaml)
  # We silently assume libyaml headers and static lib available
  target_link_directories(lyaml PRIVATE ${LIBLUA_LIBDIR})
  target_link_libraries(lyaml PRIVATE liblua yaml)
else()
  message(FATAL_ERROR "Not yet fully implemented.")
endif()
# Install
install(TARGETS lyaml RUNTIME DESTINATION ${INSTALL_TOP_CDIR})

# ------------------------------------------------------------------------------
# Create docs with ldoc from CMAKE_INSTALL_PREFIX
set(LDOC_EXE "${CMAKE_INSTALL_PREFIX}/bin/ldoc.exe")
set(DOC_INST_DIR "${CMAKE_CURRENT_BINARY_DIR}/doc")
add_custom_target(docs
  COMMENT "Generate documentation ..."
  WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
  COMMAND ${LDOC_EXE} .
)
add_dependencies(lyaml docs)

# ------------------------------------------------------------------------------
# Install Lua files belonging to lyaml Lua extension
install(
  DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/lib/lyaml/"
  DESTINATION "${INSTALL_TOP_LDIR}/lyaml"
  FILES_MATCHING
  PATTERN "*.lua"
)
# Install generated documentation
install(
  DIRECTORY ${DOC_INST_DIR}/
  DESTINATION ${INSTALL_DOCDIR}
)
# Install busted test suite
install(
  FILES "${CMAKE_CURRENT_SOURCE_DIR}/spec/lyaml_spec.lua"
  "${CMAKE_CURRENT_SOURCE_DIR}/spec/README.txt"
  DESTINATION "${INSTALL_DOCDIR}/spec"
)
# Install README
install(
  FILES "${CMAKE_CURRENT_SOURCE_DIR}/spec/README.txt"
  DESTINATION "${INSTALL_DOCDIR}"
)
# ------------------------------------------------------------------------------
