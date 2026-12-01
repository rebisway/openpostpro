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
* Deformation of a drawing between a bottom line and a top line (envelope)
*************************************************************************/

#pragma once
#ifndef _TEXT_WARP_H
#define _TEXT_WARP_H

#include <algorithm>
#include <cmath>
#include <vector>
#include <glm/glm.hpp>

// Each line has the same number of anchors (at least 2), spread regularly along the text (u from 0 to 1). Only the displacements of
// the anchors from their flat place are kept: all zero, the drawing is not deformed. The lines are natural cubic splines.
namespace text_warp
{
	// the displacement given by a line at u: natural cubic spline through the displacements, straight beyond the ends
	inline glm::dvec2 evaluate(const std::vector<glm::dvec2>& d, double u)
	{
		const int n = (int)d.size();
		if (n == 0)
			return glm::dvec2(0);
		if (n == 1)
			return d[0];

		// second derivatives at the knots (knots one unit apart, zero at both ends), tridiagonal system
		std::vector<glm::dvec2> m(n, glm::dvec2(0));
		std::vector<double> c(n, 0);
		for (int i = 1; i + 1 < n; i++)
		{
			const double pivot = 4.0 - c[i - 1];
			c[i] = 1.0 / pivot;
			const glm::dvec2 rhs = 6.0 * (glm::dvec2(d[i + 1]) - 2.0 * glm::dvec2(d[i]) + glm::dvec2(d[i - 1]));
			m[i] = (rhs - m[i - 1]) / pivot;
		}
		for (int i = n - 2; i >= 1; i--)
			m[i] -= c[i] * m[i + 1];

		auto value = [&](int i, double t)
		{
			const double s = 1.0 - t;
			return s * glm::dvec2(d[i]) + t * glm::dvec2(d[i + 1]) + ((s * s * s - s) * m[i] + (t * t * t - t) * m[i + 1]) / 6.0;
		};

		const double x = (double)u * (n - 1);
		if (x < 0)
		{
			const glm::dvec2 slope = glm::dvec2(d[1]) - glm::dvec2(d[0]) - m[1] / 6.0;
			return glm::dvec2(glm::dvec2(d[0]) + slope * x);
		}
		if (x > n - 1)
		{
			const glm::dvec2 slope = glm::dvec2(d[n - 1]) - glm::dvec2(d[n - 2]) + m[n - 2] / 6.0;
			return glm::dvec2(glm::dvec2(d[n - 1]) + slope * (x - (n - 1)));
		}
		const int i = (std::min)((int)x, n - 2);
		return glm::dvec2(value(i, x - i));
	}

	// the same lines with another number of anchors: the new ones are on the old curves
	inline std::vector<glm::dvec2> resample(const std::vector<glm::dvec2>& d, int count)
	{
		std::vector<glm::dvec2> result(count, glm::dvec2(0));
		for (int i = 0; i < count; i++)
			result[i] = evaluate(d, count > 1 ? (double)i / (count - 1) : 0.0);
		return result;
	}

	// computed shapes of the two lines, in the order of the list of the properties (saved in the drawings: add at the end only)
	enum class Preset { Free, Circle, Arch, Dome, Bulge, Wave, Perspective, Rise, BowTie, CurvedBowTie, StraightDome };
	constexpr int preset_count = 11;

	// the number of anchors a preset needs for its curves to be followed closely
	inline int preset_anchors(Preset preset)
	{
		switch (preset)
		{
		case Preset::Circle: return 13;
		case Preset::Wave: case Preset::BowTie: case Preset::CurvedBowTie: case Preset::StraightDome: return 9;
		case Preset::Arch: case Preset::Dome: case Preset::Bulge: return 5;
		default: return 2;
		}
	}

	// the displacements of the anchors for a preset: `size` is the box of the flat drawing, `intensity` goes from -1 to 1 (its sign
	// reverses the shape), `bottom` and `top` keep their number of anchors
	inline void apply(Preset preset, glm::dvec2 size, double intensity, std::vector<glm::dvec2>& bottom, std::vector<glm::dvec2>& top)
	{
		const int n = (int)bottom.size();
		if (preset == Preset::Free || n < 2 || (int)top.size() != n || size.x <= 0 || size.y <= 0)
			return;

		constexpr double pi = 3.14159265358979323846;
		const double k = std::clamp(intensity, -1.0, 1.0), w = size.x, h = size.y;

		// the opening of the arc of circle, up to 3/4 of a turn; the inner radius of a short and high text stays positive
		const double angle = k * (std::min)(1.5 * pi, 1.8 * w / h);

		for (int i = 0; i < n; i++)
		{
			const double u = (double)i / (n - 1);
			glm::dvec2 low(0), high(0);
			switch (preset)
			{
			case Preset::Circle:
				// concentric arcs, the middle line keeps its length
				if (std::abs(angle) > 1e-6)
				{
					const double radius = w / angle, a = (u - 0.5) * angle;
					const glm::dvec2 center(w * 0.5, h * 0.5 - radius), direction(std::sin(a), std::cos(a));
					low = center + (radius - h * 0.5) * direction - glm::dvec2(w * u, 0.0);
					high = center + (radius + h * 0.5) * direction - glm::dvec2(w * u, h);
				}
				break;
			case Preset::Arch:
				low.y = high.y = k * h * std::sin(pi * u);
				break;
			case Preset::Dome:
				high.y = k * h * std::sin(pi * u);
				break;
			case Preset::Bulge:
				high.y = 0.4 * k * h * std::sin(pi * u);
				low.y = -high.y;
				break;
			case Preset::Wave:
				low.y = high.y = 0.5 * k * h * std::sin(2.0 * pi * u);
				break;
			case Preset::Perspective:
				// the height changes from one end to the other, around the middle line
				high.y = 0.35 * k * h * (2.0 * u - 1.0);
				low.y = -high.y;
				break;
			case Preset::Rise:
				low.y = high.y = 0.25 * k * w * u;
				break;
			case Preset::BowTie:
				// straight sides which come together in the middle, the ends keep their height
				high.y = -0.4 * k * h * (1.0 - std::abs(2.0 * u - 1.0));
				low.y = -high.y;
				break;
			case Preset::CurvedBowTie:
				// curved sides: level at the ends and in the middle, as the wings of a bow tie
				high.y = -0.4 * k * h * std::sin(pi * u) * std::sin(pi * u);
				low.y = -high.y;
				break;
			case Preset::StraightDome:
				// the top rises to a point with straight sides, the base stays straight
				high.y = k * h * (1.0 - std::abs(2.0 * u - 1.0));
				break;
			default:
				break;
			}
			bottom[i] = low;
			top[i] = high;
		}
	}

	struct Envelope
	{
		glm::dvec2 low = glm::dvec2(0);	// lower left corner of the flat drawing
		glm::dvec2 size = glm::dvec2(0);
		const std::vector<glm::dvec2>* bottom = nullptr;
		const std::vector<glm::dvec2>* top = nullptr;

		glm::dvec2 map(glm::dvec2 p) const
		{
			const double u = (p.x - low.x) / size.x, v = (p.y - low.y) / size.y;
			return p + (1.0 - v) * evaluate(*bottom, u) + v * evaluate(*top, u);
		}

		// a deformed polyline: the segments are cut as long as the middle is farther than `tolerance` from the straight line (a
		// vertical segment stays straight and is not cut)
		std::vector<glm::dvec2> map(const std::vector<glm::dvec2>& line, double tolerance) const
		{
			std::vector<glm::dvec2> result;
			if (line.empty())
				return result;
			// a long segment is first cut in pieces shorter than half the distance between two anchors: a wave is not missed
			const double longest = size.x / (2.0 * (std::max)((size_t)2, bottom->size()));
			result.push_back(map(line.front()));
			for (size_t i = 1; i < line.size(); i++)
			{
				const glm::dvec2 a = line[i - 1], b = line[i];
				const int pieces = (std::max)(1, (int)std::ceil(glm::abs(b.x - a.x) / longest));
				for (int k = 0; k < pieces; k++)
				{
					const glm::dvec2 from = glm::mix(a, b, (double)k / pieces), to = glm::mix(a, b, (double)(k + 1) / pieces);
					const glm::dvec2 end = map(to);
					cut(from, to, result.back(), end, tolerance, 0, result);
				}
			}
			return result;
		}

	private:
		void cut(glm::dvec2 a, glm::dvec2 b, glm::dvec2 wa, glm::dvec2 wb, double tolerance, int depth, std::vector<glm::dvec2>& result) const
		{
			const glm::dvec2 middle = (a + b) * 0.5, wm = map(middle);
			if (depth < 8 && glm::distance(wm, (wa + wb) * 0.5) > tolerance)
			{
				cut(a, middle, wa, wm, tolerance, depth + 1, result);
				cut(middle, b, wm, wb, tolerance, depth + 1, result);
			}
			else
				result.push_back(wb);
		}
	};
}

#endif
