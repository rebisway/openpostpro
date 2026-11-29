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
	float _tool_radius = 1;
	TipShape _tip = TipShape::Flat;		// the end of the mill, from the table of the tools, can be changed in the operation
	float _corner_radius = 1;
	float _tool_angle = 90;
	float _tip_diameter = 0;
	int _tool_length_compensation = -1;
	bool _cw = true;
	float _feed = 1000;
	float _finition_offset = 0.5f;
	float _finition_feed = 1000;
	float _plung_feed = 500;
	float _pass = 1;
	float _origin = 0;
	float _depth = -3;
	float _safe = 5;
	float _spindle_speed = 0;
	bool _spindle_cw = true;
	CoolingType _cooling = CoolingType::None;
	float _dwell = 0;
	float _back_position = 5;
	std::string _pre_command = "";
	std::string _post_command = "";
	StartPointType _start_point_type = StartPointType::normal;
	float _start_point_offset = 0;
	bool _tool_editing = false;	// the field of the tool is being typed (otherwise it shows the name of the tool of the table)
	bool _tool_focus = false;
	bool _oblique = false;		// the tool goes down along the entry of the offset start instead of vertically
	bool _lead_out = false;		// the paths leave the contour (an exit) like they come to it (the entry)
	int _repeat_x = 0;
	float _repeat_x_offset = 10;
	int _repeat_y = 0;
	float _repeat_y_offset = 10;
	int _pocket_entry = 0;		// how the tool goes down into the pockets: EntryMode (vertical, ramp, helix)
	float _entry_angle = 5;		// slope of this entry, in degrees
	float _helix_radius = 0;	// radius of the helix (0: three quarters of the radius of the tool)
	float _ramp_out = 0;		// at both ends of an open line of a follow, the tool comes in from the surface and leaves it over this length (0: no)
	float _ramp_fillet = -1;	// negative: adapted to the ramp

public:
	std::vector<Toolpath*>& toolpaths() { return _toolpaths; }
	glm::vec4 color() { return _color; }
	void color(glm::vec4 color) { _color = color; }
	bool visible() { return _visible; }
	void visible(bool value) { _visible = value; }
	bool generate() { return _generate; }
	void generate(bool value) { _generate = value; }
	GraphicType type() override { return GraphicType::Group; }

	float tool_radius() { return _tool_radius; }
	void tool_radius(float value);

	TipShape tip() { return _tip; }
	void tip(TipShape value);
	float corner_radius() { return _corner_radius; }
	void corner_radius(float value);
	float tool_angle() { return _tool_angle; }
	void tool_angle(float value);
	float tip_diameter() { return _tip_diameter; }
	void tip_diameter(float value);

	// what the toolpaths are told about the tool, and the telling after each change
	ToolSpecs tool_specs();
	void send_tool_specs();

	int tool_length_compensation() { return _tool_length_compensation; }
	void tool_length_compensation(int value) { _tool_length_compensation = value; }

	bool cw() { return _cw; }
	void cw(bool value);

	bool spindle_cw() { return _spindle_cw; }
	void spindle_cw(bool value) { _spindle_cw = value; }

	float spindle_speed() { return _spindle_speed; }
	void spindle_speed(float value) { _spindle_speed = value; }

	int tool_number() { return _tool_number; }
	void tool_number(int value) { _tool_number = value; }

	ToolType tool_type() { return _tool_type; }
	void tool_type(ToolType value) { _tool_type = value; }
	bool is_torch() { return ::is_torch(_tool_type); }

	CoolingType cooling() { return _cooling; }
	void cooling(CoolingType value) { _cooling = value; }

	// the group takes the values of the tool (number, type, diameter, feeds, pass, spindle, cooling); they can be changed afterwards
	void apply_tool(const Tool& tool);

	float safe() { return _safe; }
	void safe(float value) { _safe = value; }

	float feed() { return _feed; }
	void feed(float value) { _feed = value; }

	float finition_feed() { return _finition_feed; }
	void finition_feed(float value) { _finition_feed = value; }

	float plung_feed() { return _plung_feed; }
	void plung_feed(float value) { _plung_feed = value; }

	float pass() { return _pass; }
	void pass(float value) { _pass = value; }
	
	float origin() { return _origin; }
	void origin(float value);

	float depth() { return _depth; }
	void depth(float value);

	std::string pre_command() { return _pre_command; }
	void pre_command(std::string value) { _pre_command = value; }

	std::string post_command() { return _post_command; }
	void post_command(std::string value) { _post_command = value; }


	StartPointType start_point_type() { return _start_point_type; }
	void start_point_type(StartPointType value);

	float start_point_offset() { return _start_point_offset; }
	void start_point_offset(float value);

	bool oblique() { return _oblique; }
	void oblique(bool value) { _oblique = value; }

	bool lead_out() { return _lead_out; }
	void lead_out(bool value);

	int pocket_entry() { return _pocket_entry; }
	void pocket_entry(int value) { _pocket_entry = value >= 0 && value <= 2 ? value : 0; }
	float entry_angle() { return _entry_angle; }
	void entry_angle(float value) { _entry_angle = value < 0.5f ? 0.5f : value > 45 ? 45.0f : value; }
	float helix_radius() { return _helix_radius > 0 ? _helix_radius : _tool_radius * 0.75f; }
	void helix_radius(float value) { _helix_radius = value > 0 ? value : 0; }

	float ramp_out() { return _ramp_out; }
	void ramp_out(float value) { _ramp_out = value > 0 ? value : 0; }

	// length over which the junction of the ramps with the flat part is rounded
	// By default it is adapted to the ramp and to the depth (for the whole depth here; each pass adapts it to its own depth).
	float ramp_fillet() { return _ramp_fillet < 0 ? adapted_ramp_fillet(_ramp_out, _origin - _depth) : _ramp_fillet; }
	// what the path is computed with: negative when it is adapted
	float ramp_fillet_setting() { return _ramp_fillet; }
	void ramp_fillet(float value) { _ramp_fillet = value > 0 ? value : 0; }
	bool ramp_fillet_auto() { return _ramp_fillet < 0; }
	// leaving the automatic value keeps it as the starting point
	void ramp_fillet_auto(bool value) { _ramp_fillet = value ? -1.0f : ramp_fillet(); }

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
	void read(std::string value, float version = 0) override;
};