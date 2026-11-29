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

// A serial port (Windows and Linux) which never blocks: it only carries bytes, the protocol belongs to the driver of the machine.

#pragma once
#ifndef _SERIAL_PORT_H
#define _SERIAL_PORT_H

#include <string>
#include <vector>

struct SerialSettings
{
	int baud = 115200;
	int bits = 8;
	char parity = 'N';				// N, E, O
	int stop = 1;					// 1 or 2
	std::string flow = "none";		// none, xonxoff, hardware
};

class SerialPort
{
public:
	~SerialPort() { close(); }

	// the ports of the computer: "COM3", "/dev/ttyUSB0"
	static std::vector<std::string> list();

	bool open(const std::string& name, const SerialSettings& settings, std::string& error);
	void close();
	bool is_open() const { return _handle != -1; }

	// The bytes are sent as the port accepts them: what remains is kept and goes first at the next call (an empty text only sends
	// what remains). False if the port is lost.
	bool write(const std::string& data, std::string& error);
	// true while the port has not taken all that was written (the machine holds the sending back)
	bool pending() const { return !_pending.empty(); }
	// forgets what is not sent yet
	void discard();

	// Adds to `data` what has arrived. False if the port is lost.
	bool read(std::string& data, std::string& error);

private:
	long long _handle = -1;
	std::string _pending;
};

#endif
