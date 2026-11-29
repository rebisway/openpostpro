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
#include <vector>
#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <curve.h>

// Rest machining: a pocket which was already cleared with a larger tool is only machined where this tool left material. The
// path of the small tool is kept where its disc is not inside the disc of the large tool at one of the places it could go to:
// farther than the difference of the radii from the area of the centers of the large tool (bounded by the offset of the
// contours by its radius).
namespace rest_machining
{
	// angle swept by an arc from its start to the next point, signed (negative: clockwise)
	inline double sweep(const Segment& s, glm::dvec2 to)
	{
		const glm::dvec2 a = s.point - s.center, b = to - s.center;
		double angle = std::atan2(a.x * b.y - a.y * b.x, glm::dot(a, b));
		if (s.type == SegmentType::Circle)
			return s.cw ? -glm::two_pi<double>() : glm::two_pi<double>();
		if (s.cw && angle >= -0.000001)
			angle -= glm::two_pi<double>();
		if (!s.cw && angle <= 0.000001)
			angle += glm::two_pi<double>();
		return angle;
	}

	// the point at the fraction t of the segment which goes from s to `to`
	inline glm::dvec2 point_at(const Segment& s, glm::dvec2 to, double t)
	{
		if (s.type == SegmentType::Line)
			return glm::mix(s.point, to, t);
		const glm::dvec2 a = s.point - s.center;
		const double angle = sweep(s, to) * t;
		return s.center + glm::dvec2(a.x * std::cos(angle) - a.y * std::sin(angle), a.x * std::sin(angle) + a.y * std::cos(angle));
	}

	// the curve as a line; the arcs are cut by angle, so the precision does not depend on the unit of the document
	inline std::vector<glm::dvec2> outline(const Curve& c)
	{
		std::vector<glm::dvec2> line;
		for (size_t i = 0; i + 1 < c.size(); i++)
		{
			const Segment& s = c[i];
			const glm::dvec2 to = c[i + 1].point;
			const int pieces = s.type == SegmentType::Line ? 1 : (std::max)(2, (int)std::ceil(std::fabs(sweep(s, to)) / glm::two_pi<double>() * 128));
			for (int k = 0; k < pieces; k++)
				line.push_back(point_at(s, to, (double)k / pieces));
		}
		if (!c.empty())
			line.push_back(c.back().point);
		return line;
	}

	// true if the small tool at `p` reaches material which the large one has left. `large` are the contours of the area of the
	// centers of the large tool, `reach` the difference of the radii (and a small margin)
	inline bool left_over(const std::vector<std::vector<glm::dvec2>>& large, glm::dvec2 p, double reach)
	{
		bool inside = false;
		for (const std::vector<glm::dvec2>& line : large)
			for (size_t k = 0; k + 1 < line.size(); k++)
			{
				const glm::dvec2 a = line[k], b = line[k + 1];
				// far from the segment: only the side counts
				if ((std::min)(a.x, b.x) - reach <= p.x && (std::max)(a.x, b.x) + reach >= p.x &&
					(std::min)(a.y, b.y) - reach <= p.y && (std::max)(a.y, b.y) + reach >= p.y)
				{
					const glm::dvec2 e = b - a;
					const double l = glm::dot(e, e), t = l > 0 ? glm::clamp(glm::dot(p - a, e) / l, 0.0, 1.0) : 0.0;
					if (glm::distance(p, a + e * t) <= reach)
						return false;
				}
				if ((a.y > p.y) != (b.y > p.y) && p.x < a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y))
					inside = !inside;
			}
		return !inside;
	}

	// The parts of the curves of the small tool which have to be machined. A curve which is wholly needed is kept as it is.
	inline std::vector<Curve> keep(std::vector<Curve>& curves, std::vector<Curve>& large_curves, double large_radius, double radius)
	{
		std::vector<std::vector<glm::dvec2>> large;
		for (const Curve& c : large_curves)
			if (c.size() > 1)
				large.push_back(outline(c));
		// the margin leaves out the paths along the straight walls, which the large tool has finished
		const double reach = large_radius - radius + radius * 0.05, step = radius * 0.25;

		std::vector<Curve> result;
		for (Curve& c : curves)
		{
			if (c.size() < 2)
				continue;
			// the pieces of segments which are needed, those which follow each other in the same run
			struct Part { Segment from; glm::dvec2 to; };
			std::vector<std::vector<Part>> runs;
			bool open = false, whole = true, first_needed = false;
			for (size_t i = 0; i + 1 < c.size(); i++)
			{
				const Segment& s = c[i];
				const glm::dvec2 to = c[i + 1].point;
				const double length = s.type == SegmentType::Line ? glm::distance(s.point, to) : std::fabs(sweep(s, to)) * glm::distance(s.point, s.center);
				const int count = (std::max)(1, (std::min)(100000, (int)std::ceil(length / step)));
				auto needed = [&](double t) { return left_over(large, point_at(s, to, t), reach); };
				// where the answer changes between a and b
				auto change = [&](double a, double b, bool at_a)
				{
					for (int n = 0; n < 20; n++)
					{
						const double m = (a + b) / 2;
						(needed(m) == at_a ? a : b) = m;
					}
					return (a + b) / 2;
				};
				auto add = [&](double a, double b)
				{
					Part part{ s, b >= 1 ? to : point_at(s, to, b) };
					if (a > 0)
						part.from.point = point_at(s, to, a);
					// a part of a circle is an arc
					if (s.type == SegmentType::Circle && (a > 0 || b < 1))
						part.from.type = SegmentType::Arc;
					if (!open)
						runs.push_back({});
					runs.back().push_back(part);
					open = b >= 1;
				};
				bool state = needed(0);
				if (i == 0)
					first_needed = state;
				double start = 0, previous = 0;
				for (int k = 1; k <= count; k++)
				{
					const double t = (double)k / count;
					const bool now = needed(t);
					if (now != state)
					{
						const double at = change(previous, t, state);
						if (state)
							add(start, at);
						else
							start = at;
						if (state)
							open = false;
						state = now;
						whole = false;
					}
					previous = t;
				}
				if (state)
					add(start, 1);
				else
				{
					open = false;
					whole = false;
				}
			}
			if (whole)
			{
				result.push_back(c);
				continue;
			}
			// a closed curve needed at its start and at its end: the last run goes on with the first one
			if (c.closed() && first_needed && open && runs.size() > 1)
			{
				runs.back().insert(runs.back().end(), runs.front().begin(), runs.front().end());
				runs.erase(runs.begin());
			}
			for (const std::vector<Part>& run : runs)
			{
				Curve piece;
				double length = 0;
				for (const Part& part : run)
				{
					if (part.from.type == SegmentType::Line)
						piece.add(part.from.point);
					else
						piece.add(part.from.point, part.from.center, part.from.radius, part.from.cw);
					length += part.from.type == SegmentType::Line ? glm::distance(part.from.point, part.to) : std::fabs(sweep(part.from, part.to)) * glm::distance(part.from.point, part.from.center);
				}
				piece.add(run.back().to);
				piece.level(c.level());
				// a sliver is not worth a plunge
				if (length > radius * 0.1)
					result.push_back(piece);
			}
		}
		return result;
	}
}
