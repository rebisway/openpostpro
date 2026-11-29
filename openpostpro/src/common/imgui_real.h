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

// The number fields of Dear ImGui for the values of the geometry, which are in double precision.

#pragma once
#include <imgui.h>

namespace ImGui
{
	inline bool InputFloat(const char* label, double* value, double step = 0.0, double fast = 0.0, const char* format = "%.3f", ImGuiInputTextFlags flags = 0)
	{
		return InputDouble(label, value, step, fast, format, flags);
	}

	inline bool SliderFloat(const char* label, double* value, double low, double high, const char* format = "%.3f", ImGuiSliderFlags flags = 0)
	{
		return SliderScalar(label, ImGuiDataType_Double, value, &low, &high, format, flags);
	}
}
