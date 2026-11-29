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

#include "shape.h"
#include <anchor.h>

#define POINT_SIZE 10.0

class Point : public Shape
{
private:
	glm::dvec2 _p1 = geometry::vec2_empty;	// coordinates
	Anchor* _a1 = nullptr;				// anchor on _p1
	double _scale = 0.0;				// used to store actual scale factor as a ref_point is drawing with always the same size
	Buffer* _buffer = nullptr;			// vertices buffer for drawing

public:
	static double point_size;			// length of cross lines representing the ref_point

	// properties
	glm::dvec2 p1();
	void p1(glm::dvec2 value);

	// constructor
	Point(Renderer* r);
	~Point() override;
	Shape* clone() override;

	// overrides
	// Shape type
	GraphicType type() override { return GraphicType::Point; }

	// Matrix transformation
	void transform(glm::tmat4x4<double> mat) override;

	// mouse construction / modification
	void move(glm::dvec2 point) override;
	bool point(glm::dvec2 point) override;

	// ref_point is over shape
	bool is_over(glm::dvec2 point) override;
	double distance(glm::dvec2 point) override;

	// return anchor under ref_point
	Anchor* anchor(glm::dvec2 point) override;

	// return anchor under ref_point
	virtual std::vector<Anchor*> anchors() override;

	// return magnet points
	std::vector<glm::dvec2> magnets() override;

	// construction
	Shape* symmetry(glm::dvec2 p1, glm::dvec2 p2) override;
	Shape* symmetry(glm::dvec2 center) override;

	// display
	void compute() override;
	void scaled() override;
	void update() override;
	void draw() override;
	void draw_anchors() override;
	void properties() override;

	// IO
	std::string write() override;
	void read(std::string value, double version = 0) override;
};