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

// openpostpro.cpp : this file contains the 'main' function. Program execution begins and ends here.
//

#include <logger.h>
#include <lang.h>
#include <environment.h>
#include "src/ui/application.h"
#include "stringex.h"
#include <filesystem>
#include <system_error>

// Python requirement (Windows):
// This executable is built against the Python stable ABI (Py_LIMITED_API, Python >= 3.12)
// and imports python3.dll, which is NOT shipped with the application. Windows resolves it
// at startup through the PATH, before main() runs. Python 3.12 or later must therefore be
// installed with "Add Python to PATH" checked. Without it, Windows reports
// "python3.dll was not found" and the program cannot start; this cannot be checked from
// the code (python3.dll cannot be delay loaded because of the data symbols imported by the
// PyXxx_Check macros). The same Python installation provides the standard library and tkinter.
int main(int argc, char** argv)
{
	// a file given on the command line (a double click on a .opp file, or "openpostpro file.opp"): the first argument which is not an option
	// (made absolute at once, in case the folder of the program is not the current folder)
	std::string start_file;
	for (int i = 1; i < argc && start_file.empty(); i++)
		if (argv[i][0] != '-' && argv[i][0] != 0)
		{
			std::error_code error;
			auto absolute = std::filesystem::absolute(argv[i], error);
			start_file = error ? std::string(argv[i]) : absolute.string();
		}

	// needs to be initialized first
	environment::init();
	auto path = environment::application_data_path();

	//File::LogErrors = true;

	// needs to be opened before access
	Logger::start(path + environment::application_name_without_extension() + ".log");

	Logger::log("Exe path [" + environment::application_path() + "]");
	Logger::log("Data path [" + environment::application_data_path() + "]");
	Logger::log("User path [" + environment::user_path() + "]");
	Logger::log("Documents path [" + environment::user_documents() + "]");

	Lang::load("fr-fr");

	auto langs = Lang::get_langs();

	Logger::log("languages available : " + stringex::concat_strings(langs, " "));
	Logger::log("language selected : " + Lang::getName());

	Application application("OpenPostpro");

	application.start_file(start_file);
	const int code = application.run();		// the window, initialize(), the loop and finalize()

	Logger::stop();

	return code;
}
