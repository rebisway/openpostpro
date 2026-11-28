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
#include <vector>
#include <glm/glm.hpp>

// Each line has the same number of anchors (at least 2), spread regularly along the text (u from 0 to 1). Only the displacements of
// the anchors from their flat place are kept: all zero, the drawing is not deformed. The lines are natural cubic splines.
namespace text_warp
{
	// the displacement given by a line at u: natural cubic spline through the displacements, straight beyond the ends
	inline glm::vec2 evaluate(const std::vector<glm::vec2>& d, float u)
	{
		const int n = (int)d.size();
		if (n == 0)
			return glm::vec2(0);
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
			return glm::vec2(glm::dvec2(d[0]) + slope * x);
		}
		if (x > n - 1)
		{
			const glm::dvec2 slope = glm::dvec2(d[n - 1]) - glm::dvec2(d[n - 2]) + m[n - 2] / 6.0;
			return glm::vec2(glm::dvec2(d[n - 1]) + slope * (x - (n - 1)));
		}
		const int i = (std::min)((int)x, n - 2);
		return glm::vec2(value(i, x - i));
	}

	// the same lines with another number of anchors: the new ones are on the old curves
	inline std::vector<glm::vec2> resample(const std::vector<glm::vec2>& d, int count)
	{
		std::vector<glm::vec2> result(count, glm::vec2(0));
		for (int i = 0; i < count; i++)
			result[i] = evaluate(d, count > 1 ? (float)i / (count - 1) : 0.0f);
		return result;
	}

	struct Envelope
	{
		glm::vec2 low = glm::vec2(0);	// lower left corner of the flat drawing
		glm::vec2 size = glm::vec2(0);
		const std::vector<glm::vec2>* bottom = nullptr;
		const std::vector<glm::vec2>* top = nullptr;

		glm::vec2 map(glm::vec2 p) const
		{
			const float u = (p.x - low.x) / size.x, v = (p.y - low.y) / size.y;
			return p + (1.0f - v) * evaluate(*bottom, u) + v * evaluate(*top, u);
		}

		// a deformed polyline: the segments are cut as long as the middle is farther than `tolerance` from the straight line (a
		// vertical segment stays straight and is not cut)
		std::vector<glm::vec2> map(const std::vector<glm::vec2>& line, float tolerance) const
		{
			std::vector<glm::vec2> result;
			if (line.empty())
				return result;
			// a long segment is first cut in pieces shorter than half the distance between two anchors: a wave is not missed
			const float longest = size.x / (2.0f * (std::max)((size_t)2, bottom->size()));
			result.push_back(map(line.front()));
			for (size_t i = 1; i < line.size(); i++)
			{
				const glm::vec2 a = line[i - 1], b = line[i];
				const int pieces = (std::max)(1, (int)std::ceil(glm::abs(b.x - a.x) / longest));
				for (int k = 0; k < pieces; k++)
				{
					const glm::vec2 from = glm::mix(a, b, (float)k / pieces), to = glm::mix(a, b, (float)(k + 1) / pieces);
					const glm::vec2 end = map(to);
					cut(from, to, result.back(), end, tolerance, 0, result);
				}
			}
			return result;
		}

	private:
		void cut(glm::vec2 a, glm::vec2 b, glm::vec2 wa, glm::vec2 wb, float tolerance, int depth, std::vector<glm::vec2>& result) const
		{
			const glm::vec2 middle = (a + b) * 0.5f, wm = map(middle);
			if (depth < 8 && glm::distance(wm, (wa + wb) * 0.5f) > tolerance)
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
