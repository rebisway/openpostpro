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

#include "sim_material.h"
#include "sim_view.h"
#include <algorithm>
#include <cmath>

void SimView::Lines::add(const glm::vec3& a, const glm::vec3& b)
{
	if (count + 2 > capacity)
	{
		// larger by steps, the vertices which are not used yet repeat the last one (a line of length zero, which is not seen)
		size_t bigger = std::max<size_t>(4096, capacity * 2);
		vertices.resize(bigger, a);
		capacity = bigger;
		recreate = true;
	}
	vertices[count++] = a;
	vertices[count++] = b;
	changed = true;
}

SimView::SimView(Renderer* render)
{
	_render = render;
	_camera.set_size(1.0f, 1.0f);
}

SimView::~SimView()
{
	if (_feed.buffer) _render->delete_buffer(_feed.buffer);
	if (_rapid.buffer) _render->delete_buffer(_rapid.buffer);
	if (_box) _render->delete_buffer(_box);
	if (_axes) _render->delete_buffer(_axes);
	if (_tool) _render->delete_buffer(_tool);
}

void SimView::set_model(SimModel& model)
{
	_model = &model;
	_model->create_graphics(_render);

	build_box();
	fit();
}

void SimView::fit()
{
	if (_model == nullptr)
		return;
	_camera.fit(glm::vec3(_model->low()), glm::vec3(_model->high()));
}

void SimView::upload()
{
	if (_model != nullptr)
		_model->upload();
}

void SimView::add_move(const SimMove& move)
{
	glm::vec3 a((float)move.from.x, (float)move.from.y, (float)move.from.z);
	glm::vec3 b((float)move.to.x, (float)move.to.y, (float)move.to.z);
	(move.rapid ? _rapid : _feed).add(a, b);
}

void SimView::clear_paths()
{
	_feed.clear();
	_rapid.clear();
}

void SimView::set_tool(const SimTool& tool, const glm::dvec3& position)
{
	if (tool.shape != _tool_shape.shape || tool.radius != _tool_shape.radius || tool.length != _tool_shape.length || tool.angle != _tool_shape.angle
		|| tool.small_radius != _tool_shape.small_radius || tool.shank_radius != _tool_shape.shank_radius)
		_tool_changed = true;
	_tool_shape = tool;
	_tool_position = glm::vec3((float)position.x, (float)position.y, (float)position.z);
}

void SimView::sync(Lines& lines)
{
	if (lines.capacity == 0)
		return;
	if (lines.recreate || lines.buffer == nullptr)
	{
		if (lines.buffer)
			_render->delete_buffer(lines.buffer);
		lines.buffer = _render->create_buffer(lines.vertices);
		lines.recreate = false;
		lines.changed = false;
	}
	else if (lines.changed)
	{
		lines.buffer->update(lines.vertices);
		lines.changed = false;
	}
}

void SimView::build_box()
{
	if (_box)
	{
		_render->delete_buffer(_box);
		_box = nullptr;
	}
	if (_model == nullptr)
		return;

	float x0 = (float)_model->low().x, y0 = (float)_model->low().y, x1 = (float)_model->high().x, y1 = (float)_model->high().y;
	float z0 = (float)_model->low().z, z1 = (float)_model->high().z;
	glm::vec3 c[8] = { { x0, y0, z0 }, { x1, y0, z0 }, { x1, y1, z0 }, { x0, y1, z0 }, { x0, y0, z1 }, { x1, y0, z1 }, { x1, y1, z1 }, { x0, y1, z1 } };
	int edges[24] = { 0, 1, 1, 2, 2, 3, 3, 0, 4, 5, 5, 6, 6, 7, 7, 4, 0, 4, 1, 5, 2, 6, 3, 7 };
	std::vector<glm::vec3> vertices;
	for (int i = 0; i < 24; i++)
		vertices.push_back(c[edges[i]]);
	_box = _render->create_buffer(vertices);

	// the axes at the origin of the program
	if (_axes)
	{
		_render->delete_buffer(_axes);
		_axes = nullptr;
	}
	_axes_length = std::max(5.0f, std::max(x1 - x0, y1 - y0) * 0.12f);
	std::vector<glm::vec3> axes = {
		{ 0, 0, 0 }, { _axes_length, 0, 0 }, { 0, 0, 0 }, { 0, _axes_length, 0 }, { 0, 0, 0 }, { 0, 0, _axes_length } };
	_axes = _render->create_buffer(axes);
}

void SimView::build_tool()
{
	if (_tool)
	{
		_render->delete_buffer(_tool);
		_tool = nullptr;
	}
	_tool_changed = false;

	const float r = (float)std::max(_tool_shape.radius, 0.1);
	// the outline of the tool, from its axis: the end of the cutter (the same profile which cuts the material), the flutes, the
	// shank
	std::vector<glm::vec2> outline;
	std::vector<size_t> rings;		// the points of the outline which are drawn as circles
	const int samples = 12;
	for (int i = 0; i <= samples; i++)
	{
		// closer samples near the side, where a ball and a rounded corner turn quickly
		const double t = (double)i / samples;
		const double d = r * std::sin(t * 1.57079632679);
		const double z = SimMaterial::profile(_tool_shape, std::min(d, (double)r * 0.999999));
		outline.push_back(glm::vec2((float)d, (float)z));
		if (i == samples || (i % 4 == 0 && i > 0) || (i > 0 && z > 0 && outline[i - 1].y == 0))
			rings.push_back(outline.size() - 1);
	}
	// the flat end of a V cutter
	if (_tool_shape.shape == SimToolShape::Cone && _tool_shape.small_radius > 0 && _tool_shape.small_radius < r)
	{
		size_t at = 0;
		while (at < outline.size() && outline[at].x < _tool_shape.small_radius)
			at++;
		outline.insert(outline.begin() + at, glm::vec2((float)_tool_shape.small_radius, 0.0f));
		for (size_t& ring : rings)
			if (ring >= at)
				ring++;
		rings.push_back(at);
	}
	const float length = std::max((float)std::max(_tool_shape.length, 1.0), outline.back().y * 1.3f);
	outline.push_back(glm::vec2(r, length));
	rings.push_back(outline.size() - 1);
	if (_tool_shape.shank_radius > 0)
	{
		const float shank = (float)_tool_shape.shank_radius;
		outline.push_back(glm::vec2(shank, length));
		rings.push_back(outline.size() - 1);
		outline.push_back(glm::vec2(shank, length * 1.6f));
		rings.push_back(outline.size() - 1);
	}

	const int n = 24;
	std::vector<glm::vec3> v;
	for (size_t ring : rings)
		for (int i = 0; i < n; i++)
		{
			// no circle inside of a flat end (only the point of a V cutter): it would hide what is below the tool
			if (outline[ring].y == 0 && outline[ring].x < r * 0.999f && !(_tool_shape.shape == SimToolShape::Cone && outline[ring].x == (float)_tool_shape.small_radius))
				continue;
			const float a0 = 6.2831853f * i / n, a1 = 6.2831853f * (i + 1) / n;
			v.push_back(glm::vec3(outline[ring].x * std::cos(a0), outline[ring].x * std::sin(a0), outline[ring].y));
			v.push_back(glm::vec3(outline[ring].x * std::cos(a1), outline[ring].x * std::sin(a1), outline[ring].y));
		}
	for (int i = 0; i < 8; i++)
	{
		const float a = 0.78539816f * i;
		for (size_t k = 1; k < outline.size(); k++)
		{
			// under a flat end only a cross is drawn: more lines would hide what is below the tool
			if (i % 2 == 1 && outline[k - 1].y == 0 && outline[k].y == 0)
				continue;
			for (const glm::vec2& q : { outline[k - 1], outline[k] })
				v.push_back(glm::vec3(q.x * std::cos(a), q.x * std::sin(a), q.y));
		}
	}
	_tool = _render->create_buffer(v);
}

void SimView::draw(float width, float height)
{
	_camera.set_size(width, height);

	_render->depth_test(true);

	// the block
	if (show_material && _model != nullptr)
	{
		SimLook look;
		look.projection = _camera.projection();
		look.modelview = _camera.modelview();
		look.eye = _camera.eye();
		look.top_color = top_color;
		look.cut_color = cut_color;
		look.side_color = side_color;
		_model->draw(look);
	}

	// the lines
	_render->use_program("line3d");
	_render->set_uniform("projection", _camera.projection());
	_render->set_uniform("modelview", _camera.modelview());
	_render->set_uniform("offset", glm::vec3(0.0f));

	if (show_box && _box)
	{
		_render->set_uniform("inner_color", box_color);
		_box->draw(_render->pr_lines());
	}
	if (show_axes && _axes)
	{
		_render->set_uniform("inner_color", glm::vec4(1.0f, 0.25f, 0.25f, 1.0f));
		_axes->draw(_render->pr_lines(), 0, 2);
		_render->set_uniform("inner_color", glm::vec4(0.3f, 1.0f, 0.3f, 1.0f));
		_axes->draw(_render->pr_lines(), 2, 2);
		_render->set_uniform("inner_color", glm::vec4(0.4f, 0.5f, 1.0f, 1.0f));
		_axes->draw(_render->pr_lines(), 4, 2);
	}

	sync(_feed);
	sync(_rapid);
	if (show_rapid && _rapid.buffer && _rapid.count > 0)
	{
		_render->set_uniform("inner_color", rapid_color);
		_rapid.buffer->draw(_render->pr_lines(), 0, (int)_rapid.count);
	}
	if (show_feed && _feed.buffer && _feed.count > 0)
	{
		_render->set_uniform("inner_color", feed_color);
		_feed.buffer->draw(_render->pr_lines(), 0, (int)_feed.count);
	}

	if (show_tool)
	{
		if (_tool_changed || _tool == nullptr)
			build_tool();
		_render->set_uniform("offset", _tool_position);
		_render->set_uniform("inner_color", tool_color);
		_tool->draw(_render->pr_lines());
	}

	_render->depth_test(false);
}
