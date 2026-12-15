@echo off
setlocal EnableExtensions

cd /d "%~dp0"

set "CLICKED=0"
echo %cmdcmdline% | find /i "%~nx0" >nul
if not errorlevel 1 set "CLICKED=1"

set "FORCE_REBUILD=0"
set "APP_ARGS="

:parse_args
if "%~1"=="" goto :args_done
if /i "%~1"=="--rebuild" (
    set "FORCE_REBUILD=1"
) else (
    set "APP_ARGS=%APP_ARGS% "%~1""
)
shift
goto :parse_args
:args_done

set "EXE="
if "%FORCE_REBUILD%"=="0" (
    if exist "build\shopping_cart.exe" (
        set "EXE=build\shopping_cart.exe"
    ) else if exist "build_cmake\Release\shopping_cart.exe" (
        set "EXE=build_cmake\Release\shopping_cart.exe"
    ) else if exist "build_cmake\shopping_cart.exe" (
        set "EXE=build_cmake\shopping_cart.exe"
    ) else if exist "build_cmake\Debug\shopping_cart.exe" (
        set "EXE=build_cmake\Debug\shopping_cart.exe"
    )
)

if defined EXE goto :run_app

set "SRCS=src\main.cpp src\dataset.cpp src\greedy_solver.cpp src\dp_solver.cpp src\bnb_solver.cpp src\graph_solver.cpp src\benchmark.cpp"

where g++ >nul 2>&1
if not errorlevel 1 (
    echo Building Shopping Cart Optimizer with g++...
    if not exist "build" mkdir "build"
    g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude %SRCS% -o build\shopping_cart.exe
    if errorlevel 1 goto :build_failed
    set "EXE=build\shopping_cart.exe"
    goto :run_app
)

where cmake >nul 2>&1
if not errorlevel 1 (
    echo Building Shopping Cart Optimizer with CMake...
    cmake -S . -B build_cmake >nul 2>&1
    if errorlevel 1 (
        if exist "build_cmake\CMakeCache.txt" (
            rmdir /s /q "build_cmake"
            cmake -S . -B build_cmake
            if errorlevel 1 goto :build_failed
        ) else (
            cmake -S . -B build_cmake
            goto :build_failed
        )
    )
    cmake --build build_cmake --config Release
    if errorlevel 1 goto :build_failed
    if exist "build_cmake\Release\shopping_cart.exe" (
        set "EXE=build_cmake\Release\shopping_cart.exe"
    ) else if exist "build_cmake\shopping_cart.exe" (
        set "EXE=build_cmake\shopping_cart.exe"
    ) else (
        goto :build_failed
    )
    goto :run_app
)

where cl >nul 2>&1
if not errorlevel 1 (
    echo Building Shopping Cart Optimizer with MSVC cl...
    if not exist "build" mkdir "build"
    cl /nologo /std:c++17 /O2 /EHsc /Iinclude /Fe:build\shopping_cart.exe /Fo:build\ %SRCS%
    if errorlevel 1 goto :build_failed
    set "EXE=build\shopping_cart.exe"
    goto :run_app
)

echo.
echo Error: No C++17 compiler found ^(g++, cmake, or cl^).
echo To build on Windows, install one of:
echo   - MinGW-w64 / MSYS2 / WinLibs ^(provides g++^)
echo   - Visual Studio Build Tools or CMake
echo.
if "%CLICKED%"=="1" pause
exit /b 1

:build_failed
echo.
echo Build failed. Please check the compiler output above.
if "%CLICKED%"=="1" pause
exit /b 1

:run_app
"%EXE%"%APP_ARGS%
set "EXIT_CODE=%ERRORLEVEL%"
if not "%EXIT_CODE%"=="0" (
    echo.
    echo Application exited with error code %EXIT_CODE%.
    if "%CLICKED%"=="1" pause
)
exit /b %EXIT_CODE%
