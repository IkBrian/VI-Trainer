@echo off
rem Builds build\VITrainer.dll (copy it to VODKA\mods), build\selftest.exe and build\preview.exe
setlocal
rem find the newest Visual Studio (or Build Tools) with the C++ tools
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR (echo Install Visual Studio or Build Tools with "Desktop development with C++". & exit /b 1)
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist third_party\imgui\imgui.cpp (echo Dear ImGui is missing: run "git submodule update --init". & exit /b 1)
if not exist build\obj mkdir build\obj
set IMGUI=third_party\imgui
set FLAGS=/nologo /std:c++20 /O2 /EHsc /MT /DUNICODE /D_UNICODE /DNOMINMAX /utf-8 /Fobuild\obj\ /Isrc /I%IMGUI% /I%IMGUI%\backends
set IMGUI_SRC=%IMGUI%\imgui.cpp %IMGUI%\imgui_draw.cpp %IMGUI%\imgui_tables.cpp %IMGUI%\imgui_widgets.cpp %IMGUI%\backends\imgui_impl_win32.cpp %IMGUI%\backends\imgui_impl_dx11.cpp
set LIBS=user32.lib gdi32.lib d3d11.lib dxgi.lib dwmapi.lib shell32.lib d3dcompiler.lib
cl %FLAGS% /W4 /wd4324 /c src\dllmain.cpp src\ui.cpp src\features.cpp src\runtime.cpp src\preview.cpp src\selftest.cpp || exit /b 1
cl %FLAGS% /c %IMGUI_SRC% || exit /b 1
set OBJ=build\obj
set IMGUI_OBJ=%OBJ%\imgui.obj %OBJ%\imgui_draw.obj %OBJ%\imgui_tables.obj %OBJ%\imgui_widgets.obj %OBJ%\imgui_impl_win32.obj %OBJ%\imgui_impl_dx11.obj
link /nologo /DLL /OUT:build\VITrainer.dll %OBJ%\dllmain.obj %OBJ%\ui.obj %OBJ%\features.obj %OBJ%\runtime.obj %IMGUI_OBJ% %LIBS% || exit /b 1
link /nologo /SUBSYSTEM:WINDOWS /OUT:build\preview.exe %OBJ%\preview.obj %OBJ%\ui.obj %OBJ%\features.obj %OBJ%\runtime.obj %IMGUI_OBJ% %LIBS% || exit /b 1
link /nologo /SUBSYSTEM:CONSOLE /OUT:build\selftest.exe %OBJ%\selftest.obj %OBJ%\runtime.obj user32.lib || exit /b 1
echo Built build\VITrainer.dll, build\selftest.exe and build\preview.exe
