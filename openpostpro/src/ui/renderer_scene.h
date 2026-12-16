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


// The renderer of the modules on the scene layer of imgui-app: the same interface as before (programs and uniforms by name, buffers,
// textures), drawn by the graphics API that imgui-app chose (OpenGL or Vulkan). The shaders stay in the dialect of OpenGL 3.3; they
// are adapted when they are loaded.

#pragma once
#ifndef ENGINE_RENDERER_SCENE
#define ENGINE_RENDERER_SCENE

#include "renderer.h"
#include <imgui_app.h>
#include <map>
#include <memory>

class SceneRenderer : public Renderer
{
public:
	SceneRenderer();
	~SceneRenderer() override;

	bool blend() override { return _blend; }
	void blend(bool state) override { _blend = state; }

	int pr_points() override { return 0; }
	int pr_lines() override { return 1; }
	int pr_line_strip() override { return 2; }
	int pr_triangles() override { return 3; }
	int pr_triangle_strip() override { return 4; }
	int pr_triangle_fan() override { return 5; }		// not supported by the graphics APIs of imgui-app (drawn as triangles)

	void finalize() override;
	void set_size(float width, float height) override;
	void set_bottom(float value) override { _bottom = value; }
	void clear(float r, float g, float b, float a) override;

	void load_program(std::string name, std::string directory) override;
	void use_program(std::string name) override;

	void set_uniform(std::string name, int value) override;
	void set_uniform(std::string name, float value) override;
	void set_uniform(std::string name, double value) override { set_uniform(name, (float)value); }
	void set_uniform(std::string name, glm::vec2 value) override;
	void set_uniform(std::string name, glm::vec3 value) override;
	void set_uniform(std::string name, glm::vec4 value) override;
	void set_uniform(std::string name, glm::mat4 value) override;

	int get_uniform_int(std::string name) override;
	float get_uniform_float(std::string name) override;
	double get_uniform_double(std::string name) override { return get_uniform_float(name); }
	glm::vec2 get_uniform_vec2(std::string name) override;
	glm::vec3 get_uniform_vec3(std::string name) override;
	glm::vec4 get_uniform_vec4(std::string name) override;

	Buffer* create_buffer(std::vector<glm::vec3> vertices, std::vector<glm::vec3> normales = std::vector<glm::vec3>(), int usage = 0) override;
	void delete_buffer(Buffer* buffer) override;
	Texture* load_texture(std::string path) override;
	Texture* create_rgba_texture(int width, int height, const unsigned char* data) override;
	Texture* create_float_texture(int width, int height, const float* data) override;
	void update_float_texture(Texture* texture, int x, int y, int width, int height, const float* data, int row_length) override;
	void delete_texture(Texture* texture) override;
	void bind_texture(Texture* texture, int unit) override;
	void draw_arrays(int primitive, int count) override;
	void depth_test(bool state) override { _depth_test = state; }

	// The commands of the frame, given by imgui_app (Application::scene): the draws are only possible while it is set
	static void set_context(imgui_app::scene::Context* context);

	struct Program;
	static bool blend_state() { return _blend; }
	static bool depth_state() { return _depth_test; }
	// Draws a buffer of the layout `kind` with the current program (called by the buffers)
	static void draw_buffer(imgui_app::scene::Buffer buffer, int kind, int primitive, int first, int count, const int* indices, int index_count);

private:
	std::map<std::string, std::unique_ptr<Program>> _programs;
	static bool _blend;
	static bool _depth_test;
};

// The vertices of a buffer, laid out one after the other (position, then colour or texture coordinates, then normal)
class SceneBuffer : public Buffer
{
public:
	SceneBuffer() {}
	SceneBuffer(std::vector<glm::vec3> vertices, std::vector<glm::vec3> normales, bool dynamic);
	~SceneBuffer() override;

	size_t size() override { return _count; }

	void update(std::vector<glm::vec3> vertices, std::vector<glm::vec3> normales = std::vector<glm::vec3>(), int usage = 0) override;
	void update(std::vector<glm::vec3> vertices, std::vector<glm::vec4> colors, std::vector<glm::vec3> normales = std::vector<glm::vec3>(), int usage = 0) override;
	void update(std::vector<glm::vec3> vertices, std::vector<glm::vec2> textures, std::vector<glm::vec3> normales = std::vector<glm::vec3>(), int usage = 0) override;
	void flush(std::vector<glm::vec3> vertices, std::vector<glm::vec3> normales = std::vector<glm::vec3>(), int usage = 0) override;
	void flush(std::vector<glm::vec3> vertices, std::vector<glm::vec4> colors, std::vector<glm::vec3> normales = std::vector<glm::vec3>(), int usage = 0) override;
	void flush(std::vector<glm::vec3> vertices, std::vector<glm::vec2> textures, std::vector<glm::vec3> normales = std::vector<glm::vec3>(), int usage = 0) override;

	void draw(int primitive) override;
	void draw(int primitive, int first, int count) override;
	void draw(int primitive, int count, int* indice) override;

private:
	void store(const std::vector<glm::vec3>& vertices, const std::vector<glm::vec4>* colors, const std::vector<glm::vec2>* textures, const std::vector<glm::vec3>& normales);

	imgui_app::scene::Buffer _id = 0;
	size_t _count = 0;
	size_t _capacity = 0;		// vertices the buffer holds
	int _kind = 0;
	bool _dynamic = false;
};

class SceneTexture : public Texture
{
public:
	SceneTexture() {}
	~SceneTexture() override;
	void load(std::string path) override;
	// takes the texture made by the scene layer
	void adopt(ImTextureID texture, int width, int height);
};

#endif // !ENGINE_RENDERER_SCENE
