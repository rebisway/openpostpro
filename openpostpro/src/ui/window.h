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

#pragma once
#ifndef ENGINE_WINDOW_H
#define ENGINE_WINDOW_H

#include <GLFW/glfw3.h>
#include <functional>
#include <string>
#include <vector>
//#include "renderer.h"
//#include "orthographic_camera.h"
#include <imgui.h>
#include <map>

enum Driver : int {
	OpengGL,
	Vulkan
};

namespace imgui_app { class Window; }

class Window
{
private:
	GLFWwindow* _window = NULL;
	imgui_app::Window* _app_window = nullptr;

	float _left;
	float _top;
	float _width;
	float _height;
	int _graphic_card;
	Driver _driver;
	bool _internal_camera = false;
	ImFont* _default_font = NULL;
	std::map<std::string, ImFont*> _fonts;

	std::string _title;
	std::string _imgui_ini;

#pragma region events of the window (given by imgui_app, or simulated)
	void cursor_position(double xpos, double ypos) { onMouseMove(xpos, ypos); }
	void mouse_button(int button, int action, int mods);
	void scroll(double xoffset, double yoffset) { onScroll(xoffset, yoffset); }
	void cursor_enter(bool entered) { if (entered) onEnter(); else onLeave(); }
	void key(int key, int scancode, int action, int mods) { onKeyPressed(key, scancode, action, mods); }
	void character(unsigned int codepoint) { onCharacterInput(codepoint); }
	void save_placement();
	friend class WindowHost;
#pragma endregion

#pragma region callback transfert
	void delegate_size_changed(float width, float height) { onSizeChanged(width, height); }
	void delegate_cursor_position(double xpos, double ypos) { onMouseMove(xpos, ypos); }
	void delegate_left_down() { onLeftButtonDown(); }
	void delegate_left_up() { onLeftButtonUp(); }
	void delegate_right_down() { onRightButtonDown(); }
	void delegate_right_up() { onRightButtonUp(); }
	void delegate_scroll(double xoffset, double yoffset) { onScroll(xoffset, yoffset); }
	void delegate_enter() { onEnter(); }
	void delegate_leave() { onLeave(); }
	void delegate_key(int key, int scancode, int action, int mods) { onKeyPressed(key, scancode, action, mods); }
	void delegate_character(unsigned int codepoint) { onCharacterInput(codepoint); }
	void delegate_drop(std::vector<std::string> paths) { onDrop(paths); }
#pragma endregion

protected:
#pragma region virtual methods
	virtual void onSizeChanged(float width, float height) {
		_width = width;
		_height = height;

		if (SizeChanged) SizeChanged(this, width, height);
	}

	virtual void onMouseMove(double xpos, double ypos) {
		if (MouseMove) MouseMove(this, xpos, ypos);
	}

	virtual void onLeftButtonDown() {
		if (MouseLeftDown) MouseLeftDown(this);
	}

	virtual void onLeftButtonUp() {
		if (MouseLeftUp) MouseLeftUp(this);
	}

	virtual void onRightButtonDown() {
		if (MouseRightDown) MouseRightDown(this);
	}

	virtual void onRightButtonUp() {
		if (MouseRightUp) MouseRightUp(this);
	}

	virtual void onScroll(double xoffset, double yoffset) {
		if (MouseScroll) MouseScroll(this, xoffset, yoffset);
	}

	virtual void onEnter() {
		if (MouseEnter) MouseEnter(this);
	}

	virtual void onLeave() {
		if (MouseLeave) MouseLeave(this);
	}

	virtual void onKeyPressed(int key, int scancode, int action, int mods) {
		if (KeyPressed) KeyPressed(this, key, scancode, action, mods);
	}

	virtual void onCharacterInput(unsigned int codepoint) {
		if (CharacterInput) CharacterInput(this, codepoint);
	}

	virtual void onDrop(std::vector<std::string> paths) {
		if (Drop) Drop(this, paths);
	}

	virtual void onRenderFrame() {
		if (RenderFrame) RenderFrame(this);
	}

	virtual void onRenderGUI() {
		if (RenderGUI) RenderGUI(this);
	}

	// the window is asked to close: false keeps it open
	// work done at each frame and between them; true while it has to be done often
	virtual bool onBackground() { return false; }
	virtual bool onCloseRequested() {
		return true;
	}

	virtual void onClosing() {
		if (Closing) Closing(this);
	}
#pragma endregion

public:
#pragma region constructor/destructor
	Window(std::string title = "My Window");
	~Window();
#pragma endregion

#pragma region events
	std::function<void(Window*, float, float)> SizeChanged;
	std::function<void(Window*, double, double)> MouseMove;
	std::function<void(Window*)> MouseLeftDown;
	std::function<void(Window*)> MouseLeftUp;
	std::function<void(Window*)> MouseRightDown;
	std::function<void(Window*)> MouseRightUp;
	std::function<void(Window*, double, double)> MouseScroll;
	std::function<void(Window*)> MouseEnter;
	std::function<void(Window*)> MouseLeave;
	std::function<void(Window*, int, int, int, int)> KeyPressed;
	std::function<void(Window*, unsigned int)> CharacterInput;
	std::function<void(Window*, std::vector<std::string>)> Drop;
	std::function<void(Window*)> RenderFrame;
	std::function<void(Window*)> RenderGUI;
	std::function<void(Window*)> Initialised;
	std::function<void(Window*)> Finalized;
	std::function<void(Window*)> Closing;
#pragma endregion

#pragma region loop
	// Everything: creates the window (imgui_app), calls initialize(), runs the loop until the window closes, then calls finalize().
	// Returns the exit code of the process.
	int run();
	// Called by run() once the window and the graphics context exist, and when the loop is over (the window still exists)
	virtual void initialize();

	GLFWwindow* glfw_window() { return _window; }
	// the window of imgui_app (to draw a frame outside of the loop); null before run()
	imgui_app::Window* app_window() { return _app_window; }

	// the icon of the window, from the png files of the textures folder (sizes 16 to 256)
	void set_icon();
	virtual void finalize();
#pragma endregion

#pragma region window properties
	float left() { return _left; }
	float left(float l) { if (_left != l) _left = l; glfwSetWindowPos(_window, (int)_left, (int)_top); }

	float top() { return _top; }
	float top(float t) { if (_top != t) _top = t; glfwSetWindowPos(_window, (int)_left, (int)_top); }

	float width() { return _width; }
	float width(float w) { if (_width != w) _width = w; glfwSetWindowSize(_window, (int)_width, (int)_height); }

	float height() { return _height; }
	float height(float h) { if (_height != h) _height = h; glfwSetWindowSize(_window, (int)_width, (int)_height); }

	std::string title() { return _title; }
	void title(std::string t) { _title = t; glfwSetWindowTitle(_window, _title.data()); }

	bool is_visible() { return glfwGetWindowAttrib(_window, GLFW_VISIBLE); }

	GLFWwindow* window() { return _window; }

#pragma endregion

	// Events given by the program (the test bridge) as if they came from the person: they go through the same callbacks as the
	// ones of GLFW (the interface first, then the modules)
	void simulate_cursor(double x, double y);
	void simulate_button(int button, int action, int mods);
	void simulate_scroll(double x, double y);
	void simulate_key(int key, int action, int mods);
	void simulate_char(unsigned int codepoint);

	void show();
	void hide();
	void close();

	// a font is pushed at the size it was added with
	void push_default_font() { ImGui::PushFont(_default_font, _default_font != nullptr ? _default_font->LegacySize : 0.0f); }
	void push_font(std::string name) { ImFont* font = _fonts[name]; ImGui::PushFont(font, font != nullptr ? font->LegacySize : 0.0f); }
	void pop_font() { ImGui::PopFont(); }

};

#endif // !ENGINE_WINDOW_H
