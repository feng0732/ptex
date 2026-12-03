# Install script for directory: /srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/ptex

# Set the install prefix
if(NOT DEFINED CMAKE_INSTALL_PREFIX)
  set(CMAKE_INSTALL_PREFIX "/usr/local")
endif()
string(REGEX REPLACE "/$" "" CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

# Set the install configuration name.
if(NOT DEFINED CMAKE_INSTALL_CONFIG_NAME)
  if(BUILD_TYPE)
    string(REGEX REPLACE "^[^A-Za-z0-9_]+" ""
           CMAKE_INSTALL_CONFIG_NAME "${BUILD_TYPE}")
  else()
    set(CMAKE_INSTALL_CONFIG_NAME "Debug")
  endif()
  message(STATUS "Install configuration: \"${CMAKE_INSTALL_CONFIG_NAME}\"")
endif()

# Set the component getting installed.
if(NOT CMAKE_INSTALL_COMPONENT)
  if(COMPONENT)
    message(STATUS "Install component: \"${COMPONENT}\"")
    set(CMAKE_INSTALL_COMPONENT "${COMPONENT}")
  else()
    set(CMAKE_INSTALL_COMPONENT)
  endif()
endif()

# Install shared libraries without execute permission?
if(NOT DEFINED CMAKE_INSTALL_SO_NO_EXE)
  set(CMAKE_INSTALL_SO_NO_EXE "1")
endif()

# Is this installation the result of a crosscompile?
if(NOT DEFINED CMAKE_CROSSCOMPILING)
  set(CMAKE_CROSSCOMPILING "FALSE")
endif()

# Set default install directory permissions.
if(NOT DEFINED CMAKE_OBJDUMP)
  set(CMAKE_OBJDUMP "/usr/bin/objdump")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Unspecified" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib" TYPE STATIC_LIBRARY MESSAGE_LAZY FILES "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/build-asan/src/ptex/libPtex.a")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Unspecified" OR NOT CMAKE_INSTALL_COMPONENT)
  include("/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/build-asan/src/ptex/CMakeFiles/Ptex_static.dir/install-cxx-module-bmi-Debug.cmake" OPTIONAL)
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "devel" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include" TYPE FILE MESSAGE_LAZY FILES
    "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/ptex/PtexExports.h"
    "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/ptex/PtexHalf.h"
    "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/ptex/PtexInt.h"
    "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/ptex/PtexPlatform.h"
    "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/ptex/Ptexture.h"
    "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/ptex/PtexUtils.h"
    "/srv/fb2/feng0732/0362-ptex-7-bc92c4e9/src/ptex/PtexVersion.h"
    )
endif()

