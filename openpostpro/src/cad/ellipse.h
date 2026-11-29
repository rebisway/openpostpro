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
#ifndef _ELLIPSE_H
#define _ELLIPSE_H
#include "shape.h"
#include <anchor.h>


class Ellipse : public Shape
{
private:
	glm::dvec2 _center = geometry::vec2_empty;	// center coordinates
	double _major = -1.0;					// major axe length
	double _minor = -1.0;					// minor axe length
	double _start = 0.0;					// start angle in rad
	double _stop = 0.0;						// end angle in rad
	double _angle = 0.0;					// whole angle orientation following major axe

	Anchor* _a1 = nullptr;					// anchor for center
	Anchor* _a2 = nullptr;					// anchor for major right
	Anchor* _a3 = nullptr;					// anchor for minor top

	std::vector<glm::dvec2> _coordinates;
	std::vector<glm::vec3> _vertices;
	Buffer* _buffer = nullptr;

public:
	// properties
	glm::dvec2 center() { return _center; }
	double start() { return _start; }
	double stop() { return _stop; }
	double minor() { return _minor; }
	double major() { return _major; }
	double angle() { return _angle; }

	void center(glm::dvec2 value);
	void start(double value);
	void stop(double value);
	void minor(double value);
	void major(double value);
	void angle(double value);
	void set(glm::dvec2 center, double minor, double major, double start, double stop, double angle);

	// constructor/destructor
	Ellipse(Renderer* r);
	~Ellipse() override;
	Shape* clone() override;

	std::vector<glm::dvec2> coordinates();

	void reverse() override;

	// overrides
	// Shape type
	GraphicType type() override { return GraphicType::Ellipse; }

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
	void update() override;
	void draw() override;
	void draw_anchors() override;
	void properties() override;

	// IO
	std::string write() override;
	void read(std::string value, double version = 0) override;
};

#endif