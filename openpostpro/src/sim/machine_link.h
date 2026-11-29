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

// The link with a machine. The protocol is the one of a driver written in Python (the folder `driver`): this class only carries the
// bytes between the driver and the port, and keeps what the driver tells. The port is a serial port of the computer, or a virtual
// machine also in Python (grbl_emulator.py): the whole chain can be tried without any hardware. Python never
// calls C++, and nothing blocks: update() is called at each frame, on the main thread.

#pragma once
#ifndef _MACHINE_LINK_H
#define _MACHINE_LINK_H

#include <glm/glm.hpp>
#include <machine.h>
#include <string>
#include <vector>

struct _object;		// PyObject

class MachineLink
{
public:
	// what happened, to be shown to the user
	enum class Notice
	{
		None,
		Ready,			// the machine answers (text: its version)
		ToolChange,		// number: the tool; the program waits for resume()
		Error,			// the machine refused a line (number: its code); the machine is held
		Alarm,			// number: its code
		Finished,
		Silent			// nothing was heard from the machine on its port
	};
	struct Event
	{
		Notice notice = Notice::None;
		int line = 0;
		int number = 0;
		std::string text;
	};

	~MachineLink() { disconnect(); }

	// Loads the driver of the folder for the protocol of the link and opens its port, with its settings. Without a port, the
	// virtual machine (GRBL). The python interpreter has to be initialized.
	bool connect(const std::string& folder, const MachineSerial& link, std::string& error);
	bool is_virtual() const { return _machine != nullptr; }
	void disconnect();
	bool connected() const { return _driver != nullptr; }

	// Starts to send the program, one string for each line
	bool send(const std::vector<std::string>& lines);
	void pause();
	void resume();
	void stop();

	// One turn of the loop, to be called often. `elapsed` is in seconds; the time of the virtual machine goes `speed` times faster.
	// The events are added to `events`. False (and an error text) if the driver fails: the link is then closed.
	bool update(double elapsed, double speed, std::vector<Event>& events, std::string& error);

	bool ready() const { return _ready; }
	bool running() const { return flag("running"); }
	bool paused() const { return flag("paused"); }
	bool failed() const { return flag("failed"); }
	const std::string& state() const { return _state; }
	glm::dvec3 position() const { return _position; }		// millimetres, as the machine reports it
	int executing() const { return _executing; }			// the lines before this one are machined, 0: none yet
	size_t done() const { return _done; }
	size_t total() const { return _total; }

private:
	_object* _driver = nullptr;
	_object* _machine = nullptr;
	bool _ready = false;
	std::string _state;
	glm::dvec3 _position = glm::dvec3(0);
	int _executing = 0;
	size_t _done = 0;
	size_t _total = 0;
	SerialPort _port;
	bool _answered = false;		// something was received
	bool _told_silent = false;
	double _clock = 0;		// the time given to the driver (with a virtual machine, it goes as fast as the machine)

	bool flag(const char* name) const;
	void command(const char* method);
	bool write(_object* bytes, std::string& error);
	bool receive(_object* data, std::vector<Event>& events);
	bool turn(double seconds, std::vector<Event>& events, std::string& error);
};

#endif
