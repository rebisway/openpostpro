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


#include "renderer_scene.h"
#include <environment.h>
#include <file.h>
#include <logger.h>
#include <stdexcept>
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#include "stringex.h"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <regex>
#include <sstream>

namespace sc = imgui_app::scene;

#pragma region state shared by the renderers
// What OpenGL kept for the whole program (the current program, the textures of the units, the blending...) is kept here: the
// renderers of the modules take turns on the same frame
namespace
{
	constexpr int max_units = 8;

	sc::Context* g_context = nullptr;
	struct Viewport { int x = 0, y = 0, width = 0, height = 0; bool valid = false; } g_viewport;
	sc::Pipeline g_bound_pipeline = 0;
	const void* g_uniform_owner = nullptr;
	ImTextureID g_bound_texture[max_units] = {};
	ImTextureID g_units[max_units] = {};
	bool g_warned = false;
}
bool SceneRenderer::_blend = false;
bool SceneRenderer::_depth_test = false;
#pragma endregion

#pragma region programs
struct SceneRenderer::Program
{
	struct Uniform
	{
		std::string type;
		int offset = 0;
	};
	struct Sampler
	{
		std::string name;
		int binding = 0;
		int unit = 0;			// the value the application gave to the sampler: the unit of bind_texture
	};

	sc::Program id = 0;
	std::map<std::string, Uniform> uniforms;
	std::vector<Sampler> samplers;
	std::vector<unsigned char> block;		// the uniform block, std140
	int height_offset = 0;					// where the height of the picture is (gl_FragCoord is turned upside down with it)
	bool dirty = true;
	std::map<int, sc::Pipeline> pipelines;	// by buffer layout, primitive and states

	~Program()
	{
		for (auto& p : pipelines)
			sc::destroy_pipeline(p.second);
		if (id != 0)
			sc::destroy_program(id);
	}
};

namespace
{
	using Program = SceneRenderer::Program;

	int type_size(const std::string& t)
	{
		if (t == "float" || t == "int" || t == "bool") return 4;
		if (t == "vec2") return 8;
		if (t == "vec3") return 12;
		if (t == "vec4") return 16;
		if (t == "mat4") return 64;
		return 0;
	}

	int type_align(const std::string& t)
	{
		if (t == "float" || t == "int" || t == "bool") return 4;
		if (t == "vec2") return 8;
		return 16;
	}

	std::vector<std::string> split_lines(const std::string& text)
	{
		std::vector<std::string> lines;
		std::istringstream in(text);
		std::string line;
		while (std::getline(in, line))
		{
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			lines.push_back(line);
		}
		return lines;
	}

	// The shaders are written for OpenGL 3.3 (loose uniforms, varyings without location). The scene layer wants the dialect of Vulkan:
	// one uniform block (set 0), the textures in set 1, the locations of the varyings, the index of the vertex called gl_VertexIndex.
	// The uniforms of the two stages are put in one block, in the same order, which the program fills by name (set_uniform).
	bool adapt(const std::string& vertex, const std::string& fragment, Program& program, std::string& vertex_out, std::string& fragment_out)
	{
		static const std::regex uniform_line(R"(^\s*uniform\s+(\w+)\s+(\w+)\s*;)");
		static const std::regex varying_out(R"(^\s*(flat\s+)?out\s+(\w+)\s+(\w+)\s*;)");
		static const std::regex varying_in(R"(^\s*(flat\s+)?in\s+(\w+)\s+(\w+)\s*;)");
		static const std::regex frag_y(R"(gl_FragCoord\.y)");
		static const std::regex vertex_id(R"(gl_VertexID)");

		const std::vector<std::string> vertex_lines = split_lines(vertex), fragment_lines = split_lines(fragment);

		std::vector<std::pair<std::string, std::string>> members;		// type, name
		for (const auto* lines : { &vertex_lines, &fragment_lines })
			for (const std::string& line : *lines)
			{
				std::smatch m;
				if (!std::regex_search(line, m, uniform_line))
					continue;
				const std::string type = m[1], name = m[2];
				if (program.uniforms.count(name) || std::any_of(program.samplers.begin(), program.samplers.end(), [&](const Program::Sampler& s) { return s.name == name; }))
					continue;
				if (type == "sampler2D")
				{
					Program::Sampler s;
					s.name = name;
					s.binding = (int)program.samplers.size();
					program.samplers.push_back(s);
				}
				else if (type_size(type) > 0)
				{
					Program::Uniform u;
					u.type = type;
					program.uniforms[name] = u;
					members.push_back({ type, name });
				}
				else
					return false;
			}
		members.insert(members.begin(), { "float", "opp_fb_height" });
		Program::Uniform height;
		height.type = "float";
		program.uniforms["opp_fb_height"] = height;

		// std140 offsets
		int offset = 0;
		std::string block = "layout(set = 0, binding = 0, std140) uniform Params {\n";
		for (const auto& [type, name] : members)
		{
			const int align = type_align(type);
			offset = (offset + align - 1) / align * align;
			program.uniforms[name].offset = offset;
			offset += type_size(type);
			block += "\t" + type + " " + name + ";\n";
		}
		block += "};\n";
		offset = (offset + 15) / 16 * 16;
		if (offset > 4096)
			return false;
		program.block.assign((size_t)offset, 0);
		program.height_offset = program.uniforms["opp_fb_height"].offset;

		std::map<std::string, int> locations;
		int next_location = 0;
		const auto convert = [&](const std::vector<std::string>& lines, bool is_vertex)
		{
			std::string out = "#version 450\n" + block;
			int outputs = 0;
			for (const std::string& original : lines)
			{
				std::string line = original;
				std::smatch m;
				if (line.find("#version") != std::string::npos)
					continue;
				if (std::regex_search(line, m, uniform_line))
				{
					if (std::string(m[1]) == "sampler2D")
					{
						const std::string name = m[2];
						const auto it = std::find_if(program.samplers.begin(), program.samplers.end(), [&](const Program::Sampler& s) { return s.name == name; });
						out += "layout(set = 1, binding = " + std::to_string(it->binding) + ") uniform sampler2D " + name + ";\n";
					}
					continue;
				}
				if (is_vertex && std::regex_search(line, m, varying_out))
				{
					locations[m[3]] = next_location;
					line = "layout(location = " + std::to_string(next_location++) + ") " + std::string(m[1]) + "out " + std::string(m[2]) + " " + std::string(m[3]) + ";";
				}
				else if (!is_vertex && std::regex_search(line, m, varying_in))
				{
					const auto it = locations.find(m[3]);
					const int location = it != locations.end() ? it->second : next_location++;
					line = "layout(location = " + std::to_string(location) + ") " + std::string(m[1]) + "in " + std::string(m[2]) + " " + std::string(m[3]) + ";";
				}
				else if (!is_vertex && std::regex_search(line, m, varying_out))
					line = "layout(location = " + std::to_string(outputs++) + ") out " + std::string(m[2]) + " " + std::string(m[3]) + ";";
				line = std::regex_replace(line, vertex_id, "gl_VertexIndex");
				// the origin of gl_FragCoord is at the bottom in OpenGL
				line = std::regex_replace(line, frag_y, "(opp_fb_height - gl_FragCoord.y)");
				out += line + "\n";
			}
			return out;
		};
		vertex_out = convert(vertex_lines, true);
		fragment_out = convert(fragment_lines, false);
		return true;
	}

	std::string read_text(const std::filesystem::path& path)
	{
		return file::read_all_text(path.string());
	}

	std::filesystem::path find_shader(const std::filesystem::path& directory, const std::string& name, const char* first, const char* second)
	{
		for (const char* extension : { first, second })
		{
			const auto path = directory / (name + extension);
			if (std::filesystem::exists(path))
				return path;
		}
		return std::filesystem::path();
	}
}

namespace
{
	SceneRenderer::Program* g_current = nullptr;
}

SceneRenderer::SceneRenderer()
{
}

SceneRenderer::~SceneRenderer()
{
	finalize();
}

void SceneRenderer::finalize()
{
	for (auto& p : _programs)
	{
		if (g_current == p.second.get())
			g_current = nullptr;
		if (g_uniform_owner == p.second.get())
			g_uniform_owner = nullptr;
	}
	_programs.clear();
	Renderer::finalize();
}

void SceneRenderer::load_program(std::string name, std::string directory)
{
	std::filesystem::path path(environment::application_path());
	path /= "shaders";
	if (!directory.empty())
		path = directory;
	const auto vertex_path = find_shader(path, name, ".vert", ".vs");
	const auto fragment_path = find_shader(path, name, ".frag", ".fs");
	if (vertex_path.empty() || fragment_path.empty())
		return;

	Logger::log(std::string("Compiling shader ") + vertex_path.string() + " + " + fragment_path.filename().string());
	auto program = std::make_unique<Program>();
	std::string vertex, fragment, error;
	if (!adapt(read_text(vertex_path), read_text(fragment_path), *program, vertex, fragment))
	{
		Logger::error("ERROR(Shader compiling): cannot adapt " + name);
		return;
	}
	program->id = sc::create_program(vertex, fragment, &error);
	if (program->id == 0)
	{
		Logger::log("ERROR(Shader compiling): " + name + ": " + error);
		return;
	}
	_programs[name] = std::move(program);
}

void SceneRenderer::use_program(std::string name)
{
	const auto it = _programs.find(name);
	g_current = it != _programs.end() ? it->second.get() : nullptr;
}
#pragma endregion

#pragma region uniforms
namespace
{
	// Writes a value in the block of the current program; the sampler of this name takes the unit
	void put(const std::string& name, const char* type, const void* data, int size)
	{
		Program* p = g_current;
		if (p == nullptr)
			return;
		const auto it = p->uniforms.find(name);
		if (it == p->uniforms.end())
			return;
		if (it->second.type != type)
		{
			// a number given for another kind of number
			float f = 0;
			int i = 0;
			if (std::string(type) == "int" && it->second.type == "float") { std::memcpy(&i, data, 4); f = (float)i; std::memcpy(&p->block[it->second.offset], &f, 4); p->dirty = true; }
			else if (std::string(type) == "float" && it->second.type == "int") { std::memcpy(&f, data, 4); i = (int)f; std::memcpy(&p->block[it->second.offset], &i, 4); p->dirty = true; }
			return;
		}
		std::memcpy(&p->block[it->second.offset], data, (size_t)size);
		p->dirty = true;
	}

	bool get(const std::string& name, void* out, int size)
	{
		Program* p = g_current;
		if (p == nullptr)
			return false;
		const auto it = p->uniforms.find(name);
		if (it == p->uniforms.end())
			return false;
		std::memcpy(out, &p->block[it->second.offset], (size_t)size);
		return true;
	}
}

void SceneRenderer::set_uniform(std::string name, int value)
{
	if (g_current != nullptr)
		for (auto& s : g_current->samplers)
			if (s.name == name)
			{
				s.unit = std::clamp(value, 0, max_units - 1);
				return;
			}
	put(name, "int", &value, 4);
}
void SceneRenderer::set_uniform(std::string name, float value) { put(name, "float", &value, 4); }
void SceneRenderer::set_uniform(std::string name, glm::vec2 value) { put(name, "vec2", &value, 8); }
void SceneRenderer::set_uniform(std::string name, glm::vec3 value) { put(name, "vec3", &value, 12); }
void SceneRenderer::set_uniform(std::string name, glm::vec4 value) { put(name, "vec4", &value, 16); }
void SceneRenderer::set_uniform(std::string name, glm::mat4 value) { put(name, "mat4", &value, 64); }

int SceneRenderer::get_uniform_int(std::string name) { int v = 0; get(name, &v, 4); return v; }
float SceneRenderer::get_uniform_float(std::string name) { float v = 0; get(name, &v, 4); return v; }
glm::vec2 SceneRenderer::get_uniform_vec2(std::string name) { glm::vec2 v; get(name, &v, 8); return v; }
glm::vec3 SceneRenderer::get_uniform_vec3(std::string name) { glm::vec3 v; get(name, &v, 12); return v; }
glm::vec4 SceneRenderer::get_uniform_vec4(std::string name) { glm::vec4 v; get(name, &v, 16); return v; }
#pragma endregion

#pragma region frame
void SceneRenderer::set_context(sc::Context* context)
{
	g_context = context;
	if (context == nullptr)
		return;
	// a new frame: what the commands kept is gone
	g_bound_pipeline = 0;
	g_uniform_owner = nullptr;
	std::fill(std::begin(g_bound_texture), std::end(g_bound_texture), (ImTextureID)0);
	if (g_viewport.valid)
		context->viewport(g_viewport.x, g_viewport.y, g_viewport.width, g_viewport.height);
}

void SceneRenderer::set_size(float width, float height)
{
	Renderer::set_size(width, height);
	g_viewport = { 0, (int)_bottom, (int)width, (int)height, true };
	if (g_context != nullptr)
		g_context->viewport(g_viewport.x, g_viewport.y, g_viewport.width, g_viewport.height);
}

void SceneRenderer::clear(float r, float g, float b, float a)
{
	if (g_context == nullptr)
		return;
	g_context->clear_color(r, g, b, a);
	g_context->clear_depth();
}

namespace
{
	// The layout of the vertices of a buffer: bit 0 colour, bit 1 texture coordinates, bit 2 normal; -1: no buffer
	void layout_of(int kind, std::vector<sc::Attribute>& attributes, unsigned& stride)
	{
		attributes.clear();
		stride = 0;
		if (kind < 0)
			return;
		attributes.push_back({ 0, sc::AttributeType::Vec3, 0 });
		stride = 12;
		if (kind & 1) { attributes.push_back({ 1, sc::AttributeType::Vec4, stride }); stride += 16; }
		if (kind & 2) { attributes.push_back({ 1, sc::AttributeType::Vec2, stride }); stride += 8; }
		if (kind & 4) { attributes.push_back({ (kind & 3) ? 2u : 1u, sc::AttributeType::Vec3, stride }); stride += 12; }
	}

	sc::Primitive primitive_of(int p)
	{
		switch (p)
		{
		case 0: return sc::Primitive::Points;
		case 1: return sc::Primitive::Lines;
		case 2: return sc::Primitive::LineStrip;
		case 4: return sc::Primitive::TriangleStrip;
		default: return sc::Primitive::Triangles;
		}
	}

	// Binds the pipeline, the uniforms and the textures of the current program for a draw
	bool prepare(int kind, int primitive)
	{
		if (g_context == nullptr)
		{
			if (!g_warned)
				Logger::log("ERROR: a draw outside of the frame is ignored");
			g_warned = true;
			return false;
		}
		Program* p = g_current;
		if (p == nullptr || p->id == 0)
			return false;
		const int key = (((kind + 1) * 8 + primitive) * 4) + (SceneRenderer::blend_state() ? 2 : 0) + (SceneRenderer::depth_state() ? 1 : 0);
		sc::Pipeline& pipeline = p->pipelines[key];
		if (pipeline == 0)
		{
			sc::PipelineDesc desc;
			desc.program = p->id;
			desc.primitive = primitive_of(primitive);
			layout_of(kind, desc.attributes, desc.stride);
			desc.blend = SceneRenderer::blend_state();
			desc.depth_test = SceneRenderer::depth_state();
			desc.depth_write = true;
			pipeline = sc::create_pipeline(desc);
		}
		if (pipeline != g_bound_pipeline)
		{
			g_context->bind_pipeline(pipeline);
			g_bound_pipeline = pipeline;
		}
		if (g_uniform_owner != p || p->dirty)
		{
			const float height = (float)g_context->height();
			std::memcpy(&p->block[p->height_offset], &height, 4);
			g_context->set_uniforms(p->block.data(), p->block.size());
			g_uniform_owner = p;
			p->dirty = false;
		}
		for (const auto& s : p->samplers)
		{
			const ImTextureID texture = g_units[s.unit];
			if (g_bound_texture[s.binding] != texture)
			{
				g_context->bind_texture(s.binding, texture);
				g_bound_texture[s.binding] = texture;
			}
		}
		return true;
	}
}

void SceneRenderer::draw_buffer(sc::Buffer buffer, int kind, int primitive, int first, int count, const int* indices, int index_count)
{
	if (buffer == 0 || count <= 0 || !prepare(kind, primitive))
		return;
	sc::DrawCall call;
	call.vertices = buffer;
	call.first = first;
	call.count = count;
	if (indices != nullptr)
	{
		const sc::StreamRange range = g_context->stream(indices, (size_t)index_count * sizeof(int));
		if (!range)
			return;
		call.indices = range.buffer;
		call.index_offset = range.offset;
		call.index_type = sc::IndexType::U32;
		call.first = 0;
		call.count = index_count;
	}
	g_context->submit(call);
}

void SceneRenderer::draw_arrays(int primitive, int count)
{
	if (count > 0 && prepare(-1, primitive))
		g_context->draw_vertices(count);
}
#pragma endregion

#pragma region buffers
Buffer* SceneRenderer::create_buffer(std::vector<glm::vec3> vertices, std::vector<glm::vec3> normales, int usage)
{
	return new SceneBuffer(vertices, normales, usage != 0);
}

void SceneRenderer::delete_buffer(Buffer* buffer)
{
	delete buffer;
}

SceneBuffer::SceneBuffer(std::vector<glm::vec3> vertices, std::vector<glm::vec3> normales, bool dynamic)
{
	_dynamic = dynamic;
	store(vertices, nullptr, nullptr, normales);
}

SceneBuffer::~SceneBuffer()
{
	if (_id != 0)
		sc::destroy_buffer(_id);
}

// Lays the arrays out one vertex after the other, then sends them: in the buffer when they fit, else in a new one
void SceneBuffer::store(const std::vector<glm::vec3>& vertices, const std::vector<glm::vec4>* colors, const std::vector<glm::vec2>* textures, const std::vector<glm::vec3>& normales)
{
	const size_t n = vertices.size();
	const bool has_color = colors != nullptr && colors->size() >= n, has_texture = textures != nullptr && textures->size() >= n, has_normal = normales.size() >= n && n > 0;
	const int kind = (has_color ? 1 : 0) | (has_texture ? 2 : 0) | (has_normal ? 4 : 0);
	std::vector<sc::Attribute> attributes;
	unsigned stride = 0;
	layout_of(kind, attributes, stride);

	std::vector<float> data(n * stride / 4);
	for (size_t i = 0; i < n; i++)
	{
		float* v = &data[i * stride / 4];
		std::memcpy(v, &vertices[i], 12);
		v += 3;
		if (has_color) { std::memcpy(v, &(*colors)[i], 16); v += 4; }
		if (has_texture) { std::memcpy(v, &(*textures)[i], 8); v += 2; }
		if (has_normal) std::memcpy(v, &normales[i], 12);
	}

	_count = n;
	if (n == 0)
		return;
	if (_id != 0 && n <= _capacity && kind == _kind)
	{
		sc::update_buffer(_id, 0, data.size() * sizeof(float), data.data());
		return;
	}
	if (_id != 0)
		sc::destroy_buffer(_id);
	_id = sc::create_buffer(data.size() * sizeof(float), data.data(), _dynamic);
	_capacity = n;
	_kind = kind;
}

void SceneBuffer::update(std::vector<glm::vec3> vertices, std::vector<glm::vec3> normales, int)
{
	if (vertices.size() > _capacity)
		throw std::runtime_error("ERROR - Buffer is too small for vertices");
	_dynamic = true;
	store(vertices, nullptr, nullptr, normales);
}

void SceneBuffer::update(std::vector<glm::vec3> vertices, std::vector<glm::vec4> colors, std::vector<glm::vec3> normales, int)
{
	if (vertices.size() > _capacity)
		throw std::runtime_error("ERROR - Buffer is too small for vertices");
	_dynamic = true;
	store(vertices, &colors, nullptr, normales);
}

void SceneBuffer::update(std::vector<glm::vec3> vertices, std::vector<glm::vec2> textures, std::vector<glm::vec3> normales, int)
{
	if (vertices.size() > _capacity)
		throw std::runtime_error("ERROR - Buffer is too small for vertices");
	_dynamic = true;
	store(vertices, nullptr, &textures, normales);
}

void SceneBuffer::flush(std::vector<glm::vec3> vertices, std::vector<glm::vec3> normales, int) { _dynamic = true; store(vertices, nullptr, nullptr, normales); }
void SceneBuffer::flush(std::vector<glm::vec3> vertices, std::vector<glm::vec4> colors, std::vector<glm::vec3> normales, int) { _dynamic = true; store(vertices, &colors, nullptr, normales); }
void SceneBuffer::flush(std::vector<glm::vec3> vertices, std::vector<glm::vec2> textures, std::vector<glm::vec3> normales, int) { _dynamic = true; store(vertices, nullptr, &textures, normales); }

void SceneBuffer::draw(int primitive) { SceneRenderer::draw_buffer(_id, _kind, primitive, 0, (int)_count, nullptr, 0); }
void SceneBuffer::draw(int primitive, int first, int count) { SceneRenderer::draw_buffer(_id, _kind, primitive, first, count, nullptr, 0); }
void SceneBuffer::draw(int primitive, int count, int* indice) { SceneRenderer::draw_buffer(_id, _kind, primitive, 0, (int)_count, indice, count); }
#pragma endregion

#pragma region textures
SceneTexture::~SceneTexture()
{
	if (id() != nullptr)
		sc::destroy_texture((ImTextureID)(uintptr_t)id());
}

void SceneTexture::adopt(ImTextureID texture, int w, int h)
{
	id((void*)(uintptr_t)texture);
	width(w);
	height(h);
}

void SceneTexture::load(std::string path)
{
	auto filename = path;
	if (!std::filesystem::exists(filename))
		filename = environment::combine_path(environment::combine_path(environment::application_path(), "textures"), path);
	if (!std::filesystem::exists(filename))
		return;
	int w = 0, h = 0, n = 0;
	unsigned char* data = stbi_load(filename.c_str(), &w, &h, &n, STBI_rgb_alpha);
	if (data == nullptr)
		return;
	const ImTextureID texture = sc::create_texture(w, h, sc::TextureFormat::RGBA8, sc::Filter::Linear, sc::Wrap::Repeat, true, data);
	stbi_image_free(data);
	if (texture != 0)
		adopt(texture, w, h);
}

Texture* SceneRenderer::load_texture(std::string path)
{
	SceneTexture* texture = new SceneTexture();
	texture->load(path);
	return texture;
}

Texture* SceneRenderer::create_rgba_texture(int width, int height, const unsigned char* data)
{
	SceneTexture* texture = new SceneTexture();
	texture->adopt(sc::create_texture(width, height, sc::TextureFormat::RGBA8, sc::Filter::Linear, sc::Wrap::Clamp, false, data), width, height);
	return texture;
}

Texture* SceneRenderer::create_float_texture(int width, int height, const float* data)
{
	SceneTexture* texture = new SceneTexture();
	texture->adopt(sc::create_texture(width, height, sc::TextureFormat::R32F, sc::Filter::Nearest, sc::Wrap::Clamp, false, data), width, height);
	return texture;
}

void SceneRenderer::update_float_texture(Texture* texture, int x, int y, int width, int height, const float* data, int row_length)
{
	if (texture == nullptr || data == nullptr || texture->id() == nullptr)
		return;
	sc::update_texture((ImTextureID)(uintptr_t)texture->id(), x, y, width, height, data, row_length);
}

void SceneRenderer::delete_texture(Texture* texture)
{
	delete texture;
}

void SceneRenderer::bind_texture(Texture* texture, int unit)
{
	if (unit >= 0 && unit < max_units)
		g_units[unit] = texture != nullptr ? (ImTextureID)(uintptr_t)texture->id() : 0;
}
#pragma endregion
