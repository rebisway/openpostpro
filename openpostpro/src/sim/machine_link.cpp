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

#include "machine_link.h"
#include "sim_translator.h"
#include <python_api.h>
#include <algorithm>
#include <filesystem>

namespace
{
	// An object of the class `type` of the file folder/module.py, loaded under a name of its own. A new reference, NULL with the
	// python error pending if it fails.
	PyObject* create(const std::string& folder, const std::string& module, const char* type)
	{
		const std::string name = "opp_driver_" + module;
		const std::string path = (std::filesystem::path(folder) / (module + ".py")).string();
		PyObject* result = NULL;
		PyObject* util = PyImport_ImportModule("importlib.util");
		PyObject* spec = util ? PyObject_CallMethod(util, "spec_from_file_location", "ss", name.c_str(), path.c_str()) : NULL;
		PyObject* loaded = spec && spec != Py_None ? PyObject_CallMethod(util, "module_from_spec", "O", spec) : NULL;
		PyObject* loader = loaded ? PyObject_GetAttrString(spec, "loader") : NULL;
		PyObject* run = loader ? PyObject_CallMethod(loader, "exec_module", "O", loaded) : NULL;
		if (run != NULL)
			result = PyObject_CallMethod(loaded, type, NULL);
		Py_XDECREF(run);
		Py_XDECREF(loader);
		Py_XDECREF(loaded);
		Py_XDECREF(spec);
		Py_XDECREF(util);
		return result;
	}

	std::string python_error()
	{
		PyObject *type = NULL, *value = NULL, *trace = NULL;
		PyErr_Fetch(&type, &value, &trace);
		std::string result = "python error";
		PyObject* text = value ? PyObject_Str(value) : NULL;
		if (text != NULL)
		{
			const char* s = py_utf8(text);
			if (s != NULL)
				result = s;
		}
		Py_XDECREF(text);
		Py_XDECREF(type);
		Py_XDECREF(value);
		Py_XDECREF(trace);
		PyErr_Clear();
		return result;
	}

	std::string string_of(PyObject* tuple, Py_ssize_t i)
	{
		PyObject* item = i < PyTuple_Size(tuple) ? PyTuple_GetItem(tuple, i) : NULL;		// borrowed
		const char* s = item && PyUnicode_Check(item) ? py_utf8(item) : NULL;
		return s ? s : "";
	}

	double number_of(PyObject* tuple, Py_ssize_t i)
	{
		PyObject* item = i < PyTuple_Size(tuple) ? PyTuple_GetItem(tuple, i) : NULL;
		if (item != NULL && PyFloat_Check(item))
			return PyFloat_AsDouble(item);
		return item != NULL && PyLong_Check(item) ? (double)PyLong_AsLong(item) : 0.0;
	}
}

bool MachineLink::connect(const std::string& folder, std::string& error)
{
	disconnect();
	_driver = create(folder, "grbl", "Driver");
	if (_driver != nullptr)
		_machine = create(folder, "grbl_emulator", "Machine");
	if (_driver == nullptr || _machine == nullptr)
	{
		error = python_error();
		disconnect();
		return false;
	}

	// the settings of the port (not used by the virtual machine) and the bytes which restart the machine
	PyObject* settings = PyObject_CallMethod(_driver, "start", NULL);
	PyObject* init = settings != NULL && PyDict_Check(settings) ? PyDict_GetItemString(settings, "init") : NULL;		// borrowed
	const bool started = init != NULL && write(init);
	if (!started)
		error = python_error();
	Py_XDECREF(settings);
	if (!started)
		disconnect();
	return started;
}

void MachineLink::disconnect()
{
	if (_driver != nullptr && _machine != nullptr && running())
		stop();
	Py_XDECREF(_driver);
	Py_XDECREF(_machine);
	_driver = _machine = nullptr;
	_ready = false;
	_state.clear();
	_position = glm::dvec3(0);
	_executing = 0;
	_done = _total = 0;
	_now = _clock = 0;
}

bool MachineLink::write(PyObject* bytes)
{
	PyObject* result = PyObject_CallMethod(_machine, "write", "O", bytes);
	Py_XDECREF(result);
	return result != NULL;
}

bool MachineLink::flag(const char* name) const
{
	if (_driver == nullptr)
		return false;
	PyObject* value = PyObject_GetAttrString(_driver, name);
	const bool result = value != NULL && PyObject_IsTrue(value) == 1;
	Py_XDECREF(value);
	PyErr_Clear();
	return result;
}

// pause, resume and stop give the bytes to write at once
void MachineLink::command(const char* method)
{
	if (_driver == nullptr)
		return;
	PyObject* bytes = PyObject_CallMethod(_driver, method, NULL);
	if (bytes != NULL)
		write(bytes);
	Py_XDECREF(bytes);
	PyErr_Clear();
}

void MachineLink::pause() { command("pause"); }
void MachineLink::resume() { command("resume"); }

void MachineLink::stop()
{
	command("stop");
	_ready = false;			// until the machine has restarted
	_executing = 0;
	_done = _total = 0;
}

bool MachineLink::send(const std::vector<std::string>& lines)
{
	if (_driver == nullptr || !_ready || running() || lines.empty())
		return false;
	PyObject* list = PyList_New((Py_ssize_t)lines.size());
	for (size_t i = 0; i < lines.size(); i++)
		PyList_SetItem(list, (Py_ssize_t)i, PyUnicode_FromString(SimTranslator::to_utf8(lines[i]).c_str()));		// steals the item
	PyObject* loaded = PyObject_CallMethod(_driver, "load", "O", list);
	Py_DECREF(list);
	PyObject* run = loaded != NULL ? PyObject_CallMethod(_driver, "run", NULL) : NULL;
	const bool result = run != NULL;
	Py_XDECREF(loaded);
	Py_XDECREF(run);
	PyErr_Clear();
	_executing = 0;
	_done = 0;
	_total = lines.size();
	return result;
}

bool MachineLink::update(double now, double elapsed, double speed, std::vector<Event>& events, std::string& error)
{
	if (_driver == nullptr)
		return true;

	// several short turns for each frame: at high speed the buffers of the machine would run empty between two frames
	const double machine_time = elapsed * speed;
	const int turns = (std::max)(1, (std::min)(200, (int)(machine_time / 0.02) + 1));
	auto fail = [&]()
	{
		error = python_error();
		disconnect();
		return false;
	};
	for (int turn = 0; turn < turns; turn++)
	{
		_clock += machine_time / turns;
		PyObject* out = PyObject_CallMethod(_driver, "poll", "d", _clock);
		if (out == NULL || !write(out))
		{
			Py_XDECREF(out);
			return fail();
		}
		Py_DECREF(out);
		PyObject* moved = PyObject_CallMethod(_machine, "advance", "d", machine_time / turns);
		if (moved == NULL)
			return fail();
		Py_DECREF(moved);
		PyObject* data = PyObject_CallMethod(_machine, "read", NULL);
		PyObject* list = data != NULL ? PyObject_CallMethod(_driver, "receive", "O", data) : NULL;
		Py_XDECREF(data);
		if (list == NULL || !PyList_Check(list))
		{
			Py_XDECREF(list);
			return fail();
		}
		for (Py_ssize_t i = 0; i < PyList_Size(list); i++)
		{
			PyObject* tuple = PyList_GetItem(list, i);		// borrowed
			if (tuple == NULL || !PyTuple_Check(tuple))
				continue;
			const std::string kind = string_of(tuple, 0);
			Event event;
			if (kind == "ready")
			{
				_ready = true;
				event.notice = Notice::Ready;
				event.text = string_of(tuple, 1);
			}
			else if (kind == "done")
				_done++;
			else if (kind == "position")
			{
				_state = string_of(tuple, 1);
				_position = glm::dvec3(number_of(tuple, 2), number_of(tuple, 3), number_of(tuple, 4));
			}
			else if (kind == "executing")
				_executing = (int)number_of(tuple, 1);
			else if (kind == "tool")
			{
				event.notice = Notice::ToolChange;
				event.line = (int)number_of(tuple, 1);
				event.number = (int)number_of(tuple, 2);
			}
			else if (kind == "error")
			{
				event.notice = Notice::Error;
				event.line = (int)number_of(tuple, 1);
				event.number = (int)number_of(tuple, 2);
			}
			else if (kind == "alarm")
			{
				event.notice = Notice::Alarm;
				event.number = (int)number_of(tuple, 1);
			}
			else if (kind == "finished")
			{
				_executing = (int)_total + 1;
				event.notice = Notice::Finished;
			}
			if (event.notice != Notice::None)
				events.push_back(event);
		}
		Py_DECREF(list);
	}
	return true;
}
