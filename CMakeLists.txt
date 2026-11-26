cmake_minimum_required(VERSION 3.16)
project(OpenGL_RobotPlanet LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(OpenGL_RobotPlanet src/main.cpp)

find_package(OpenGL REQUIRED)
find_package(GLUT QUIET)

target_link_libraries(OpenGL_RobotPlanet PRIVATE OpenGL::GL OpenGL::GLU)

if(WIN32)
    target_link_libraries(OpenGL_RobotPlanet PRIVATE winmm)
endif()

if(MSVC AND GLUT_FOUND)
    string(TOLOWER "${GLUT_INCLUDE_DIR}" GLUT_INCLUDE_DIR_LOWER)
    string(TOLOWER "${GLUT_LIBRARIES}" GLUT_LIBRARIES_LOWER)
    if(GLUT_INCLUDE_DIR_LOWER MATCHES "msys|mingw" OR GLUT_LIBRARIES_LOWER MATCHES "msys|mingw|\\.a")
        message(STATUS "Ignoring MSYS/MinGW FreeGLUT for MSVC; using Win32 OpenGL fallback.")
        set(GLUT_FOUND FALSE)
    endif()
endif()

if(GLUT_FOUND)
    target_compile_definitions(OpenGL_RobotPlanet PRIVATE ROBOTPLANET_USE_GLUT=1)
    target_include_directories(OpenGL_RobotPlanet PRIVATE ${GLUT_INCLUDE_DIR})
    target_link_libraries(OpenGL_RobotPlanet PRIVATE ${GLUT_LIBRARIES})
else()
    if(WIN32)
        target_compile_definitions(OpenGL_RobotPlanet PRIVATE ROBOTPLANET_WIN32_FALLBACK=1)
        target_link_libraries(OpenGL_RobotPlanet PRIVATE gdi32 user32)
    else()
        message(FATAL_ERROR "GLUT/freeglut was not found. Install freeglut or build on Windows with the included Win32 OpenGL fallback.")
    endif()
endif()
