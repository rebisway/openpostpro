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

#ifndef _CURVE_H
#define _CURVE_H

#include <glm/glm.hpp>
#include <vector>
#include <variant>
#include <deque>
#include <forward_list>
#include <deque>
#include <list>
#include <ftree.h>

enum class SegmentType
{
	Line,
	Arc,
	Circle
};

class Segment
{
private:

public:
	glm::dvec2 point = glm::dvec2();
	glm::dvec2 center = glm::dvec2();
	double radius = 0;
	SegmentType type = SegmentType::Line;
	bool cw = false;
	int tag = -1;
	int next_tag = -1;
	double length = -1;
	std::list<Segment>::iterator next;
	bool excluded = false;
	int index = -1;
	// the move starting at this point is a tab (holding bridge): the tool stays above the tab height
	bool tab = false;
	// V carving: height of the tool at this point, from the surface (negative: in the material)
	double depth = 0;
	// index of the tab this move belongs to (-1 if none)
	int tab_index = -1;

#ifdef _DEBUG
	double perimeter = 0;
#endif

	geometry::rectangle bounds = geometry::rectangle();

	Segment() {}
	Segment(glm::dvec2 point, int tag = -1);
	Segment(glm::dvec2 point, glm::dvec2 center, double radius, bool cw, SegmentType type = SegmentType::Arc, int tag = -1, bool excluded=false);

	int intersect(glm::dvec2 dst1, const Segment& s2, glm::dvec2 dst2, glm::dvec2 result[2]) const;

	glm::dvec2 coordinates_at(double length, glm::dvec2 dst);
	std::vector<Segment> split_at(double length, glm::dvec2 dst);
};

class SegmentUntrim : public Segment
{
public:
	glm::dvec2 dst = glm::dvec2();

	SegmentUntrim(glm::dvec2 point, glm::dvec2 dst, int index, bool excluded = false) : Segment(point)
	{
		this->dst = dst;
		this->index = index;
		this->excluded = excluded;
	};

	SegmentUntrim(glm::dvec2 point, glm::dvec2 center, glm::dvec2 dst, double radius, bool cw, int index, SegmentType type = SegmentType::Arc) : Segment(point, center, radius, cw, type)
	{
		this->dst = dst;
		this->index = index;
	};
};

enum class Position
{
	inside,
	outside,
	intersect,
	outline
};

// The rounding of the junction of a ramp of a toolpath, adapted to the length of the ramp and to the depth it climbs:
// 2 x square root (ramp x depth), so a steep ramp is rounded on a bigger part of its length, never more than twice the ramp.
inline double adapted_ramp_fillet(double ramp, double depth)
{
	return ramp > 0 && depth > 0 ? (std::min)(2 * ramp, 2 * std::sqrt(ramp * depth)) : 0.0;
}

/// <summary>
/// A curve is composed with segments and arcs
/// If arc, then arc start coordinates are current arc segment ref_point, end coordinates are next segment ref_point
/// </summary>
class Curve : public std::vector<Segment>
{
private:
	double _length = -1;
	double _area = -1;
	int _cw = -1;
	geometry::rectangle _bounds;

	std::vector<Segment> _sorted;
	QuadNode<int> _tree;		// the indices of the segments, by their bounds
	int _tag = -1;
	int _reference = -1;
	int _index = -1;
	int _level = -1;
	Position _tag_inside = Position::outline;

public:
	static thread_local int counter[10];	// debug counters (one set per thread: the toolpaths are computed in parallel)
	std::vector<glm::dvec2> intersection_points; // for debug purpose

	int tag();
	void tag(int value);

	int reference();
	void reference(int value);

	int index();
	void index(int value);

	int level();
	void level(int value);

	Position tag_inside();
	void tag_inside(Position value);

	geometry::rectangle& bounds();

	void reset_bounds();

	/// <summary>
	/// Add a segment ref_point
	/// </summary>
	/// <param name="ref_point">ref_point coordinates</param>
	void add(glm::dvec2 point);

	/// <summary>
	/// Add a arc ref_point, 
	/// </summary>
	/// <param name="ref_point">start coordinates</param>
	/// <param name="center">center coordinates</param>
	/// <param name="radius">radius</param>
	/// <param name="cw">if true, clockwise</param>
	void add(glm::dvec2 point, glm::dvec2 center, double radius, bool cw);

	/// <summary>
	/// Add a circle ref_point. This method will add twice the 0 radian coordinates, for start and stop
	/// </summary>
	/// <param name="center">center coordinates</param>
	/// <param name="radius">radius</param>
	/// <param name="cw">if true, clockwise</param>
	void add(glm::dvec2 center, double radius, bool cw);

	/// <summary>
	/// Add following the type
	/// </summary>
	/// <param name="type"></param>
	/// <param name="ref_point"></param>
	/// <param name="center"></param>
	/// <param name="radius"></param>
	/// <param name="cw"></param>
	void add(SegmentType type, glm::dvec2 point, glm::dvec2 center, double radius, bool cw);

	/// <summary>
	/// Add following the type
	/// </summary>
	/// <param name="Segment"></param>
	void add(Segment& s);

	/// <summary>
	/// Return curve start coordinates
	/// </summary>
	/// <returns>coordinates</returns>
	glm::dvec2 first();

	/// <summary>
	/// return curve stop coordinates
	/// </summary>
	/// <returns>corrdinates</returns>
	glm::dvec2 last();

	/// <summary>
	/// return true if closed, start and stop coordinates are equal
	/// </summary>
	/// <returns>bool</returns>
	bool closed();

	/// <summary>
	/// close the curve
	/// </summary>
	void close() { if (!closed()) push_back(Segment(front().point)); }

	/// <summary>
	/// return true if curve is clockwise
	/// </summary>
	/// <returns>bool</returns>
	bool cw();

	/// <summary>
	/// set the curve direction
	/// </summary>
	/// <param name="direction">if true, clockwise</param>
	void cw(bool direction);

	/// <summary>
	/// reverse curve direction
	/// </summary>
	void reverse();

	/// <summary>
	/// return curve length
	/// </summary>
	/// <returns></returns>
	double length();

	/// <summary>
	/// return curve area
	/// </summary>
	/// <returns></returns>
	double area();

	/// <summary>
	/// return true if ref_point p is inside the curve. if not closed, start coordinate is added for computation
	/// </summary>
	/// <param name="p">coordinates to test</param>
	/// <returns></returns>
	bool inside(glm::dvec2 p);

	/// <summary>
	/// return true if curve is inside b
	/// </summary>
	/// <param name="b"></param>
	/// <returns></returns>
	bool inside(Curve& b);

	/// <summary>
	/// return true if curve is outside b curve
	/// </summary>
	/// <param name="b"></param>
	/// <returns></returns>
	bool outside(Curve& b);

	/// <summary>
	/// return true if curve intersects with b curve
	/// </summary>
	/// <param name="b"></param>
	/// <returns></returns>
	bool intersect(Curve& b);

	/// <summary>
	/// return coordinates of the curve, arcs are interpolated
	/// </summary>
	/// <returns></returns>
	std::vector<glm::dvec2> coordinates();

	/// <summary>
	/// Apply scale factor to the curve
	/// </summary>
	/// <param name="factor"></param>
	void scale(double factor);

	/// <summary>
	/// Return a curve that represent the boolean union of current curve with b curve
	/// </summary>
	/// <param name="b"></param>
	/// <returns></returns>
	std::vector<Curve> boolean_union(Curve& b);

	/// <summary>
	/// Return a curve that represent the boolean substraction of b curve to current curve
	/// </summary>
	/// <param name="b"></param>
	/// <returns></returns>
	std::vector<Curve> boolean_substract(Curve& b);

	/// <summary>
	/// Return a curve that represent the boolean intersection of current curve with b curve
	/// </summary>
	/// <param name="b"></param>
	/// <returns></returns>
	std::vector<Curve> boolean_intersect(Curve& b);


	/// <summary>
	/// create an offseted curve. if cw && positive offset or !cw && negative offset, outside, else inside
	/// </summary>
	/// <param name="o">offset value</param>
	/// <returns>new curve</returns>
	// `cut`: a result which comes too close to the curve (a neck narrower than the offset) is cut where it does, giving open curves (for a
	// toolpath which can have them). Otherwise such a result is dropped, as the pockets and the drawing tools need closed curves.
	// `close_pieces` (with `cut`): the pieces whose two ends are less than a neck apart are closed by a line (a region which a neck divides in two
	// gives two closed curves, and the pocket goes on in both); the others are dropped
	std::vector<Curve> offset(double o, double max=0, bool cut=false, bool close_pieces=false);

	// The tolerances of the offsets and of the booleans are fixed numbers, made for distances of a few units and more. Smaller
	// ones (small offsets, drawings in inches) are computed on a larger copy: the factor to apply to a distance `size` so that
	// it reaches `reference`, 1 if it is already large enough. `extent` (the largest coordinate from the origin of the copy)
	// limits it, to keep the precision of the numbers.
	static double working_scale(double size, double reference, double extent);
	// the copy: (point - origin) * factor, and the way back
	void normalize(glm::dvec2 origin, double factor);
	void restore(glm::dvec2 origin, double factor);
	// An offset of this distance or more is computed as it is. Measured on drawings with test_offset_scale (OFFSET_STUDY): from 1
	// to 10 the results agree, 20 and more lose offsets. It is a variable for that test only.
	inline static double offset_reference = 2.0;
	// a curve whose center is farther than this from the origin is computed on a centered copy: the numbers are more precise there
	static constexpr double far_from_origin = 1000.0;
	static bool is_far(glm::dvec2 center) { return (std::max)(glm::abs(center.x), glm::abs(center.y)) > far_from_origin; }
	// a boolean of two curves which are at least this large is computed as it is
	static constexpr double boolean_reference = 20.0;

	// removes the vertices of the runs of lines which are within `tolerance` of the line joining the two ends of what is kept (Douglas-Peucker).
	// The arcs, the first and the last vertices stay as they are. Returns the number of vertices removed
	int simplify(double tolerance);

	/// <summary>
	/// fill position with the middle coordinates of the curve, angle with the derivative angle at position
	/// </summary>
	/// <param name="position"></param>
	/// <param name="angle"></param>
	void middle(glm::dvec2& position, double& angle);

	/// <summary>
	/// Remove segments less than max
	/// </summary>
	/// <param name="max"></param>
	void reduce(double max);

public:
	/// <summary>
	/// Internal purpose
	/// Return an untrim segment list. Each original segment is offseted by distance o. 
	/// If o is negative, the offset is done inside the curve otherwise outside;
	/// If the original curve is not closed, the result depends of the clockwise direction computed by temporaly closing the original curve.
	/// </summary>
	/// <param name="o">Offset</param>
	/// <returns></returns>
	std::vector<SegmentUntrim> untrim(double o);

	/// <summary>
	/// Internal purpose
	/// Link untrimed segments to created a closed curve
	/// </summary>
	/// <param name="original"></param>
	/// <param name="o"></param>
	/// <returns></returns>
	Curve trim(std::vector<SegmentUntrim>& original, double o);

	/// <summary>
	/// Replace the spikes (a segment going back along the previous one) of a raw offset curve by a single segment
	/// </summary>
	void remove_spikes();

	// removes the arcs whose two ends are the same point but which turn almost a whole circle (an arc reversed by a hair after a trim);
	// `tolerance`: distance under which two points are the same. Returns the number of arcs removed
	int remove_reversed_arcs(double tolerance);

	/// <summary>
	/// Split the curve into several parts following the self intersections points detected
	/// </summary>
	/// <returns></returns>
	std::vector<Curve> split_at_intersections();

	/// <summary>
	/// Same as split_at_intersections() but the pieces to keep are chosen with the winding number of the raw curve, which does not
	/// depend on the order of intersections that are very close to each other
	/// </summary>
	/// <param name="orientation">1 if the valid area is on the left of the curve (counter clockwise), -1 if it is on the right</param>
	std::vector<Curve> split_at_intersections(int orientation);

	bool too_small(double o);

	bool too_close(Curve& test, double o);
	// cuts the offset curve `piece` where it comes closer to this curve than the offset (a narrow neck, which a tool of this radius can not enter):
	// the pieces which stay are returned (open curves, or the curve itself when nothing is cut), the ones shorter than the offset are dropped
	std::vector<Curve> cut_close(Curve& piece, double o);

	bool curve_intersect(Curve& test);

	std::vector<Segment> search(geometry::rectangle bounds);
	// the indices of the segments whose bounds touch `bounds`, in `result` (cleared first): no copy of the segments, no allocation when the list is reused
	void search_indices(geometry::rectangle bounds, std::vector<int>& result);

	static void sort_level(std::vector<Curve>& curves);

private:

	/// <summary>
	/// Internal purpose
	/// Return curve area without arc interpolation for clockwise computing. if area < 0, then clockwise
	/// </summary>
	/// <returns></returns>
	double limited_area();

	/// <summary>
	/// Return the result of union/intersection/substraction using Weiler algorythm
	/// </summary>
	/// <param name="b">second curve</param>
	/// <param name="outside">if true start with outside segment for union/sub, false for intersect/xor</param>
	/// <returns></returns>
	bool robust_boolean(Curve& other, bool same_direction, bool outside, std::vector<Curve>& result);
	std::vector<Curve> weiler(Curve& b, bool same_direction, bool outside);
	std::vector<Curve> offset_here(double o, double max, bool cut, bool close_pieces);
	// the boolean of two curves, on a larger copy of small ones
	std::vector<Curve> boolean(Curve& b, bool same_direction, bool outside);
};


struct TreeCurve
{
	Curve* curve = nullptr;
	int level = 0;
	std::vector<TreeCurve*> children;
	void add(TreeCurve* c);
	void sort();
	void cw_all(bool direction);
	void cw_alter();
	void cw_alter(bool direction);
	TreeCurve(Curve* c);
	TreeCurve(std::vector<Curve>& curves);
	~TreeCurve();
	size_t size();
	std::vector<Curve> curves();

	//TreeCurve& operator&(const TreeCurve& b);
};

#endif