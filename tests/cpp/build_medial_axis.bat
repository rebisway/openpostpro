@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist "%~dp0obj" mkdir "%~dp0obj"
set SRC=%~dp0..\..\openpostpro\src
cl /nologo /std:c++20 /EHsc /O2 /I"%SRC%\common" /I"%SRC%\third\GLM" /Fo"%~dp0obj\\" /Fe"%~dp0test_medial_axis.exe" "%~dp0test_medial_axis.cpp" 2>&1
