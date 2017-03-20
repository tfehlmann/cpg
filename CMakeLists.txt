# HOW TO USE
# pass the needed compiler if necessary with -DCMAKE_C_COMPILER=/opt/gcc-4.9/bin/gcc -DCMAKE_CXX_COMPILER=/opt/gcc-4.9/bin/g++
# The minimum required version of cmake
cmake_minimum_required(VERSION 2.8)

# The name of the project
project(cpg)

# Use Debug as default build
if(NOT DEFINED CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Debug)
endif()

#configure static linking
option(BUILD_SHARED_LIBS "Build a shared (ON) or static (OFF) executable" ON)
option(USE_LIBCPP "Use libc++ instead of libstdc++" OFF)
option(USE_CXXABI "Use cxxabi for clang" OFF)

if(NOT ${BUILD_SHARED_LIBS})
  #disable -rdynamic
  set(CMAKE_SHARED_LIBRARY_LINK_CXX_FLAGS "")
  set(CMAKE_SHARED_LIBRARY_LINK_C_FLAGS "")
  # prefer static libraries
  if(WIN32)
    set(CMAKE_FIND_LIBRARY_SUFFIXES .lib .a ${CMAKE_FIND_LIBRARY_SUFFIXES})
  ELSE(WIN32)
    set(CMAKE_FIND_LIBRARY_SUFFIXES .a ${CMAKE_FIND_LIBRARY_SUFFIXES})
  endif(WIN32)
endif()

# Install rpath settings
# use, i.e. don't skip the full RPATH for the build tree
set(CMAKE_SKIP_BUILD_RPATH  FALSE)

# when building, don't use the install RPATH already
# (but later on when installing)
set(CMAKE_BUILD_WITH_INSTALL_RPATH FALSE)

# add the automatically determined parts of the RPATH
# which point to directories outside the build tree to the install RPATH
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)

# the RPATH to be used when installing, but only if it's not a system directory
list(FIND CMAKE_PLATFORM_IMPLICIT_LINK_DIRECTORIES "${CMAKE_INSTALL_PREFIX}/lib" isSystemDir)
if("${isSystemDir}" STREQUAL "-1")
   set(CMAKE_INSTALL_RPATH "$ORIGIN/../lib")
endif("${isSystemDir}" STREQUAL "-1")

# include compiler specific additional flags (e.g. {GCC,CLANG,MSVC}_CXX_FLAGS_{DEBUG,RELWITHDEBINFO,RELEASE})
include("${PROJECT_SOURCE_DIR}/CMake/GlobalCompilerFlags.cmake")

include(ExternalProject)
#include("${PROJECT_SOURCE_DIR}/CMake/External_cppformat.cmake")


if(__COMPILER_GNU AND NOT "${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang") # GCC, MINGW
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++14")
        set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} ${GCC_CXX_FLAGS_DEBUG}")
        set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO} -pipe -march=native")
        set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -pipe -march=native")
        if(NOT ${BUILD_SHARED_LIBS})
          set(CMAKE_EXE_LINKER_FLAGS "-static")
          #set(CMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO "-static-libasan")
        endif()
        # needed for std::to_string
        if(${CMAKE_SYSTEM_NAME} MATCHES "FreeBSD")
            add_definitions(-D_GLIBCXX_USE_C99 -D_GLIBCXX_USE_C99_MATH -D_GLIBCXX_USE_C99_MATH_TR1)
        endif()
endif()

if("${CMAKE_CXX_COMPILER_ID}" STREQUAL "Clang")
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++14")
        if(${USE_LIBCPP})
            set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -stdlib=libc++")
        else()
            set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -stdlib=libstdc++")
        endif()
        set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} ${CLANG_CXX_FLAGS_DEBUG}")
        set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -pipe -march=native")
        if(NOT ${BUILD_SHARED_LIBS})
          set(CMAKE_EXE_LINKER_FLAGS "-static")
        endif()
endif()

if(MSVC)
        set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} ${MSVC_CXX_DEBUG_FLAGS}")
        set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} ${MSVC_CXX_RELEASE_FLAGS}")
endif()

if(WIN32)
add_definitions(-D_WIN32_WINNT=0x0601)
endif()

include_directories(include)
# add the executable
add_executable(${PROJECT_NAME}_tests test.cpp include/cpg/cpg.hpp)

set(COMMON_LIBS)
# link with libraries
if(NOT WIN32)
        if(${CMAKE_SYSTEM_NAME} MATCHES "Linux" AND ${USE_CXXABI})
            set(COMMON_LIBS "c++abi ${COMMON_LIBS}")
        endif()
        target_link_libraries(${PROJECT_NAME}_tests)
else()
    target_link_libraries(${PROJECT_NAME}_tests)
endif()

