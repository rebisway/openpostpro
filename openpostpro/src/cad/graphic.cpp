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
#ifndef _GRAPHIC_H
#define _GRAPHIC_H

#include <imgui_real.h>
#include "graphic.h"
#include <imgui.h>
#include <logger.h>
#include <chrono>
#include <cstdio>
#include <lang.h>
#include "stringex.h"



void Graphic::name(std::string n)
{
	//if (!_name.empty() && _name != n) 
	//	History::undo(HistoryActionType::Modify, write()); 
	_name = n;
}

bool Graphic::shape()
{
	return (int)type() >= 100 && (int)type() < 200;
}

bool Graphic::toolpath()
{
	return (int)type() >= 200 && (int)type() < 300;
}

void Graphic::compute()
{
	_needs_update = true;
}

void Graphic::log_time(double seconds, const char* what)
{
	char duration[32];
	if (seconds >= 1)
		snprintf(duration, sizeof(duration), "%.2f s", seconds);
	else
		snprintf(duration, sizeof(duration), "%.0f ms", seconds * 1000);
	Logger::log(name() + " : " + Lang::t(what) + " " + duration);
}

void Graphic::scaled()
{

}

void Graphic::draw()
{
	if (_needs_update)
	{
		_needs_update = false;
		const auto started = std::chrono::steady_clock::now();
		update();
		// a pocket writes its own time (it can be calculated when the document is opened, apart from its drawing)
		if (toolpath() && type() != GraphicType::CamPocket)
			log_time(std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count());
	}
}



#endif

void Graphic::display_properties()
{
	ImGui::Begin((_name + "###OBJECT").c_str());

	properties_toolbar();

	ImGui::BeginTable("##TABLE_OBJECT", 2, ImGuiTableFlags_SizingFixedFit);
	ImGui::TableSetupColumn("##COL0", ImGuiTableColumnFlags_WidthFixed);
	ImGui::TableSetupColumn("##COL1", ImGuiTableColumnFlags_WidthStretch);

	properties();

	ImGui::EndTable();
	ImGui::End();
}

void Graphic::property_label(const char* label)
{
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Spacing();
	ImGui::TextUnformatted(label);
	ImGui::TableSetColumnIndex(1);
	ImGui::PushItemWidth(-FLT_MIN);
}

bool Graphic::property_point(const char* label, const char* id, glm::dvec2& value)
{
	char input[32];
	bool changed = false;

	sprintf_s(input, "%0.3f;%0.3f", value.x, value.y);
	property_label(label);
	if (ImGui::InputText(id, input, sizeof(input), ImGuiInputTextFlags_EnterReturnsTrue))
	{
		std::string text = input;
		auto numbers = stringex::split(text, ';');
		if (numbers.size() == 2)
		{
			try
			{
				glm::dvec2 point(std::stod(numbers[0]), std::stod(numbers[1]));
				if (point != value)
				{
					value = point;
					changed = true;
				}
			}
			catch (const std::exception& e)
			{
				Logger::log(e.what());
			}
		}
	}
	return changed;
}

bool Graphic::property_float(const char* label, const char* id, double& value)
{
	char input[32];
	bool changed = false;

	sprintf_s(input, "%.3f", value);
	property_label(label);
	if (ImGui::InputText(id, input, sizeof(input), ImGuiInputTextFlags_EnterReturnsTrue))
	{
		try
		{
			auto number = std::stod(input);
			if (number != value)
			{
				value = number;
				changed = true;
			}
		}
		catch (const std::exception& e)
		{
			Logger::log(e.what());
		}
	}
	return changed;
}

bool Graphic::property_updown(const char* label, const char* id, double& value, double step)
{
	char input[32];
	bool changed = false;

	sprintf_s(input, "%.0f", value);
	property_label(label);
	ImGui::PushID(id);
	const float buttons = 2.0f * (ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x);
	ImGui::SetNextItemWidth(-buttons);
	if (ImGui::InputText("##value", input, sizeof(input), ImGuiInputTextFlags_EnterReturnsTrue))
	{
		try
		{
			const double number = std::stod(input);
			if (number != value)
			{
				History::undo(HistoryActionType::Modify, write());
				value = number;
				changed = true;
			}
		}
		catch (const std::exception& e)
		{
			Logger::log(e.what());
		}
	}

	ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
	for (int direction : { 1, -1 })
	{
		ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		const bool pressed = ImGui::ArrowButton(direction > 0 ? "##up" : "##down", direction > 0 ? ImGuiDir_Up : ImGuiDir_Down);
		if (ImGui::IsItemActivated())
			_slider_snapshot = write();
		if (pressed)
		{
			if (!_slider_snapshot.empty())
			{
				History::undo(HistoryActionType::Modify, _slider_snapshot);
				_slider_snapshot.clear();
			}
			value += direction * step;
			changed = true;
		}
	}
	ImGui::PopItemFlag();
	ImGui::PopID();
	return changed;
}

void Graphic::modify(const std::function<void()>& change)
{
	History::undo(HistoryActionType::Modify, write());
	change();
}

bool Graphic::property_bool(const char* label, const char* id, bool& value)
{
	property_label(label);
	bool checked = value;
	if (ImGui::Checkbox(id, &checked) && checked != value)
	{
		value = checked;
		return true;
	}
	return false;
}

bool Graphic::property_string(const char* label, const char* id, std::string& value)
{
	char input[400];		// 100 characters of 3 bytes, such as Chinese ones
	bool changed = false;

	snprintf(input, sizeof(input), "%s", value.c_str());
	property_label(label);
	if (ImGui::InputText(id, input, sizeof(input), ImGuiInputTextFlags_EnterReturnsTrue))
	{
		if (std::string(input) != value)
		{
			value = input;
			changed = true;
		}
	}
	return changed;
}

bool Graphic::property_combo(const char* label, const char* id, int& selected, const std::vector<std::string>& items)
{
	bool changed = false;

	property_label(label);
	const char* current = (selected >= 0 && selected < (int)items.size()) ? items[selected].c_str() : "";
	if (ImGui::BeginCombo(id, current, 0))
	{
		for (int i = 0; i < (int)items.size(); i++)
		{
			const bool is_selected = (i == selected);
			if (ImGui::Selectable(items[i].c_str(), is_selected) && i != selected)
			{
				selected = i;
				changed = true;
			}
			if (is_selected)
				ImGui::SetItemDefaultFocus();
		}
		ImGui::EndCombo();
	}
	return changed;
}

void Graphic::property_text(const char* label, const std::string& value)
{
	property_label(label);
	ImGui::Text("%s", value.c_str());
}

bool Graphic::property_int(const char* label, const char* id, int& value, double reserved)
{
	char input[32];
	bool changed = false;

	sprintf_s(input, "%d", value);
	property_label(label);
	if (reserved > 0)
		ImGui::SetNextItemWidth((float)-reserved);
	if (ImGui::InputText(id, input, sizeof(input), ImGuiInputTextFlags_EnterReturnsTrue))
	{
		try
		{
			std::string text = input;
			int number = text.empty() ? 0 : std::stoi(text);
			if (number != value)
			{
				value = number;
				changed = true;
			}
		}
		catch (const std::exception& e)
		{
			Logger::log(e.what());
		}
	}
	return changed;
}

bool Graphic::property_slider(const char* label, const char* id, double& value, double min, double max)
{
	property_label(label);
	bool changed = ImGui::SliderFloat(id, &value, min, max);

	// one undo step for a whole drag: the state is saved when the drag starts, before the caller applies any change
	if (ImGui::IsItemActivated())
		_slider_snapshot = write();
	if (changed && !_slider_snapshot.empty())
	{
		History::undo(HistoryActionType::Modify, _slider_snapshot);
		_slider_snapshot.clear();
	}
	return changed;
}
