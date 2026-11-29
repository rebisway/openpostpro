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
#include <graphic.h>
#include <anchor.h>
#include <functional>
#include <cfloat>

#define PRECISION  5.0

class Shape : public Graphic
{
private:
	bool _done = false;								// true if the shape is fully constructed
	Anchor* _modification_anchor = nullptr;			// hold current anchor that is manipulated
	std::string _parent;							// hold parent name
	int _tag = -1;

protected:
	bool _over = false;								// true if mouse is over
	std::string _block;								// name of the block this shape belongs to, empty if none (the last field of the shape in the file)
	geometry::rectangle _bounds;					// clip rectangle

public:
	// global variable to store the max distance to the shape for is_over method
	static double precision;

	int tag();
	void tag(int value);

	// A block gathers shapes under a name: selecting, hovering, moving, turning or mirroring one shape of a block acts on all of them.
	// The block is only this name, nothing else is stored.
	std::string block();
	void block(std::string value);
	// the document keeps a table of the blocks: change the block of a shape of a document with Document::block_set

	// properties
	std::string parent();
	void parent(std::string value);

	bool over();
	void over(bool value);

	geometry::rectangle& bounds();
	glm::dvec2& topLeft();
	glm::dvec2& bottomRight();

	// constructor/destructor
	Shape(Renderer* r) : Graphic(r) {}
	virtual ~Shape() {}
	virtual Shape* clone() { return nullptr; }

	virtual void reverse() {}

	virtual glm::dvec2 first() { return glm::dvec2(); }
	virtual void first(glm::dvec2 value) {}
	virtual glm::dvec2 last() { return glm::dvec2(); }
	virtual void last(glm::dvec2 value) {}

	// return anchor under ref_point
	virtual Anchor* anchor(glm::dvec2 point) { return nullptr; }

	// return anchor under ref_point
	virtual std::vector<Anchor*> anchors() { return std::vector<Anchor*>(); }

	// ref_point is over shape
	virtual bool is_over(glm::dvec2 point) { return false; }

	// distance from ref_point to the drawn outline of the shape, in drawing units (huge when there is nothing to hover)
	virtual double distance(glm::dvec2 point) { return FLT_MAX; }

	// distance from point to the segment p1 p2
	static double segment_distance(glm::dvec2 p1, glm::dvec2 p2, glm::dvec2 point);
	// distance from point to the line made of `count` vertices (glm::dvec2 or glm::vec3) from `first`
	template <typename V>
	static double strip_distance(const std::vector<V>& v, size_t first, size_t count, glm::dvec2 point)
	{
		if (count == 1 && first < v.size())
			return glm::distance(glm::dvec2(v[first]), point);
		double d = FLT_MAX;
		for (size_t i = first + 1; i < first + count && i < v.size(); i++)
		{
			const double s = segment_distance(glm::dvec2(v[i - 1]), glm::dvec2(v[i]), point);
			if (s < d)
				d = s;
		}
		return d;
	}

	// return magnets ref_point to test, include anchors but can have more
	virtual std::vector<glm::dvec2> magnets() { return std::vector<glm::dvec2>(); }	

	void modification(Anchor* value) { _modification_anchor = value; }
	Anchor* modification() { return _modification_anchor; }

	virtual void move(glm::dvec2 point) {}
	virtual bool point(glm::dvec2 point) { return true; }
	virtual void done(bool value) { _done = value; }
	virtual bool done() { return _done; }

	virtual Shape* symmetry(glm::dvec2 p1, glm::dvec2 p2) { return nullptr; }
	virtual Shape* symmetry(glm::dvec2 center) { return nullptr; }

	// draw the properties window, the rows come from properties()
	void ui() override { display_properties(); }
};