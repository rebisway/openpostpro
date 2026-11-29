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

bool MachineLink::connect(const std::string& folder, const std::string& port, std::string& error)
{
	disconnect();
	_driver = create(folder, "grbl", "Driver");
	if (_driver != nullptr && port.empty())
		_machine = create(folder, "grbl_emulator", "Machine");
	// the settings of the port and the bytes which restart the machine
	PyObject* settings = _driver != nullptr && (!port.empty() || _machine != nullptr) ? PyObject_CallMethod(_driver, "start", NULL) : NULL;
	if (settings == NULL || !PyDict_Check(settings))
	{
		error = python_error();
		Py_XDECREF(settings);
		disconnect();
		return false;
	}

	bool started = true;
	if (!port.empty())
	{
		auto number = [&](const char* key, int fallback)
		{
			PyObject* item = PyDict_GetItemString(settings, key);		// borrowed
			return item != NULL && PyLong_Check(item) ? (int)PyLong_AsLong(item) : fallback;
		};
		auto text = [&](const char* key, const std::string& fallback)
		{
			PyObject* item = PyDict_GetItemString(settings, key);
			const char* value = item != NULL && PyUnicode_Check(item) ? py_utf8(item) : NULL;
			return value != NULL ? std::string(value) : fallback;
		};
		SerialSettings s;
		s.baud = number("baud", s.baud);
		s.bits = number("bits", s.bits);
		s.stop = number("stop", s.stop);
		const std::string parity = text("parity", "N");
		s.parity = parity.empty() ? 'N' : parity[0];
		s.flow = text("flow", s.flow);
		started = _port.open(port, s, error);
	}
	PyObject* init = PyDict_GetItemString(settings, "init");		// borrowed
	if (started && init != NULL)
		started = write(init, error);
	Py_DECREF(settings);
	if (!started)
		disconnect();
	return started;
}

void MachineLink::disconnect()
{
	// a machine is not left running alone
	if (running())
		stop();
	_port.close();
	_answered = _told_silent = false;
	Py_XDECREF(_driver);
	Py_XDECREF(_machine);
	_driver = _machine = nullptr;
	_ready = false;
	_state.clear();
	_position = glm::dvec3(0);
	_executing = 0;
	_done = _total = 0;
	_clock = 0;
}

// to the virtual machine or to the port
bool MachineLink::write(PyObject* bytes, std::string& error)
{
	if (_machine != nullptr)
	{
		PyObject* result = PyObject_CallMethod(_machine, "write", "O", bytes);
		Py_XDECREF(result);
		if (result == NULL)
			error = python_error();
		return result != NULL;
	}
	char* data = NULL;
	Py_ssize_t size = 0;
	if (PyBytes_AsStringAndSize(bytes, &data, &size) != 0)
	{
		error = python_error();
		return false;
	}
	return _port.write(std::string(data, (size_t)size), error);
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
	std::string error;		// a lost port is found by the next update
	if (bytes != NULL)
		write(bytes, error);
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

// what the machine answered goes to the driver, and its events to the caller
bool MachineLink::receive(PyObject* data, std::vector<Event>& events)
{
	PyObject* list = PyObject_CallMethod(_driver, "receive", "O", data);
	if (list == NULL || !PyList_Check(list))
	{
		Py_XDECREF(list);
		return false;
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
	return true;
}

// one exchange: what has arrived, then what the driver wants to send
bool MachineLink::turn(double seconds, std::vector<Event>& events, std::string& error)
{
	_clock += seconds;
	PyObject* data = NULL;
	if (_machine != nullptr)
	{
		PyObject* moved = PyObject_CallMethod(_machine, "advance", "d", seconds);
		data = moved != NULL ? PyObject_CallMethod(_machine, "read", NULL) : NULL;
		Py_XDECREF(moved);
	}
	else
	{
		std::string bytes;
		if (!_port.read(bytes, error))
			return false;
		_answered = _answered || !bytes.empty();
		data = PyBytes_FromStringAndSize(bytes.data(), (Py_ssize_t)bytes.size());
	}
	const bool received = data != NULL && receive(data, events);
	Py_XDECREF(data);
	PyObject* out = received ? PyObject_CallMethod(_driver, "poll", "d", _clock) : NULL;
	if (out == NULL)
	{
		error = python_error();
		return false;
	}
	const bool sent = write(out, error);
	Py_DECREF(out);
	return sent;
}

bool MachineLink::update(double elapsed, double speed, std::vector<Event>& events, std::string& error)
{
	if (_driver == nullptr)
		return true;

	// the virtual machine makes several short turns for each frame: at high speed its buffers would run empty between two frames
	const double time = _machine != nullptr ? elapsed * speed : elapsed;
	const int turns = _machine != nullptr ? (std::max)(1, (std::min)(200, (int)(time / 0.02) + 1)) : 1;
	for (int i = 0; i < turns; i++)
		if (!turn(time / turns, events, error))
		{
			disconnect();
			return false;
		}
	if (_machine == nullptr && !_answered && !_told_silent && _clock > 5)
	{
		_told_silent = true;
		Event event;
		event.notice = Notice::Silent;
		events.push_back(event);
	}
	return true;
}
