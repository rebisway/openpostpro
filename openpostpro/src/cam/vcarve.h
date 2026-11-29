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

/************************************************************************
* V carving: a V cutter follows the medial axis of closed contours, as
* deep as the width of the stroke asks
*************************************************************************/

#pragma once
#ifndef _VCARVE_H
#define _VCARVE_H

#include "toolpath.h"
#include "tool.h"
#include <lang.h>
#include "stringex.h"
#include <medial_axis.h>

// What the toolpath does: everything with the V cutter; the V cutter on the strokes and the walls only, the flat bottom being left
// to another toolpath; the flat bottom with a straight mill (its radius is the one of the operation).
enum class VCarveMode
{
	Complete,
	Contours,
	FlatBottom
};

class VCarve : public Toolpath
{
private:
	VCarveMode _mode = VCarveMode::Complete;
	double _angle = 90;		// included angle of the cutter, in degrees
	double _tip = 0;			// diameter of the flat at its point
	double _step = 0;		// distance between the points of the contours (precision); 0: from the size of the drawing

	double _max_depth = 0;	// the carving does not go deeper (positive; 0: no limit): the wider places get a flat bottom
	double _floor = 0;		// distance between the lines which clear the flat bottom (0: only its limit is done)

	// the length of a segment of a contour
	static void flatten(const Segment& from, glm::dvec2 to, double step, std::vector<glm::dvec2>& points)
	{
		points.push_back(from.point);
		if (from.type == SegmentType::Line)
			return;
		const glm::dvec2 a = from.point - from.center;
		const double radius = glm::length(a);
		double sweep = 6.28318530718;
		if (from.type == SegmentType::Arc)
		{
			const glm::dvec2 b = to - from.center;
			sweep = std::atan2(a.x * b.y - a.y * b.x, glm::dot(a, b));
			if (from.cw)
				sweep = -sweep;
			if (sweep <= 0.000001)
				sweep += 6.28318530718;
		}
		const int pieces = (std::max)(2, (int)std::ceil(radius * sweep / step));
		for (int i = 1; i < pieces; i++)
		{
			const double t = (from.cw ? -sweep : sweep) * i / pieces;
			points.push_back(from.center + glm::dvec2(a.x * std::cos(t) - a.y * std::sin(t), a.x * std::sin(t) + a.y * std::cos(t)));
		}
	}

public:
	GraphicType type() override { return GraphicType::CamVCarve; }

	VCarve(Renderer* r) : Toolpath(r) {}

	double angle() { return _angle; }
	void angle(double value) { _angle = glm::clamp(value, 1.0, 179.0); compute(); }
	double tip() { return _tip; }
	void tip(double value) { _tip = (std::max)(0.0, value); compute(); }
	double step() { return _step; }
	void step(double value) { _step = (std::max)(0.0, value); compute(); }

	VCarveMode mode() { return _mode; }
	void mode(VCarveMode value) { _mode = value; compute(); }

	double max_depth() { return _max_depth; }
	void max_depth(double value) { _max_depth = (std::max)(0.0, value); compute(); }
	double floor_step() { return _floor; }
	void floor_step(double value) { _floor = (std::max)(0.0, value); compute(); }

	// The V cutter of the operation gives its shape. The angle of a flat bottom is the one of the walls, left by the cutter of
	// another operation: its own straight mill does not change it. The carving goes down to the depth of the operation.
	void tool_specs(const ToolSpecs& specs) override
	{
		bool changed = false;
		auto set = [&](double& value, double to)
		{
			if (value != to)
			{
				value = to;
				changed = true;
			}
		};
		if (_mode != VCarveMode::FlatBottom && specs.tip == TipShape::Cone)
		{
			set(_angle, glm::clamp(specs.angle, 1.0, 179.0));
			const double tip = (std::max)(0.0, specs.tip_diameter);
			if (tip != _tip && _mode == VCarveMode::Complete)
				_floor = tip * 0.8;
			set(_tip, tip);
		}
		set(_max_depth, (std::max)(0.0, specs.depth));
		if (changed)
			compute();
	}

	// the half width of a stroke from which the cutter is at the maximum depth
	double limit_radius() const
	{
		return _tip / 2 + wall_width();
	}

	// the width of the sloped wall seen from above: the flat bottom starts at this distance of the contours
	double wall_width() const
	{
		return _max_depth * std::tan(_angle * 3.14159265359 / 360);
	}

	// the depth (negative, from the surface) where the cutter touches both sides of a stroke of half width `radius`
	double depth_of(double radius) const
	{
		return -(std::max)(0.0, radius - _tip / 2) / std::tan(_angle * 3.14159265359 / 360);
	}

	// the curves of the toolpath: lines whose segments keep the depth of their start (Segment::depth)
	void calculate()
	{
		_computed.clear();
		if (_tree == nullptr)
			return;
		std::vector<Curve> curves = _tree->curves();
		glm::dvec2 low(1e30), high(-1e30);
		for (Curve& c : curves)
			for (const Segment& s : c)
			{
				const glm::dvec2 r = s.type == SegmentType::Line ? glm::dvec2(0) : glm::dvec2(s.type == SegmentType::Circle ? s.radius : glm::distance(s.point, s.center));
				const glm::dvec2 p = s.type == SegmentType::Circle ? s.center : s.point;
				low = glm::min(low, p - r);
				high = glm::max(high, p + r);
			}
		if (low.x > high.x)
			return;
		// by default a 2000th of the biggest side of the drawing: the same precision in millimetres and in inches
		const double extent = (std::max)(high.x - low.x, high.y - low.y);
		const double step = _step > 0 ? _step : extent / 2000;
		if (step <= 0)
			return;

		std::vector<std::vector<glm::dvec2>> contours;
		for (Curve& c : curves)
		{
			const bool circle = c.size() > 0 && c[0].type == SegmentType::Circle;
			if (!circle && !c.closed())
				continue;
			std::vector<glm::dvec2> points;
			for (size_t i = 0; i < c.size(); i++)
				if (i + 1 < c.size() || c[i].type == SegmentType::Circle)
					flatten(c[i], c[i + 1 < c.size() ? i + 1 : i].point, step, points);
			if (points.size() > 2)
				contours.push_back(points);
		}

		// the branches are smoothed and lightened, then chained: the tool comes back along a carved line (up to a twentieth of the
		// drawing) instead of going up
		if (_mode == VCarveMode::FlatBottom)
		{
			// the straight mill clears what is further from the contours than the walls: its center stays at its radius of them,
			// lines every `floor step` (its radius by default) up to the middle of the widest places
			if (_max_depth <= 0 || _radius <= 0)
				return;
			const medial::Field field(contours, (std::max)(step, extent / 1500));
			const double first = wall_width() + _radius;
			const double apart = _floor > 0 ? (std::min)(_floor, _radius * 1.8) : _radius;
			std::vector<medial::Branch> lines;
			for (int k = 0; k < 2000 && first + k * apart < field.biggest(); k++)
			{
				const auto ring = field.lines(first + k * apart);
				lines.insert(lines.end(), ring.begin(), ring.end());
			}
			for (const medial::Branch& line : medial::refine(lines, step * 0.15, [](double) { return 0.0; }))
			{
				Curve c;
				for (const medial::Point& p : line)
				{
					Segment s(p.position);
					s.depth = -_max_depth;
					c.push_back(s);
				}
				if (c.size() > 1)
					_computed.push_back(c);
			}
			return;
		}

		auto height = [this](double radius) { return depth_of(radius); };
		auto branches = medial::refine(medial::axis(contours, step), step * 0.15, height);
		std::vector<medial::Branch> bottom;
		if (_max_depth > 0)
		{
			// where a stroke is too wide for the depth: the axis stops, the cutter follows the lines at the distance which gives the
			// maximum depth (the walls), then lines further inside clear the flat bottom
			const double limit = limit_radius();
			branches = medial::below(branches, limit);
			const medial::Field field(contours, (std::max)(step, extent / 1500));
			bottom = field.lines(limit);
			if (_mode == VCarveMode::Complete && _floor > 0)
				for (int k = 1; k < 2000 && limit + k * _floor < field.biggest(); k++)
				{
					const auto ring = field.lines(limit + k * _floor);
					bottom.insert(bottom.end(), ring.begin(), ring.end());
				}
			// all of them at the maximum depth
			for (medial::Branch& line : bottom)
				for (medial::Point& p : line)
					p.radius = limit;
			bottom = medial::refine(bottom, step * 0.15, height);
		}
		std::vector<medial::Branch> paths = medial::join(branches, extent / 20);
		paths.insert(paths.end(), bottom.begin(), bottom.end());
		for (const medial::Branch& branch : paths)
		{
			Curve c;
			for (const medial::Point& p : branch)
			{
				Segment s(p.position);
				s.depth = depth_of(p.radius);
				c.push_back(s);
			}
			if (c.size() > 1)
				_computed.push_back(c);
		}
	}

	void update() override
	{
		calculate();
		generate_data(_computed);
		_deco_indices.clear();
	}

	// the toolpath is made from all the contours
	void refresh(TreeCurve* value) override
	{
		_tree = value;
		compute();
	}

	std::vector<Curve> coordinates() override { return _computed; }

	void properties() override
	{
		int index = (int)_mode;
		if (property_combo(Lang::l("MODE"), "##VC_MODE", index, { Lang::t("VCARVE_COMPLETE"), Lang::t("VCARVE_CONTOURS"), Lang::t("VCARVE_BOTTOM") }))
			modify([&] { mode((VCarveMode)index); });
		// the cutter belongs to the operation; a flat bottom asks the angle of the walls, left by the cutter of another one
		if (_mode == VCarveMode::FlatBottom)
		{
			double a = _angle;
			if (property_float(Lang::l("SIM_ANGLE"), "##VC_ANGLE", a))
				modify([&] { angle(a); });
		}
		double d = _max_depth;
		if (property_float(Lang::l("VCARVE_MAX_DEPTH"), "##VC_DEPTH", d))
			modify([&] { max_depth(d); });
		if (_mode == VCarveMode::FlatBottom || (_mode == VCarveMode::Complete && _max_depth > 0))
		{
			double f = _floor;
			if (property_float(Lang::l("VCARVE_FLOOR"), "##VC_FLOOR", f))
				modify([&] { floor_step(f); });
		}
		double s = _step;
		if (property_float(Lang::l("VCARVE_PRECISION"), "##VC_STEP", s))
			modify([&] { step(s); });
	}

	std::string write() override
	{
		std::string result =
			WN((short)type()) +
			WN(id()) +
			WS(parent()) +
			WS(_name) +
			WN(_radius) +
			WB(_cw) +
			WF(_angle) +
			WF(_tip) +
			WF(_step) +
			WF(_max_depth) +
			WF(_floor) +
			WN((int)_mode);

		auto ref = references();
		result += WS(std::string("[#REF_IDS#]"));
		result += WN(ref.size());
		for (int i = 0; i < ref.size(); i++)
			result += WN(ref[i]);

		std::vector<Curve> curves;
		if (_tree != nullptr)
			curves = _tree->curves();
		result += WS(std::string("[#COORDINATES#]"));
		result += WN(curves.size());
		for (auto& c : curves)
		{
			result += WN(c.size());
			for (int i = 0; i < c.size(); i++)
				result += WSEGMENT(c[i]);
		}
		return result;
	}

	void read(std::string value, double version = 0) override
	{
		_original.clear();
		auto data = stringex::split(value, ';');
		RU(_id, 1);
		RT(2);
		RS(_name, 3);
		RF(_radius, 4);
		RB(_cw, 5);
		RF(_angle, 6);
		RF(_tip, 7);
		RF(_step, 8);
		// the files of the first version have no maximum depth
		_max_depth = _floor = 0;
		if (data.size() > 10 && data[9] != "[#REF_IDS#]")
		{
			RF(_max_depth, 9);
			RF(_floor, 10);
		}
		_mode = VCarveMode::Complete;
		if (data.size() > 11 && data[9] != "[#REF_IDS#]" && data[11] != "[#REF_IDS#]")
		{
			const int m = std::stoi(data[11]);
			if (m >= 0 && m <= (int)VCarveMode::FlatBottom)
				_mode = (VCarveMode)m;
		}

		for (size_t i = 0; i < data.size(); i++)
		{
			if (data[i] == "[#REF_IDS#]")
			{
				size_t at = i + 1;
				int count = 0, id = 0;
				RI(count, at);
				std::vector<int> ids;
				for (int k = 0; k < count; k++)
				{
					RI(id, at + 1 + k);
					ids.push_back(id);
				}
				references(ids);
			}
			if (data[i] == "[#COORDINATES#]")
			{
				size_t at = i + 1;
				int count = 0;
				RI(count, at);
				at++;
				std::vector<Curve> curves;
				for (int k = 0; k < count; k++)
				{
					int size = 0;
					RI(size, at);
					at++;
					Curve c;
					for (int j = 0; j < size; j++)
					{
						Segment s;
						RSEGMENT(s, at);
						c.add(s.type, s.point, s.center, s.radius, s.cw);
						at++;
					}
					curves.push_back(c);
				}
				if (!curves.empty())
				{
					TreeCurve* tree = new TreeCurve(curves);
					tree->sort();
					tree->cw_alter();
					_tree = tree;
				}
			}
		}
		compute();
	}
};

#endif
