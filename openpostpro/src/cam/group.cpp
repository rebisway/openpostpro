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

#include <imgui_real.h>
#include "group.h"
#include <config.h>
#include "stringex.h"
#include <lang.h>
#include <logger.h>

void Group::tool_radius(double value)
{
	if (_tool_radius != value)
	{
		_tool_radius = value;
		for (auto t : _toolpaths)
		{
			t->radius(_tool_radius);
			t->compute();
		}
		send_tool_specs();
	}
}

ToolSpecs Group::tool_specs()
{
	ToolSpecs specs;
	specs.radius = _tool_radius;
	specs.depth = (std::max)(0.0, _origin - _depth);
	specs.tip = _tip;
	specs.corner_radius = _corner_radius;
	specs.angle = _tool_angle;
	specs.tip_diameter = _tip_diameter;
	return specs;
}

void Group::send_tool_specs()
{
	const ToolSpecs specs = tool_specs();
	for (Toolpath* t : _toolpaths)
		t->tool_specs(specs);
}

void Group::tip(TipShape value)
{
	if (_tip != value)
	{
		_tip = value;
		send_tool_specs();
	}
}

void Group::corner_radius(double value)
{
	value = (std::max)(0.0, value);
	if (_corner_radius != value)
	{
		_corner_radius = value;
		send_tool_specs();
	}
}

void Group::tool_angle(double value)
{
	value = value < 1 ? 1.0 : value > 179 ? 179.0 : value;
	if (_tool_angle != value)
	{
		_tool_angle = value;
		send_tool_specs();
	}
}

void Group::tip_diameter(double value)
{
	value = (std::max)(0.0, value);
	if (_tip_diameter != value)
	{
		_tip_diameter = value;
		send_tool_specs();
	}
}

void Group::apply_tool(const Tool& tool)
{
	_tool_number = tool.number;
	_tool_type = tool.type;
	_feed = tool.feed;
	_finition_feed = tool.feed;
	_plung_feed = tool.plunge_feed;
	_pass = tool.pass;
	_spindle_speed = tool.spindle_speed;
	_spindle_cw = tool.spindle_cw;
	_cooling = tool.cooling;
	_tip = tool.tip;
	_corner_radius = tool.corner_radius;
	_tool_angle = tool.angle;
	_tip_diameter = tool.tip_diameter;
	if (tool.diameter > 0 && tool.diameter / 2 != _tool_radius)
		tool_radius(tool.diameter / 2);		// it tells the toolpaths
	else
		send_tool_specs();
}

// the depth under the surface follows in the toolpaths when the origin or the depth is changed
void Group::origin(double value)
{
	if (value == _origin)
		return;
	_origin = value;
	send_tool_specs();
}

void Group::depth(double value)
{
	if (value == _depth)
		return;
	_depth = value;
	send_tool_specs();
}

void Group::cw(bool value)
{
	if (value != _cw)
	{
		_cw = value;
		for (auto t : _toolpaths)
		{
			t->cw(!t->cw());
		}
	}
}

void Group::start_point_type(StartPointType value)
{
	if (_start_point_type != value)
	{
		_start_point_type = value;
		for (auto t : _toolpaths)
			t->start_point_type(_start_point_type);

		if (_start_point_offset == 0)
			start_point_offset(_tool_radius * 2);
	}
}

void Group::start_point_offset(double value)
{
	if (_start_point_offset != value)
	{
		_start_point_offset = value;
		for (auto t : _toolpaths)
			t->start_point_offset(_start_point_offset);
	}
}

void Group::lead_out(bool value)
{
	if (_lead_out != value)
	{
		_lead_out = value;
		for (auto t : _toolpaths)
			t->lead_out(_lead_out);
	}
}

Group::Group(Renderer* r) : Graphic(r)
{
	_color = config.groupColor;
}

Group::~Group()
{
	for (Toolpath* f : _toolpaths)
	{
		delete f;
	}
	_toolpaths.clear();
}

void Group::add(Toolpath* value)
{
	if (value->name().empty())
	{
		std::string n;
		switch (value->type())
		{
		case GraphicType::CamMoveTo:
			n = Lang::t("CAM_MOVETO");
			break;
		case GraphicType::CamOffset:
			n = Lang::t("CAM_OFFSET");
			break;
		case GraphicType::CamFollow:
			n = Lang::t("CAM_FOLLOW");
			break;
		case GraphicType::CamDrill:
			n = Lang::t("CAM_DRILL");
			break;
		case GraphicType::CamSpiral:
			n = Lang::t("CAM_SPIRAL");
			break;
		case GraphicType::CamPocket:
			n = Lang::t("CAM_POCKET");
			break;
			case GraphicType::CamVCarve:
				n = Lang::t("CAM_VCARVE");
			break;
		}

		// the first number which is free: after a deletion, the count of toolpaths is the number of another one
		auto taken = [&](const std::string& candidate)
		{
			return std::any_of(_toolpaths.begin(), _toolpaths.end(), [&](Toolpath* t) { return t->name() == candidate; });
		};
		size_t number = _toolpaths.size() + 1;
		while (taken(n + "_" + std::to_string(number)))
			number++;
		value->name(n + "_" + std::to_string(number));
	}
	
	// default group params
	value->start_point_offset(_start_point_offset);
	value->start_point_type(_start_point_type);
	value->lead_out(_lead_out);

	// the radius of the tool (the shifted arrow of the compensation, the fit of the start), for the toolpaths which did not get one
	if (value->radius() <= 0 && _tool_radius > 0)
	{
		value->radius(_tool_radius);
		value->compute();
	}

	_toolpaths.push_back(value);
	value->parent(_name);
}

void Group::remove(Toolpath* value)
{
	if (value != nullptr)
	{
		auto it = std::find(_toolpaths.begin(), _toolpaths.end(), value);
		if (it != _toolpaths.end())
			_toolpaths.erase(it);
	}
}

void Group::remove(std::string name)
{
	Toolpath* toolpath = nullptr;
	for (Toolpath* m : _toolpaths)
	{
		if (m->name() == name)
		{
			toolpath = m;
			break;
		}
	}
	remove(toolpath);
}

void Group::remove(unsigned int id)
{
	Toolpath* toolpath = nullptr;
	for (Toolpath* m : _toolpaths)
	{
		if (m->id() == id)
		{
			toolpath = m;
			break;
		}
	}
	remove(toolpath);
}

Toolpath* Group::toolpath(std::string name)
{
	for (Toolpath* m : _toolpaths)
		if (m->name() == name)
			return m;
	return nullptr;
}

Toolpath* Group::toolpath(unsigned int id)
{
	for (Toolpath* m : _toolpaths)
		if (m->id() == id)
			return m;
	return nullptr;
}

void Group::reset(Renderer* r)
{
	Graphic::reset(r);

	for (Toolpath* f : _toolpaths)
	{
		f->reset(r);
	}
}

void Group::scaled()
{
	for (Toolpath* f : _toolpaths)
	{
		f->scaled();
	}
}

void Group::draw()
{
	// start drawing
	if (_visible)
	{
		_render->set_uniform("inner_color", _color);
		auto cc = _color, lc = _color;
		for (Toolpath* f : _toolpaths)
		{
			if (f->selected())
				cc = config.selectedCamColor;
			else
				cc = _color;
			if (cc != lc)
				_render->set_uniform("inner_color", cc);
			lc = cc;
			f->draw();
			// the tabs are drawn over the toolpath, the selected one of the selected toolpath is highlighted
			f->draw_tabs(config.tabsCamColor, config.selectedTabCamColor);
			_render->set_uniform("inner_color", cc);
		}
	}
}

// a command of the operation (before or after its toolpaths): a text box of three lines, each line is a line of the program
static void command_box(const char* id, std::string& value)
{
	std::vector<char> buffer(2048, 0);
	snprintf(buffer.data(), buffer.size(), "%s", value.c_str());
	ImGui::SetNextItemWidth(-1);
	if (ImGui::InputTextMultiline(id, buffer.data(), buffer.size(), ImVec2(-1.0f, ImGui::GetTextLineHeight() * 3.0f + ImGui::GetStyle().FramePadding.y * 2.0f)))
		value = buffer.data();
}

void Group::ui()
{
	char input[20];

	ImGui::Begin((_name + "###OBJECT").c_str());

	ImGui::BeginTable("##TABLE_OBJECT", 2, ImGuiTableColumnFlags_WidthFixed);
	ImGui::TableSetupColumn("##COL0", ImGuiTableColumnFlags_WidthFixed);
	ImGui::TableSetupColumn("##COL1", ImGuiTableColumnFlags_WidthStretch);

	// VISIBILITY
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Spacing();
	ImGui::Text(Lang::l("VISIBLE"));
	ImGui::TableSetColumnIndex(1);
	ImGui::PushItemWidth(-FLT_MIN);
	bool v = _visible;
	if (ImGui::Checkbox("##GROUP_VISIBLE", &v))
	{
		visible(v);
	}

	// GENERATION
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Spacing();
	ImGui::Text(Lang::l("GENERATE"));
	ImGui::TableSetColumnIndex(1);
	ImGui::PushItemWidth(-FLT_MIN);
	bool g = _generate;
	if (ImGui::Checkbox("##GROUP_GENERATE", &g))
	{
		generate(g);
	}

	// COLOR
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Spacing();
	ImGui::Text(Lang::l("COLOR"));
	ImGui::TableSetColumnIndex(1);
	ImGui::PushItemWidth(-FLT_MIN);
	ImGui::ColorEdit4("##COLOR", &_color.r);

	// CW
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Spacing();
	ImGui::Text(Lang::l("GROUP_CW"));
	ImGui::TableSetColumnIndex(1);
	ImGui::PushItemWidth(-FLT_MIN);
	bool cw = _cw;
	if (ImGui::Checkbox("##GROUP_CW", &cw))
	{
		this->cw(cw);
	}

	// TOOL
	ImGui::Spacing();
	ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
	ImGui::TableNextRow();
	ImGui::Spacing();

	// TOOL NUMBER
	ImGui::TableNextRow();
	if (_tool_number >= 0)
		sprintf_s(input, "%d", _tool_number);
	else
		*input = 0;
	ImGui::TableSetColumnIndex(0);
	ImGui::Spacing();
	ImGui::Text(Lang::l("TOOL"));
	ImGui::TableSetColumnIndex(1);
	// editable combo: the number of the tool is typed, or a tool of the table is chosen in the list
	ImGui::SetNextItemWidth(-(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x));
	bool typed = false;
	if (_tool_editing)
	{
		if (_tool_focus)
		{
			ImGui::SetKeyboardFocusHere();
			_tool_focus = false;
		}
		typed = ImGui::InputText("##TOOL_NUMBER", input, sizeof(input), ImGuiInputTextFlags_EnterReturnsTrue);
		// leaving the field (Tab, a click elsewhere) validates it too; Escape cancels
		if (ImGui::IsItemDeactivatedAfterEdit() && !ImGui::IsKeyPressed(ImGuiKey_Escape))
			typed = true;
		if (ImGui::IsItemDeactivated())
			_tool_editing = false;
	}
	else
	{
		// the tool of the table is known by its name, a number alone otherwise; a click types the number
		std::string shown = input;
		if (Tool* known = _tool_number >= 0 ? tool_table().find(_tool_number) : nullptr)
			shown = "T" + std::to_string(_tool_number) + "  " + known->name;
		ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
		ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.0, 0.5));
		if (ImGui::Button((shown + "###TOOL_SHOWN").c_str(), ImVec2(ImGui::CalcItemWidth(), 0)))
		{
			_tool_editing = true;
			_tool_focus = true;
		}
		// the name may be cut by the width of the field: the whole text is in the tooltip
		if (!shown.empty() && ImGui::IsItemHovered())
			ImGui::SetTooltip("%s", shown.c_str());
		ImGui::PopStyleVar();
		ImGui::PopStyleColor();
	}
	if (typed)
	{
		try
		{
			std::string result = input;
			if (result.size() == 0)
				_tool_number = _tool_length_compensation = -1;
			else
			{
				int t = std::stoi(result);
				if (_tool_number != t)
				{
					_tool_length_compensation = -1;
					// a tool of the table gives its values
					if (Tool* known = tool_table().find(t))
						apply_tool(*known);
					else
						tool_number(t);
				}
			}
		}
		catch (const std::exception& e)
		{
			Logger::log(e.what());
		}
	}
	ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
	if (ImGui::ArrowButton("##TOOL_LIST", ImGuiDir_Down))
		ImGui::OpenPopup("##TOOL_POPUP");
	if (ImGui::BeginPopup("##TOOL_POPUP"))
	{
		if (tool_table().tools().empty())
			ImGui::TextDisabled("%s", Lang::l("TOOLS_EMPTY"));
		for (const Tool& tool : tool_table().tools())
		{
			char label[160];
			sprintf_s(label, "T%d  %s  (%.3g)", tool.number, tool.name.c_str(), tool.diameter);
			if (ImGui::Selectable(label, tool.number == _tool_number))
			{
				if (_tool_number != tool.number)
					_tool_length_compensation = -1;
				apply_tool(tool);
			}
		}
		ImGui::EndPopup();
	}

	// TOOL RADIUS
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Spacing();
	ImGui::Text(Lang::l("RADIUS"));
	ImGui::TableSetColumnIndex(1);
	double tr = _tool_radius;
	if (ImGui::InputFloat("##TOOL_RADIUS", &tr, 0.1, 0.1, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue))
	{
		try
		{
			tool_radius(tr);
		}
		catch (const std::exception& e)
		{
			Logger::log(e.what());
		}
	}

	if (!is_torch())
	{
		// the end of the mill, with the sizes which its shape needs
		auto row = [](const char* label)
		{
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Spacing();
			ImGui::Text("%s", label);
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
		};
		row(Lang::l("TOOL_TIP"));
		const char* tips[]{ Lang::l("SIM_SHAPE_FLAT"), Lang::l("SIM_SHAPE_BALL"), Lang::l("SIM_SHAPE_TORUS"), Lang::l("SIM_SHAPE_CONE") };
		int shape = (int)_tip;
		if (ImGui::Combo("##GROUP_TIP", &shape, tips, IM_ARRAYSIZE(tips)))
			tip((TipShape)shape);
		if (_tip == TipShape::Torus)
		{
			row(Lang::l("SIM_CORNER_RADIUS"));
			double value = _corner_radius;
			if (ImGui::InputFloat("##GROUP_CORNER", &value, 0, 0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue))
				corner_radius(value);
		}
		if (_tip == TipShape::Cone)
		{
			row(Lang::l("SIM_ANGLE"));
			double value = _tool_angle;
			if (ImGui::InputFloat("##GROUP_ANGLE", &value, 0, 0, "%.1f", ImGuiInputTextFlags_EnterReturnsTrue))
				tool_angle(value);
			row(Lang::l("TOOL_TIP_DIAMETER"));
			value = _tip_diameter;
			if (ImGui::InputFloat("##GROUP_TIP_DIAMETER", &value, 0, 0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue))
				tip_diameter(value);
		}

		// TOOL SPEED
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Spacing();
		ImGui::Text(Lang::l("TOOL_SPEED"));
		ImGui::TableSetColumnIndex(1);
		int ts = (int)_spindle_speed;
		if (ImGui::InputInt("##TOOL_SPEED", &ts, 0, 0, ImGuiInputTextFlags_EnterReturnsTrue))
		{
			try
			{
				spindle_speed((double)ts);
			}
			catch (const std::exception& e)
			{
				Logger::log(e.what());
			}
		}

		// TOOL CW
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Spacing();
		ImGui::Text(Lang::l("TOOL_CW"));
		ImGui::TableSetColumnIndex(1);
		ImGui::PushItemWidth(-FLT_MIN);
		cw = _spindle_cw;
		if (ImGui::Checkbox("##TOOL_CW", &cw))
		{
			spindle_cw(cw);
		}

		// COOLING
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Spacing();
		ImGui::Text(Lang::l("TOOL_COOLING"));
		ImGui::TableSetColumnIndex(1);
		ImGui::PushItemWidth(-FLT_MIN);
		const char* cooling_items[]{ Lang::l("COOLING_NONE"), Lang::l("COOLING_FLOOD"), Lang::l("COOLING_MIST") };
		int cooling_item = (int)_cooling;
		if (ImGui::Combo("##TOOL_COOLING", &cooling_item, cooling_items, IM_ARRAYSIZE(cooling_items)))
			cooling((CoolingType)cooling_item);

	}

	// FEED
	ImGui::TableNextRow();
	sprintf_s(input, "%d", (int)_feed);
	ImGui::TableSetColumnIndex(0);
	ImGui::Spacing();
	ImGui::Text(Lang::l("TOOL_FEED"));
	ImGui::TableSetColumnIndex(1);
	int fd = (int)_feed;
	if (ImGui::InputInt("##TOOL_FEED", &fd, 0, 0, ImGuiInputTextFlags_EnterReturnsTrue))
	{
		try
		{
			feed((double)fd);
		}
		catch (const std::exception& e)
		{
			Logger::log(e.what());
		}
	}	

	if (!is_torch())
	{
		// PLUNG
		ImGui::TableNextRow();
		sprintf_s(input, "%d", (int)_plung_feed);
		ImGui::TableSetColumnIndex(0);
		ImGui::Spacing();
		ImGui::Text(Lang::l("TOOL_PLUNG"));
		ImGui::TableSetColumnIndex(1);
		int pl = (int)_plung_feed;
		if (ImGui::InputInt("##TOOL_PLUNG", &pl, 0, 0, ImGuiInputTextFlags_EnterReturnsTrue))
		{
			try
			{
				plung_feed((double)pl);
			}
			catch (const std::exception& e)
			{
				Logger::log(e.what());
			}
		}

	}

	if (_tool_number >= 0)
	{

		// (the radius compensation is a property of the "follow" toolpaths, not of the group)

		// LENGTH COMPENSATION
		ImGui::TableNextRow();
		if (_tool_length_compensation >= 0)
			sprintf_s(input, "%d", _tool_length_compensation);
		else
			*input = 0;
		ImGui::TableSetColumnIndex(0);
		ImGui::Spacing();
		ImGui::Text(Lang::l("TOOL_LENGTH_COMPENSATION"));
		ImGui::TableSetColumnIndex(1);
		if (ImGui::InputText("##TOOL_LENGTH_COMPENSATION", input, ImGuiInputTextFlags_EnterReturnsTrue))
		{
			try
			{
				std::string result = input;
				if (result.size() == 0)
					_tool_length_compensation = -1;
				else
					_tool_length_compensation = std::stoi(result);
			}
			catch (const std::exception& e)
			{
				Logger::log(e.what());
			}
		}
	}

	// TOOLPATH PARAMS
	ImGui::Spacing();
	ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
	ImGui::TableNextRow();
	ImGui::Spacing();

	// ORIGIN
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Spacing();
	ImGui::Text(Lang::l("GROUP_ORIGIN"));
	ImGui::TableSetColumnIndex(1);
	double o = _origin;
	if (ImGui::InputFloat("##GROUP_ORIGIN", &o, 0, 0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue))
	{
		try
		{
			origin(o);
		}
		catch (const std::exception& e)
		{
			Logger::log(e.what());
		}
	}
	
	// DEPTH: a torch cuts through the material, at the height of the origin
	if (!is_torch())
	{
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Spacing();
		ImGui::Text(Lang::l("GROUP_DEPTH"));
		ImGui::TableSetColumnIndex(1);
		double d = _depth;
		if (ImGui::InputFloat("##GROUP_DEPTH", &d, 0, 0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue))
		{
			try
			{
				depth(d);
			}
			catch (const std::exception& e)
			{
				Logger::log(e.what());
			}
		}
	}

	if (!is_torch())
	{
		// DEPTH
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Spacing();
		ImGui::Text(Lang::l("GROUP_PASS"));
		ImGui::TableSetColumnIndex(1);
		double p = _pass;
		if (ImGui::InputFloat("##GROUP_PASS", &p, 0, 0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue))
		{
			try
			{
				pass(p);
			}
			catch (const std::exception& e)
			{
				Logger::log(e.what());
			}
		}

		// how the tool goes down into the pockets, for the mills which can not plunge
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Spacing();
		ImGui::Text(Lang::l("GROUP_ENTRY"));
		ImGui::TableSetColumnIndex(1);
		ImGui::PushItemWidth(-FLT_MIN);
		const char* entry_items[]{ Lang::l("GROUP_ENTRY_VERTICAL"), Lang::l("GROUP_ENTRY_RAMP"), Lang::l("GROUP_ENTRY_HELIX") };
		int entry_item = _pocket_entry;
		if (ImGui::Combo("##GROUP_ENTRY", &entry_item, entry_items, IM_ARRAYSIZE(entry_items)))
			pocket_entry(entry_item);

		if (_pocket_entry != 0)
		{
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Spacing();
			ImGui::Text(Lang::l("GROUP_ENTRY_ANGLE"));
			ImGui::TableSetColumnIndex(1);
			double slope = _entry_angle;
			if (ImGui::InputFloat("##GROUP_ENTRY_ANGLE", &slope, 0, 0, "%.1f", ImGuiInputTextFlags_EnterReturnsTrue))
				entry_angle(slope);
		}
		if (_pocket_entry == 2)
		{
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Spacing();
			ImGui::Text(Lang::l("GROUP_HELIX_RADIUS"));
			ImGui::TableSetColumnIndex(1);
			double turn = helix_radius();
			if (ImGui::InputFloat("##GROUP_HELIX_RADIUS", &turn, 0, 0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue))
				helix_radius(turn);
		}

		// the tool goes down and up progressively at the ends of the open lines (single line texts)
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Spacing();
		ImGui::Text(Lang::l("GROUP_RAMP_OUT"));
		ImGui::TableSetColumnIndex(1);
		double ramp = _ramp_out;
		if (ImGui::InputFloat("##GROUP_RAMP_OUT", &ramp, 0, 0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue))
			ramp_out(ramp);

		if (_ramp_out > 0)
		{
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Spacing();
			ImGui::Text(Lang::l("GROUP_RAMP_FILLET"));
			ImGui::TableSetColumnIndex(1);
			double fillet = ramp_fillet();
			bool automatic = ramp_fillet_auto();
			// the box of the automatic value comes first, without text (the column is narrow): its name is in the tooltip
			if (ImGui::Checkbox("##GROUP_RAMP_FILLET_AUTO", &automatic))
				ramp_fillet_auto(automatic);
			if (ImGui::IsItemHovered())
				ImGui::SetTooltip("Auto");
			ImGui::SameLine();
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::BeginDisabled(automatic);
			if (ImGui::InputFloat("##GROUP_RAMP_FILLET", &fillet, 0, 0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue))
				ramp_fillet(fillet);
			ImGui::EndDisabled();
		}
	}

	// PRE COMMAND
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Spacing();
	ImGui::Text(Lang::l("GROUP_PRE_COMMAND"));
	ImGui::TableSetColumnIndex(1);
	command_box("##GROUP_PRE_COMMAND", _pre_command);

	// POST COMMAND
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Spacing();
	ImGui::Text(Lang::l("GROUP_POST_COMMAND"));
	ImGui::TableSetColumnIndex(1);
	command_box("##GROUP_POST_COMMAND", _post_command);

	// START POINT
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Spacing();
	ImGui::Text(Lang::l("GROUP_START_POINT_TYPE"));
	ImGui::TableSetColumnIndex(1);
	ImGui::PushItemWidth(-FLT_MIN);
	const char* items[]{ Lang::l("NORMAL"), Lang::l("CAD_LINE"), Lang::l("CAD_ARC") };
	int selected_item = (int)_start_point_type;
	if (ImGui::Combo("##GROUP_START_POINT_TYPE", &selected_item, items, IM_ARRAYSIZE(items)))
	{
		start_point_type((StartPointType)selected_item);
	}

	if (_start_point_type != StartPointType::normal)
	{
		// OFFSET
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Spacing();
		ImGui::Text(Lang::l("GROUP_START_POINT_OFFSET"));
		ImGui::TableSetColumnIndex(1);
		double offset = _start_point_offset;
		if (ImGui::InputFloat("##GROUP_START_POINT_OFFSET", &offset, 0, 0, "%.3f", ImGuiInputTextFlags_EnterReturnsTrue))
		{
			try
			{
				if (offset != _start_point_offset && offset > 0)
					start_point_offset(offset);
			}
			catch (const std::exception& e)
			{
				Logger::log(e.what());
			}
		}

		// EXIT: the path leaves the contour as it comes to it
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Spacing();
		ImGui::Text(Lang::l("CAM_FOLLOW_EXIT"));
		ImGui::TableSetColumnIndex(1);
		bool leave = _lead_out;
		if (ImGui::Checkbox("##GROUP_LEAD_OUT", &leave))
			lead_out(leave);

		// OBLIQUE: the tool goes down along the entry (a torch pierces, it does not plunge)
		if (!is_torch())
		{
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Spacing();
			ImGui::Text(Lang::l("GROUP_OBLIQUE"));
			ImGui::TableSetColumnIndex(1);
			bool oblique_value = _oblique;
			if (ImGui::Checkbox("##GROUP_OBLIQUE", &oblique_value))
				oblique(oblique_value);
		}
	}

	ImGui::EndTable();
	ImGui::End();
}


std::string Group::write()
{
	std::string result =
		WN((short)type()) +
		WN(id()) +
		WS(_name) +
		WC(_color) +
		WN(_visible) +
		WF(_tool_radius) +
		WF(_feed) +
		WF(_plung_feed) +
		WF(_depth) +
		WF(_finition_feed) +
		WN(_tool_number) +
		WF(_finition_offset) +
		WN(0) +	// the radius compensation of the group does not exist any more: the field keeps its place in the file
		WN(_tool_length_compensation) +
		WS(stringex::replace(_pre_command, "\n", "U000A")) +
		WS(stringex::replace(_post_command, "\n", "U000A")) +
		WN((int)_start_point_type) +
		WF(_start_point_offset) +
		WN((int)_lead_out) +
		WN((int)_oblique) +
		WN((int)_tool_type) +
		WF(_pass) +
		WF(_spindle_speed) +
		WN((int)_spindle_cw) +
		WN((int)_cooling) +
		WF(_ramp_out) +
		WF(_ramp_fillet) +
		WN(_pocket_entry) +
		WF(_entry_angle) +
		WF(_helix_radius) +
		WN((int)_tip) +
		WF(_corner_radius) +
		WF(_tool_angle) +
		WF(_tip_diameter);

	return result;
}

void Group::read(std::string value, double version)
{
	auto data = stringex::split(value, ';');
	//if (data.size() == 6)
	{
		// data[0] = type
		RU(_id, 1);
		RS(_name, 2);
		RC(_color, 3);
		RB(_visible, 4);
		RF(_tool_radius, 5);
		RF(_feed, 6);
		RF(_plung_feed, 7);
		RF(_depth, 8);
		RF(_finition_feed, 9);
		RI(_tool_number, 10);
		RF(_finition_offset, 11);
		// data[12]: radius compensation of the group in the old files, not used any more
		RI(_tool_length_compensation, 13);
		RS(_pre_command, 14);
		RS(_post_command, 15);
		_pre_command = stringex::replace(_pre_command, "U000A", "\n");
		_post_command = stringex::replace(_post_command, "U000A", "\n");
		if (16 < data.size()) _start_point_type = (StartPointType)std::stoi(data[16]);
		RF(_start_point_offset, 17);
		// older data have no exit
		if (18 < data.size()) _lead_out = std::stoi(data[18]) != 0;
		// older data have no oblique plunge, tool type, pass, spindle and cooling: they keep their default value
		if (19 < data.size()) _oblique = std::stoi(data[19]) != 0;
		if (20 < data.size()) _tool_type = (ToolType)std::stoi(data[20]);
		RF(_pass, 21);
		RF(_spindle_speed, 22);
		if (23 < data.size()) _spindle_cw = std::stoi(data[23]) != 0;
		if (24 < data.size()) _cooling = (CoolingType)std::stoi(data[24]);
		_ramp_out = 0;
		RF(_ramp_out, 25);
		_ramp_fillet = -1;
		RF(_ramp_fillet, 26);
		_pocket_entry = 0;
		if (27 < data.size()) pocket_entry(std::stoi(data[27]));
		_entry_angle = 5;
		RF(_entry_angle, 28);
		_helix_radius = 0;
		RF(_helix_radius, 29);
		if (30 < data.size())
		{
			const int shape = std::stoi(data[30]);
			_tip = shape >= 0 && shape <= (int)TipShape::Cone ? (TipShape)shape : TipShape::Flat;
			RF(_corner_radius, 31);
			RF(_tool_angle, 32);
			RF(_tip_diameter, 33);
		}
		else if (const Tool* known = _tool_number >= 0 ? tool_table().find(_tool_number) : nullptr)
		{
			// a document saved before the operation had the end of its tool: the one of the table
			_tip = known->tip;
			_corner_radius = known->corner_radius;
			_tool_angle = known->angle;
			_tip_diameter = known->tip_diameter;
		}
	}
}
