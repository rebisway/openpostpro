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
#include <vector>
#include <algorithm>
#include "window.h"
#include "renderer.h"
#include <inifile.h>

enum class MessageBoxResult
{
	None,
	Ok,
	Cancel
};

class Config
{
private:
	IniFile _ini;
	std::string _section = "GENERAL";
	IniFile _ini_temp;
	bool _load_temp = true;


	void load_colors();

public:
	std::vector<std::string> file_history;

	bool first = true;
	int display_style = 1;
	bool open_last_file = true;
	std::string last_file_path = "";
	bool small_axe = false;
	bool use_grid = false;
	float inc_grid = 10;
	bool show_decoration = false;
	bool show_examples = true;	// the Examples entry of the File menu
	bool check_updates = true;	// at the start, ask the web site of the project for the latest version
	bool auto_save = false;		// a copy of the document is written beside it every auto_save_minutes
	int auto_save_minutes = 5;
	bool show_measures = false;	// the floating window of the measures of the selection
	bool show_point_as_cross = false;
	bool show_cam_arrow = true;
	bool show_cam_start = true;
	std::string postpro = "";
	std::string output_path = "";

	bool display_log = false;
	bool log_docked = false;			// the log is a panel at the bottom of the window instead of a tab
	int log_height = 200;				// height of this panel
	bool display_output = false;


	// language code (name of a file of the lang folder), empty keeps the default one
	std::string language = "";

	// translator of the simulator (name of a module of the simulator folder)
	std::string simulation_translator = "gcode";
	bool simulation_force = false;				// the translator is the one of the list for every file (otherwise the one which reads the extension of the file)

	// unit given to the new documents: 0 millimeter, 1 inch
	int default_unit = 0;

	Config();


	glm::vec4 anchorFillColor = glm::vec4(1.0f, 1.0f, 1.0f, 0.5f);
	glm::vec4 anchorLineColor = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);
	glm::vec4 anchorOverFillColor = glm::vec4(0.0f, 1.0f, 0.0f, 0.5f);
	glm::vec4 anchorOverLineColor = glm::vec4(0.0f, 1.0f, 0.0f, 1.0f);
	glm::vec4 decorationColor = glm::vec4(0.871f, 0.871f, 0.871f, 0.5f);
	glm::vec4 mouseOverColor = glm::vec4(0.0f, 1.0f, 0.0f, 1.0f);
	glm::vec4 axeColor = glm::vec4(0.55f, 0.55f, 0.55f, 1.0f);
	glm::vec4 cursorColor = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f);
	glm::vec4 gridColor = glm::vec4(1.0f, 1.0f, 1.0f, 0.5f);
	glm::vec4 background2DColor = glm::vec4(0.25f, 0.25f, 0.25f, 0.0f);
	glm::vec4 layerColor = glm::vec4(0.278f, 0.78f, 1.0f, 1.0f);
	glm::vec4 groupColor = glm::vec4(0.173f, 0.271f, 0.631f, 1.0f);
	glm::vec4 selectedCadColor = glm::vec4(0.0f, 0.8f, 0.0f, 1.0f);
	glm::vec4 simMaterialColor = glm::vec4(0.78f, 0.64f, 0.46f, 1.0f);	// the material in the simulator (the machined parts and the sides are darker)
	glm::vec4 simFeedColor = glm::vec4(0.1f, 0.8f, 0.2f, 1.0f);		// the machining moves in the simulator
	glm::vec4 simRapidColor = glm::vec4(1.0f, 0.15f, 0.15f, 1.0f);	// the rapid moves in the simulator
	glm::vec4 selectedCamColor = glm::vec4(1.0f, 1.1f, 1.0f, 1.0f);
	glm::vec4 tabsCamColor = glm::vec4(1.0f, 0.6f, 0.0f, 1.0f);
	glm::vec4 selectedTabCamColor = glm::vec4(1.0f, 0.0f, 0.3f, 1.0f);

	std::map<std::string, glm::vec4> colors;
	std::vector<std::string> dxfColorNames;
	std::vector<std::string> colorNames;
	std::vector<std::string> vividColorNames;

	// debug
	bool field_space_toggled = false;
	bool field_f1_toggled = false;
	bool field_f2_toggled = false;
	bool field_f3_toggled = false;
	bool field_f4_toggled = false;
	bool field_f5_toggled = false;
	bool field_f6_toggled = false;
	bool field_f7_toggled = false;
	bool field_f8_toggled = false;
	bool field_f9_toggled = false;
	// end debug

	// internal autosave state field
	float chamfer_radius = 1.0f;

	void read();
	void write();

	MessageBoxResult drawUI();
};

extern Config config;
