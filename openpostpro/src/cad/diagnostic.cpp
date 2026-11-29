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

#include "diagnostic.h"
#include <line.h>
#include <arc.h>
#include <circle.h>
#include <polyline.h>
#include <ellipse.h>
#include <spline.h>
#include <geometry.h>
#include <algorithm>

namespace
{
	bool same(glm::dvec2 a, glm::dvec2 b, double tolerance)
	{
		return glm::distance(a, b) <= tolerance;
	}

	// shapes which have two ends (an open contour may start or end on them)
	bool has_ends(Shape* s)
	{
		switch (s->type())
		{
		case GraphicType::Line:
		case GraphicType::Arc:
		case GraphicType::Polyline:
		case GraphicType::Spline:
			return true;
		case GraphicType::Ellipse:
		{
			auto points = ((Ellipse*)s)->coordinates();
			return points.size() > 1;
		}
		default:
			return false;
		}
	}

	glm::dvec2 first_of(Shape* s)
	{
		return s->type() == GraphicType::Ellipse ? ((Ellipse*)s)->coordinates().front() : s->first();
	}

	glm::dvec2 last_of(Shape* s)
	{
		return s->type() == GraphicType::Ellipse ? ((Ellipse*)s)->coordinates().back() : s->last();
	}

	// the line which a shape draws, the arcs and circles cut finely enough to stay within half of the tolerance (empty: a text,
	// a point)
	std::vector<glm::dvec2> outline(Shape* s, double tolerance)
	{
		std::vector<glm::dvec2> result;
		auto arc = [&](glm::dvec2 center, double radius, double start, double sweep)
		{
			const double step = 2 * std::acos((std::max)(-1.0, 1 - tolerance * 0.5 / radius));
			const int pieces = (std::max)(8, (std::min)(4000, (int)std::ceil(std::fabs(sweep) / (std::max)(step, 0.0001))));
			for (int i = 0; i <= pieces; i++)
			{
				const double a = start + sweep * i / pieces;
				result.push_back(center + radius * glm::dvec2(std::cos(a), std::sin(a)));
			}
		};
		switch (s->type())
		{
		case GraphicType::Line:
			result = { ((Line*)s)->p1(), ((Line*)s)->p2() };
			break;
		case GraphicType::Arc:
		{
			Arc* a = (Arc*)s;
			const glm::dvec2 u = a->first() - a->center(), v = a->last() - a->center();
			double sweep = std::atan2(u.x * v.y - u.y * v.x, glm::dot(u, v));
			if (a->cw() && sweep >= 0)
				sweep -= 6.28318530718;
			if (!a->cw() && sweep <= 0)
				sweep += 6.28318530718;
			arc(a->center(), a->radius(), std::atan2(u.y, u.x), sweep);
			// the ends exactly where the shape says
			result.front() = a->first();
			result.back() = a->last();
			break;
		}
		case GraphicType::Circle:
			arc(((Circle*)s)->center(), ((Circle*)s)->radius(), 0, 6.28318530718);
			result.back() = result.front();
			break;
		case GraphicType::Polyline:
			result = ((Polyline*)s)->coordinates();
			break;
		case GraphicType::Ellipse:
			result = ((Ellipse*)s)->coordinates();
			break;
		case GraphicType::Spline:
		{
			Curve curve = ((Spline*)s)->curve();
			for (const glm::dvec2& q : curve.coordinates())
				result.push_back(q);
			break;
		}
		default:
			break;
		}
		return result;
	}

	double segment_distance(glm::dvec2 a, glm::dvec2 b, glm::dvec2 p)
	{
		const glm::dvec2 e = b - a;
		const double l = glm::dot(e, e), t = l > 0 ? glm::clamp(glm::dot(p - a, e) / l, 0.0, 1.0) : 0.0;
		return glm::distance(p, a + e * t);
	}

	// where the segments a b and c d cross; a point exactly on the other line counts for one side only, so a crossing through a
	// vertex of a line is found once
	bool cross_point(glm::dvec2 a, glm::dvec2 b, glm::dvec2 c, glm::dvec2 d, glm::dvec2& where)
	{
		auto side = [](glm::dvec2 p, glm::dvec2 q, glm::dvec2 r) { return (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x); };
		const double c_side = side(a, b, c), d_side = side(a, b, d), a_side = side(c, d, a), b_side = side(c, d, b);
		if ((c_side >= 0) == (d_side >= 0) || (a_side >= 0) == (b_side >= 0))
			return false;
		where = glm::dvec2(a + (b - a) * (a_side / (a_side - b_side)));
		return true;
	}

	// the points of a shape, to compare two shapes
	std::vector<glm::dvec2> points_of(Shape* s)
	{
		switch (s->type())
		{
		case GraphicType::Polyline:
			return ((Polyline*)s)->coordinates();
		case GraphicType::Ellipse:
			return ((Ellipse*)s)->coordinates();
		default:
			return std::vector<glm::dvec2>();
		}
	}

	bool same_points(const std::vector<glm::dvec2>& a, const std::vector<glm::dvec2>& b, double tolerance)
	{
		if (a.size() != b.size() || a.empty())
			return false;

		bool forward = true, backward = true;
		for (size_t i = 0; i < a.size() && (forward || backward); i++)
		{
			forward = forward && same(a[i], b[i], tolerance);
			backward = backward && same(a[i], b[b.size() - 1 - i], tolerance);
		}
		return forward || backward;
	}

	bool zero_length(Shape* s, double tolerance)
	{
		switch (s->type())
		{
		case GraphicType::Line:
			return same(((Line*)s)->p1(), ((Line*)s)->p2(), tolerance);
		case GraphicType::Arc:
			return ((Arc*)s)->radius() <= tolerance;
		case GraphicType::Circle:
			return ((Circle*)s)->radius() <= tolerance;
		case GraphicType::Polyline:
		{
			auto points = ((Polyline*)s)->coordinates();
			for (glm::dvec2 p : points)
				if (!same(p, points.front(), tolerance))
					return false;
			return true;
		}
		default:
			return false;
		}
	}

	// are the two shapes the same shape, at the same place?
	bool duplicate(Shape* a, Shape* b, double tolerance)
	{
		if (a->type() != b->type())
			return false;

		switch (a->type())
		{
		case GraphicType::Line:
		{
			Line* l1 = (Line*)a;
			Line* l2 = (Line*)b;
			return (same(l1->p1(), l2->p1(), tolerance) && same(l1->p2(), l2->p2(), tolerance))
				|| (same(l1->p1(), l2->p2(), tolerance) && same(l1->p2(), l2->p1(), tolerance));
		}
		case GraphicType::Arc:
		{
			Arc* a1 = (Arc*)a;
			Arc* a2 = (Arc*)b;
			if (!same(a1->center(), a2->center(), tolerance) || std::fabs(a1->radius() - a2->radius()) > tolerance)
				return false;
			return (same(a1->first(), a2->first(), tolerance) && same(a1->last(), a2->last(), tolerance))
				|| (same(a1->first(), a2->last(), tolerance) && same(a1->last(), a2->first(), tolerance));
		}
		case GraphicType::Circle:
			return same(((Circle*)a)->center(), ((Circle*)b)->center(), tolerance) && std::fabs(((Circle*)a)->radius() - ((Circle*)b)->radius()) <= tolerance;
		case GraphicType::Polyline:
		case GraphicType::Ellipse:
			return same_points(points_of(a), points_of(b), tolerance);
		default:
			return false;
		}
	}
}

std::vector<cad_diag::Issue> cad_diag::check(std::vector<Layer*>& layers, double tolerance)
{
	std::vector<Issue> result;

	std::vector<Shape*> shapes;
	for (Layer* layer : layers)
		if (layer->visible())
			for (Shape* s : layer->shapes())
				shapes.push_back(s);

	// a shape of length zero has no end to speak about, and is not compared
	std::vector<Shape*> valid;
	for (Shape* s : shapes)
	{
		if (zero_length(s, tolerance))
		{
			Issue issue;
			issue.type = IssueType::ZeroLength;
			issue.shape = s;
			issue.point = s->type() == GraphicType::Circle ? ((Circle*)s)->center() : s->first();
			result.push_back(issue);
		}
		else
			valid.push_back(s);
	}

	// two shapes at the same place: the second one is the one to delete
	std::vector<bool> is_duplicate(valid.size(), false);
	for (size_t i = 0; i < valid.size(); i++)
	{
		for (size_t j = i + 1; j < valid.size() && !is_duplicate[i]; j++)
		{
			if (!is_duplicate[j] && duplicate(valid[i], valid[j], tolerance))
			{
				is_duplicate[j] = true;
				Issue issue;
				issue.type = IssueType::Duplicate;
				issue.shape = valid[j];
				issue.point = valid[j]->type() == GraphicType::Circle ? ((Circle*)valid[j])->center() : valid[j]->first();
				result.push_back(issue);
			}
		}
	}

	// the ends of the shapes which are left (a duplicate would hide a free end)
	struct End
	{
		Shape* shape;
		glm::dvec2 point;
	};
	std::vector<End> ends;
	for (size_t i = 0; i < valid.size(); i++)
	{
		Shape* s = valid[i];
		if (is_duplicate[i] || !has_ends(s))
			continue;
		// a closed shape (the end is the start) has no free end
		if (same(first_of(s), last_of(s), tolerance))
			continue;
		ends.push_back({ s, first_of(s) });
		ends.push_back({ s, last_of(s) });
	}

	// the segments of all the shapes, sorted by their left side: each one is only compared with the ones which overlap it
	struct Piece
	{
		size_t shape, index;
		glm::dvec2 a, b;
		double left, right;
	};
	std::vector<Piece> pieces;
	std::vector<std::vector<glm::dvec2>> lines(valid.size());
	for (size_t i = 0; i < valid.size(); i++)
	{
		if (is_duplicate[i])
			continue;
		lines[i] = outline(valid[i], tolerance);
		for (size_t k = 1; k < lines[i].size(); k++)
			pieces.push_back({ i, k - 1, lines[i][k - 1], lines[i][k], (std::min)(lines[i][k - 1].x, lines[i][k].x), (std::max)(lines[i][k - 1].x, lines[i][k].x) });
	}
	std::sort(pieces.begin(), pieces.end(), [](const Piece& a, const Piece& b) { return a.left < b.left; });

	auto report = [&](IssueType type, Shape* shape, glm::dvec2 point)
	{
		Issue issue;
		issue.type = type;
		issue.shape = shape;
		issue.point = point;
		result.push_back(issue);
	};

	// the ends which touch no other end: on the middle of a shape, or free
	std::vector<End> free_ends;
	for (size_t i = 0; i < ends.size(); i++)
	{
		bool touched = false;
		for (size_t j = 0; j < ends.size() && !touched; j++)
			touched = ends[j].shape != ends[i].shape && same(ends[i].point, ends[j].point, tolerance);
		if (touched)
			continue;

		bool on_shape = false;
		for (size_t k = 0; k < pieces.size() && !on_shape && pieces[k].left <= ends[i].point.x + tolerance; k++)
			on_shape = pieces[k].right >= ends[i].point.x - tolerance && valid[pieces[k].shape] != ends[i].shape
				&& segment_distance(pieces[k].a, pieces[k].b, ends[i].point) <= tolerance;
		if (on_shape)
			report(IssueType::EndOnShape, ends[i].shape, ends[i].point);
		else
			free_ends.push_back(ends[i]);
	}

	// two free ends close to each other are one gap, the closest pairs first
	std::vector<std::pair<double, std::pair<size_t, size_t>>> near_ends;
	for (size_t i = 0; i < free_ends.size(); i++)
		for (size_t j = i + 1; j < free_ends.size(); j++)
		{
			const double d = glm::distance(free_ends[i].point, free_ends[j].point);
			if (d <= tolerance * 100)
				near_ends.push_back({ d, { i, j } });
		}
	std::sort(near_ends.begin(), near_ends.end());
	std::vector<bool> paired(free_ends.size(), false);
	for (const auto& pair : near_ends)
	{
		const size_t i = pair.second.first, j = pair.second.second;
		if (paired[i] || paired[j])
			continue;
		paired[i] = paired[j] = true;
		report(IssueType::Gap, free_ends[i].shape, (free_ends[i].point + free_ends[j].point) * 0.5);
	}
	for (size_t i = 0; i < free_ends.size(); i++)
		if (!paired[i])
			report(IssueType::FreeEnd, free_ends[i].shape, free_ends[i].point);

	// the crossings: not at an end of one of the two open shapes (a junction, or an end on a shape, already said)
	auto at_an_end = [&](size_t shape, glm::dvec2 point)
	{
		const std::vector<glm::dvec2>& line = lines[shape];
		return !same(line.front(), line.back(), tolerance) && (same(point, line.front(), tolerance) || same(point, line.back(), tolerance));
	};
	std::vector<std::pair<std::pair<size_t, size_t>, glm::dvec2>> found;
	for (size_t i = 0; i < pieces.size(); i++)
		for (size_t j = i + 1; j < pieces.size() && pieces[j].left <= pieces[i].right; j++)
		{
			const Piece &a = pieces[i], &b = pieces[j];
			if (a.shape == b.shape)
			{
				// two segments which follow each other share a point: not a crossing
				const size_t apart = a.index > b.index ? a.index - b.index : b.index - a.index;
				const size_t count = lines[a.shape].size() - 1;
				if (apart <= 1 || (apart == count - 1 && same(lines[a.shape].front(), lines[a.shape].back(), tolerance)))
					continue;
			}
			glm::dvec2 where;
			if (!cross_point(a.a, a.b, b.a, b.b, where))
				continue;
			if (a.shape != b.shape && (at_an_end(a.shape, where) || at_an_end(b.shape, where)))
				continue;
			const std::pair<size_t, size_t> couple((std::min)(a.shape, b.shape), (std::max)(a.shape, b.shape));
			bool known = false;
			for (const auto& f : found)
				known = known || (f.first == couple && same(f.second, where, tolerance * 4));
			if (known)
				continue;
			found.push_back({ couple, where });
			report(a.shape == b.shape ? IssueType::SelfIntersection : IssueType::Crossing, valid[couple.second], where);
			// both shapes of a crossing are worth showing: the first one has its own entry at the same place
			if (a.shape != b.shape)
				report(IssueType::Crossing, valid[couple.first], where);
		}

	return result;
}

std::vector<Shape*> cad_diag::contour(const std::vector<Shape*>& selection, std::vector<Layer*>& layers, double tolerance)
{
	std::vector<Shape*> result = selection;

	std::vector<Shape*> candidates;
	for (Layer* layer : layers)
		if (layer->visible())
			for (Shape* s : layer->shapes())
				if (has_ends(s) && std::find(result.begin(), result.end(), s) == result.end())
					candidates.push_back(s);

	// each shape which joins the contour is then used to find the next ones
	for (size_t k = 0; k < result.size(); k++)
	{
		Shape* current = result[k];
		if (!has_ends(current))
			continue;

		auto it = candidates.begin();
		while (it != candidates.end())
		{
			Shape* other = *it;
			bool touch = same(current->first(), other->first(), tolerance) || same(current->first(), other->last(), tolerance)
				|| same(current->last(), other->first(), tolerance) || same(current->last(), other->last(), tolerance);
			if (touch)
			{
				result.push_back(other);
				it = candidates.erase(it);
			}
			else
				++it;
		}
	}

	return result;
}

std::string cad_diag::summary(const std::vector<Issue>& issues, std::string zero_length, std::string duplicate, std::string free_end,
	std::string gap, std::string end_on_shape, std::string crossing, std::string self_intersection)
{
	int counts[7] = {};
	for (const Issue& i : issues)
		counts[(int)i.type]++;
	// a crossing has an entry for each of its two shapes
	counts[(int)IssueType::Crossing] /= 2;

	const std::string labels[7] = { zero_length, duplicate, free_end, gap, end_on_shape, crossing, self_intersection };
	std::string result;
	for (int i = 0; i < 7; i++)
		if (counts[i] > 0)
			result += (result.empty() ? "" : ", ") + labels[i] + ": " + std::to_string(counts[i]);
	return result;
}
