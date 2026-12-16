// OpenPostPro - www.rebisway.com - contact@rebisway.com
// Copyright (C) 2024-2026 Thomas Gourgnier
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU Affero General Public License as
// published by the Free Software Foundation, either version 3 of the
// License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.

#include <chrono>
#include <thread>
#ifdef _WIN32
// the resolution of the waits (winmm), declared here to keep windows.h out of this file
#pragma comment(lib, "winmm.lib")
extern "C" __declspec(dllimport) unsigned int __stdcall timeBeginPeriod(unsigned int);
extern "C" __declspec(dllimport) unsigned int __stdcall timeEndPeriod(unsigned int);
#endif
#include "window.h"
#include "logger.h"
#include "inifile.h"
#include <imgui.h>
#include "imgui_impl_glfw.h"
#include <imgui_app.h>
#include <imgui_app_render.h>
#include "renderer_scene.h"
#include "environment.h"
#include "bridge.h"
#include <filesystem>
#include <memory>
#include <stb_image.h>

#pragma region initialisation/finalization
Window::Window(std::string title)
{
	_title = title;

	IniFile ini;

	_left = ini.get_float(_title, "Left", 20);
	_top = ini.get_float(_title, "Top", 30);
	_width = ini.get_float(_title, "Width", 1024);
	_height = ini.get_float(_title, "Height", 768);
	_graphic_card = ini.get_int(_title, "Graphic", 0);
	_driver = (Driver)ini.get_int(_title, "GraphicsApi", Driver::Vulkan);

	Logger::log("Load initialization file");

	// GLFW is started by imgui_app when the loop begins; its error callback is global and can be set before
	glfwSetErrorCallback([](int, const char* description) { Logger::log(std::string("ERROR: ") + description); });
}

Window::~Window()
{
}

// The position and the size of the window are kept in the ini file
void Window::save_placement()
{
	if (_window == nullptr)
		return;
	IniFile ini;

	int w, h, l, t;

	glfwGetWindowSize(_window, &w, &h);
	glfwGetWindowPos(_window, &l, &t);

	_left = (float)l;
	_top = (float)t;
	_width = (float)w;
	_height = (float)h;

	ini.set(_title, "Left", _left);
	ini.set(_title, "Top", _top);
	ini.set(_title, "Width", _width);
	ini.set(_title, "Height", _height);
	ini.set(_title, "Graphic", _graphic_card);
	ini.set(_title, "GraphicsApi", _driver);

	ini.write();
}

void Window::set_icon()
{
	const int sizes[] = { 16, 32, 64, 128, 256 };
	GLFWimage images[5];
	unsigned char* pixels[5] = {};
	int count = 0;
	for (int size : sizes)
	{
		auto path = environment::combine_path(environment::combine_path(environment::application_path(), "textures"), "icon_" + std::to_string(size) + ".png");
		if (!std::filesystem::exists(path))
			continue;
		int w = 0, h = 0, n = 0;
		unsigned char* data = stbi_load(path.c_str(), &w, &h, &n, 4);
		if (data == nullptr)
			continue;
		images[count].width = w;
		images[count].height = h;
		images[count].pixels = data;
		pixels[count] = data;
		count++;
	}
	if (count > 0)
		glfwSetWindowIcon(_window, count, images);	// the images are copied by GLFW
	for (int i = 0; i < count; i++)
		stbi_image_free(pixels[i]);
}

void Window::initialize()
{
	glfwSetWindowPos(_window, (int)_left, (int)_top);
	glfwSetWindowSize(_window, (int)_width, (int)_height);
	glfwShowWindow(_window);

	// the Dear ImGui context and its backends are made by imgui_app
	ImGuiIO& io = ImGui::GetIO(); (void)io;

	IniFile ini;

	//_imgui_ini = Environment::application_data_path() + "imgui.ini";

	/*if (ini.get(title(), "First", "True") == "True")
	{
		ini.set(title(), "First", "False");
		IniFile im(_imgui_ini);
		im.set("Window][###PROJECT", "Pos", "11,62");
		im.set("Window][###PROJECT", "Size", "184,402");
		im.set("Window][###OBJECT", "Pos", "11,472");
		im.set("Window][###OBJECT", "Size", "186,93");
	}*/

	//io.IniFilename = _imgui_ini.c_str();
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;  // Enable Keyboard Controls
	//io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;   // Enable Gamepad Controls

	// Setup Dear ImGui style
	//ImGui::StyleColorsDark();
	ImGui::StyleColorsClassic();
	//ImGui::StyleColorsLight();

	_default_font = io.Fonts->AddFontDefault();

	auto path = environment::application_path() + "\\fonts\\" + "ProggyTiny.ttf";
	if (std::filesystem::exists(path))
		_fonts["properties"] = io.Fonts->AddFontFromFileTTF(path.c_str(), 10);
	else
		_fonts["properties"] = _default_font;

	if (Initialised) Initialised(this);
}

void Window::finalize()
{
	if (Finalized) Finalized(this);
}

void Window::show() 
{ 
	glfwShowWindow(_window); 
}

void Window::hide() 
{ 
	glfwHideWindow(_window); 
}

void Window::close() 
{
	glfwSetWindowShouldClose(_window, GLFW_TRUE);
}


void Window::simulate_cursor(double x, double y)
{
	ImGui_ImplGlfw_CursorPosCallback(_window, x, y);
	cursor_position(x, y);
}

void Window::simulate_button(int button, int action, int mods)
{
	ImGui_ImplGlfw_MouseButtonCallback(_window, button, action, mods);
	mouse_button(button, action, mods);
}

void Window::simulate_scroll(double x, double y)
{
	ImGui_ImplGlfw_ScrollCallback(_window, x, y);
	scroll(x, y);
}

void Window::simulate_key(int key, int action, int mods)
{
	int scancode = glfwGetKeyScancode(key);
	ImGui_ImplGlfw_KeyCallback(_window, key, scancode, action, mods);
	this->key(key, scancode, action, mods);
}

void Window::simulate_char(unsigned int codepoint)
{
	ImGui_ImplGlfw_CharCallback(_window, codepoint);
	character(codepoint);
}
#pragma endregion

#pragma region rendering loop
// The application of imgui_app which gives the events and the frames of the loop to the window. The scene is drawn by the modules
// with their own OpenGL renderers, between the clear and the interface (imgui_app::Application::scene).
class WindowHost : public imgui_app::Application
{
public:
	explicit WindowHost(Window& window) : _window(window) {}

	void frame() override
	{
		if (!_sized)
		{
			// the modules know the size of the window before the first frame
			_sized = true;
			int w = 0, h = 0;
			glfwGetFramebufferSize(_window._window, &w, &h);
			_window.onSizeChanged((float)w, (float)h);
		}
		_window.onRenderGUI();
	}

	void scene(imgui_app::scene::Context& context) override
	{
		SceneRenderer::set_context(&context);		// the renderers of the modules draw with it
		_window.onRenderFrame();
		SceneRenderer::set_context(nullptr);
	}

	void before_frame() override { bridge::poll(&_window); }					// the test bridge gives its events before the frame is built
	void after_draw() override { bridge::after_render(&_window); }

	void on_framebuffer_size(int w, int h) override { _window.onSizeChanged((float)w, (float)h); }
	void on_cursor_pos(double x, double y) override { _window.cursor_position(x, y); }
	void on_mouse_button(int button, int action, int mods) override { _window.mouse_button(button, action, mods); }
	void on_scroll(double x, double y) override { _window.scroll(x, y); }
	void on_cursor_enter(bool entered) override { _window.cursor_enter(entered); }
	void on_key(int key, int scancode, int action, int mods) override { _window.key(key, scancode, action, mods); }
	void on_char(unsigned int codepoint) override { _window.character(codepoint); }
	void on_drop(const std::vector<std::string>& paths) override { _window.onDrop(paths); }
	bool close_requested() override { return _window.onCloseRequested(); }
	bool background() override { return _window.onBackground(); }

	void closing() override
	{
		_window._app_window = nullptr;
		_window.onClosing();
		_window.finalize();
		_window.save_placement();
	}

private:
	Window& _window;
	bool _sized = false;
};

int Window::run()
{
	imgui_app::Config config;
	config.title = _title;
	config.width = (int)_width;
	config.height = (int)_height;
	// the choice of the preferences; a graphics API which does not start gives its place to the other (IMGUI_APP_RENDERER overrides)
	config.renderer = _driver == Driver::Vulkan ? imgui_app::Renderer::Vulkan : imgui_app::Renderer::OpenGL;
	config.scene = true;
	config.ini_file = "imgui.ini";
	config.cjk = false;
	config.clear_color[0] = 0.3f, config.clear_color[1] = 0.3f, config.clear_color[2] = 0.32f, config.clear_color[3] = 1.0f;
	config.log = [](const std::string& message) { Logger::log(message); };

	const imgui_app::Factory factory = [this](imgui_app::Window& window) -> std::unique_ptr<imgui_app::Application>
	{
		_window = window.handle();
		_app_window = &window;
		Logger::log(std::string("Graphics: ") + imgui_app::render::api_name() + ", " + imgui_app::render::device_name());
		set_icon();
		initialize();
		return std::make_unique<WindowHost>(*this);
	};
	return imgui_app::run(config, factory);
}
#pragma endregion

#pragma region events
void Window::mouse_button(int button, int action, int mods)
{
	ImGuiIO& io = ImGui::GetIO(); (void)io;
	if (io.WantCaptureMouse)
		return;

	if (button == GLFW_MOUSE_BUTTON_LEFT)
	{
		if (action == GLFW_PRESS)
			onLeftButtonDown();
		else if (action == GLFW_RELEASE)
			onLeftButtonUp();
	}
	else if (button == GLFW_MOUSE_BUTTON_RIGHT)
	{
		if (action == GLFW_PRESS)
			onRightButtonDown();
		else if (action == GLFW_RELEASE)
			onRightButtonUp();
	}
}
#pragma endregion
