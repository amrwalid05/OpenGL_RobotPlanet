@echo off
setlocal
cd /d "%~dp0"

echo Configuring Robot Planet OpenGL build...
where g++.exe >nul 2>&1 || goto :visual_studio
where ninja.exe >nul 2>&1 || goto :visual_studio
set "build_dir=build\mingw"
cmake -S . -B "%build_dir%" -G Ninja -DCMAKE_CXX_COMPILER=g++.exe -DCMAKE_BUILD_TYPE=Release "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=%CD%\build\Release"
goto :configured

:visual_studio
set "build_dir=build"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64

:configured
if errorlevel 1 (
    echo CMake configure failed.
    exit /b 1
)

echo Building Robot Planet OpenGL game...
cmake --build "%build_dir%" --config Release
if errorlevel 1 (
    echo Build failed.
    exit /b 1
)

echo.
echo Build complete.
echo Run:
echo build\Release\OpenGL_RobotPlanet.exe
endlocal
