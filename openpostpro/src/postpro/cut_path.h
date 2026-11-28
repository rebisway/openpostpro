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
	// over this length an open curve goes down from ramp_top to the depth of the pass after its start, and goes up again before
	// its end (0: no ramp). A curve shorter than the two ramps gives half of its length to each
	float ramp = 0;
	float ramp_top = 0;			// the surface of the material
	// length over which the junction of a ramp with the flat part is rounded, so that the tool does not turn abruptly (0: sharp)
	float ramp_fillet = 0;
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

// A V carving: the tool follows the curve at the height of each point (Segment::depth, from the surface), not lower than the
// depth of the pass. From the plunge at the first point to the end.
template <class Post>
std::string cut_carving(Post& post, const Curve& c, float surface, const CutPathParams& p)
{
	std::string output;
	if (c.empty())
		return output;
	auto height = [&](const Segment& s) { return (std::max)(surface + s.depth, p.z); };
	output += post.feed(p.plunge_feed);
	output += post.linear(glm::vec3(c.front().point, height(c.front())));
	output += post.feed(p.feed);
	output += post.start_single_path();
	for (size_t i = 1; i < c.size(); i++)
	{
		auto it = c.begin() + i;
		output += post.linear(glm::vec3((*it).point, height(*it)));
	}
	return output;
}

// The curve at the depth of the pass, from the plunge to its end
template <class Post>
std::string cut_path(Post& post, const Curve& c, const CutPathParams& p)
{
	std::string output;

	// the ramps: only an open curve has ends where the tool can come into the material and leave it progressively
	float total = 0, ramp = 0, blend = 0;	// blend: half of the rounded length
	if (p.ramp > 0 && p.ramp_top > p.z && c.size() > 1 && glm::distance(c.front().point, c.back().point) > 0.001f)
	{
		for (size_t i = 1; i < c.size(); i++)
		{
			auto before = c.begin() + (i - 1);
			total += cut_length(*before, (*(c.begin() + i)).point);
		}
		// a short curve: the rounded part keeps at most a quarter of it, the ramps take what remains of their half
		// negative: adapted to the ramp and to the depth of this pass
		const float fillet = p.ramp_fillet < 0 ? adapted_ramp_fillet(p.ramp, p.ramp_top - p.z) : p.ramp_fillet;
		blend = (std::max)(0.0f, (std::min)({ fillet / 2, p.ramp, total / 4 }));
		ramp = (std::min)(p.ramp, total / 2 - blend);
		blend = (std::min)(blend, ramp);
	}

	// the lengths where the segments are cut: the ends of the ramps, or several places along the rounded junctions
	std::vector<float> cuts;
	if (ramp > 0)
	{
		const int pieces = blend > 0.0001f ? 8 : 0;
		for (int side = 0; side < 2; side++)
			for (int i = 0; i <= pieces; i++)
			{
				const float d = pieces == 0 ? ramp : ramp - blend + 2 * blend * i / pieces;
				cuts.push_back(side == 0 ? d : total - d);
			}
		std::sort(cuts.begin(), cuts.end());
	}

	// with a ramp the plunge stops at the surface, the path goes down
	CutPathParams entry = p;
	if (ramp > 0)
	{
		entry.z = p.ramp_top;
		entry.oblique = false;
	}
	const bool ramped = plunge(post, output, c, entry);
	output += post.feed(p.feed);

	output += post.start_single_path();

	auto from = ramped ? c[1] : c.front();
	auto next = c.begin() + (ramped ? 2 : 1);
	float last_z = entry.z;

	// the height at the length `s` of the path, for a segment which is done at the height `height`
	auto raised = [&](float height, float s)
	{
		const float end = (std::min)(s, total - s);	// the distance to the nearest end
		if (ramp <= 0 || end >= ramp + blend)
			return height;
		const float d = (std::max)(end, 0.0f);
		// the part of the way back to the surface: a straight ramp, then a parabola which joins the flat part tangentially
		const float rise = blend > 0.0001f && d > ramp - blend ? (ramp + blend - d) * (ramp + blend - d) / (4 * blend * ramp) : 1 - d / ramp;
		return (std::max)(height, p.z + (p.ramp_top - p.z) * rise);
	};
	auto move = [&](const Segment& s, glm::vec2 to, float z)
	{
		if (s.type == SegmentType::Line)
			output += post.linear(glm::vec3(to, z));
		else
			output += post.circular(glm::vec3(to, z), s.center, s.cw);
	};

	float done = 0;		// length of the path before the current segment
	while (next != c.end())
	{
		float seg_z = from.tab ? (std::max)(p.z, p.tab_z) : p.z;
		const float length = ramp > 0 ? cut_length(from, (*next).point) : 0.0f;
		// the vertical move of a tab, out of the ramps
		const bool in_ramp = ramp > 0 && (done < ramp + blend - 0.0001f || total - done < ramp + blend + 0.0001f);
		if (seg_z != last_z && !in_ramp)
		{
			output += post.linear(glm::vec3(from.point, seg_z));
			last_z = seg_z;
		}
		// the segment is cut where a ramp ends or starts inside of it
		Segment part = from;
		if (ramp > 0)
			for (float at : cuts)
				if (at > done + 0.0001f && at < done + length - 0.0001f && glm::distance(part.point, cut_point(from, (*next).point, at - done)) > 0.0001f)
				{
					const glm::vec2 middle = cut_point(from, (*next).point, at - done);
					last_z = raised(seg_z, at);
					move(part, middle, last_z);
					part.point = middle;
				}
		last_z = raised(seg_z, done + length);
		move(part, (*next).point, last_z);
		done += length;
		from = (*next);
		next = std::next(next);
	}
	return output;
}
