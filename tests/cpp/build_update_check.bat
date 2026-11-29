@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
set SRC=%~dp0..\..\openpostpro\src
cl /nologo /std:c++20 /EHsc /MD /O1 /I"%SRC%\common" /Fo"%~dp0obj\\" /Fe"%~dp0test_update_check.exe" "%~dp0test_update_check.cpp" "%SRC%\common\update_check.cpp" 2>&1
