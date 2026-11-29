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

#include "ellipse.h"
#include "geometry.h"
#include "imgui.h"
#include "lang.h"
#include "stringex.h"
#include "logger.h"
#include "config.h"
#include <glm/gtx/transform.hpp>
#include <history.h>


Ellipse::Ellipse(Renderer* r) : Shape(r)
{
	std::vector<glm::vec3> vertices{ glm::vec3(0.0, 0.0, 0.0), glm::vec3(0.0, 0.0, 0.0) };
	_buffer = r->create_buffer(vertices);

	_a1 = new Anchor(r);
	_a2 = new Anchor(r);
	_a3 = new Anchor(r);

	_start = 0.0;
	_stop = 2 * glm::pi<double>();
}

Ellipse::~Ellipse()
{
	// deleting anchors
	delete _a1;
	delete _a2;
	delete _a3;

	// deleting graphic buffer
	_render->delete_buffer(_buffer);
}

Shape* Ellipse::clone()
{
	Ellipse* e = new Ellipse(_render);
	// the start and the stop of an elliptic arc too
	e->set(_center, _minor, _major, _start, _stop, _angle);
	e->done(true);
	e->compute();
	return e;
}

std::vector<glm::dvec2> Ellipse::coordinates()
{
	return _coordinates;
}

void Ellipse::reverse()
{
	//_angle = -_angle;
	//auto p = _start;
	//_start = _stop;
	//_stop = p;
	//compute();
}

void Ellipse::center(glm::dvec2 value)
{
	if (_center != value)
	{
		//if (done())
		//	History::undo(HistoryActionType::Modify, write());

		_center = value;
		if (_minor > 0 && _major > 0)
		{
			done(true);
			compute();
		}
	}
}

void Ellipse::start(double value)
{
	if (_start != value)
	{
		//if (done())
		//	History::undo(HistoryActionType::Modify, write());

		_start = value;
		if (_minor > 0 && _major > 0)
		{
			done(true);
			compute();
		}
	}
}

void Ellipse::stop(double value)
{
	if (_stop != value)
	{
		//if (done())
		//	History::undo(HistoryActionType::Modify, write());

		_stop = value;
		if (_minor > 0 && _major > 0)
		{
			done(true);
			compute();
		}
	}
}

void Ellipse::minor(double value)
{
	if (_minor != value)
	{
		//if (done())
		//	History::undo(HistoryActionType::Modify, write());

		_minor = value;
		if (_minor > 0 && _major > 0)
		{
			done(true);
			compute();
		}
	}
}

void Ellipse::major(double value)
{
	if (_major != value)
	{
		//if (done())
		//	History::undo(HistoryActionType::Modify, write());

		_major = value;
		if (_minor > 0 && _major > 0)
		{
			done(true);
			compute();
		}
	}
}

void Ellipse::angle(double value)
{
	if (_angle != value)
	{
		//if (done())
		//	History::undo(HistoryActionType::Modify, write());

		_angle = value;
		if (_minor > 0 && _major > 0)
		{
			done(true);
			compute();
		}
	}
}

void Ellipse::set(glm::dvec2 center, double minor, double major, double start, double stop, double angle)
{
	if (_center != center || _minor != minor || _major != major || _start != start || _stop != stop || _angle != angle)
	{
		//if (done())
		//	History::undo(HistoryActionType::Modify, write());

		_center = center;
		_minor = minor;
		_major = major;
		_start = start;
		_stop = stop;
		_angle = angle;
		if (_minor > 0 && _major > 0)
		{
			done(true);
			compute();
		}
	}
}

Anchor* Ellipse::anchor(glm::dvec2 point)
{
	if (_a1->is_over(point))
		return _a1;
	if (_a2->is_over(point))
		return _a2;
	if (_a3->is_over(point))
		return _a3;
	return nullptr;
}

std::vector<Anchor*> Ellipse::anchors()
{
	return std::vector<Anchor*>({_a1, _a2, _a3});
}

std::vector<glm::dvec2> Ellipse::magnets()
{
	std::vector<glm::dvec2> points;
	if (done())
	{
		if (modification() == nullptr)
		{
			points.push_back(_center);
			points.push_back(_a2->point());
			points.push_back(_a3->point());
			points.push_back(geometry::symmetry(_a2->point(), _center));
			points.push_back(geometry::symmetry(_a3->point(), _center));
		}
	}
	else
		points.push_back(_center);

	return points;
}

Shape* Ellipse::symmetry(glm::dvec2 p1, glm::dvec2 p2)
{
	Ellipse* e = new Ellipse(_render);
	e->center(geometry::symmetry(_center, p1, p2));
	e->minor(_minor);
	e->major(_major);
	e->angle(_angle);
	e->done(true);
	e->compute();
	return e;
}

Shape* Ellipse::symmetry(glm::dvec2 center)
{
	Ellipse* e = new Ellipse(_render);
	e->center(geometry::symmetry(_center, center));
	e->minor(_minor);
	e->major(_major);
	e->angle(_angle);
	e->done(true);
	e->compute();
	return e;
}

void Ellipse::transform(glm::tmat4x4<double> mat)
{
	_center = mat * glm::vec4(_center.x, _center.y, 1, 1);
	compute();
}

void Ellipse::move(glm::dvec2 point)
{
	if (done())
	{
		if (_a1 == modification())
			_center = point;
		else if (_a2 == modification())
		{
			auto pmin = geometry::position(glm::half_pi<double>() + _angle, _minor / 2.0, _center);
			auto projection = geometry::projection(point, _center, pmin);
			if (projection.y != point.y)
				_minor = _minor;
			_minor = glm::distance(_center, projection) * 2;
		}
		else if (_a3 == modification())
		{
			auto pmaj = geometry::position(_angle, _major / 2.0, _center);
			auto projection = geometry::projection(point, _center, pmaj);
			_major = glm::distance(_center, projection) * 2;
		}
	}
	else if (_center != geometry::vec2_empty)
	{
		if (_major == -1)
		{
			_vertices[1] = glm::vec3(point, 0.0);
		}
		else
		{
			auto h = geometry::position(_angle + glm::half_pi<double>(), 100.0, _center);
			auto p = geometry::projection(point, _center, h);
			_minor = glm::distance(_center, p) * 2.0;
		}
	}
	compute();
}

bool Ellipse::point(glm::dvec2 point)
{
	if (_center == geometry::vec2_empty)
	{
		_center = point;
		_vertices.push_back(glm::vec3(_center, 0.0));
		_vertices.push_back(glm::vec3(_center, 0.0));
	}
	else if (_major == -1)
	{
		_major = glm::distance(_center, point);
		_center = geometry::middle(_center, point);
		_angle = geometry::oriented_angle(point, _center);
	}
	else
	{
		auto h = geometry::position(_angle + glm::half_pi<double>(), 100.0, _center);
		auto p = geometry::projection(point, _center, h);
		_minor = glm::distance(_center, p) * 2.0;
		done(true);
		compute();
		return true;
	}
	return false;
}


double Ellipse::distance(glm::dvec2 point)
{
	// the last 4 vertices are the axes
	return _vertices.size() > 4 ? strip_distance(_vertices, 0, _vertices.size() - 4, point) : FLT_MAX;
}

bool Ellipse::is_over(glm::dvec2 point)
{
	return _a1->is_over(point) || distance(point) < Shape::precision;
}

void Ellipse::compute()
{
	if (done())
	{
		_coordinates = geometry::ellipse(_center, _minor, _major, _start, _stop, _angle, 0.5);

		// update clip rect
		_bounds.max();
		for (glm::dvec2 p : _coordinates)
		{
			_bounds.top_left.x = (glm::min)(_bounds.top_left.x, p.x);
			_bounds.top_left.y = (glm::max)(_bounds.top_left.y, p.y);
			_bounds.bottom_right.x = (glm::max)(_bounds.bottom_right.x, p.x);
			_bounds.bottom_right.y = (glm::min)(_bounds.bottom_right.y, p.y);
		}

		// update vertices
		//std::vector<glm::vec3> vertices;
		_vertices.clear();
		for (glm::dvec2 v : _coordinates)
			_vertices.push_back(glm::vec3(v.x, v.y, 0));

		// add vertices to draw selected lines
		auto pmin = geometry::position(glm::half_pi<double>() + _angle, _minor / 2.0, _center);
		auto pmaj = geometry::position(_angle, _major / 2.0, _center);
		_vertices.push_back(glm::vec3(pmin, 0.0));
		_vertices.push_back(glm::vec3(geometry::symmetry(pmin, _center), 0.0));
		_vertices.push_back(glm::vec3(geometry::symmetry(pmaj, _center), 0.0));
		_vertices.push_back(glm::vec3(pmaj, 0.0));
	}
	else if (_center != geometry::vec2_empty)
	{
		if (_major != -1)
		{
			_vertices.clear();
			std::vector<glm::dvec2> coordinates = geometry::ellipse(_center, _minor, _major, _start, _stop, _angle, 0.5);
			for (glm::dvec2 v : coordinates)
				_vertices.push_back(glm::vec3(v.x, v.y, 0));
		}
	}

	Graphic::compute();
}

void Ellipse::update()
{
	if (done())
	{
		if (_buffer == nullptr)
			_buffer = _render->create_buffer(_vertices);
		else
			_buffer->flush(_vertices);

		auto pmin = geometry::position(glm::half_pi<double>() + _angle, _minor / 2.0, _center);
		auto pmaj = geometry::position(_angle, _major / 2.0, _center);

		_a1->point(_center);
		_a2->point(pmin);
		_a3->point(pmaj);
	}
	
	if (_vertices.size() > 1)
	{
		if (_buffer == nullptr)
			_buffer = _render->create_buffer(_vertices);
		else
			_buffer->flush(_vertices);
	}
}

void Ellipse::draw()
{
	Graphic::draw();

	if (_buffer->size() < 4)
		_buffer->draw(_render->pr_lines());
	else
		_buffer->draw(_render->pr_line_strip(), 0, (int)_buffer->size() - 4);
}

void Ellipse::draw_anchors()
{
	// draw anchors
	if (_selected)
	{
		if (config.show_decoration)
		{
			_render->set_uniform("inner_color", config.decorationColor);
			_buffer->draw(_render->pr_lines(), (int)_buffer->size() - 4, 4);
		}

		_a1->draw();
		_a2->draw();
		_a3->draw();
	}
}

void Ellipse::properties()
{
	auto center = _center;
	if (property_point(Lang::l("CENTER"), "##CENTER", center))
		modify([&] { this->center(center); });

	auto minor = _minor;
	if (property_float(Lang::l("MINOR"), "##MINOR", minor))
		modify([&] { this->minor(minor); });

	auto major = _major;
	if (property_float(Lang::l("MAJOR"), "##MAJOR", major))
		modify([&] { this->major(major); });

	auto start = glm::degrees(_start);
	if (property_float(Lang::l("START_ANGLE"), "##START_ANGLE", start))
		modify([&] { this->start(glm::radians(start)); });

	auto stop = glm::degrees(_stop);
	if (property_float(Lang::l("STOP_ANGLE"), "##STOP_ANGLE", stop))
		modify([&] { this->stop(glm::radians(stop)); });

	auto angle = glm::degrees(_angle);
	if (property_float(Lang::l("ANGLE"), "##ANGLE", angle))
		modify([&] { this->angle(glm::radians(angle)); });
}

std::string Ellipse::write()
{
	return
		std::to_string((short)type()) + ';' +
		std::to_string(id()) + ';' +
		parent() + ';' +
		_name + ';' +
		stringex::to_string(_center.x) + ';' +
		stringex::to_string(_center.y) + ';' +
		stringex::to_string(_major) + ';' +
		stringex::to_string(_minor) + ';' +
		stringex::to_string(_start) + ';' +
		stringex::to_string(_stop) + ';' +
		stringex::to_string(_angle) + ';' +
		WS(block());
}

void Ellipse::read(std::string value, double version)
{
	auto data = stringex::split(value, ';');
	if (data.size() == 11 || data.size() == 12)
	{
		// data[0] = type
		_id = (unsigned int)std::stoi(data[1]);
		parent(data[2]);
		_name = data[3];
		_center.x = std::stod(data[4]);
		_center.y = std::stod(data[5]);
		_major = std::stod(data[6]);
		_minor = std::stod(data[7]);
		_start = std::stod(data[8]);
		_stop = std::stod(data[9]);
		_angle = std::stod(data[10]);
		RS(_block, 11);

		done(true);
		compute();
	}
}