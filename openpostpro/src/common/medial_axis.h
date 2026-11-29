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
* Medial axis of a region bounded by closed contours (V carving)
*
* The contours are cut into points close to each other. The centers of the
* circles of the Delaunay triangulation of these points are the vertices of
* their Voronoi diagram: those inside of the region, joined between
* neighbour triangles, follow the medial axis; the radius of the circle is
* the distance to the contour. The tests of the triangulation are done with
* whole numbers, so they are exact.
*************************************************************************/

#pragma once
#ifndef _MEDIAL_AXIS_H
#define _MEDIAL_AXIS_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <vector>
#include <glm/glm.hpp>

namespace medial
{
	// a point of the axis: position and radius of the biggest circle inside of the region centered there
	struct Point
	{
		glm::dvec2 position;
		double radius = 0;
	};
	typedef std::vector<Point> Branch;

	namespace detail
	{
		// ------------------------------------------------------------------------------------------ exact arithmetic

		// a signed number of 128 bits, only to add products of 64 bit numbers and to read the sign of the sum
		struct Wide
		{
			uint64_t low = 0, high = 0;

			void add(int64_t a, int64_t b)
			{
				const bool negative = (a < 0) != (b < 0);
				const uint64_t x = a < 0 ? (uint64_t)(-a) : (uint64_t)a, y = b < 0 ? (uint64_t)(-b) : (uint64_t)b;
				const uint64_t x0 = x & 0xffffffffu, x1 = x >> 32, y0 = y & 0xffffffffu, y1 = y >> 32;
				const uint64_t p00 = x0 * y0, p01 = x0 * y1, p10 = x1 * y0, p11 = x1 * y1;
				const uint64_t middle = (p00 >> 32) + (p01 & 0xffffffffu) + (p10 & 0xffffffffu);
				uint64_t l = (p00 & 0xffffffffu) | (middle << 32);
				uint64_t h = p11 + (p01 >> 32) + (p10 >> 32) + (middle >> 32);
				if (negative)
				{
					l = ~l + 1;
					h = ~h + (l == 0 ? 1 : 0);
				}
				const uint64_t sum = low + l;
				high += h + (sum < low ? 1 : 0);
				low = sum;
			}

			int sign() const { return (high >> 63) ? -1 : (high != 0 || low != 0) ? 1 : 0; }
		};

		// coordinates stay under 2^24: differences under 2^25, squares and cross products under 2^52
		struct Node { int64_t x, y; };

		// positive when c is on the left of a -> b
		inline int64_t side(const Node& a, const Node& b, const Node& c)
		{
			return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
		}

		// positive when d is inside of the circle through a, b, c (counter clockwise)
		inline int in_circle(const Node& a, const Node& b, const Node& c, const Node& d)
		{
			const int64_t ax = a.x - d.x, ay = a.y - d.y, bx = b.x - d.x, by = b.y - d.y, cx = c.x - d.x, cy = c.y - d.y;
			Wide w;
			w.add(ax * ax + ay * ay, bx * cy - by * cx);
			w.add(bx * bx + by * by, cx * ay - cy * ax);
			w.add(cx * cx + cy * cy, ax * by - ay * bx);
			return w.sign();
		}

		// ------------------------------------------------------------------------------------------ Delaunay

		struct Triangle
		{
			int v[3];		// counter clockwise
			int next[3];	// the neighbour across the edge opposite to the vertex, -1: none
			bool alive = true;
		};

		// incremental triangulation: the triangles whose circle holds the new point are removed, the hole is joined to the point
		class Delaunay
		{
		public:
			std::vector<Node> nodes;
			std::vector<Triangle> triangles;

			// the first three nodes make a triangle which holds all the others
			void start(Node a, Node b, Node c)
			{
				nodes = { a, b, c };
				triangles = { Triangle{ { 0, 1, 2 }, { -1, -1, -1 }, true } };
				_last = 0;
			}

			void insert(const Node& p)
			{
				const int index = (int)nodes.size();
				nodes.push_back(p);

				// walk from the last triangle to the one which holds the point
				int t = _last;
				for (size_t guard = 0; guard <= triangles.size(); guard++)
				{
					int across = -1;
					for (int i = 0; i < 3 && across < 0; i++)
						if (side(nodes[triangles[t].v[(i + 1) % 3]], nodes[triangles[t].v[(i + 2) % 3]], p) < 0)
							across = triangles[t].next[i];
					if (across < 0)
						break;
					t = across;
				}

				// the hole: this triangle and the neighbours whose circle holds the point
				_hole.assign(1, t);
				_border.clear();
				triangles[t].alive = false;
				for (size_t k = 0; k < _hole.size(); k++)
				{
					const int h = _hole[k];
					for (int i = 0; i < 3; i++)
					{
						const int n = triangles[h].next[i];
						const int a = triangles[h].v[(i + 1) % 3], b = triangles[h].v[(i + 2) % 3];
						if (n >= 0 && !triangles[n].alive)
							continue;
						// a point on the edge also takes the neighbour: no flat triangle
						if (n >= 0 && (side(nodes[a], nodes[b], p) <= 0 ||
							in_circle(nodes[triangles[n].v[0]], nodes[triangles[n].v[1]], nodes[triangles[n].v[2]], p) > 0))
						{
							triangles[n].alive = false;
							_hole.push_back(n);
						}
						else
							_border.push_back({ a, b, n });
					}
				}
				// an edge noted before its neighbour entered the hole is not a border any more
				_border.erase(std::remove_if(_border.begin(), _border.end(), [&](const Edge& e) { return e.outside >= 0 && !triangles[e.outside].alive; }), _border.end());

				// one new triangle on each edge of the border
				_start.clear();
				const size_t first = triangles.size();
				for (const Edge& e : _border)
				{
					const int created = (int)triangles.size();
					triangles.push_back(Triangle{ { e.a, e.b, index }, { -1, -1, e.outside }, true });
					if (e.outside >= 0)
					{
						Triangle& out = triangles[e.outside];
						for (int i = 0; i < 3; i++)
							if (out.v[(i + 1) % 3] == e.b && out.v[(i + 2) % 3] == e.a)
								out.next[i] = created;
					}
					_start[e.a] = created;
				}
				// the new triangles are neighbours around the point
				for (size_t i = first; i < triangles.size(); i++)
				{
					auto found = _start.find(triangles[i].v[1]);
					if (found == _start.end())
						continue;
					triangles[i].next[0] = found->second;			// across b -> point
					triangles[found->second].next[1] = (int)i;		// across point -> a
				}
				_last = (int)triangles.size() - 1;
			}

		private:
			struct Edge { int a, b, outside; };
			std::vector<int> _hole;
			std::vector<Edge> _border;
			std::map<int, int> _start;
			int _last = 0;
		};

		// the place of a cell along a Hilbert curve: points inserted in this order are close to each other, the walk is short
		inline uint64_t hilbert(uint32_t x, uint32_t y)
		{
			uint64_t d = 0;
			for (uint32_t s = 1u << 15; s > 0; s >>= 1)
			{
				const uint32_t rx = (x & s) ? 1 : 0, ry = (y & s) ? 1 : 0;
				d += (uint64_t)s * s * ((3 * rx) ^ ry);
				if (ry == 0)
				{
					if (rx == 1)
					{
						x = s - 1 - x;
						y = s - 1 - y;
					}
					std::swap(x, y);
				}
			}
			return d;
		}
	}

	// inside of the region: an odd number of contours around the point (holes and islands)
	inline bool inside(const std::vector<std::vector<glm::dvec2>>& contours, glm::dvec2 p)
	{
		bool result = false;
		for (const auto& c : contours)
			for (size_t i = 0, j = c.size() - 1; i < c.size(); j = i++)
				if ((c[i].y > p.y) != (c[j].y > p.y) && p.x < c[i].x + (p.y - c[i].y) * (c[j].x - c[i].x) / (c[j].y - c[i].y))
					result = !result;
		return result;
	}

	// The branches made ready for a toolpath: the small waves of the points are smoothed (the ends do not move), then the points which
	// are less than `tolerance` from the straight line between their neighbours are dropped, in space: `depth` gives the height of a radius.
	inline std::vector<Branch> refine(std::vector<Branch> branches, double tolerance, const std::function<double(double)>& depth)
	{
		for (Branch& b : branches)
		{
			if (b.size() < 3)
				continue;
			for (int pass = 0; pass < 3; pass++)
			{
				const Branch before = b;
				for (size_t i = 1; i + 1 < b.size(); i++)
				{
					b[i].position = (before[i - 1].position + before[i].position * 2.0 + before[i + 1].position) * 0.25;
					b[i].radius = (before[i - 1].radius + before[i].radius * 2 + before[i + 1].radius) * 0.25;
				}
			}
			// Douglas and Peucker, with a stack
			std::vector<char> kept(b.size(), 0);
			kept.front() = kept.back() = 1;
			std::vector<std::pair<size_t, size_t>> stack = { { 0, b.size() - 1 } };
			while (!stack.empty())
			{
				const auto range = stack.back();
				stack.pop_back();
				const glm::dvec3 from(b[range.first].position, depth(b[range.first].radius)), to(b[range.second].position, depth(b[range.second].radius));
				const glm::dvec3 e = to - from;
				const double length = glm::dot(e, e);
				double worst = tolerance;
				size_t at = 0;
				for (size_t i = range.first + 1; i < range.second; i++)
				{
					const glm::dvec3 p(b[i].position, depth(b[i].radius));
					const double t = length > 0 ? glm::clamp(glm::dot(p - from, e) / length, 0.0, 1.0) : 0.0;
					const double d = glm::distance(p, from + e * t);
					if (d > worst)
					{
						worst = d;
						at = i;
					}
				}
				if (at != 0)
				{
					kept[at] = 1;
					stack.push_back({ range.first, at });
					stack.push_back({ at, range.second });
				}
			}
			Branch result;
			for (size_t i = 0; i < b.size(); i++)
				if (kept[i])
					result.push_back(b[i]);
			b = result;
		}
		return branches;
	}

	// The distance to the contours on a grid inside of the region (negative outside), to draw the lines which are at a given distance
	// of the contours: the limit of the flat bottom of a carving and the lines which clear it.
	class Field
	{
	private:
		int _nx = 0, _ny = 0;
		double _cell = 0;
		glm::dvec2 _low = glm::dvec2(0);
		std::vector<double> _value;
		double _biggest = 0;

	public:
		double biggest() const { return _biggest; }	// the radius of the biggest circle inside of the region (on the grid)

		Field(const std::vector<std::vector<glm::dvec2>>& contours, double cell)
		{
			glm::dvec2 low(1e30), high(-1e30);
			std::vector<std::pair<glm::dvec2, glm::dvec2>> segments;
			for (const auto& c : contours)
				for (size_t i = 0; i < c.size(); i++)
				{
					low = glm::min(low, c[i]);
					high = glm::max(high, c[i]);
					segments.push_back({ c[i], c[(i + 1) % c.size()] });
				}
			if (segments.empty() || cell <= 0)
				return;
			_cell = cell;
			_low = low - glm::dvec2(cell * 1.37);	// the grid does not go exactly along the sides of the drawing
			_nx = (int)((high.x - _low.x) / cell) + 3;
			_ny = (int)((high.y - _low.y) / cell) + 3;
			_value.assign((size_t)_nx * _ny, -1.0);

			// the segments by square buckets of 8 cells
			const double size = cell * 8;
			const int bx = (int)(_nx * cell / size) + 1, by = (int)(_ny * cell / size) + 1;
			std::vector<std::vector<int>> buckets((size_t)bx * by);
			auto bucket = [&](double v, double origin, int count) { return (std::min)(count - 1, (std::max)(0, (int)((v - origin) / size))); };
			for (int s = 0; s < (int)segments.size(); s++)
			{
				const glm::dvec2 a = glm::min(segments[s].first, segments[s].second), b = glm::max(segments[s].first, segments[s].second);
				for (int y = bucket(a.y, _low.y, by); y <= bucket(b.y, _low.y, by); y++)
					for (int x = bucket(a.x, _low.x, bx); x <= bucket(b.x, _low.x, bx); x++)
						buckets[(size_t)y * bx + x].push_back(s);
			}

			for (int j = 0; j < _ny; j++)
			{
				const double y = _low.y + j * cell;
				// the places where the line of the grid crosses the contours: inside between the first and the second one, etc.
				std::vector<double> crossings;
				for (const auto& s : segments)
					if ((s.first.y > y) != (s.second.y > y))
						crossings.push_back(s.first.x + (y - s.first.y) * (s.second.x - s.first.x) / (s.second.y - s.first.y));
				std::sort(crossings.begin(), crossings.end());
				size_t passed = 0;
				for (int i = 0; i < _nx; i++)
				{
					const glm::dvec2 p(_low.x + i * cell, y);
					while (passed < crossings.size() && crossings[passed] < p.x)
						passed++;
					if (passed % 2 == 0)
						continue;
					// the closest segment: the buckets around, ring after ring, until none can be closer
					const int cx = bucket(p.x, _low.x, bx), cy = bucket(p.y, _low.y, by);
					double best = 1e30;
					for (int ring = 0; ring <= (std::max)(bx, by); ring++)
					{
						if (best <= (ring - 1) * size)
							break;
						for (int v = cy - ring; v <= cy + ring; v++)
							for (int u = cx - ring; u <= cx + ring; u += (v == cy - ring || v == cy + ring) ? 1 : (std::max)(1, 2 * ring))
							{
								if (u < 0 || v < 0 || u >= bx || v >= by)
									continue;
								for (int s : buckets[(size_t)v * bx + u])
								{
									const glm::dvec2 a = segments[s].first, e = segments[s].second - a;
									const double l = glm::dot(e, e), t = l > 0 ? glm::clamp(glm::dot(p - a, e) / l, 0.0, 1.0) : 0.0;
									best = (std::min)(best, glm::distance(p, a + e * t));
								}
							}
					}
					_value[(size_t)j * _nx + i] = best;
					_biggest = (std::max)(_biggest, best);
				}
			}
		}

		// the closed lines which are at `distance` of the contours, inside of the region (squares of the grid cut by interpolation)
		std::vector<Branch> lines(double distance) const
		{
			std::vector<Branch> result;
			if (_value.empty() || distance <= 0 || distance >= _biggest)
				return result;
			auto above = [&](int i, int j) { return _value[(size_t)j * _nx + i] >= distance; };
			// an edge of the grid: its first node and its direction (0: along x, 1: along y)
			auto edge = [&](int i, int j, int along) { return ((long long)j * _nx + i) * 2 + along; };
			auto place = [&](long long e)
			{
				const int along = (int)(e % 2), i = (int)((e / 2) % _nx), j = (int)((e / 2) / _nx);
				const double a = _value[(size_t)j * _nx + i], b = _value[(size_t)(j + along) * _nx + i + 1 - along];
				const double t = glm::clamp((distance - a) / (b - a), 0.0, 1.0);
				return _low + glm::dvec2(i + (along ? 0.0 : t), j + (along ? t : 0.0)) * _cell;
			};
			std::map<long long, std::vector<long long>> links;
			for (int j = 0; j + 1 < _ny; j++)
				for (int i = 0; i + 1 < _nx; i++)
				{
					const bool a = above(i, j), b = above(i + 1, j), c = above(i + 1, j + 1), d = above(i, j + 1);
					std::vector<long long> cut;
					if (a != b) cut.push_back(edge(i, j, 0));
					if (b != c) cut.push_back(edge(i + 1, j, 1));
					if (c != d) cut.push_back(edge(i, j + 1, 0));
					if (d != a) cut.push_back(edge(i, j, 1));
					// four cuts (two opposite corners above): joined two by two around the corners a and c
					if (cut.size() == 4 && a)
						std::rotate(cut.begin(), cut.begin() + 3, cut.end());
					for (size_t k = 0; k + 1 < cut.size(); k += 2)
					{
						links[cut[k]].push_back(cut[k + 1]);
						links[cut[k + 1]].push_back(cut[k]);
					}
				}
			std::map<long long, bool> done;
			for (const auto& start : links)
			{
				if (done[start.first])
					continue;
				Branch line;
				long long previous = -1, current = start.first;
				while (!done[current])
				{
					done[current] = true;
					line.push_back({ place(current), distance });
					const auto& next = links[current];
					long long to = current;
					for (long long n : next)
						if (n != previous && !done[n])
						{
							to = n;
							break;
						}
					previous = current;
					current = to;
				}
				if (line.size() > 2)
				{
					line.push_back(line.front());
					result.push_back(line);
				}
			}
			return result;
		}
	};

	// the parts of the branches whose radius is at most `limit`, cut where it is crossed
	inline std::vector<Branch> below(const std::vector<Branch>& branches, double limit)
	{
		std::vector<Branch> result;
		for (const Branch& b : branches)
		{
			Branch part;
			auto close = [&]() { if (part.size() > 1) result.push_back(part); part.clear(); };
			for (size_t i = 0; i < b.size(); i++)
			{
				if (i > 0 && (b[i - 1].radius <= limit) != (b[i].radius <= limit))
				{
					const double t = (limit - b[i - 1].radius) / (b[i].radius - b[i - 1].radius);
					part.push_back({ glm::mix(b[i - 1].position, b[i].position, t), limit });
					if (b[i].radius > limit)
						close();
				}
				if (b[i].radius <= limit)
					part.push_back(b[i]);
			}
			close();
		}
		return result;
	}

	// The branches which meet are chained into paths, so that the tool stays in the material: at the end of a branch it goes back
	// along what it has just carved to the last fork which has branches left, if this way is not longer than `longest_return`
	// (else a new path starts: the tool goes up). Every branch is in one path.
	inline std::vector<Branch> join(const std::vector<Branch>& branches, double longest_return)
	{
		typedef std::pair<double, double> Key;
		auto key = [](const Point& p) { return Key(p.position.x, p.position.y); };
		std::map<Key, std::vector<size_t>> at;
		std::vector<double> length(branches.size(), 0);
		for (size_t i = 0; i < branches.size(); i++)
		{
			if (branches[i].size() < 2)
				continue;
			at[key(branches[i].front())].push_back(i);
			if (key(branches[i].back()) != key(branches[i].front()))
				at[key(branches[i].back())].push_back(i);
			for (size_t k = 1; k < branches[i].size(); k++)
				length[i] += glm::distance(branches[i][k - 1].position, branches[i][k].position);
		}
		std::vector<char> used(branches.size(), 0);
		// the shortest branch left at a place: a short one costs little to come back from, the longest is done last
		auto next_at = [&](Key place)
		{
			int best = -1;
			auto found = at.find(place);
			if (found != at.end())
				for (size_t i : found->second)
					if (!used[i] && (best < 0 || length[i] < length[best]))
						best = (int)i;
			return best;
		};

		std::vector<Branch> result;
		// the paths start at the ends of the axis, then anywhere (loops)
		for (int pass = 0; pass < 2; pass++)
			for (size_t first = 0; first < branches.size(); first++)
			{
				if (used[first] || branches[first].size() < 2)
					continue;
				Key start = key(branches[first].front());
				if (pass == 0)
				{
					if (at[start].size() != 1)
						start = key(branches[first].back());
					if (at[start].size() != 1)
						continue;
				}
				Branch path;
				std::vector<Branch> way;	// the branches from the start of the path to the place of the tool
				Key place = start;
				while (true)
				{
					const int i = next_at(place);
					if (i >= 0)
					{
						Branch b = branches[i];
						if (key(b.front()) != place)
							std::reverse(b.begin(), b.end());
						used[i] = 1;
						path.insert(path.end(), b.begin() + (path.empty() ? 0 : 1), b.end());
						place = key(b.back());
						way.push_back(b);
						continue;
					}
					// back to a fork which has something left
					double back = 0;
					size_t keep = way.size();
					bool fork = false;
					while (keep > 0 && !fork)
					{
						keep--;
						for (size_t k = 1; k < way[keep].size(); k++)
							back += glm::distance(way[keep][k - 1].position, way[keep][k].position);
						fork = next_at(key(way[keep].front())) >= 0;
					}
					if (!fork || back > longest_return)
						break;
					while (way.size() > keep)
					{
						const Branch& b = way.back();
						path.insert(path.end(), b.rbegin() + 1, b.rend());
						place = key(b.front());
						way.pop_back();
					}
				}
				if (path.size() > 1)
					result.push_back(path);
			}
		return result;
	}

	// the same test for many points: the sides of the contours by horizontal bands, a point only looks at the sides of its band
	class Region
	{
	private:
		std::vector<std::vector<std::pair<glm::dvec2, glm::dvec2>>> _bands;
		double _low = 0, _scale = 0;

		int band(double y) const { return (std::min)((int)_bands.size() - 1, (std::max)(0, (int)((y - _low) * _scale))); }

	public:
		explicit Region(const std::vector<std::vector<glm::dvec2>>& contours)
		{
			double low = 1e30, high = -1e30;
			size_t count = 0;
			for (const auto& c : contours)
				for (glm::dvec2 p : c)
				{
					low = (std::min)(low, p.y);
					high = (std::max)(high, p.y);
					count++;
				}
			_bands.resize((std::min)((size_t)4096, (std::max)((size_t)1, count / 4)));
			_low = low;
			_scale = high > low ? _bands.size() / (high - low) : 0.0;
			for (const auto& c : contours)
				for (size_t i = 0, j = c.size() - 1; i < c.size(); j = i++)
					for (int b = band((std::min)(c[i].y, c[j].y)); b <= band((std::max)(c[i].y, c[j].y)); b++)
						_bands[b].push_back({ c[i], c[j] });
		}

		bool holds(glm::dvec2 p) const
		{
			bool result = false;
			if (!_bands.empty())
				for (const auto& s : _bands[band(p.y)])
					if ((s.first.y > p.y) != (s.second.y > p.y) && p.x < s.first.x + (p.y - s.first.y) * (s.second.x - s.first.x) / (s.second.y - s.first.y))
						result = !result;
			return result;
		}
	};

	// The branches of the medial axis. contours: closed polygons (the last point may repeat the first one). step: distance between
	// the points of the contours, it gives the precision. corner: a branch goes into the corners sharper than this angle, in degrees.
	inline std::vector<Branch> axis(const std::vector<std::vector<glm::dvec2>>& contours, double step, double corner = 150.0)
	{
		using namespace detail;
		std::vector<Branch> result;

		// the contours without repeated points
		std::vector<std::vector<glm::dvec2>> shapes;
		glm::dvec2 low(1e30), high(-1e30);
		for (const auto& c : contours)
		{
			std::vector<glm::dvec2> s;
			for (glm::dvec2 p : c)
				if (s.empty() || glm::distance(s.back(), p) > step * 0.01)
					s.push_back(p);
			if (s.size() > 1 && glm::distance(s.front(), s.back()) <= step * 0.01)
				s.pop_back();
			if (s.size() < 3)
				continue;
			for (glm::dvec2 p : s)
			{
				low = glm::min(low, p);
				high = glm::max(high, p);
			}
			shapes.push_back(s);
		}
		if (shapes.empty() || step <= 0)
			return result;
		const double extent = (std::max)({ (double)(high.x - low.x), (double)(high.y - low.y), (double)step });
		const double scale = (1 << 20) / extent;

		// the points of the contours: their place along the contour tells which ones are neighbours
		struct Sample { glm::dvec2 p; int contour; double along; };
		std::vector<Sample> samples;
		std::vector<double> lengths;
		std::vector<glm::dvec2> corners;
		std::map<std::pair<int64_t, int64_t>, bool> used;
		std::vector<Node> where;
		for (int c = 0; c < (int)shapes.size(); c++)
		{
			const auto& s = shapes[c];
			const size_t n = s.size();
			double area = 0;
			for (size_t i = 0; i < n; i++)
				area += (double)s[i].x * s[(i + 1) % n].y - (double)s[(i + 1) % n].x * s[i].y;
			double along = 0;
			for (size_t i = 0; i < n; i++)
			{
				const glm::dvec2 a = s[i], b = s[(i + 1) % n], previous = s[(i + n - 1) % n];
				// a corner which points out of the region (convex seen from inside) takes a branch
				const glm::dvec2 u = glm::normalize(previous - a), v = glm::normalize(b - a);
				const double angle = std::acos(glm::clamp(glm::dot(u, v), -1.0, 1.0)) * 57.29578;
				if (angle < corner)
				{
					const glm::dvec2 towards = u + v;
					if (glm::length(towards) > 1e-5 && inside(shapes, a + glm::normalize(towards) * (step * 0.05)))
						corners.push_back(a);
				}
				const double length = glm::distance(a, b);
				const int pieces = (std::max)(1, (int)std::ceil(length / step));
				for (int k = 0; k < pieces; k++)
				{
					const glm::dvec2 p = glm::mix(a, b, (double)k / pieces);
					const Node node{ (int64_t)std::llround((p.x - low.x) * scale), (int64_t)std::llround((p.y - low.y) * scale) };
					if (used.emplace(std::make_pair(node.x, node.y), true).second)
					{
						samples.push_back({ p, c, along + length * k / pieces });
						where.push_back(node);
					}
				}
				along += length;
			}
			lengths.push_back(along);
		}

		std::vector<std::pair<uint64_t, int>> order;
		for (int i = 0; i < (int)samples.size(); i++)
			order.push_back({ hilbert((uint32_t)(where[i].x >> 5), (uint32_t)(where[i].y >> 5)), i });
		std::sort(order.begin(), order.end());

		Delaunay mesh;
		const int64_t far_away = 1 << 23;
		mesh.start({ -far_away, -far_away }, { far_away, -far_away }, { 0, far_away });
		std::vector<int> sample_of = { -1, -1, -1 };
		for (const auto& item : order)
		{
			mesh.insert(where[item.second]);
			sample_of.push_back(item.second);
		}

		// the vertices of the axis: the centers of the circles of the triangles which are inside of the region
		std::vector<Point> points;
		std::vector<int> point_of(mesh.triangles.size(), -1);
		const Region region(shapes);
		for (size_t t = 0; t < mesh.triangles.size(); t++)
		{
			const Triangle& tri = mesh.triangles[t];
			if (!tri.alive || tri.v[0] < 3 || tri.v[1] < 3 || tri.v[2] < 3)
				continue;
			const glm::dvec2 a(samples[sample_of[tri.v[0]]].p), b(samples[sample_of[tri.v[1]]].p), c(samples[sample_of[tri.v[2]]].p);
			const glm::dvec2 u = b - a, v = c - a;
			const double d = 2 * (u.x * v.y - u.y * v.x);
			if (std::abs(d) < 1e-12)
				continue;
			const glm::dvec2 o((v.y * glm::dot(u, u) - u.y * glm::dot(v, v)) / d, (u.x * glm::dot(v, v) - v.x * glm::dot(u, u)) / d);
			const glm::dvec2 center(a + o);
			if (!region.holds(center))
				continue;
			point_of[t] = (int)points.size();
			points.push_back({ center, (double)glm::length(o) });
		}

		// two neighbour triangles share two points of the contour: their centers are joined, unless these points are neighbours
		// along a smooth contour (the segment would only go from the axis towards the contour)
		const double keep = 1.0 / std::sin(corner * 0.5 / 57.29578);
		std::vector<std::vector<int>> links(points.size());
		for (size_t t = 0; t < mesh.triangles.size(); t++)
		{
			if (point_of[t] < 0)
				continue;
			const Triangle& tri = mesh.triangles[t];
			for (int i = 0; i < 3; i++)
			{
				const int n = tri.next[i];
				if (n <= (int)t || point_of[n] < 0)
					continue;
				const Sample& a = samples[sample_of[tri.v[(i + 1) % 3]]];
				const Sample& b = samples[sample_of[tri.v[(i + 2) % 3]]];
				if (a.contour == b.contour)
				{
					double around = std::abs(a.along - b.along);
					around = (std::min)(around, lengths[a.contour] - around);
					if (around <= glm::distance(a.p, b.p) * keep + step * 0.05)
						continue;
				}
				links[point_of[t]].push_back(point_of[n]);
				links[point_of[n]].push_back(point_of[t]);
			}
		}

		// the sharp corners: the closest end of the axis goes on to the corner, where the radius is zero
		for (glm::dvec2 c : corners)
		{
			int best = -1;
			double distance = step * 4;
			for (int i = 0; i < (int)links.size(); i++)
			{
				if (links[i].empty())
					continue;
				const double d = glm::distance(points[i].position, c) + (links[i].size() == 1 ? 0.0 : step);
				if (d < distance)
				{
					distance = d;
					best = i;
				}
			}
			if (best < 0)
				continue;
			links[best].push_back((int)points.size());
			points.push_back({ c, 0.0 });
			links.push_back({ best });
		}

		// the branches: chains of links between the ends and the forks, then the loops which have neither
		std::map<std::pair<int, int>, bool> done;
		auto walk = [&](int from, int to)
		{
			Branch branch{ points[from] };
			while (true)
			{
				done[{ (std::min)(from, to), (std::max)(from, to) }] = true;
				branch.push_back(points[to]);
				if (links[to].size() != 2)
					break;
				const int next = links[to][0] == from ? links[to][1] : links[to][0];
				if (done.count({ (std::min)(to, next), (std::max)(to, next) }))
					break;
				from = to;
				to = next;
			}
			result.push_back(branch);
		};
		for (int pass = 0; pass < 2; pass++)
			for (int i = 0; i < (int)links.size(); i++)
				if (pass == 1 || links[i].size() != 2)
					for (int j : links[i])
						if (!done.count({ (std::min)(i, j), (std::max)(i, j) }))
							walk(i, j);
		return result;
	}
}

#endif
