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

// Diagnostic: is the drawing ready for machining? It looks for what makes a toolpath wrong or impossible:
// - a shape of length zero (nothing to machine),
// - two shapes at the same place (the toolpath would be machined twice),
// - a free end: an end of a line, arc, polyline, spline or open ellipse which touches no other shape (an open contour),
// - a gap: two free ends close to each other (a contour which is almost closed),
// - an end on a shape: an end which touches the middle of another shape (the contours can not be followed through it),
// - a crossing: two shapes which cross each other away from their ends,
// - a self intersection: a polyline, a spline or an ellipse which crosses itself.

#pragma once
#ifndef _DIAGNOSTIC_H
#define _DIAGNOSTIC_H

#include <layer.h>
#include <vector>

namespace cad_diag
{
	enum class IssueType
	{
		ZeroLength,
		Duplicate,
		FreeEnd,
		Gap,
		EndOnShape,
		Crossing,
		SelfIntersection
	};

	struct Issue
	{
		IssueType type = IssueType::FreeEnd;
		Shape* shape = nullptr;		// the shape with the problem (for a duplicate, the second one: the one to delete)
		glm::dvec2 point;			// where to look: the end, or the first point of the shape
	};

	// Looks at the shapes of the visible layers. `tolerance` is the distance under which two points are the same point; two free
	// ends closer than 100 times the tolerance are a gap.
	std::vector<Issue> check(std::vector<Layer*>& layers, double tolerance = 0.01);

	// The contour of a selection: the shapes of the selection and every shape of the visible layers which is connected to them, directly or
	// through other shapes (an end of one touches an end of the other, within `tolerance`). The shapes are not modified.
	// The selection comes first, in its order. Shapes without ends (circles, ellipses, points, texts) are only returned when selected.
	std::vector<Shape*> contour(const std::vector<Shape*>& selection, std::vector<Layer*>& layers, double tolerance = 0.01);

	// One line of text with the number of problems of each type ("" if there is none)
	// (the texts of the types are given by the caller, in the language of the user)
	std::string summary(const std::vector<Issue>& issues, std::string zero_length, std::string duplicate, std::string free_end,
		std::string gap = "gap", std::string end_on_shape = "end on a shape", std::string crossing = "crossing", std::string self_intersection = "self intersection");
}

#endif
