# Inject the matching GCC LTO aware archive utilities after project() has
# initialized CMake's compiler defaults. build_libjpeg.ps1 sets these vars.
if(DEFINED ENV{FASTJPEG_AR} AND NOT "$ENV{FASTJPEG_AR}" STREQUAL "")
  set(CMAKE_AR "$ENV{FASTJPEG_AR}")
endif()
if(DEFINED ENV{FASTJPEG_RANLIB} AND NOT "$ENV{FASTJPEG_RANLIB}" STREQUAL "")
  set(CMAKE_RANLIB "$ENV{FASTJPEG_RANLIB}")
endif()

if(CMAKE_AR MATCHES "gcc-ar")
  set(CMAKE_C_ARCHIVE_CREATE "<CMAKE_AR> qc <TARGET> <LINK_FLAGS> <OBJECTS>")
  set(CMAKE_C_ARCHIVE_FINISH "<CMAKE_RANLIB> <TARGET>")
endif()
