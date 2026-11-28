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

// How the tool goes down into a pocket: straight (it must be able to plunge), along the path, or along a helix
enum class EntryMode { Vertical, Ramp, Helix };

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
	// the way down at the start of the curve, instead of the vertical plunge
	EntryMode entry = EntryMode::Vertical;
	float entry_angle = 5;		// slope of the ramp or of the helix, in degrees
	// the helix is made next to the first point of the curve; a radius of 0 (it does not fit there) gives a ramp
	float helix_radius = 0;
	glm::vec2 helix_center = glm::vec2(0);
	bool helix_cw = false;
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

// A center for the entry helix of radius `radius` near `start`, in the pocket bounded by `contours` (closed lines, the inside
// being given by the even-odd rule, so the islands are outside): the disc swept by the tool stays inside, and so does the straight
// move from the circle to `start`. The closest centers are tried first. False if there is no room around this point.
inline bool find_helix_center(const std::vector<std::vector<glm::vec2>>& contours, glm::vec2 start, float tool_radius, float radius, glm::vec2& center)
{
	if (radius <= 0)
		return false;
	// true if the point is inside the pocket, at least at `room` from its contours
	auto clear = [&](glm::vec2 c, float room)
	{
		bool inside = false;
		for (const std::vector<glm::vec2>& line : contours)
			for (size_t k = 0; k < line.size(); k++)
			{
				const glm::vec2 a = line[k], b = line[(k + 1) % line.size()], e = b - a;
				const float l = glm::dot(e, e), t = l > 0 ? glm::clamp(glm::dot(c - a, e) / l, 0.0f, 1.0f) : 0.0f;
				if (glm::distance(c, a + e * t) < room * 0.999f)
					return false;
				if ((a.y > c.y) != (b.y > c.y) && c.x < a.x + (c.y - a.y) * e.x / e.y)
					inside = !inside;
			}
		return inside;
	};
	for (float reach : { 1.0f, 1.5f, 2.0f, 3.0f, 4.0f })
		for (int i = 0; i < 32; i++)
		{
			const float angle = 6.28318530718f * i / 32;
			const glm::vec2 way(std::cos(angle), std::sin(angle));
			const glm::vec2 c = start + reach * radius * way;
			if (!clear(c, tool_radius + radius))
				continue;
			// from the point of the circle nearest to the start
			const glm::vec2 q = c - radius * way;
			bool open = true;
			for (int k = 0; k <= 8 && open; k++)
				open = clear(glm::mix(q, start, k / 8.0f), tool_radius);
			if (open)
			{
				center = c;
				return true;
			}
		}
	return false;
}

// where the helix starts and ends: the point of its circle nearest to the first point of the curve
inline glm::vec2 helix_start(glm::vec2 first, const CutPathParams& p)
{
	const glm::vec2 way = first - p.helix_center;
	const float length = glm::length(way);
	return length > 0 ? p.helix_center + way * (p.helix_radius / length) : first;
}

// Down from `top` to the depth of the pass along a helix, then a flat turn which levels the bottom, and to the first point of
// the curve
template <class Post>
void helix_down(Post& post, std::string& output, glm::vec2 first, float top, const CutPathParams& p)
{
	const float drop = 6.28318530718f * p.helix_radius * std::tan(glm::radians(p.entry_angle));
	const int turns = (std::max)(1, (std::min)(1000, (int)std::ceil((top - p.z) / drop - 0.0001f)));
	const glm::vec2 start = helix_start(first, p), opposite = 2.0f * p.helix_center - start;
	// two half circles for each turn: a full circle in one block is not understood by every machine
	for (int i = 1; i <= 2 * turns + 2; i++)
	{
		const float z = (std::max)(p.z, top - (top - p.z) * i / (2 * turns));
		output += post.circular(glm::vec3(i % 2 == 1 ? opposite : start, z), p.helix_center, p.helix_cw);
	}
	if (glm::distance(start, first) > 0.0001f)
		output += post.linear(glm::vec3(first, p.z));
}

// Down from `top` to the depth of the pass along the curve, and back at its first point. A short closed curve is followed for
// whole turns; otherwise the tool goes forth and back over the beginning of the curve. False if the curve is too short for it.
template <class Post>
bool ramp_down(Post& post, std::string& output, const Curve& c, float top, const CutPathParams& p)
{
	std::vector<float> at = { 0 };	// length of the curve at each of its points
	for (size_t i = 1; i < c.size(); i++)
		at.push_back(at.back() + cut_length(*(c.begin() + (i - 1)), (*(c.begin() + i)).point));
	const float total = at.back(), needed = (top - p.z) / std::tan(glm::radians(p.entry_angle));
	// too short: it would take hundreds of turns
	if (total <= 0 || needed > total * 200)
		return false;

	const bool turns = total <= needed && glm::distance(c.front().point, c.back().point) <= 0.001f;
	const float stretch = turns ? total : (std::min)(total, needed / 2);
	const int count = (std::max)(1, (int)std::ceil(needed / (turns ? total : 2 * stretch) - 0.0001f));
	const float length = (turns ? 1 : 2) * stretch * count;

	// the segments of the stretch, the last one cut at its end
	struct Piece { Segment from; glm::vec2 to; float length; };
	std::vector<Piece> pieces;
	for (size_t i = 1; i < c.size() && at[i - 1] < stretch - 0.0001f; i++)
	{
		const Segment& from = *(c.begin() + (i - 1));
		const glm::vec2 to = (*(c.begin() + i)).point;
		if (at[i] <= stretch + 0.0001f)
			pieces.push_back({ from, to, at[i] - at[i - 1] });
		else
			pieces.push_back({ from, cut_point(from, to, stretch - at[i - 1]), stretch - at[i - 1] });
	}

	float done = 0;
	auto move = [&](const Segment& s, glm::vec2 to, float piece, bool cw)
	{
		done += piece;
		const float z = (std::max)(p.z, top - (top - p.z) * done / length);
		if (s.type == SegmentType::Line)
			output += post.linear(glm::vec3(to, z));
		else
			output += post.circular(glm::vec3(to, z), s.center, cw);
	};
	for (int n = 0; n < count; n++)
	{
		for (const Piece& piece : pieces)
			move(piece.from, piece.to, piece.length, piece.from.cw);
		if (!turns)
			for (size_t i = pieces.size(); i > 0; i--)
				move(pieces[i - 1].from, pieces[i - 1].from.point, pieces[i - 1].length, !pieces[i - 1].from.cw);
	}
	return true;
}

// The plunge. Vertical by default: straight down from the first point. Oblique: the tool goes down to the height of the surface above
// the first point, then the first segment of the curve (the entry) is done going down, so that it arrives at the depth of the pass at the
// end of the entry. Returns true when the first segment is done by the plunge (the path goes on with the second one).
template <class Post>
bool plunge(Post& post, std::string& output, const Curve& c, const CutPathParams& p)
{
	const float top = (std::min)(p.z_top, p.safe);
	const bool ramp = p.oblique && c.size() > 1 && top > p.z && glm::distance(c[0].point, c[1].point) > 0.0001f;

	if (p.entry == EntryMode::Helix && p.helix_radius > 0 && c.size() > 1 && top > p.z)
	{
		// next to the first point, at the safe height, then down to the surface and the helix
		const glm::vec2 start = helix_start(c[0].point, p);
		if (glm::distance(start, c[0].point) > 0.0001f)
			output += post.rapid(glm::vec3(start, p.safe));
		if (top < p.safe)
			output += post.rapid(glm::vec3(start, top));
		output += post.feed(p.plunge_feed);
		helix_down(post, output, c[0].point, top, p);
		return false;
	}
	output += post.feed(p.plunge_feed);
	if (p.entry != EntryMode::Vertical && c.size() > 1 && top > p.z)
	{
		// down to the surface, then the helix or the ramp; the path starts from its first point afterwards
		if (top < p.safe)
			output += post.rapid(glm::vec3(c[0].point.x, c[0].point.y, top));
		if (ramp_down(post, output, c, top, p))
			return false;
	}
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
