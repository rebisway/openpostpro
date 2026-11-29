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

#include "circle.h"
#include "geometry.h"
#include "imgui.h"
#include "logger.h"
#include <lang.h>
#include "stringex.h"
#include <config.h>
#include <history.h>

Circle::Circle(Renderer* r) : Shape(r)
{
	_a1 = new Anchor(r);
	_a2 = new Anchor(r);
}

Circle::~Circle()
{
	// deleting anchors
	delete _a1;
	delete _a2;

	// deleting graphic buffer
	_render->delete_buffer(_buffer);
}

Shape* Circle::clone()
{
	Circle* c = new Circle(_render);
	c->center(_center);
	// not radius(): it refuses a radius of 0 (a file can hold one) and the copy would get the default radius
	c->_radius = _radius;
	c->done(true);
	c->compute();
	return c;
}

void Circle::center(glm::dvec2 p)
{
	if (_center != p)
	{
		//if (done())
		//	History::undo(HistoryActionType::Modify, write());

		_center = p;
		if (_radius > 0)
		{
			done(true);
			compute();
		}
	}
}

void Circle::radius(double r)
{
	if (r > 0 && r != _radius) 
	{ 
		//if (done())
		//	History::undo(HistoryActionType::Modify, write());

		_radius = r;
		done(true); 
		compute(); 
	}
}

void Circle::set(glm::dvec2 p, double r)
{
	if (_center != p || (r > 0 && r != _radius))
	{
		//if (done())
		//	History::undo(HistoryActionType::Modify, write());

		_center = p;
		if (r > 0)
		{
			_radius = r;
			done(true);
			compute();
		}
	}
}

void Circle::transform(glm::tmat4x4<double> mat)
{
	auto p = glm::dvec2(_center.x + _radius, _center.y);
	_center = mat * glm::vec4(_center.x, _center.y, 1, 1);
	p = mat * glm::vec4(p.x, p.y, 1, 1);
	// the radius is the distance between the center and the moved point (a division by the radius gave NaN for a radius of 0)
	_radius = geometry::distance(_center, p);
	compute();
}

void Circle::move(glm::dvec2 point)
{
	if (_center != geometry::vec2_empty)
	{
		if (modification() == _a1) // mouse on center, so we move the circle
			_center = point;
		else
			_radius = glm::distance(_center, point);
		compute();
	}
}

bool Circle::point(glm::dvec2 point)
{
	if (_center == geometry::vec2_empty)
	{
		_center = point;
		return false;
	}
	else
	{
		_radius = glm::distance(_center, point);
		done(true);
		compute();
		return true;
	}
}

double Circle::distance(glm::dvec2 point)
{
	return glm::abs(glm::distance(_center, point) - _radius);
}

bool Circle::is_over(glm::dvec2 point)
{
	// a selected circle is also taken by its center
	return distance(point) < Shape::precision || (_selected && glm::distance(_center, point) < Shape::precision);
}

Anchor* Circle::anchor(glm::dvec2 point)
{
	if (_a1->is_over(point))
		return _a1;
	if (_a2->is_over(point))
		return _a2;
	return nullptr;
}

std::vector<Anchor*> Circle::anchors()
{
	return std::vector<Anchor*>({_a1, _a2});
}

std::vector<glm::dvec2> Circle::magnets()
{
	if (done())
	{
		return std::vector<glm::dvec2>({
		   _a1->point(),
		   _a2->point(),
		   glm::dvec2(_center.x - _radius, _center.y),
		   glm::dvec2(_center.x, _center.y + _radius),
		   glm::dvec2(_center.x, _center.y - _radius),
			});
	}
	else
		return std::vector<glm::dvec2>();
}

Shape* Circle::symmetry(glm::dvec2 p1, glm::dvec2 p2)
{
	Circle* c = new Circle(_render);
	c->center(geometry::symmetry(_center, p1, p2));
	c->radius(_radius);
	c->done(true);
	c->compute();
	return c;
}

Shape* Circle::symmetry(glm::dvec2 center)
{
	Circle* c = new Circle(_render);
	c->center(geometry::symmetry(_center, center));
	c->radius(_radius);
	c->done(true);
	c->compute();
	return c;
}

void Circle::compute()
{
	if (_center != geometry::vec2_empty)
	{
		_bounds = geometry::rectangle(_center.x - _radius, _center.y + _radius, _center.x + _radius, _center.y - _radius);

		std::vector<glm::dvec2> coordinates = geometry::circle(_radius, 0.5);

		// update vertices
		_vertices.clear();
		for (glm::dvec2 v : coordinates)
			_vertices.push_back(glm::vec3(v.x + _center.x, v.y + _center.y, 0));
		_vertices.push_back(_vertices.front());
	}

	Graphic::compute();
}

void Circle::update()
{
	if (_center != geometry::vec2_empty)
	{
		if (_buffer == nullptr)
		{
			_buffer = _render->create_buffer(_vertices);
		}
		else
			_buffer->flush(_vertices);

		_a1->point(_center);
		_a2->point(glm::dvec2(_center.x + _radius, _center.y));
	}
}

void Circle::draw()
{
	Graphic::draw();

	if (_buffer == nullptr) return;

	if (!done())
		_render->set_uniform("inner_color", config.decorationColor);

	_buffer->draw(_render->pr_line_strip());
}

void Circle::draw_anchors()
{
	// draw anchors
	if (_selected)
	{
		_a1->draw();
		_a2->draw();
	}
}

void Circle::properties()
{
	auto center = _center;
	if (property_point(Lang::l("CENTER"), "##0", center))
		modify([&] { this->center(center); });

	auto radius = _radius;
	if (property_float(Lang::l("RADIUS"), "##1", radius))
		modify([&] { this->radius(radius); });

	auto diameter = _radius * 2;
	if (property_float(Lang::l("DIAMETER"), "##2", diameter))
		modify([&] { this->radius(diameter / 2.0); });
}

std::string Circle::write()
{
	return
		std::to_string((short)type()) + ';' +
		std::to_string(id()) + ';' +
		parent() + ';' +
		_name + ';' +
		stringex::to_string(_center.x) + ';' +
		stringex::to_string(_center.y) + ';' +
		stringex::to_string(_radius) + ';' +
		WS(block());
}

void Circle::read(std::string value, double version)
{
	auto data = stringex::split(value, ';');
	if (data.size() == 7 || data.size() == 8)
	{
		// data[0] = type
		_id = (unsigned int)std::stoi(data[1]);
		parent(data[2]);
		_name = data[3];
		_center.x = std::stod(data[4]);
		_center.y = std::stod(data[5]);
		_radius = std::stod(data[6]);
		RS(_block, 7);

		done(true);
		compute();
	}
}
