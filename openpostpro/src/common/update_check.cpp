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

#include "update_check.h"
#include <atomic>
#include <cctype>
#include <thread>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")
#else
#include <cstdio>
#endif

std::string update::version_of(const std::string& address)
{
	const std::string mark = "/releases/tag/";
	size_t i = address.find(mark);
	if (i == std::string::npos)
		return "";
	i += mark.size();
	if (i < address.size() && (address[i] == 'v' || address[i] == 'V'))
		i++;
	std::string result;
	while (i < address.size() && (std::isdigit((unsigned char)address[i]) || address[i] == '.'))
		result += address[i++];
	return !result.empty() && std::isdigit((unsigned char)result[0]) ? result : "";
}

bool update::newer(const std::string& other, const std::string& current)
{
	size_t a = 0, b = 0;
	auto next = [](const std::string& text, size_t& i)
	{
		long number = 0;
		while (i < text.size() && std::isdigit((unsigned char)text[i]) && number < 100000000)
			number = number * 10 + (text[i++] - '0');
		while (i < text.size() && text[i] != '.')
			i++;
		if (i < text.size())
			i++;
		return number;
	};
	while (a < other.size() || b < current.size())
	{
		const long x = next(other, a), y = next(current, b);
		if (x != y)
			return x > y;
	}
	return false;
}

#ifdef _WIN32

std::string update::redirection(const std::string& address, std::string& error)
{
	const std::wstring url(address.begin(), address.end());		// an address of ASCII characters
	wchar_t host[256] = {}, path[1024] = {};
	URL_COMPONENTS parts = {};
	parts.dwStructSize = sizeof(parts);
	parts.lpszHostName = host;
	parts.dwHostNameLength = 255;
	parts.lpszUrlPath = path;
	parts.dwUrlPathLength = 1023;
	if (!WinHttpCrackUrl(url.c_str(), 0, 0, &parts))
	{
		error = "wrong address";
		return "";
	}

	std::string result;
	HINTERNET session = WinHttpOpen(L"OpenPostPro", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	HINTERNET connection = session ? WinHttpConnect(session, host, parts.nPort, 0) : NULL;
	HINTERNET request = connection ? WinHttpOpenRequest(connection, L"HEAD", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
		parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : NULL;
	if (request != NULL)
	{
		WinHttpSetTimeouts(session, 10000, 10000, 10000, 10000);
		WinHttpSetTimeouts(request, 10000, 10000, 10000, 10000);
		DWORD disabled = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES;
		WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof(disabled));
		if (WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(request, NULL))
		{
			wchar_t location[2048] = {};
			DWORD size = sizeof(location) - sizeof(wchar_t);
			if (WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, location, &size, WINHTTP_NO_HEADER_INDEX))
				for (const wchar_t* c = location; *c != 0; c++)
					result += *c < 128 ? (char)*c : '?';
		}
	}
	if (result.empty())
		error = "no answer (Windows error " + std::to_string(GetLastError()) + ")";
	if (request) WinHttpCloseHandle(request);
	if (connection) WinHttpCloseHandle(connection);
	if (session) WinHttpCloseHandle(session);
	return result;
}

#else

std::string update::redirection(const std::string& address, std::string& error)
{
	// curl is on almost every Linux: no library to link. The address is a constant of the application.
	const std::string command = "curl --silent --head --max-time 10 --user-agent OpenPostPro '" + address + "' 2>/dev/null";
	std::string result;
	if (FILE* pipe = popen(command.c_str(), "r"))
	{
		char line[2048];
		while (fgets(line, sizeof(line), pipe) != nullptr)
		{
			std::string text = line;
			std::string start = text.substr(0, 9);
			for (char& c : start)
				c = (char)std::tolower((unsigned char)c);
			if (start == "location:")
			{
				result = text.substr(9);
				while (!result.empty() && std::isspace((unsigned char)result.back()))
					result.pop_back();
				while (!result.empty() && std::isspace((unsigned char)result.front()))
					result.erase(0, 1);
			}
		}
		pclose(pipe);
	}
	if (result.empty())
		error = "no answer (is curl installed?)";
	return result;
}

#endif

struct update::Check::Answer
{
	std::atomic<bool> ready{ false };
	std::string version;
	std::string error;
};

void update::Check::start()
{
	if (_answer != nullptr)
		return;
	_answer = std::make_shared<Answer>();
	std::thread([answer = _answer]()
	{
		const std::string address = redirection(latest_release, answer->error);
		answer->version = version_of(address);
		if (answer->version.empty() && answer->error.empty())
			answer->error = "no version in the answer";
		answer->ready = true;
	}).detach();
}

bool update::Check::finished(std::string& version, std::string& error)
{
	if (_answer == nullptr || !_answer->ready)
		return false;
	version = _answer->version;
	error = _answer->error;
	_answer.reset();
	return true;
}
