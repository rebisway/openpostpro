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

#include <cad.h>
#include <line.h>
#include <circle.h>
#include <algorithm>
#include <array>
#include <functional>
#include <arc.h>
#include <polyline.h>
#include <spline.h>
#include <ellipse.h>
#include <logger.h>
#include <text.h>


bool compare_vec2_x_smaller(glm::dvec2 v1, glm::dvec2 v2)
{
	return (v1.x < v2.x);
}

bool compare_vec2_x_greater(glm::dvec2 v1, glm::dvec2 v2)
{
	return (v1.x > v2.x);
}

bool compare_vec2_y_smaller(glm::dvec2 v1, glm::dvec2 v2)
{
	return (v1.y < v2.y);
}

bool compare_vec2_y_greater(glm::dvec2 v1, glm::dvec2 v2)
{
	return (v1.y > v2.y);
}

struct segment
{
	glm::dvec2 vec1;
	glm::dvec2 vec2;
	int index;

	segment() {
		vec1 = vec2 = geometry::vec2_empty;
		index = -1;
	}

	segment(glm::dvec2 &v1, glm::dvec2 &v2, int i)
	{
		vec1 = v1;
		vec2 = v2;
		index = i;
	}
};

bool compare_vector_x_greater(segment v1, segment v2)
{
	return (v1.vec1.x > v2.vec1.x);
}

bool compare_vector_x_smaller(segment v1, segment v2)
{
	return (v1.vec1.x < v2.vec1.x);
}

/// <summary>
/// generate a segment list with vec1 get always the lower x coordinates, then the list is sorted following vec1.x from lower to greater
/// </summary>
/// <param name="list"></param>
/// <returns></returns>
std::vector<segment> sort_vec2_x_smaller(std::vector<glm::dvec2> list)
{
	std::vector<segment> result;
	result.reserve(list.size());
	for (int i = 0; i + 1 < list.size(); i++)
	{
		auto& v1 = list[i];
		auto& v2 = list[i+1];
		if (v1.x < v2.x)
		{
			result.push_back(segment(v1, v2, i));
		}
		else
		{
			result.push_back(segment(v2, v1, i));
		}
	}

	std::sort(result.begin(), result.end(), compare_vector_x_smaller);
	return result;
}

/// <summary>
/// return every segments that contains p
/// </summary>
/// <param name="list"></param>
/// <param name="p"></param>
/// <returns></returns>
std::vector<segment> get_segments(std::vector<segment>& list, glm::dvec2 p)
{
	std::vector<segment> result;

	// we use diccotomie
	int pivot = (int)list.size() / 2, left = 0, right = (int)list.size();
	bool done = false;
	while (!done)
	{
		if (list[pivot].vec1.x > p.x)
		{
			// left
			right = pivot;
			pivot = left + (pivot - left) / 2;
		}
		else
		{
			left = pivot;
			pivot = right - (right - pivot) / 2;
			// right
		}

		if (/*pivot == left || pivot == left + 1 ||*/ pivot == right || pivot == right - 1)
		{
			done = true;
		}
	}

	// we have excluded every segments where vec1.x > p.x
	// we now have to test if vec2.x > p.x

	while ((pivot >= list.size() || list[pivot].vec1.x > p.x) && pivot > 0)
		pivot--;
	for (int i = pivot; i >= 0; i--)
	{
		if (list[i].vec2.x >= p.x)
			result.push_back(list[i]);
	}

	return result;
}

// The position of a point on a segment of a curve, as a distance from its start; false if the point is not on the segment.
static bool on_segment(const Segment& from, glm::dvec2 to, glm::dvec2 point, double& along)
{
	const double tolerance = 0.001;
	if (from.type == SegmentType::Line)
	{
		const glm::dvec2 d = to - from.point;
		const double l2 = glm::dot(d, d);
		if (l2 < 1e-18)
			return false;
		const double t = glm::clamp(glm::dot(point - from.point, d) / l2, 0.0, 1.0);
		if (glm::distance(point, from.point + d * t) > tolerance)
			return false;
		along = t * std::sqrt(l2);
		return true;
	}
	if (from.type != SegmentType::Arc)
		return false;
	// an arc: the point is on its circle, and between its two ends in its direction
	if (std::abs(glm::distance(point, from.center) - glm::distance(from.point, from.center)) > tolerance)
		return false;
	const double radius = glm::distance(from.point, from.center);
	const glm::dvec2 a = from.point - from.center, b = to - from.center, c = point - from.center;
	auto sweep = [&](glm::dvec2 u, glm::dvec2 v)
	{
		double angle = std::atan2(u.x * v.y - u.y * v.x, glm::dot(u, v));
		if (from.cw)
			angle = -angle;
		if (angle < -1e-9)
			angle += 6.28318530717958647692;
		return angle;
	};
	double total = sweep(a, b);
	if (total < 1e-9)
		total = 6.28318530717958647692;		// the arc goes all the way around
	const double to_point = sweep(a, c);
	if (to_point > total + tolerance / radius)
		return false;
	along = (std::min)(to_point, total) * radius;
	return true;
}

// A curve cut at points which are on it: the pieces, in the order of the curve (none if no point cuts it). A closed curve is opened at
// the cut point, or at the first one if there are several.
static std::vector<Curve> split_curve(Curve& curve, const std::vector<glm::dvec2>& points)
{
	const double tolerance = 0.001;
	std::vector<Curve> pieces;
	if (curve.size() < 2)
		return pieces;
	const bool closed = glm::distance(curve.front().point, curve.back().point) < tolerance;

	// the cut points of each segment, from its start
	const size_t count = curve.size() - 1;
	std::vector<std::vector<std::pair<double, glm::dvec2>>> cuts(count);
	for (glm::dvec2 p : points)
	{
		// the ends of an open curve are not cut, and the end of a closed one is its start
		if (glm::distance(p, curve.back().point) < tolerance || (!closed && glm::distance(p, curve.front().point) < tolerance))
			continue;
		for (size_t i = 0; i < count; i++)
		{
			double along = 0;
			if (on_segment(curve[i], curve[i + 1].point, p, along))
			{
				cuts[i].push_back({ along, p });
				break;
			}
		}
	}

	// the points of the curve and of the cuts, in order; a cut at a point of the curve marks it
	struct Node { Segment segment; bool cut; };
	std::vector<Node> nodes;
	bool any = false;
	for (size_t i = 0; i < count; i++)
	{
		std::sort(cuts[i].begin(), cuts[i].end(), [](const auto& x, const auto& y) { return x.first < y.first; });
		nodes.push_back({ curve[i], false });
		for (auto& cut : cuts[i])
		{
			if (glm::distance(cut.second, nodes.back().segment.point) < tolerance)
				nodes.back().cut = true;
			else
			{
				Segment inserted = curve[i];
				inserted.point = cut.second;
				nodes.push_back({ inserted, true });
			}
			any = true;
		}
	}
	nodes.push_back({ curve.back(), false });
	if (!any)
		return pieces;

	// the pieces go from a cut to the next one; their last point has no direction of its own
	auto piece = [&](const std::vector<size_t>& from)
	{
		Curve c;
		for (size_t k = 0; k < from.size(); k++)
		{
			const Segment& s = nodes[from[k]].segment;
			if (k + 1 == from.size() || s.type == SegmentType::Line)
				c.add(s.point);
			else
				c.add(s.type, s.point, s.center, s.radius, s.cw);
		}
		return c;
	};
	auto range = [&](size_t from, size_t to)
	{
		std::vector<size_t> r;
		for (size_t k = from; k <= to; k++)
			r.push_back(k);
		return r;
	};

	std::vector<size_t> at;
	for (size_t k = 0; k < nodes.size(); k++)
		if (nodes[k].cut)
			at.push_back(k);
	std::vector<size_t> head = range(0, at.front()), tail = range(at.back(), nodes.size() - 1);
	if (closed && !nodes.front().cut)
	{
		// the last piece goes on with the first one
		tail.insert(tail.end(), head.begin() + 1, head.end());
		if (at.size() == 1)
		{
			pieces.push_back(piece(tail));
			return pieces;
		}
	}
	else if (head.size() > 1)
		pieces.push_back(piece(head));
	std::vector<std::vector<size_t>> middle;
	for (size_t k = 0; k + 1 < at.size(); k++)
		middle.push_back(range(at[k], at[k + 1]));
	for (auto& m : middle)
		pieces.push_back(piece(m));
	if (tail.size() > 1)
		pieces.push_back(piece(tail));
	return pieces;
}

std::vector<Shape*> cad::split(Shape* shape, std::vector<glm::dvec2> points)
{
	std::vector<Shape*> result;

	if (shape->type() == GraphicType::Line)
	{
		Line* s = (Line*)shape;
		
		// we sort following x coordinates
		if (s->p1().x == s->p2().x) // vertical
		{
			if (s->p1().y < s->p2().y)
				std::sort(points.begin(), points.end(), compare_vec2_y_smaller);
			else
				std::sort(points.begin(), points.end(), compare_vec2_y_greater);
		}
		else
		{
			if (s->p1().x < s->p2().x)
				std::sort(points.begin(), points.end(), compare_vec2_x_smaller);
			else
				std::sort(points.begin(), points.end(), compare_vec2_x_greater);
		}

		glm::dvec2 from = s->p1();
		points.push_back(s->p2());
		for (int i=0; i<points.size(); i++)
		{
			Line* l = new Line(shape->render());

			l->set(from, points[i]);
			l->parent(s->parent());
			l->done(true);
			l->compute();
			result.push_back(l);

			from = points[i];
		}
	}
	else if (shape->type() == GraphicType::Circle)
	{
		Circle* c = (Circle*)shape;

		// we compute angles then sort them from 0 to 2*PI
		std::vector<double> angles;
		for (glm::dvec2 p : points)
			angles.push_back(geometry::oriented_angle(p, c->center()));
		std::sort(angles.begin(), angles.end(), std::less<double>());

		// we can now split into arcs the circle
		double start = angles.back();
		for (double angle : angles)
		{
			auto p1 = geometry::position(start, c->radius(), c->center());
			auto p2 = geometry::position(angle, c->radius(), c->center());
			Arc* a = new Arc(shape->render());
			a->set(p1, c->center(), p2, false);
			a->parent(c->parent());
			a->done(true);
			a->compute();
			result.push_back(a);
			start = angle;
		}
	}
	else if (shape->type() == GraphicType::Arc)
	{
		Arc* c = (Arc*)shape;

		// cutting an arc, first, we get sure to have an arc in counterclock direction
		// then we retreive the oriented angle of start, stop and each split points
		// we add start and stop angles to the list of angles
		// we sort the list, here from lower to greater
		// because oriented angle start from 0 to 2*PI, an arc can pass through the 0 angle
		// so we will rotate the list to start angle, to be sure to get all arc angles from start
		// next, start angle is removed from the list, to iterate through it
		bool reversed;
		if (reversed = c->cw())
			c->reverse();

		double start = geometry::oriented_angle(c->start(), c->center());
		double stop = geometry::oriented_angle(c->stop(), c->center());

		// we compute angles then sort them following 0 to 2*PI
		std::vector<double> angles;
		for (glm::dvec2 p : points)
			angles.push_back(geometry::oriented_angle(p, c->center()));

		angles.push_back(start);
		angles.push_back(stop);
		std::sort(angles.begin(), angles.end(), std::less<double>());

		// we needs to rotate list to start angle
		auto it = std::find(angles.begin(), angles.end(), start);
		std::rotate(angles.begin(), it, angles.end());
		angles.erase(angles.begin());
		
		// we can now split into arcs the circle
		for (double angle : angles)
		{
			auto p1 = geometry::position(start, c->radius(), c->center());
			auto p2 = geometry::position(angle, c->radius(), c->center());
			Arc* a = new Arc(shape->render());
			a->set(p1, c->center(), p2, false);
			a->parent(c->parent());
			a->done(true);
			a->compute();
			result.push_back(a);
			start = angle;
		}

		if (reversed)
			c->reverse();
	}
	else if (shape->type() == GraphicType::Ellipse)
	{
		Ellipse* ellipse = (Ellipse*)shape;
		auto lists = split(ellipse->coordinates(), points);
		for (std::vector<glm::dvec2> list : lists)
		{
			if (list.size() == 2)
			{
				Line* l = new Line(shape->render());
				l->parent(shape->parent());
				l->set(list[0], list[1]);
				result.push_back(l);
			}
			else
			{
				Polyline* p = new Polyline(shape->render());
				p->parent(shape->parent());
				p->mode(PolylineMode::Polyline);
				p->points(list);
				result.push_back(p);
			}
		}
		}
	else if (shape->type() == GraphicType::Spline)
	{
		// the segments of a spline are lines and arcs: the pieces are splines too
		Spline* spline = (Spline*)shape;
		for (Curve& piece : split_curve(spline->curve(), points))
		{
			if (piece.size() < 2)
				continue;
			Spline* s = new Spline(shape->render());
			s->parent(shape->parent());
			s->add(piece);
			s->done(true);
			s->compute();
			result.push_back(s);
		}
	}
	else if (shape->type() == GraphicType::Polyline)
	{
		Polyline* poly = (Polyline*)shape;
		std::vector<glm::dvec2> coordinates;
		if (poly->mode() == PolylineMode::Polyline)
			coordinates = poly->points();
		else
			coordinates = poly->coordinates();

		auto lists = split(coordinates, points);
		for (std::vector<glm::dvec2> list : lists)
		{
			if (list.size() == 2)
			{
				Line* l = new Line(poly->render());
				l->parent(poly->parent());
				l->set(list[0], list[1]);
				result.push_back(l);
			}
			else
			{
				Polyline* p = new Polyline(shape->render());
				p->parent(shape->parent());
				p->mode(PolylineMode::Polyline);
				p->points(list);
				result.push_back(p);
			}
		}

	}

	return result;
}

std::vector<std::vector<glm::dvec2>> cad::split(std::vector<glm::dvec2> coordinates, std::vector<glm::dvec2> points, std::vector<std::vector<int>> indices)
{
	return std::vector<std::vector<glm::dvec2>>();
}

struct intersection
{
	int a;
	int b;
	glm::dvec2 point;

	intersection() {
		a = b = 0;
		point = geometry::vec2_empty;
	}

	intersection(int a, int b, glm::dvec2 point) {
		this->a = a;
		this->b = b;
		this->point = point;
	}
};

std::vector<std::vector<glm::dvec2>> cad::split(std::vector<glm::dvec2> coordinates)
{
	std::vector < std::vector<glm::dvec2>> result; // contains final result
	glm::dvec2 p = glm::dvec2();
	std::vector<int> indices;

	//auto sorted = sort_vec2_x_smaller(coordinates);

	std::vector<std::vector<glm::dvec2>> intersections(coordinates.empty() ? 0 : coordinates.size() - 1);
	for (int i = 0; i + 1 < coordinates.size(); i++)
		intersections[i] = std::vector<glm::dvec2>();

	for (int i = 0; i + 1 < coordinates.size(); i++)
	{
		for (int j = i + 2; j + 1 < coordinates.size(); j++)
		{
			glm::dvec2 a1 = coordinates[i];
			glm::dvec2 a2 = coordinates[i+1];
			glm::dvec2 b1 = coordinates[j];
			glm::dvec2 b2 = coordinates[j+1];

			if (geometry::segment_segment_intersect(a1, a2, b1, b2, p))
			{
				if (std::find(indices.begin(), indices.end(), i) == indices.end())
					indices.push_back(i);
				if (std::find(intersections[i].begin(), intersections[i].end(), p) == intersections[i].end())
					intersections[i].push_back(p);
				if (std::find(indices.begin(), indices.end(), j) == indices.end())
					indices.push_back(j);
				if (std::find(intersections[j].begin(), intersections[j].end(), p) == intersections[j].end())
					intersections[j].push_back(p);
			}
		}
	}

	//for (segment& s1 : sorted)
	//{
	//	auto segments = get_segments(sorted, s1.vec1);

	//	count++;
	//	for (segment& s2 : segments)
	//	{
	//		if (geometry::segment_segment_intersect(s1.vec1, s1.vec2, s2.vec1, s2.vec2, p))
	//		{
	//			if (std::find(indices.begin(), indices.end(), s1.index) == indices.end())
	//				indices.push_back(s1.index);
	//			if (std::find(intersections[s1.index].begin(), intersections[s1.index].end(), p) == intersections[s1.index].end())
	//				intersections[s1.index].push_back(p);
	//			if (std::find(indices.begin(), indices.end(), s2.index) == indices.end())
	//				indices.push_back(s2.index);
	//			if (std::find(intersections[s2.index].begin(), intersections[s2.index].end(), p) == intersections[s2.index].end())
	//				intersections[s2.index].push_back(p);
	//		}
	//	}
	//}

	// we have segments in indices and its intersections coordinates in intersections[]
	for (int i : indices)
	{
		glm::dvec2 p1 = coordinates[i];
		glm::dvec2 p2 = coordinates[i+1];

		if (p1.x == p2.x) // vertical
		{
			if (p1.y < p2.y)
				std::sort(intersections[i].begin(), intersections[i].end(), compare_vec2_y_smaller);
			else
				std::sort(intersections[i].begin(), intersections[i].end(), compare_vec2_y_greater);
		}
		else 
		{
			if (p1.x < p2.x)
				std::sort(intersections[i].begin(), intersections[i].end(), compare_vec2_x_smaller);
			else
				std::sort(intersections[i].begin(), intersections[i].end(), compare_vec2_x_greater);
		}
	}

	// the cleaning can empty the list of a segment which was shared with its neighbour: it must not be split any more
	indices.erase(std::remove_if(indices.begin(), indices.end(), [&](int i) { return intersections[i].empty(); }), indices.end());

	// we now construct the new list of polylines
	std::sort(indices.begin(), indices.end(), std::less<int>());
	int from = 0;
	result.push_back(std::vector<glm::dvec2>());						// adding first empty polyline
	for (int i : indices)
	{
		for (int j = from; j <= i; j++)							// we go from to first indice to split
			result.back().push_back(coordinates[j]);
		result.back().push_back(intersections[i][0]);				// we add first intersection of current indice
		result.push_back(std::vector<glm::dvec2>());					// then we construct a new polyline
		for (int j = 0; j + 1 < intersections[i].size(); j++)	// we add next intersection
		{
			result.back().push_back(intersections[i][j]);			// if there are several intersections, we add just segments
			result.back().push_back(intersections[i][j + 1]);
			result.push_back(std::vector<glm::dvec2>());				// then we construct a new polyline 
		}
		result.back().push_back(intersections[i].back());			// and we loop until the last intersection ref_point
		from = i + 1;
	}
	for (int i = from; i < coordinates.size(); i++)				// we end the last polyline by adding from last intersection ref_point to the rest of original polyline
		result.back().push_back(coordinates[i]);

	return result;
}

std::vector < std::vector<glm::dvec2>> cad::split(glm::dvec2 p1, glm::dvec2 p2, std::vector<glm::dvec2> coordinates)
{
	int count = 0;
	std::vector < std::vector<glm::dvec2>> result; // contains final result
	glm::dvec2 p = glm::dvec2();
	std::vector<int> indices;

	std::vector<std::vector<glm::dvec2>> intersections(coordinates.empty() ? 0 : coordinates.size() - 1);
	for (int i = 0; i + 1 < coordinates.size(); i++)
		intersections[i] = std::vector<glm::dvec2>();

	for (int i = 0; i + 1 < coordinates.size(); i++)
	{
		glm::dvec2 a1 = coordinates[i];
		glm::dvec2 a2 = coordinates[i];
		count++;
		if (geometry::segment_segment_intersect(p1, p2, a1, a2, p))
		{
			if (std::find(indices.begin(), indices.end(), i) == indices.end())
				indices.push_back(i);
			if (std::find(intersections[i].begin(), intersections[i].end(), p) == intersections[i].end())
				intersections[i].push_back(p);
		}
	}
	// we have segments in indices and its intersections coordinates in intersections[]
	for (int i : indices)
	{
		glm::dvec2 p1 = coordinates[i];
		glm::dvec2 p2 = coordinates[i + 1];

		if (p1.x == p2.x) // vertical
		{
			if (p1.y < p2.y)
				std::sort(intersections[i].begin(), intersections[i].end(), compare_vec2_y_smaller);
			else
				std::sort(intersections[i].begin(), intersections[i].end(), compare_vec2_y_greater);
		}
		else
		{
			if (p1.x < p2.x)
				std::sort(intersections[i].begin(), intersections[i].end(), compare_vec2_x_smaller);
			else
				std::sort(intersections[i].begin(), intersections[i].end(), compare_vec2_x_greater);
		}
	}

	std::sort(indices.begin(), indices.end(), std::less<int>());
	int from = 0;
	result.push_back(std::vector<glm::dvec2>());
	for (int i : indices)
	{
		for (int j = from; j <= i; j++)
			result.back().push_back(coordinates[j]);
		result.back().push_back(intersections[i][0]);
		result.push_back(std::vector<glm::dvec2>());
		for (int j = 0; j + 1 < intersections[i].size(); j++)
		{
			result.back().push_back(intersections[i][j]);
			result.back().push_back(intersections[i][j + 1]);
			result.push_back(std::vector<glm::dvec2>());
		}
		result.back().push_back(intersections[i].back());
		from = i + 1;
	}
	for (int i = from; i < coordinates.size(); i++)
		result.back().push_back(coordinates[i]);

	Logger::trace("Nb comp=" + std::to_string(count));

	return result;
}

std::vector < std::vector<glm::dvec2>> cad::split(std::vector<glm::dvec2> coordinates, std::vector<glm::dvec2> points)
{
	std::vector < std::vector<glm::dvec2>> result; // contains final result
	if (points.size() == 0)
	{
		result.push_back(coordinates);
		return result;
	}

	auto sorted = sort_vec2_x_smaller(coordinates);

	glm::dvec2 p = glm::dvec2();
	std::vector<int> indices;

	std::vector<std::vector<glm::dvec2>> intersections;
	intersections.reserve(coordinates.empty() ? 0 : coordinates.size() - 1);
	for (int i = 0; i + 1 < coordinates.size(); i++)
		intersections.push_back(std::vector<glm::dvec2>());

	for (glm::dvec2 p : points)
	{
		auto segments = get_segments(sorted, p);

		for (segment s : segments)
		{
			if (geometry::colinear_segment_point(s.vec1, s.vec2, p))
			{
				if (std::find(indices.begin(), indices.end(), s.index) == indices.end())
					indices.push_back(s.index);
				if (std::find(intersections[s.index].begin(), intersections[s.index].end(), p) == intersections[s.index].end())
					intersections[s.index].push_back(p);
			}
		}
	}
	// we have segments in indices and its intersections coordinates in intersections[]
	for (int i : indices)
	{
		glm::dvec2 p1 = coordinates[i];
		glm::dvec2 p2 = coordinates[i + 1];

		if (p1.x == p2.x) // vertical
		{
			if (p1.y < p2.y)
				std::sort(intersections[i].begin(), intersections[i].end(), compare_vec2_y_smaller);
			else
				std::sort(intersections[i].begin(), intersections[i].end(), compare_vec2_y_greater);
		}
		else
		{
			if (p1.x < p2.x)
				std::sort(intersections[i].begin(), intersections[i].end(), compare_vec2_x_smaller);
			else
				std::sort(intersections[i].begin(), intersections[i].end(), compare_vec2_x_greater);
		}
	}

	//////////////////////////////// CLEANING SECTION //////////////////////////////
	// some of the intersection points may be referenced on two neighbouring segments due to double lake of accuracy
	// so we need to check and keep the intersection ref_point only for the closest segment
	// we start to list neighbouring segments
	std::vector<std::array<int, 2>> pairs;
	for (size_t i = 0; i + 1 < indices.size(); i++)	// (indices may be empty: no unsigned underflow)
	{
		if (indices[i] == indices[i + 1] - 1 || indices[i] - 1 == indices[i + 1])
		{
			std::array<int, 2> p;
			p[0] = indices[i];
			p[1] = indices[i + 1];
			pairs.push_back(p);
		}
	}
	// then we look for every intersection points that could be in both indices
	for (std::array<int, 2>& p : pairs)
	{
		auto iter = intersections[p[0]].begin();
		while(iter != intersections[p[0]].end())
		{
			auto pos = std::find(intersections[p[1]].begin(), intersections[p[1]].end(), *iter);
			if ( pos != intersections[p[1]].end())
			{
				// if a ref_point is in two neighbouring segments, then we test for the closest and remove the intersection ref_point in the farest segment intersection list
				double d1 = geometry::foretriangle2(coordinates[p[0]], coordinates[p[0] + 1], *iter);
				double d2 = geometry::foretriangle2(coordinates[p[1]], coordinates[p[1] + 1], *iter);
				if (d1 < d2)
				{
					iter++;
					intersections[p[1]].erase(pos);
					if (intersections[p[1]].size() == 0)
						indices.erase(std::find(indices.begin(), indices.end(), p[1]));
				}
				else
					iter = intersections[p[0]].erase(iter);
			}
			else
				iter++;
		}
	}
	//////////////////////////////////// END OF CLEANING SECTION ////////////////////////////////////////


	// the cleaning can empty the list of a segment which was shared with its neighbour: it must not be split any more
	indices.erase(std::remove_if(indices.begin(), indices.end(), [&](int i) { return intersections[i].empty(); }), indices.end());

	// we now construct the new list of polylines
	std::sort(indices.begin(), indices.end(), std::less<int>());
	int from = 0;
	result.push_back(std::vector<glm::dvec2>());						// adding first empty polyline
	for (int i : indices)
	{
		for (int j = from; j <= i; j++)							// we go from to first indice to split
			result.back().push_back(coordinates[j]);
		result.back().push_back(intersections[i][0]);				// we add first intersection of current indice
		result.push_back(std::vector<glm::dvec2>());					// then we construct a new polyline
		for (int j = 0; j + 1 < intersections[i].size(); j++)	// we add next intersection
		{
			result.back().push_back(intersections[i][j]);			// if there are several intersections, we add just segments
			result.back().push_back(intersections[i][j + 1]);
			result.push_back(std::vector<glm::dvec2>());				// then we construct a new polyline 
		}
		result.back().push_back(intersections[i].back());			// and we loop until the last intersection ref_point
		from = i + 1;
	}
	for (int i = from; i < coordinates.size(); i++)				// we end the last polyline by adding from last intersection ref_point to the rest of original polyline
		result.back().push_back(coordinates[i]);

	return result;
}

std::vector<glm::dvec2> cad::get_raw_coordinates(std::vector<Shape*> shapes)
{
	std::vector<glm::dvec2> coordinates;

	for (Shape* s : shapes)
	{
		if (s->type() == GraphicType::Circle)
		{
			auto c = geometry::circle(((Circle*)s)->radius());
			for (glm::dvec2 v : c)
				coordinates.push_back(v + ((Circle*)s)->center());
			std::reverse(coordinates.begin(), coordinates.end());
		}
		else if (s->type() == GraphicType::Ellipse)
		{
			auto cc = ((Ellipse*)s)->coordinates();
			coordinates.insert(coordinates.end(), cc.begin(), cc.end());
		}
		/*else if (s->type() == GraphicType::Arc)
		{
			std::vector<glm::dvec2> temp;
			auto cc = ((Arc*)s)->coordinates();
			std::merge(coordinates.begin(), coordinates.end(), cc.begin(), cc.end(), temp);
			coordinates = temp;
		}*/
		else if (s->type() == GraphicType::Line)
		{
			coordinates.push_back(((Line*)s)->p1());
			coordinates.push_back(((Line*)s)->p2());
		}
		else if (s->type() == GraphicType::Polyline)
		{
			auto cc = ((Polyline*)s)->coordinates();
			coordinates.insert(coordinates.end(), cc.begin(), cc.end());
		}
	}


	return coordinates;
}

std::string cad::info(std::vector<Shape*> shapes)
{
	Curve curve = to_curve(shapes);

	return "area=" + std::to_string(curve.area()) + " clockwise=" + (curve.cw() ? "true" : "false");
}

Curve cad::to_curve(std::vector<Shape*> shapes)
{
	Curve curve;
	std::string result = "";
	std::vector<glm::dvec2> temp;
	std::vector<std::vector<glm::dvec2>> text;

	for (Shape* s : shapes)
	{
		switch (s->type())
		{
		case GraphicType::Line:
			curve.add(((Line*)s)->p1());
			break;
		case GraphicType::Arc:
			curve.add(((Arc*)s)->start(), ((Arc*)s)->center(), ((Arc*)s)->radius(), ((Arc*)s)->cw());
			break;
		case GraphicType::Polyline:
			temp = ((Polyline*)s)->coordinates();
			for (glm::dvec2 v : temp)
				curve.add(v);
			break;
		case GraphicType::Ellipse:
			temp = ((Ellipse*)s)->coordinates();
			for (glm::dvec2 v : temp)
				curve.add(v);
			break;
		case GraphicType::Circle:
			curve.add(((Circle*)s)->center(), ((Circle*)s)->radius(), false);
			break;
		case GraphicType::Spline:
		{
			// the segments keep their arcs; the last point of a spline is the first one of the next shape
			Curve& source = ((Spline*)s)->curve();
			for (size_t i = 0; i < source.size(); i++)
			{
				if (i + 1 == source.size() && s != shapes.back())
					break;
				const Segment& g = source[i];
				if (g.type == SegmentType::Line)
					curve.add(g.point);
				else
					curve.add(g.type, g.point, g.center, g.radius, g.cw);
			}
			break;
		}
		}
	}

	if (shapes.size() > 1 && glm::distance(shapes.front()->first(), shapes.back()->last()) < geometry::ERR_FLOAT2)
		curve.close();
	else if (!shapes.empty() && (shapes.back()->type() == GraphicType::Line || shapes.back()->type() == GraphicType::Arc))
	{
		// open chain: a line or an arc only gives its start, its end is the start of the next one. The last one has none, so it
		// is added (without it the last segment is lost, or an arc is drawn to the wrong point)
		curve.add(shapes.back()->last());
	}

	return curve;
}

Curve cad::to_curve(std::vector<glm::dvec2> coordinates)
{
	Curve curve;
	for (glm::dvec2 v : coordinates)
		curve.add(v);

	return curve;
}

Spline* cad::to_spline(std::vector<Shape*> shapes, Renderer* render)
{
	if (shapes.size() == 0)
		return nullptr;

	Spline* spline = new Spline(render);
	std::vector<glm::dvec2> coordinates;
	glm::dvec2 last = glm::dvec2();
	bool add_last = false;

	for (Shape* s : shapes)
	{
		switch (s->type())
		{
		case GraphicType::Line:
			spline->add(((Line*)s)->p1());
			last = ((Line*)s)->p2();
			add_last = true;
			break;
		case GraphicType::Arc:
			spline->add(((Arc*)s)->start(), ((Arc*)s)->center(), ((Arc*)s)->radius(), ((Arc*)s)->cw());
			last = ((Arc*)s)->stop();
			add_last = true;
			break;
		case GraphicType::Circle:
			spline->add(((Circle*)s)->center(), ((Circle*)s)->radius(), false);
			break;
		case GraphicType::Polyline:
			coordinates = ((Polyline*)s)->coordinates();
			if (coordinates.size() > 1)
			{
				for (int i = 0; i + 1 < coordinates.size(); i++)
					spline->add(coordinates[i]);
				last = coordinates.back();
			}
			add_last = true;
			break;
		case GraphicType::Ellipse:
			coordinates = ((Ellipse*)s)->coordinates();
			if (coordinates.size() > 1)
			{
				for (int i = 0; i + 1 < coordinates.size(); i++)
					spline->add(coordinates[i]);
				last = coordinates.back();
			}
			add_last = true;
			break;
		case GraphicType::Spline:
			spline->add(((Spline*)s)->curve());
		default:
			break;
		}
	}

	if (add_last)
		spline->add(last);

	if (spline->size() > 1)
	{
		spline->done(true);
		spline->compute();
		return spline;
	}

	return nullptr;
}


Spline* cad::to_spline(std::vector<glm::dvec2> points, Renderer* render)
{
	if (points.size() > 1)
	{
		Spline* spline = new Spline(render);
		for (glm::dvec2 p : points)
			spline->add(p);
		spline->done(true);
		spline->compute();
		return spline;
	}
	else
		return nullptr;
}

std::vector<Shape*> cad::chamfer(std::vector<Shape*> shapes, double radius)
{
	std::vector<Shape*> result;
	std::vector<Shape*> clones;

	for (Shape* c : shapes)
	{
		Shape* clone = c->clone();
		clone->id(c->id());
		// the shortened shape is read back into the original one: it must keep its name and its layer
		clone->name(c->name());
		clone->parent(c->parent());
		clones.push_back(clone);
	}

	for (auto s : clones)
	{
		auto candidates = connected(s, clones);

		for (auto c : candidates)
		{
			// ensure that s->last == c->first
			if (c->first() == s->first() || c->last() == s->first())
				s->reverse();
			if (c->last() == s->last())
				c->reverse();
			if (s->last() == c->first())
			{
				bool done = false;
				glm::dvec2 h1, h2;

				switch (s->type())
				{
				case GraphicType::Line:
					switch (c->type())
					{
					case GraphicType::Line:
						h1 = geometry::position(s->first(), radius, s->last());
						h2 = geometry::position(c->last(), radius, c->first());

						Line* l = new Line(s->render());
						l->set(h1, h2);
						result.push_back(l);
						done = true;
						break;
					}
					break;
				}

				if (done)
				{
					s->last(h1);
					if (std::find(result.begin(), result.end(), s) == result.end())
						result.push_back(s);

					c->first(h2);
					if (std::find(result.begin(), result.end(), c) == result.end())
						result.push_back(c);
				}
			}
		}
	}

	for (auto shape : clones)
	{
		if (std::find(result.begin(), result.end(), shape) == result.end())
			delete shape;
	}

	return result;
}

std::vector<Shape*> cad::fillet(std::vector<Shape*> shapes, double radius)
{
	std::vector<Shape*> result;
	std::vector<Shape*> clones;

	for (Shape* c : shapes)
	{
		Shape* clone = c->clone();
		clone->id(c->id());
		// the shortened shape is read back into the original one: it must keep its name and its layer
		clone->name(c->name());
		clone->parent(c->parent());
		clones.push_back(clone);
	}

	for (auto s : clones)
	{
		auto candidates = connected(s, clones);

		for (auto c : candidates)
		{
			// ensure that s->last == c->first
			if (c->first() == s->first() || c->last() == s->first())
				s->reverse();
			if (c->last() == s->last())
				c->reverse();
			if (s->last() == c->first())
			{
				bool done = false;
				glm::dvec2 h1, h2, p1, p2;
				double a1, a2;

				switch (s->type())
				{
				case GraphicType::Line:
					switch (c->type())
					{
					case GraphicType::Line:
						a1 = geometry::oriented_angle(s->first(), s->last());
						h1 = geometry::position(a1, radius, s->last());
						p1 = geometry::position(a1 + glm::half_pi<double>(), 10, h1);

						a2 = geometry::oriented_angle(c->last(), c->first());
						h2 = geometry::position(a2, radius, c->first());
						p2 = geometry::position(a2 + glm::half_pi<double>(), 10, h2);

						if (a1 - a2 != 0 && a1 + a2 != 0) // check if not colinear
						{
							glm::dvec2 center = geometry::vec2_empty;
							geometry::line_line_intersect(h1, p1, h2, p2, center);

							// center hold the fillet center, h1 is start and h2 is stop
							// arc cw must follow the triangle cw formed by s->first, s->last, c->last
							Arc* a = new Arc(s->render());
							a->set(h1, center, h2, geometry::cw(s->first(), s->last(), c->last()));
							result.push_back(a);
							done = true;
						}
						break;
					}
					break;
				}

				if (done)
				{
					s->last(h1);
					if (std::find(result.begin(), result.end(), s) == result.end())
						result.push_back(s);

					c->first(h2);
					if (std::find(result.begin(), result.end(), c) == result.end())
						result.push_back(c);
				}
			}
		}
	}

	for (auto shape : clones)
	{
		if (std::find(result.begin(), result.end(), shape) == result.end())
			delete shape;
	}

	return result;
}

std::vector<Shape*> cad::connected(Shape* s, std::vector<Shape*> shapes)
{
	std::vector<Shape*> result;

	if (s->type() == GraphicType::Line /*|| s->type() == GraphicType::Arc*/ || s->type() == GraphicType::Polyline || s->type() == GraphicType::Spline)
	{
		for (Shape* c : shapes)
		{
			if (c->id() != s->id())
			{
				if (s->first() == c->first() || s->first() == c->last() || s->last() == c->first() || s->last() == c->last())
					result.push_back(c);
			}
		}
	}

	return result;
}
