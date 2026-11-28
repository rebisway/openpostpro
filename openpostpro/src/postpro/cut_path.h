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
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <curve.h>

// Moves of one curve at one depth, written through a post-processor object. It is a template so that the sequence of the moves (the plunge
// especially) can be tested without the Python post-processor: `Post` has rapid(vec3), linear(vec3), circular(vec3, center, cw), feed(float),
// start_single_path() and stop_single_path() which return text.

struct CutPathParams
{
	float z = 0;				// depth of the pass
	float z_top = 0;			// height where the tool is when the pass starts (the surface, or the depth of the previous pass)
	float safe = 5;				// the tool is at this height at the first point of the curve
	float plunge_feed = 500;
	float feed = 1000;
	float tab_z = 0;			// height of the tabs
	// the first segment of the curve is an entry (offset start): the tool goes down along it instead of vertically
	bool oblique = false;
	// over this length before its end, an open curve goes up from the depth of the pass to ramp_top (0: no ramp)
	float ramp_out = 0;
	float ramp_top = 0;			// the surface of the material
};

// the length of the segment which goes from `from` to `to`
inline float cut_length(const Segment& from, glm::vec2 to)
{
	if (from.type == SegmentType::Line)
		return glm::distance(from.point, to);
	const glm::vec2 a = from.point - from.center, b = to - from.center;
	float angle = std::atan2(a.x * b.y - a.y * b.x, glm::dot(a, b));
	if (from.cw)
		angle = -angle;
	if (angle <= 0.000001f)
		angle += 6.28318530718f;
	return glm::length(a) * angle;
}

// the point of the segment at the length `s` from its start
inline glm::vec2 cut_point(const Segment& from, glm::vec2 to, float s)
{
	if (from.type == SegmentType::Line)
	{
		const float length = glm::distance(from.point, to);
		return length > 0 ? glm::mix(from.point, to, s / length) : to;
	}
	const glm::vec2 a = from.point - from.center;
	const float angle = (from.cw ? -s : s) / glm::length(a);
	return from.center + glm::vec2(a.x * std::cos(angle) - a.y * std::sin(angle), a.x * std::sin(angle) + a.y * std::cos(angle));
}

// The plunge. Vertical by default: straight down from the first point. Oblique: the tool goes down to the height of the surface above
// the first point, then the first segment of the curve (the entry) is done going down, so that it arrives at the depth of the pass at the
// end of the entry. Returns true when the first segment is done by the plunge (the path goes on with the second one).
template <class Post>
bool plunge(Post& post, std::string& output, const Curve& c, const CutPathParams& p)
{
	const float top = (std::min)(p.z_top, p.safe);
	const bool ramp = p.oblique && c.size() > 1 && top > p.z && glm::distance(c[0].point, c[1].point) > 0.0001f;

	output += post.feed(p.plunge_feed);
	if (!ramp)
	{
		output += post.linear(glm::vec3(c[0].point.x, c[0].point.y, p.z));
		return false;
	}

	// down to the surface (the tool is above the material: it does not cut), then the entry which goes down
	if (top < p.safe)
		output += post.rapid(glm::vec3(c[0].point.x, c[0].point.y, top));
	if (c[0].type == SegmentType::Line)
		output += post.linear(glm::vec3(c[1].point, p.z));
	else
		output += post.circular(glm::vec3(c[1].point, p.z), c[0].center, c[0].cw);
	return true;
}

// The curve at the depth of the pass, from the plunge to its end
template <class Post>
std::string cut_path(Post& post, const Curve& c, const CutPathParams& p)
{
	std::string output;

	const bool ramped = plunge(post, output, c, p);
	output += post.feed(p.feed);

	output += post.start_single_path();

	auto from = ramped ? c[1] : c.front();
	auto next = c.begin() + (ramped ? 2 : 1);
	float last_z = p.z;

	// the ramp of the end: only an open curve has an end where the tool can leave the material. `left`: length of the path which
	// remains, from the start of the current segment
	float ramp = 0, left = 0;
	if (p.ramp_out > 0 && p.ramp_top > p.z && c.size() > 1 && glm::distance(c.front().point, c.back().point) > 0.001f)
	{
		auto a = from;
		for (auto b = next; b != c.end(); ++b)
		{
			left += cut_length(a, (*b).point);
			a = (*b);
		}
		ramp = (std::min)(p.ramp_out, left);
	}
	// the height with `remaining` length to the end
	auto raised = [&](float height, float remaining)
	{
		return remaining >= ramp ? height : (std::max)(height, p.ramp_top + (p.z - p.ramp_top) * (remaining / ramp));
	};
	auto move = [&](const Segment& s, glm::vec2 to, float z)
	{
		if (s.type == SegmentType::Line)
			output += post.linear(glm::vec3(to, z));
		else
			output += post.circular(glm::vec3(to, z), s.center, s.cw);
	};

	while (next != c.end())
	{
		float seg_z = from.tab ? (std::max)(p.z, p.tab_z) : p.z;
		const float length = ramp > 0 ? cut_length(from, (*next).point) : 0.0f;
		const float after = left - length;
		const bool rising = ramp > 0 && after < ramp - 0.0001f;
		if (seg_z != last_z && !(rising && left < ramp - 0.0001f))
		{
			output += post.linear(glm::vec3(from.point, seg_z));
			last_z = seg_z;
		}
		if (!rising)
			move(from, (*next).point, seg_z);
		else
		{
			// the segment where the ramp starts is cut at this place: flat, then rising
			Segment part = from;
			if (left > ramp + 0.0001f)
			{
				const glm::vec2 start = cut_point(from, (*next).point, left - ramp);
				move(from, start, seg_z);
				part.point = start;
			}
			move(part, (*next).point, raised(seg_z, after));
			last_z = seg_z;
		}
		left = after;
		from = (*next);
		next = std::next(next);
	}
	return output;
}
