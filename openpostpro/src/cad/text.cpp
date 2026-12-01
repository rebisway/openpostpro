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

#include "charmap.h"
#include "text.h"
#include "geometry.h"
#include "imgui.h"
#include <lang.h>
#include "stringex.h"
#include <logger.h>
#include <font.h>
#include <environment.h>
#include <filesystem>
#include <history.h>
#include "text_warp.h"
#include <config.h>

std::function<void(Text*)> Text::on_link_request;
std::function<void(Text*)> Text::on_refresh_request;
std::function<bool(const std::string&)> Text::on_button;

Text::Text(Renderer* r) : Shape(r)
{
	std::vector<glm::vec3> vertices{ glm::vec3(0.0, 0.0, 0.0), glm::vec3(0.0, 0.0, 0.0), glm::vec3(0.0, 0.0, 0.0), glm::vec3(0.0, 0.0, 0.0) };
	_buffer = r->create_buffer(vertices);
	_a1 = new Anchor(r);

	_family = environment::default_font_name();
	_height = 50.0;
	_text = "no_text";
	_mirror = false;
}

Text::~Text()
{
	delete _a1;
	for (Anchor* a : _warp_anchors)
		delete a;
	if (_warp_buffer != nullptr)
		_render->delete_buffer(_warp_buffer);
	_render->delete_buffer(_buffer);
}

Shape* Text::clone()
{
	Text* t = new Text(_render);
	t->read(write());
	t->parent("");
	t->id(-1);
	return t;
}

std::vector<std::vector<glm::dvec2>> Text::coordinates()
{
	return _transf;
}

void Text::text(std::string value) 
{ 
	if (_text != value)
	{
		//if (done())
		//	History::undo(HistoryActionType::Modify, write());

		_text = value;
		_update_origin = true;
		compute();
	}
}

void Text::p1(glm::dvec2 value)
{
	if (_p1 != value)
	{
		_p1 = value;
		compute();
	}
}

void Text::fontFamily(std::string value)
{
	if (_family != value)
	{
		_family = value;
		_update_origin = true;
		compute();
	}
}

void Text::italic(bool value)
{
	if (_italic != value)
	{
		_italic = value;
		_update_origin = true;
		compute();
	}
}

void Text::bold(bool value)
{
	if (_bold != value)
	{
		_bold = value;
		_update_origin = true;
		compute();
	}
}

void Text::inter(double value)
{
	if (_inter != value)
	{
		_inter = value;
		_update_origin = true;
		compute();
	}
}

void Text::height(double value) 
{
	if (_height != value) 
	{ 
		_height = value;
		_update_origin = true;
		compute();
	}
}

void Text::stretch(double value)
{
	value = glm::clamp(value, 10.0, 1000.0);
	if (_stretch != value)
	{
		_stretch = value;
		_update_origin = true;
		compute();
	}
}

void Text::position(TextPos value)
{
	if (_position != value)
	{
		_position = value;
		_update_origin = true;
		compute();
	}
}

void Text::mirror(bool value)
{
	if (_mirror != value)
	{
		_mirror = value;
		_update_origin = true;
		compute();
	}
}

void Text::reference(int value)
{
	if (_reference != value)
	{
		_reference = value;
		if (_reference_path.size() > 0 && _reference != -1)
			compute();
	}
}

void Text::reference_path(std::vector<glm::dvec2> path, bool closed)
{
	_reference_path.clear();
	_reference_length = 0;
	_reference_pos = 0;
	_reference_closed = closed;
	if (path.size() > 0)
	{
		_reference_path.insert(_reference_path.end(), path.begin(), path.end());
		for (int i = 0; i + 1 < _reference_path.size(); i++)
			_reference_length += geometry::distance(_reference_path[i], _reference_path[i + 1]);
		if (_reference_path.size() > 0 && _reference != -1)
			compute();
	}
}

void Text::reference_pos(double value)
{
	if (_reference_pos != value)
	{
		_reference_pos = value;
		if (_reference_path.size() > 0 && _reference != -1)
			compute();
	}
}

void Text::set(std::string text, std::string family, bool italic, bool bold, double height) 
{ 
	if (_text != text || _family != family || _italic != italic || _bold != bold || _height != height)
	{
		_text = text;
		_family = family;
		_italic = italic;
		_bold = bold;
		_height = height;
		_update_origin = true;
		compute();
	}
}

void Text::warp(bool value)
{
	if (_warp == value)
		return;
	_warp = value;
	if (_warp && _warp_bottom.size() < 2)
	{
		_warp_bottom.assign(5, glm::dvec2(0));
		_warp_top = _warp_bottom;
	}
	warp_sync();
	compute();
}

void Text::warp_anchors(int count)
{
	count = glm::clamp(count, 2, 64);
	if (count == (int)_warp_bottom.size())
		return;
	_warp_bottom = text_warp::resample(_warp_bottom, count);
	_warp_top = text_warp::resample(_warp_top, count);
	warp_sync();
	compute();
}

void Text::warp_preset(int preset)
{
	preset = glm::clamp(preset, 0, text_warp::preset_count - 1);
	_warp_preset = preset;
	const int needed = text_warp::preset_anchors((text_warp::Preset)preset);
	if (preset != 0 && (int)_warp_bottom.size() < needed)
	{
		_warp_bottom.resize(needed);
		_warp_top.resize(needed);
		warp_sync();
	}
	compute();
}

void Text::warp_intensity(double value)
{
	_warp_intensity = glm::clamp(value, -100.0, 100.0);
	compute();
}

void Text::warp_reset()
{
	_warp_preset = 0;
	_warp_bottom.assign(_warp_bottom.size(), glm::dvec2(0));
	_warp_top = _warp_bottom;
	compute();
}

void Text::warp_scale(double factor)
{
	for (std::vector<glm::dvec2>* line : { &_warp_bottom, &_warp_top })
		for (glm::dvec2& d : *line)
			d *= factor;
	if (_warp)
		compute();
}

// the displacements of a whole line, as many as the number of anchors
void Text::warp_line(bool top, std::vector<glm::dvec2> value)
{
	if (value.size() != _warp_bottom.size())
		return;
	_warp_preset = 0;
	(top ? _warp_top : _warp_bottom) = value;
	compute();
}

void Text::warp_sync()
{
	const size_t count = _warp ? _warp_bottom.size() + _warp_top.size() : 0;
	while (_warp_anchors.size() > count)
	{
		if (modification() == _warp_anchors.back())
			modification(nullptr);
		delete _warp_anchors.back();
		_warp_anchors.pop_back();
	}
	while (_warp_anchors.size() < count)
		_warp_anchors.push_back(new Anchor(_render));
}

glm::dvec2 Text::warp_rest(int line, int index) const
{
	const int count = (int)_warp_bottom.size();
	return _warp_low + glm::dvec2(_warp_size.x * index / (count - 1), line == 0 ? 0.0 : _warp_size.y);
}

void Text::transform(glm::tmat4x4<double> mat)
{
	if (_reference == -1)
	{
		_p1 = mat * glm::vec4(_p1.x, _p1.y, 1, 1);
		compute();
	}
}

void Text::move(glm::dvec2 point)
{
	if (done())
	{
		// an anchor of the deformation is dragged: only this one moves
		const int count = (int)_warp_bottom.size();
		for (int i = 0; i < (int)_warp_anchors.size(); i++)
		{
			if (_warp_anchors[i] != modification())
				continue;
			std::vector<glm::dvec2>& line = i < count ? _warp_bottom : _warp_top;
			line[i % count] = point - _p1 - warp_rest(i / count, i % count);
			_warp_preset = 0;
			compute();
			return;
		}

		if (_reference == -1)
			transform(glm::translate(glm::vec3(point - _p1, 0.0)));
		else
		{
			auto p1 = _reference_point, p2 = point;
			auto l1 = std::numeric_limits<double>::max(), l2 = std::numeric_limits<double>::max();
			int i1 = 0, i2 = 0;
			for (int i = 0; i + 1 < _reference_path.size(); i++)
			{
				auto p = geometry::projection(_reference_point, _reference_path[i], _reference_path[i + 1]);
				if (geometry::colinear_segment_point(_reference_path[i], _reference_path[i + 1], p, geometry::ERR_FLOAT3))
				{
					auto l = geometry::distance2(p, point);
					if (l < l1)
					{
						l1 = l;
						i1 = i;
						p1 = p;
					}
				}
				p = geometry::projection(point, _reference_path[i], _reference_path[i + 1]);
				if (geometry::colinear_segment_point(_reference_path[i], _reference_path[i + 1], p, geometry::ERR_FLOAT3))
				{
					auto l = geometry::distance2(p, point);
					if (l < l2)
					{
						l2 = l;
						i2 = i;
						p2 = p;
					}
				}
			}

			l1 = l2 = 0;
			// compute length on reference_path
			for (int i = 0; i < i1 && i + 1 < _reference_path.size(); i++)
				l1 += geometry::distance(_reference_path[i], _reference_path[i + 1]);
			l1 += geometry::distance(_reference_path[i1], p1);

			for (int i = 0; i < i2 && i + 1 < _reference_path.size(); i++)
				l2 += geometry::distance(_reference_path[i], _reference_path[i + 1]);
			l2 += geometry::distance(_reference_path[i1], p2);

			// compute difference
			double diff = 0.0;
			int sign = 1;
			if (i1 < i2)
			{
				diff += geometry::distance(p1, _reference_path[i1 + 1]);
				for (int i = i1 + 1; i < i2 && i + 2 < _reference_path.size(); i++)
					diff += geometry::distance(_reference_path[i], _reference_path[i + 1]);
				diff += geometry::distance(_reference_path[i2], p2);
			}
			else if (i1 > i2)
			{
				diff += geometry::distance(p2, _reference_path[i2 + 1]);
				for (int i = i2 + 1; i < i1 && i + 2 < _reference_path.size(); i++)
					diff += geometry::distance(_reference_path[i], _reference_path[i + 1]);
				diff += geometry::distance(_reference_path[i1], p1);
				sign = -1;
			}
			else
			{
				diff += geometry::distance(p1, p2);
				sign = geometry::distance(_reference_path[i1], p1) < geometry::distance(_reference_path[i1], p2) ? 1 : -1;
			}

			_reference_pos += sign * diff;
			compute();
		}
	}
}

bool Text::point(glm::dvec2 point)
{
	_p1 = point;
	_update_origin = true;
	done(true);
	compute();

	return true;
}

double Text::distance(glm::dvec2 point)
{
	// one line per contour of the letters (_indices holds their numbers of vertices)
	double d = FLT_MAX;
	size_t first = 0;
	for (int count : _indices)
	{
		d = glm::min(d, strip_distance(_vertices, first, (size_t)count, point));
		first += count;
	}
	return d;
}

bool Text::is_over(glm::dvec2 point)
{
	if (_selected && anchor(point) != nullptr)
		return true;
	return _bounds.offset(Shape::precision).contains(point) && distance(point) < Shape::precision;
}

Anchor* Text::anchor(glm::dvec2 point)
{
	if (_a1->is_over(point))
	{
		_reference_point = point;
		return _a1;
	}
	// the anchors of the deformation are only seen, and taken, on a selected text
	if (_selected && _reference == -1)
		for (Anchor* a : _warp_anchors)
			if (a->is_over(point))
				return a;
	return nullptr;
}

std::vector<Anchor*> Text::anchors()
{
	std::vector<Anchor*> result({ _a1 });
	result.insert(result.end(), _warp_anchors.begin(), _warp_anchors.end());
	return result;
}

void Text::compute()
{
	if (!done())
		return;

	if (_update_origin)
	{
		if (_font != nullptr)
		{
			delete _font;
			_font = nullptr;
		}

		auto family = environment::font_family(_family);
		// the file of the style which is asked, else the regular one, else any file of the family
		struct Candidate { const std::string* path; int index; };
		std::vector<Candidate> candidates;
		if (_bold && _italic)
			candidates.push_back({ &family.bold_italic_path, family.bold_italic_index });
		else if (_bold)
			candidates.push_back({ &family.bold_path, family.bold_index });
		else if (_italic)
			candidates.push_back({ &family.italic_path, family.italic_index });
		candidates.push_back({ &family.regular_path, family.regular_index });
		candidates.push_back({ &family.bold_path, family.bold_index });
		candidates.push_back({ &family.italic_path, family.italic_index });
		candidates.push_back({ &family.bold_italic_path, family.bold_italic_index });
		for (const Candidate& c : candidates)
		{
			if (_font != nullptr || c.path->empty() || !std::filesystem::exists(*c.path))
				continue;
			try
			{
				_font = new Font(_family, *c.path, _bold, _italic, c.index);
			}
			catch (...)
			{
				_font = nullptr;
			}
		}
		if (_font == nullptr)
		{
			Logger::log("ERROR: font " + _family + " missing or not readable");
			_origin.clear();
			_transf.clear();
			_vertices.clear();
			_indices.clear();
		}

	}

	if (_font != nullptr)
	{
		auto t = _text;
		if (_mirror)
			t = stringex::reverse_utf8(t);

		// bounds is an array of characheters bounding box
		// we use the vertical middle axis as reference for matrix operation to orientate the letter with the shape reference position
		auto bounds = _font->get_text_bounds(t, (float)_height, (float)_inter);
		auto length = bounds.back().right();

		std::string test = "é";

		if (_update_origin)
		{
			_origin = _font->get_text_coordinates(t, _chars, (float)_height, (float)_inter);
			// the origin is on the base line: the letters grow from it
			for (std::vector<glm::dvec2>& line : _origin)
				for (glm::dvec2& v : line)
					v.y *= _stretch / 100.0;
		}

		_update_origin = false;

		// the text follows the path: each letter is moved to its place on the path and turned along it
		if (_reference != -1 && _reference_path.size() > 1)
		{
			_transf.clear();

			// a position read from an old file was the end of the text: it is now the start
			if (_reference_legacy)
			{
				_reference_pos = glm::max(0.0, glm::min(_reference_pos, _reference_length) - length);
				_reference_legacy = false;
			}

			double y = 0;
			double h = (double)_font->get_glyph('o')->height() * _stretch / 100.0;
			if (_position == TextPos::Middle)
				y = h / 2; // _font->height() / 2.0;
			else if (_position == TextPos::Down)
				y = h; // _font->height() * 2.0 / 3.0;

			// _origin reference is (0;0) coordinates
			// so we compute letter vertical axis coordinates for each letter
			std::vector<glm::dvec2> axis;
			int from = 0;
			for (int to : _chars)
			{
				if (to != -1) // -1 is for non graphical characters such as space char.
				{
					axis.push_back(glm::dvec2(bounds[axis.size()].left() + (bounds[axis.size()].right() - bounds[axis.size()].left()) / 2.0, y));
					from = to + 1;
				}
				else
					axis.push_back(geometry::vec2_empty);
			}

			// position and direction of the path at a distance from its start. On a closed path the distance goes round; on an open
			// path the first and the last segment go on in a straight line, so a letter is never out of place when the text is longer than the path
			bool closed = _reference_closed || geometry::distance(_reference_path.front(), _reference_path.back()) < 0.001;
			auto at = [&](double s, glm::dvec2& position, double& angle)
			{
				if (closed && _reference_length > 0)
				{
					s = std::fmod(s, _reference_length);
					if (s < 0)
						s += _reference_length;
				}
				int segment = 0;
				double done = 0;
				int last = (int)_reference_path.size() - 2;
				for (int i = 0; i <= last; i++)
				{
					auto l = geometry::distance(_reference_path[i], _reference_path[i + 1]);
					if (l < 0.00001 && i != last)
						continue;		// a segment of length zero has no direction
					segment = i;
					if (i == last || done + l >= s)
						break;
					done += l;
				}
				position = geometry::position(_reference_path[segment + 1], s - done, _reference_path[segment]);
				angle = geometry::oriented_angle(_reference_path[segment + 1], _reference_path[segment]);
			};

			// we will follow reference_path and apply appropriate translation/rotation/translation
			std::vector<glm::mat4> matrices;
			for (int a = 0; a < axis.size(); a++)
			{
				glm::dvec2 position;
				double angle = 0;
				at(_reference_pos + axis[a].x, position, angle);

				if (_mirror)
					angle = geometry::oriented_angle(angle + glm::pi<double>());

				// now we can compute the matrix
				auto m = glm::translate(glm::dvec3(-axis[a].x, -axis[a].y, 1));
				m = glm::rotate(angle, glm::dvec3(0.0, 0.0, 1.0)) * m;
				m = glm::translate(glm::dvec3(position.x, position.y, 1)) * m;

				matrices.push_back(m);

				if (a == 0)
					_reference_point = m * glm::dvec4(0, 0, 1, 1);
			}

			int index = 0;
			from = 0;
			for (int to : _chars)
			{
				if (to != -1) // -1 is for non graphical characters such as space char.
				{
					for (int i = from; i <= to; i++)
					{
						std::vector<glm::dvec2> c;
						for (auto v : _origin[i])
						{
							auto p = matrices[glm::min<int>(index, (int)matrices.size()-1)] * glm::vec4(v.x, v.y, 1, 1);
							c.push_back(glm::dvec2(p.x, p.y));
						}
						_transf.push_back(c);
					}
					from = to + 1;
				}
				index++;
			}
		}
		else
		{
			// if there is no reference, then the _origin coordinates are just 
			// translated to _p1 coordinates, as original coordinates uses (0;0) as origin
			_pt = _p1;
			_transf.clear();

			text_warp::Envelope envelope;
			if (_warp)
			{
				glm::dvec2 low(FLT_MAX), high(-FLT_MAX);
				for (const std::vector<glm::dvec2>& p : _origin)
					for (glm::dvec2 v : p)
					{
						low = glm::min(low, v);
						high = glm::max(high, v);
					}
				_warp_low = low.x <= high.x ? low : glm::dvec2(0);
				_warp_size = low.x <= high.x ? high - low : glm::dvec2(0);
				envelope.low = _warp_low;
				envelope.size = _warp_size;
				envelope.bottom = &_warp_bottom;
				envelope.top = &_warp_top;
				text_warp::apply((text_warp::Preset)_warp_preset, _warp_size, _warp_intensity / 100.0, _warp_bottom, _warp_top);
			}
			// flat lines leave the letters as they are: no segment is cut for nothing
			auto moved = [](const std::vector<glm::dvec2>& line) { for (glm::dvec2 d : line) if (d != glm::dvec2(0)) return true; return false; };
			const bool deform = _warp && _warp_size.x > 0 && _warp_size.y > 0 && (moved(_warp_bottom) || moved(_warp_top));

			for (const std::vector<glm::dvec2>& p : _origin)
			{
				// the tolerance follows the size of the letters: the same quality in millimetres and in inches
				_transf.push_back(deform ? envelope.map(p, _height * 0.002) : p);
				for (glm::dvec2& v : _transf.back())
					v += _pt;
			}
		}

		_indices.clear();
		_vertices.clear();
		for (std::vector<glm::dvec2> poly : _transf)
		{
			std::vector<glm::vec3> vertices;
			vertices.reserve(poly.size());
			for (glm::dvec2 v : poly)
				_vertices.push_back(glm::vec3(v.x, v.y, 0.0));
			_indices.push_back((int)poly.size());
		}

	}

	// update clip rect
	_bounds.max();

	for (glm::dvec2 p : _vertices)
	{
		_bounds.top_left.x = glm::min(_bounds.top_left.x, p.x);
		_bounds.top_left.y = glm::max(_bounds.top_left.y, p.y);
		_bounds.bottom_right.x = glm::max(_bounds.bottom_right.x, p.x);
		_bounds.bottom_right.y = glm::min(_bounds.bottom_right.y, p.y);
	}

	_bounds.top_left.x = glm::min(_bounds.top_left.x, _p1.x);
	_bounds.top_left.y = glm::max(_bounds.top_left.y, _p1.y);
	_bounds.bottom_right.x = glm::max(_bounds.bottom_right.x, _p1.x);
	_bounds.bottom_right.y = glm::min(_bounds.bottom_right.y, _p1.y);

	_bounds = _bounds.offset(PRECISION);

	Graphic::compute();
}

void Text::update()
{
	if (!done())
		return;

	if (_font != nullptr)
	{
		// update vertices
		_buffer->flush(_vertices);
	}

	// update anchors
	if (_reference != -1)
		_a1->point(_reference_point);
	else
		_a1->point(_pt);

	if (_warp && _reference == -1)
	{
		const int count = (int)_warp_bottom.size();
		for (int i = 0; i < (int)_warp_anchors.size(); i++)
			_warp_anchors[i]->point(_pt + warp_rest(i / count, i % count) + (i < count ? _warp_bottom : _warp_top)[i % count]);

		// the two lines: the flat box deformed
		_warp_samples = 16 * (count - 1) + 1;
		std::vector<glm::vec3> vertices;
		for (int line = 0; line < 2; line++)
			for (int i = 0; i < _warp_samples; i++)
			{
				const double u = (double)i / (_warp_samples - 1);
				const glm::dvec2 q = _pt + _warp_low + glm::dvec2(_warp_size.x * u, line == 0 ? 0.0 : _warp_size.y)
					+ text_warp::evaluate(line == 0 ? _warp_bottom : _warp_top, u);
				vertices.push_back(glm::vec3(q.x, q.y, 0.0));
			}
		if (_warp_buffer == nullptr)
			_warp_buffer = _render->create_buffer(vertices);
		else
			_warp_buffer->flush(vertices);
	}
}

void Text::draw()
{
	Graphic::draw();

	int previous = 0;
	for (int next : _indices)
	{
		_buffer->draw(_render->pr_line_strip(), previous, next);
		previous += next;
	}
}

void Text::draw_anchors()
{
	// draw anchors
	if (_selected /*&& _reference == -1*/)
	{
		_a1->draw();
		if (_warp && _reference == -1 && _warp_buffer != nullptr)
		{
			glm::vec4 color = _render->get_uniform_vec4("inner_color");
			_render->set_uniform("inner_color", config.decorationColor);
			_warp_buffer->draw(_render->pr_line_strip(), 0, _warp_samples);
			_warp_buffer->draw(_render->pr_line_strip(), _warp_samples, _warp_samples);
			_render->set_uniform("inner_color", color);
			for (Anchor* a : _warp_anchors)
				a->draw();
		}
	}
}

// the update of a text linked to a curve: an icon above the table of the properties
void Text::properties_toolbar()
{
	if (!on_button)
		return;
	// the link itself is set or removed with the icon of the top toolbar
	if (_reference != -1 && on_button("TEXT_REFRESH") && on_refresh_request)
		on_refresh_request(this);
}

void Text::properties()
{
	auto families = environment::fonts();
	auto cur_fam = environment::font_family(_family);

	if (_reference == -1)
	{
		auto position = _p1;
		if (property_point("Point", "##LP1", position))
			modify([&] { point(position); });
	}
	else
	{
		char t[40];
		sprintf_s(t, "%0.3f;%0.3f", _p1.x, _p1.y);
		property_text("Point", t);
	}

	auto content = _text;
	if (property_string(Lang::l("FONT_TEXT"), "##FT_TEXT", content))
		modify([&] { text(content); });

	// the table of characters: the symbols and the languages which can not be typed
	property_label(Lang::l("FONT_CHARMAP_TITLE"));
	if (ImGui::Button(Lang::l("FONT_CHARMAP"), ImVec2(-FLT_MIN, 0)))
		CharMap::instance().open();
	unsigned int picked = 0;
	if (CharMap::instance().draw(render(), cur_fam, picked))
	{
		auto inserted = _text + stringex::from_utf32(std::u32string(1, (char32_t)picked));
		modify([&] { text(inserted); });
	}

	std::vector<std::string> names;
	int family = 0;
	for (auto& f : families)
	{
		if (f.first == cur_fam.name)
			family = (int)names.size();
		names.push_back(f.first);
	}
	if (property_combo(Lang::l("FONT_FAMILY"), "##FAMILY", family, names))
		modify([&] { fontFamily(names[family]); });

	auto height = _height;
	if (property_float(Lang::l("FONT_HEIGHT"), "##FT_HEIGHT", height))
		modify([&] { this->height(height); });

	auto stretch = _stretch;
	if (property_updown(Lang::l("FONT_STRETCH"), "##FT_STRETCH", stretch, 5.0))
		this->stretch(stretch);

	if (!cur_fam.bold_path.empty() || !cur_fam.bold_italic_path.empty())
	{
		bool bd = _bold;
		if (property_bool(Lang::l("FONT_BOLD"), "##FT_BOLD", bd))
			modify([&] { bold(bd); });
	}

	if (!cur_fam.italic_path.empty() || !cur_fam.bold_italic_path.empty())
	{
		bool it = _italic;
		if (property_bool(Lang::l("FONT_ITALIC"), "##FT_ITALIC", it))
			modify([&] { italic(it); });
	}

	auto inter = _inter;
	if (property_float(Lang::l("FONT_INTER"), "##FT_INTER", inter))
		modify([&] { this->inter(inter); });

	bool mr = _mirror;
	if (property_bool(Lang::l("FONT_MIRROR"), "##FT_MIRROR", mr))
		modify([&] { mirror(mr); });

	if (_reference == -1)
	{
		bool deform = _warp;
		if (property_bool(Lang::l("FONT_WARP"), "##FT_WARP", deform))
			modify([&] { warp(deform); });
		if (_warp)
		{
			int preset = _warp_preset;
			std::vector<std::string> presets;
			for (int i = 0; i < text_warp::preset_count; i++)
				presets.push_back(Lang::l("FONT_WARP_PRESET" + std::to_string(i)));
			if (property_combo(Lang::l("FONT_WARP_PRESET"), "##FT_WARP_PRESET", preset, presets))
				modify([&] { warp_preset(preset); });
			if (_warp_preset != 0)
			{
				// the undo step of a slider is pushed by the helper
				double intensity = _warp_intensity;
				if (property_slider(Lang::l("FONT_WARP_INTENSITY"), "##FT_WARP_INTENSITY", intensity, -100.0, 100.0))
					warp_intensity(intensity);
			}

			int count = warp_anchors();
			// the icon of the reset is on the line of the number: the field leaves it its width (icon of 15 and its frame)
			if (property_int(Lang::l("FONT_WARP_ANCHORS"), "##FT_WARP_ANCHORS", count, 17.0 + ImGui::GetStyle().ItemSpacing.x))
				modify([&] { warp_anchors(count); });
			ImGui::SameLine();
			if (on_button && on_button("TEXT_WARP_RESET"))
				modify([&] { warp_reset(); });
		}
	}

	if (_reference != -1)
	{
		int position = (int)_position;
		std::vector<std::string> positions;
		for (int i = 0; i < 3; i++)
			positions.push_back(Lang::l("FONT_POS" + std::to_string(i)));
		if (property_combo(Lang::l("FONT_POSITION"), "##FT_POSITION", position, positions))
			modify([&] { _position = (TextPos)position; compute(); });

		// the start of the text along the path; the undo step of a slider is pushed by the helper
		auto reference = _reference_pos;
		if (property_slider(Lang::l("FONT_LENGTH"), "##REF_LENGTH", reference, 0.0, _reference_length))
			reference_pos(reference);
	}
}

std::string Text::write()
{
	std::string result =
		std::to_string((short)type()) + ';' +
		std::to_string(id()) + ';' +
		parent() + ';' +
		_name + ';' +
		_family + ';' +
		stringex::to_escape(_text) + ';' +
		std::to_string(_italic) + ';' +
		std::to_string(_bold) + ';' +
		std::to_string(_height) + ';' +
		stringex::to_string(_p1.x) + ';' +
		stringex::to_string(_p1.y) + ';' +
		std::to_string(_reference) + ';' +
		stringex::to_string(_reference_pos) + ';' +
		std::to_string(_reference_closed) + ';' +
		std::to_string((int)_position) + ';' +
		std::to_string(_mirror) + ';' +
		stringex::to_string(_inter) + ';' +
		std::to_string(_reference_path.size()) + ';';

	for (int i = 0; i < _reference_path.size(); i++)
		result += std::to_string(_reference_path[i].x) + ';' + std::to_string(_reference_path[i].y) + ';';

	// 1: the position is the start of the text (older files have no marker: the position was its end)
	result += "1;" + WS(block());

	// the deformation: W, the number of anchors of a line, the displacements of the bottom line then of the top line
	if (_warp)
	{
		result += "W;" + std::to_string(_warp_bottom.size()) + ';';
		for (const std::vector<glm::dvec2>* line : { &_warp_bottom, &_warp_top })
			for (glm::dvec2 d : *line)
				result += std::to_string(d.x) + ';' + std::to_string(d.y) + ';';
		// the preset of the lines, ignored by the versions which do not know it: S, its number, its intensity
		if (_warp_preset != 0)
			result += "S;" + std::to_string(_warp_preset) + ';' + std::to_string(_warp_intensity) + ';';
	}

	// the height of the letters in percent, ignored by the versions which do not know it
	if (_stretch != 100.0)
		result += "V;" + std::to_string(_stretch) + ';';

	return result;
}

void Text::read(std::string value, double version)
{
	auto data = stringex::split(value, ';');

	// data[0] = type
	_id = (unsigned int)std::stoi(data[1]);
	parent(data[2]);
	_name = data[3];
	_family = data[4];
	_text = stringex::from_escape(data[5]);
	_italic = (bool)std::stoi(data[6]);
	_bold = (bool)std::stoi(data[7]);
	_height = std::stod(data[8]);
	_p1.x = std::stod(data[9]);
	_p1.y = std::stod(data[10]);
	_reference = std::stoi(data[11]);
	_reference_pos = std::stod(data[12]);
	_reference_closed = (bool)std::stoi(data[13]);
	_position = (TextPos)std::stoi(data[14]);
	_mirror = (bool)std::stoi(data[15]);
	_inter = std::stod(data[16]);

	int count = std::stoi(data[17]) * 2;
	
	_reference_path.clear();
	for (int i = 0; i < count; i+=2)
	{
		double x = std::stod(data[18 + i]);
		double y = std::stod(data[18 + i + 1]);
		_reference_path.push_back(glm::dvec2(x, y));
	}
	_update_origin = true;

	// an older file has no marker after the path: the position was the end of the text
	size_t marker = 18 + (size_t)count;
	_reference_legacy = _reference != -1 && !(marker < data.size() && data[marker] == "1");
	RS(_block, marker + 1);

	_warp = false;
	_warp_bottom.clear();
	_warp_top.clear();
	_warp_preset = 0;
	_warp_intensity = 50.0;
	const size_t w = marker + 2;
	_stretch = 100.0;
	for (size_t i = w; i + 1 < data.size(); i++)
		if (data[i] == "V")
			_stretch = glm::clamp(std::stod(data[i + 1]), 10.0, 1000.0);
	if (w + 1 < data.size() && data[w] == "W")
	{
		const size_t anchors = (size_t)std::stoi(data[w + 1]);
		if (anchors >= 2 && anchors <= 64 && w + 2 + anchors * 4 <= data.size())
		{
			for (size_t i = 0; i < anchors * 2; i++)
				(i < anchors ? _warp_bottom : _warp_top).push_back(glm::dvec2(std::stod(data[w + 2 + i * 2]), std::stod(data[w + 3 + i * 2])));
			_warp = true;

			const size_t s = w + 2 + anchors * 4;
			if (s + 2 < data.size() && data[s] == "S")
			{
				_warp_preset = glm::clamp(std::stoi(data[s + 1]), 0, text_warp::preset_count - 1);
				_warp_intensity = glm::clamp(std::stod(data[s + 2]), -100.0, 100.0);
			}
		}
	}
	warp_sync();

	_reference_length = 0;
	if (count)
	{
		for (int i = 0; i + 1 < _reference_path.size(); i++)
			_reference_length += geometry::distance(_reference_path[i], _reference_path[i + 1]);
	}

	done(true);
	compute();
}