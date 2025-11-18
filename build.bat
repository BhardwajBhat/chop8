@echo off

REM Set project root
set PROJECT_DIR=%~dp0

REM Set up compiler
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x64

REM Create build folder if it doesn't exist
if not exist "%PROJECT_DIR%build" mkdir "%PROJECT_DIR%build"

REM Enter build folder
pushd "%PROJECT_DIR%build"

set INCLUDE_DIR=%PROJECT_DIR%raylib\include
set LIB_DIR=%PROJECT_DIR%raylib\lib

cl /nologo /I "%INCLUDE_DIR%" /MD /Zi /W3 /Od /c "%PROJECT_DIR%main.c" /Fo"main.obj"
if ERRORLEVEL 1 goto :error

link /nologo main.obj /LIBPATH:"%LIB_DIR%" raylib.lib opengl32.lib gdi32.lib winmm.lib kernel32.lib user32.lib shell32.lib /DEBUG /PDB:"chip8.pdb" /OUT:"chip8.exe"
if ERRORLEVEL 1 goto :error

echo.
echo Build successful: opening debugger now
start raddbg

REM Return to original directory
popd
goto :eof

:error
echo.
echo Build failed.
popd
pause
