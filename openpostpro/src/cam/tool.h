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

enum class CoolingType
{
	None,
	Flood,
	Mist
};

// What the tool is. A torch (plasma, water jet, wire EDM) cuts through the material: it has no spindle, no pass depth and no plunge.
enum class ToolType
{
	Mill,
	Plasma,
	WaterJet,
	Edm
};

inline bool is_torch(ToolType type) { return type != ToolType::Mill; }

// The end of a mill (in the order of the shapes of the simulator): flat, hemispherical, flat with a rounded corner, V cutter.
enum class TipShape
{
	Flat,
	Ball,
	Torus,
	Cone
};

// What an operation tells its toolpaths about its tool, each time it changes (see Toolpath::tool_specs)
struct ToolSpecs
{
	double radius = 0;
	double depth = 0;			// from the surface of the material down to the depth of the operation (positive)
	TipShape tip = TipShape::Flat;
	double corner_radius = 0;	// Torus
	double angle = 90;			// Cone: included angle, in degrees
	double tip_diameter = 0;		// Cone: width of the flat at the point
};

// A tool of the tool table. The number is the Tn of the program, and the key of the table.
struct Tool
{
	int number = 1;
	std::string name;
	ToolType type = ToolType::Mill;
	int flutes = 2;				// number of teeth (for the computation of the feed)
	double diameter = 6;			// cutting width for a torch
	double feed = 1000;			// cutting speed
	double plunge_feed = 500;
	double pass = 1;				// depth of one pass
	double spindle_speed = 0;
	bool spindle_cw = true;
	CoolingType cooling = CoolingType::None;
	TipShape tip = TipShape::Flat;	// a mill only
	double corner_radius = 1;	// Torus: radius of the corner
	double angle = 90;			// Cone: included angle, in degrees
	double tip_diameter = 0;		// Cone: width of the flat at the point (0: sharp)
	double shank_diameter = 6;	// a mill: diameter of the part held by the spindle

	// Cone: the height of the point, from its end to the full diameter. It follows from the angle and the diameters.
	double tip_length() const;
	// Cone: sets the angle from the height of the point (ignored without a cone: no height or no difference of diameters)
	void tip_length(double length);

	bool torch() const { return is_torch(type); }
};

// The tools of the user, in a text file (one tool per line, fields separated by ';', so the file can be read again by any version).
class ToolTable
{
private:
	std::vector<Tool> _tools;

public:
	std::vector<Tool>& tools() { return _tools; }
	const std::vector<Tool>& tools() const { return _tools; }

	// the tool with this number, or nullptr
	Tool* find(int number);
	// adds the tool (the number is changed to the next free one if it is already used), returns the tool in the table
	Tool& add(Tool tool);
	// the lowest number which is not used, from 1
	int next_number() const;
	bool remove(int number);
	// changes the number of a tool, refused (false) if another tool has it
	bool renumber(int old_number, int new_number);

	// text of the file
	std::string write() const;
	void read(const std::string& text);

	// file of the user (in the data folder of the application, replaced by OPP_PROFILE for the tests)
	static std::string default_path();
	bool load(const std::string& path = "");
	bool save(const std::string& path = "") const;
};

// the table of the application
ToolTable& tool_table();
