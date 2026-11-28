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

/************************************************************************
* Automatic save: a copy beside the document, never the document itself
*************************************************************************/

#pragma once
#ifndef _AUTOSAVE_H
#define _AUTOSAVE_H

#include <filesystem>
#include <string>

namespace autosave
{
	// the copy of a document: beside it; of a document which has no file yet: in the data folder of the application
	inline std::string copy_path(const std::string& document, const std::string& data_folder)
	{
		if (!document.empty())
			return document + ".autosave";
		return (std::filesystem::path(data_folder) / "untitled.opp.autosave").string();
	}

	// the text of a document without what is not the work of the person: how it is looked at (moving the view is not a change to
	// save) and the path of the last program written
	inline std::string content(const std::string& text)
	{
		std::string result;
		for (size_t from = 0; from < text.size();)
		{
			size_t to = text.find('\n', from);
			if (to == std::string::npos)
				to = text.size();
			std::string line = text.substr(from, to - from);
			from = to + 1;
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			if (line.rfind("0;camera;", 0) != 0 && line.rfind("0;output;", 0) != 0)
				result += line + '\n';
		}
		return result;
	}

	// a copy is proposed when it is newer than its document (or when the document has no file)
	inline bool newer(const std::string& copy, const std::string& document)
	{
		std::error_code error;
		if (!std::filesystem::is_regular_file(copy, error))
			return false;
		if (document.empty() || !std::filesystem::exists(document, error))
			return true;
		const auto copied = std::filesystem::last_write_time(copy, error);
		const auto saved = std::filesystem::last_write_time(document, error);
		return !error && copied > saved;
	}
}

#endif
