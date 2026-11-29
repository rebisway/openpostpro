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
#include "graphic.h"
#include <toolpath.h>
#include "tool.h"

class Group : public Graphic
{
private:
	std::vector<Toolpath*> _toolpaths;
	glm::vec4 _color;
	bool _visible = true;
	bool _generate = true;
	int _tool_number = -1;
	ToolType _tool_type = ToolType::Mill;	// a torch has no spindle, no pass depth and no plunge
	double _tool_radius = 1;
	TipShape _tip = TipShape::Flat;		// the end of the mill, from the table of the tools, can be changed in the operation
	double _corner_radius = 1;
	double _tool_angle = 90;
	double _tip_diameter = 0;
	int _tool_length_compensation = -1;
	bool _cw = true;
	double _feed = 1000;
	double _finition_offset = 0.5;
	double _finition_feed = 1000;
	double _plung_feed = 500;
	double _pass = 1;
	double _origin = 0;
	double _depth = -3;
	double _safe = 5;
	double _spindle_speed = 0;
	bool _spindle_cw = true;
	CoolingType _cooling = CoolingType::None;
	double _dwell = 0;
	double _back_position = 5;
	std::string _pre_command = "";
	std::string _post_command = "";
	StartPointType _start_point_type = StartPointType::normal;
	double _start_point_offset = 0;
	bool _tool_editing = false;	// the field of the tool is being typed (otherwise it shows the name of the tool of the table)
	bool _tool_focus = false;
	bool _oblique = false;		// the tool goes down along the entry of the offset start instead of vertically
	bool _lead_out = false;		// the paths leave the contour (an exit) like they come to it (the entry)
	int _repeat_x = 0;
	double _repeat_x_offset = 10;
	int _repeat_y = 0;
	double _repeat_y_offset = 10;
	int _pocket_entry = 0;		// how the tool goes down into the pockets: EntryMode (vertical, ramp, helix)
	double _entry_angle = 5;		// slope of this entry, in degrees
	double _helix_radius = 0;	// radius of the helix (0: three quarters of the radius of the tool)
	double _ramp_out = 0;		// at both ends of an open line of a follow, the tool comes in from the surface and leaves it over this length (0: no)
	double _ramp_fillet = -1;	// negative: adapted to the ramp

public:
	std::vector<Toolpath*>& toolpaths() { return _toolpaths; }
	glm::vec4 color() { return _color; }
	void color(glm::vec4 color) { _color = color; }
	bool visible() { return _visible; }
	void visible(bool value) { _visible = value; }
	bool generate() { return _generate; }
	void generate(bool value) { _generate = value; }
	GraphicType type() override { return GraphicType::Group; }

	double tool_radius() { return _tool_radius; }
	void tool_radius(double value);

	TipShape tip() { return _tip; }
	void tip(TipShape value);
	double corner_radius() { return _corner_radius; }
	void corner_radius(double value);
	double tool_angle() { return _tool_angle; }
	void tool_angle(double value);
	double tip_diameter() { return _tip_diameter; }
	void tip_diameter(double value);

	// what the toolpaths are told about the tool, and the telling after each change
	ToolSpecs tool_specs();
	void send_tool_specs();

	int tool_length_compensation() { return _tool_length_compensation; }
	void tool_length_compensation(int value) { _tool_length_compensation = value; }

	bool cw() { return _cw; }
	void cw(bool value);

	bool spindle_cw() { return _spindle_cw; }
	void spindle_cw(bool value) { _spindle_cw = value; }

	double spindle_speed() { return _spindle_speed; }
	void spindle_speed(double value) { _spindle_speed = value; }

	int tool_number() { return _tool_number; }
	void tool_number(int value) { _tool_number = value; }

	ToolType tool_type() { return _tool_type; }
	void tool_type(ToolType value) { _tool_type = value; }
	bool is_torch() { return ::is_torch(_tool_type); }

	CoolingType cooling() { return _cooling; }
	void cooling(CoolingType value) { _cooling = value; }

	// the group takes the values of the tool (number, type, diameter, feeds, pass, spindle, cooling); they can be changed afterwards
	void apply_tool(const Tool& tool);

	double safe() { return _safe; }
	void safe(double value) { _safe = value; }

	double feed() { return _feed; }
	void feed(double value) { _feed = value; }

	double finition_feed() { return _finition_feed; }
	void finition_feed(double value) { _finition_feed = value; }

	double plung_feed() { return _plung_feed; }
	void plung_feed(double value) { _plung_feed = value; }

	double pass() { return _pass; }
	void pass(double value) { _pass = value; }
	
	double origin() { return _origin; }
	void origin(double value);

	double depth() { return _depth; }
	void depth(double value);

	std::string pre_command() { return _pre_command; }
	void pre_command(std::string value) { _pre_command = value; }

	std::string post_command() { return _post_command; }
	void post_command(std::string value) { _post_command = value; }


	StartPointType start_point_type() { return _start_point_type; }
	void start_point_type(StartPointType value);

	double start_point_offset() { return _start_point_offset; }
	void start_point_offset(double value);

	bool oblique() { return _oblique; }
	void oblique(bool value) { _oblique = value; }

	bool lead_out() { return _lead_out; }
	void lead_out(bool value);

	int pocket_entry() { return _pocket_entry; }
	void pocket_entry(int value) { _pocket_entry = value >= 0 && value <= 2 ? value : 0; }
	double entry_angle() { return _entry_angle; }
	void entry_angle(double value) { _entry_angle = value < 0.5 ? 0.5 : value > 45 ? 45.0 : value; }
	double helix_radius() { return _helix_radius > 0 ? _helix_radius : _tool_radius * 0.75; }
	void helix_radius(double value) { _helix_radius = value > 0 ? value : 0; }

	double ramp_out() { return _ramp_out; }
	void ramp_out(double value) { _ramp_out = value > 0 ? value : 0; }

	// length over which the junction of the ramps with the flat part is rounded
	// By default it is adapted to the ramp and to the depth (for the whole depth here; each pass adapts it to its own depth).
	double ramp_fillet() { return _ramp_fillet < 0 ? adapted_ramp_fillet(_ramp_out, _origin - _depth) : _ramp_fillet; }
	// what the path is computed with: negative when it is adapted
	double ramp_fillet_setting() { return _ramp_fillet; }
	void ramp_fillet(double value) { _ramp_fillet = value > 0 ? value : 0; }
	bool ramp_fillet_auto() { return _ramp_fillet < 0; }
	// leaving the automatic value keeps it as the starting point
	void ramp_fillet_auto(bool value) { _ramp_fillet = value ? -1.0 : ramp_fillet(); }

	Group(Renderer* r);
	~Group();

	void add(Toolpath* value);
	void remove(Toolpath* value);
	void remove(std::string name);
	void remove(unsigned int id);

	Toolpath* toolpath(std::string name);
	Toolpath* toolpath(unsigned int id);

	void reset(Renderer* r) override;
	void scaled() override;
	void ui() override;
	void draw() override;

	// IO
	std::string write() override;
	void read(std::string value, double version = 0) override;
};