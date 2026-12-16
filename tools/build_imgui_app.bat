@echo off
rem Builds the static library of imgui-app (git submodule in openpostpro\src\third\imgui-app) into build\imgui-app.
rem It uses the Dear ImGui of this repository (the program and the library must agree) and the GLFW 3.3.9 of imgui-app, the same as
rem openpostpro\lib\glfw. Vulkan needs the Vulkan loader at run time only (volk); glslang is fetched by CMake.
rem Run it once, and again when the submodule changes: build_imgui_app.bat
setlocal
set ROOT=%~dp0..
cmake -S "%ROOT%\openpostpro\src\third\imgui-app" -B "%ROOT%\build\imgui-app" ^
	-DIMGUI_APP_IMGUI_DIR="%ROOT%\openpostpro\src\third\IMGUI" -DIMGUI_APP_VULKAN=ON -DIMGUI_APP_GLSLANG=ON ^
	|| exit /b 1
cmake --build "%ROOT%\build\imgui-app" --config Release || exit /b 1
cmake --build "%ROOT%\build\imgui-app" --config Debug || exit /b 1
