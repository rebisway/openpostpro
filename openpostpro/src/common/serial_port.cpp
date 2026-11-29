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

#include "serial_port.h"

#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace
{
	std::string system_error(const std::string& what)
	{
		return what + " (Windows error " + std::to_string(GetLastError()) + ")";
	}
}

std::vector<std::string> SerialPort::list()
{
	std::vector<std::string> result;
	char target[512];
	for (int i = 1; i <= 256; i++)
	{
		const std::string name = "COM" + std::to_string(i);
		if (QueryDosDeviceA(name.c_str(), target, sizeof(target)) != 0)
			result.push_back(name);
	}
	return result;
}

bool SerialPort::open(const std::string& name, const SerialSettings& settings, std::string& error)
{
	close();
	// the long form is needed from COM10
	HANDLE handle = CreateFileA(("\\\\.\\" + name).c_str(), GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
	if (handle == INVALID_HANDLE_VALUE)
	{
		error = system_error(name + " can not be opened");
		return false;
	}

	DCB dcb = {};
	dcb.DCBlength = sizeof(dcb);
	bool ok = GetCommState(handle, &dcb) != 0;
	if (ok)
	{
		dcb.BaudRate = settings.baud;
		dcb.ByteSize = (BYTE)settings.bits;
		dcb.Parity = settings.parity == 'E' ? EVENPARITY : (settings.parity == 'O' ? ODDPARITY : NOPARITY);
		dcb.fParity = settings.parity != 'N';
		dcb.StopBits = settings.stop == 2 ? TWOSTOPBITS : ONESTOPBIT;
		dcb.fBinary = TRUE;
		const bool software = settings.flow == "xonxoff", hardware = settings.flow == "hardware";
		dcb.fOutX = dcb.fInX = software;
		dcb.fOutxCtsFlow = hardware;
		dcb.fRtsControl = hardware ? RTS_CONTROL_HANDSHAKE : RTS_CONTROL_ENABLE;
		dcb.fOutxDsrFlow = FALSE;
		dcb.fDsrSensitivity = FALSE;
		dcb.fDtrControl = DTR_CONTROL_ENABLE;		// an Arduino restarts when it is raised
		dcb.fNull = FALSE;
		dcb.fErrorChar = FALSE;
		dcb.fAbortOnError = FALSE;
		ok = SetCommState(handle, &dcb) != 0;
	}
	if (ok)
	{
		// a read gives at once what is there; a write which can not go on gives up quickly
		COMMTIMEOUTS timeouts = {};
		timeouts.ReadIntervalTimeout = MAXDWORD;
		timeouts.WriteTotalTimeoutConstant = 5;
		ok = SetCommTimeouts(handle, &timeouts) != 0;
	}
	if (!ok)
	{
		error = system_error(name + " refuses these settings");
		CloseHandle(handle);
		return false;
	}
	PurgeComm(handle, PURGE_RXCLEAR | PURGE_TXCLEAR);
	_handle = (long long)(intptr_t)handle;
	return true;
}

void SerialPort::close()
{
	if (_handle != -1)
		CloseHandle((HANDLE)(intptr_t)_handle);
	_handle = -1;
	_pending.clear();
}

void SerialPort::discard()
{
	if (_handle != -1)
		PurgeComm((HANDLE)(intptr_t)_handle, PURGE_TXABORT | PURGE_TXCLEAR);
	_pending.clear();
}

bool SerialPort::write(const std::string& data, std::string& error)
{
	if (_handle == -1)
	{
		error = "the port is closed";
		return false;
	}
	_pending += data;
	if (_pending.empty())
		return true;
	DWORD written = 0;
	if (!WriteFile((HANDLE)(intptr_t)_handle, _pending.data(), (DWORD)_pending.size(), &written, NULL) && GetLastError() != ERROR_TIMEOUT)
	{
		error = system_error("write error on the port");
		return false;
	}
	_pending.erase(0, written);
	return true;
}

bool SerialPort::read(std::string& data, std::string& error)
{
	if (_handle == -1)
	{
		error = "the port is closed";
		return false;
	}
	HANDLE handle = (HANDLE)(intptr_t)_handle;
	// fails when the device was unplugged
	DWORD errors = 0;
	COMSTAT state = {};
	if (!ClearCommError(handle, &errors, &state))
	{
		error = system_error("the port is lost");
		return false;
	}
	char buffer[1024];
	DWORD count = 0;
	do
	{
		if (!ReadFile(handle, buffer, sizeof(buffer), &count, NULL))
		{
			error = system_error("read error on the port");
			return false;
		}
		data.append(buffer, count);
	} while (count == sizeof(buffer));
	return true;
}

#else

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

std::vector<std::string> SerialPort::list()
{
	std::vector<std::string> result;
	std::error_code code;
	for (const auto& entry : std::filesystem::directory_iterator("/dev", code))
	{
		const std::string name = entry.path().filename().string();
		// USB adapters and boards, Raspberry Pi, Bluetooth: the ttyS of the motherboard are mostly absent ones
		for (const char* start : { "ttyUSB", "ttyACM", "ttyAMA", "rfcomm" })
			if (name.rfind(start, 0) == 0)
				result.push_back(entry.path().string());
	}
	std::sort(result.begin(), result.end());
	return result;
}

bool SerialPort::open(const std::string& name, const SerialSettings& settings, std::string& error)
{
	close();
	const int handle = ::open(name.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
	if (handle < 0)
	{
		error = name + " can not be opened: " + std::strerror(errno);
		return false;
	}
	speed_t speed = B115200;
	switch (settings.baud)
	{
	case 1200: speed = B1200; break;
	case 2400: speed = B2400; break;
	case 4800: speed = B4800; break;
	case 9600: speed = B9600; break;
	case 19200: speed = B19200; break;
	case 38400: speed = B38400; break;
	case 57600: speed = B57600; break;
	case 230400: speed = B230400; break;
	}
	termios t = {};
	bool ok = tcgetattr(handle, &t) == 0;
	if (ok)
	{
		cfmakeraw(&t);
		t.c_cflag &= ~(CSIZE | PARENB | PARODD | CSTOPB | CRTSCTS);
		t.c_cflag |= CLOCAL | CREAD | (settings.bits == 7 ? CS7 : CS8);
		if (settings.parity != 'N')
			t.c_cflag |= PARENB | (settings.parity == 'O' ? PARODD : 0);
		if (settings.stop == 2)
			t.c_cflag |= CSTOPB;
		if (settings.flow == "hardware")
			t.c_cflag |= CRTSCTS;
		t.c_iflag &= ~(IXON | IXOFF | IXANY);
		if (settings.flow == "xonxoff")
			t.c_iflag |= IXON | IXOFF;
		t.c_cc[VMIN] = 0;
		t.c_cc[VTIME] = 0;
		cfsetispeed(&t, speed);
		cfsetospeed(&t, speed);
		ok = tcsetattr(handle, TCSANOW, &t) == 0;
	}
	if (!ok)
	{
		error = name + " refuses these settings: " + std::strerror(errno);
		::close(handle);
		return false;
	}
	tcflush(handle, TCIOFLUSH);
	_handle = handle;
	return true;
}

void SerialPort::close()
{
	if (_handle != -1)
		::close((int)_handle);
	_handle = -1;
	_pending.clear();
}

void SerialPort::discard()
{
	if (_handle != -1)
		tcflush((int)_handle, TCOFLUSH);
	_pending.clear();
}

bool SerialPort::write(const std::string& data, std::string& error)
{
	if (_handle == -1)
	{
		error = "the port is closed";
		return false;
	}
	_pending += data;
	if (_pending.empty())
		return true;
	const ssize_t written = ::write((int)_handle, _pending.data(), _pending.size());
	if (written < 0 && errno != EAGAIN && errno != EINTR)
	{
		error = std::string("write error on the port: ") + std::strerror(errno);
		return false;
	}
	if (written > 0)
		_pending.erase(0, written);
	return true;
}

bool SerialPort::read(std::string& data, std::string& error)
{
	if (_handle == -1)
	{
		error = "the port is closed";
		return false;
	}
	char buffer[1024];
	ssize_t count;
	while ((count = ::read((int)_handle, buffer, sizeof(buffer))) > 0)
		data.append(buffer, count);
	if (count < 0 && errno != EAGAIN && errno != EINTR)
	{
		error = std::string("read error on the port: ") + std::strerror(errno);
		return false;
	}
	return true;
}

#endif
