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
* Shape fonts: single line characters, from a source file (.shp) or a
* compiled one (.shx: "shapes" and "unifont", the big fonts are not read)
*************************************************************************/

#pragma once
#ifndef _SHAPE_FONT_H
#define _SHAPE_FONT_H

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>
#include <glm/glm.hpp>

class ShapeFont
{
public:
	// the strokes of a character (open polylines) and where the next character starts, in the units of the font
	struct Character
	{
		std::vector<std::vector<glm::dvec2>> strokes;
		glm::dvec2 advance = glm::dvec2(0);
	};

	static bool is_shape_file(const std::string& path)
	{
		if (path.size() < 4)
			return false;
		std::string end = path.substr(path.size() - 4);
		for (char& c : end)
			c = (char)std::tolower((unsigned char)c);
		return end == ".shp" || end == ".shx";
	}

	// false if the file is not a font which can be read (a file of symbols has no description of font)
	bool load(const std::string& path)
	{
		std::ifstream in(std::filesystem::path(path), std::ios::binary);
		if (!in)
			return false;
		const std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
		return read(data);
	}

	bool read(const std::string& data)
	{
		_shapes.clear();
		_above = _below = 0;
		_wide = false;
		if (data.rfind("AutoCAD-86 ", 0) == 0)
			read_compiled(data);
		else
			read_source(data);

		auto info = _shapes.find(0);
		if (info == _shapes.end() || info->second.size() < 2)
			return false;
		_above = info->second[0];
		_below = info->second[1];
		return _above > 0;
	}

	float above() const { return (float)_above; }	// height of the capitals
	float below() const { return (float)_below; }	// depth under the base line

	std::vector<unsigned int> codes() const
	{
		std::vector<unsigned int> result;
		for (const auto& shape : _shapes)
			if (shape.first >= 32)
				result.push_back(shape.first);
		return result;
	}

	bool has(unsigned int code) const { return code != 0 && _shapes.count(code) != 0; }

	Character character(unsigned int code) const
	{
		Character result;
		State state;
		if (has(code))
			run(code, state, result, 0);
		finish(state, result);
		result.advance = glm::dvec2(state.position);
		return result;
	}

private:
	std::map<unsigned int, std::vector<int>> _shapes;	// the bytes of each shape
	int _above = 0, _below = 0;
	bool _wide = false;		// compiled unifont: the number of a sub shape takes two bytes

	struct State
	{
		glm::dvec2 position = glm::dvec2(0);
		double scale = 1.0;
		bool down = true;
		std::vector<glm::dvec2> stack;
		std::vector<glm::dvec2> stroke;
	};

	// ------------------------------------------------------------------------------------------------ the files

	// a number of a source file: hexadecimal when it starts with a zero
	static int number(std::string text)
	{
		bool negative = false;
		if (!text.empty() && (text[0] == '-' || text[0] == '+'))
		{
			negative = text[0] == '-';
			text.erase(0, 1);
		}
		const int value = (int)std::strtol(text.c_str(), nullptr, text.size() > 1 && text[0] == '0' ? 16 : 10);
		return negative ? -value : value;
	}

	// *number,bytes,name then the bytes, separated by commas, on as many lines as needed
	void read_source(const std::string& data)
	{
		std::vector<int>* shape = nullptr;
		std::string line;
		auto take = [&](const std::string& text)
		{
			std::string word;
			for (size_t i = 0; i <= text.size(); i++)
			{
				const char c = i < text.size() ? text[i] : ',';
				if (c == ',')
				{
					if (!word.empty() && shape != nullptr)
						shape->push_back(number(word));
					word.clear();
				}
				else if (std::isalnum((unsigned char)c) || c == '-' || c == '+')
					word += c;
			}
		};
		for (size_t from = 0; from < data.size();)
		{
			size_t to = data.find('\n', from);
			if (to == std::string::npos)
				to = data.size();
			line = data.substr(from, to - from);
			from = to + 1;
			const size_t comment = line.find(';');
			if (comment != std::string::npos)
				line.erase(comment);
			const size_t start = line.find_first_not_of(" \t\r\x1a");
			if (start == std::string::npos)
				continue;
			if (line[start] == '*')
			{
				std::string code = line.substr(start + 1, line.find(',', start) - start - 1);
				shape = nullptr;
				if (code.rfind("UNIFONT", 0) == 0)
					shape = &_shapes[0];
				else if (code.rfind("BIGFONT", 0) != 0 && !code.empty() && std::isalnum((unsigned char)code[0]))
					shape = &_shapes[(unsigned int)number(code)];
			}
			else
				take(line.substr(start));
		}
	}

	void read_compiled(const std::string& data)
	{
		const size_t end = data.find('\x1a');
		if (end == std::string::npos)
			return;
		const std::string header = data.substr(0, end);
		size_t at = end + 1;
		auto byte = [&](size_t i) { return (unsigned int)(unsigned char)data[i]; };
		auto word = [&](size_t i) { return byte(i) | byte(i + 1) << 8; };
		// the bytes of a record: its name, ended by a zero, then the data
		auto record = [&](unsigned int code, size_t from, size_t length)
		{
			size_t i = from;
			while (i < from + length && data[i] != 0)
				i++;
			std::vector<int>& shape = _shapes[code];
			for (i++; i < from + length; i++)
				shape.push_back((int)byte(i));
		};

		if (header.find("unifont") != std::string::npos)
		{
			_wide = true;
			if (at + 6 > data.size())
				return;
			const unsigned int count = word(at) | word(at + 2) << 16;
			at += 4;
			const size_t info = word(at);
			at += 2;
			if (at + info > data.size())
				return;
			record(0, at, info);
			at += info;
			for (unsigned int i = 1; i < count && at + 4 <= data.size(); i++)
			{
				const unsigned int code = word(at);
				const size_t length = word(at + 2);
				at += 4;
				if (at + length > data.size())
					break;
				record(code, at, length);
				at += length;
			}
		}
		else if (header.find("shapes") != std::string::npos)
		{
			if (at + 6 > data.size())
				return;
			const size_t count = word(at + 4);
			at += 6;
			size_t content = at + count * 4;
			for (size_t i = 0; i < count && at + 4 <= data.size(); i++, at += 4)
			{
				const unsigned int code = word(at);
				const size_t length = word(at + 2);
				if (content + length > data.size())
					break;
				record(code, content, length);
				content += length;
			}
		}
	}

	// ------------------------------------------------------------------------------------------------ the commands

	static int signed_byte(int v) { return v > 127 ? v - 256 : v; }

	static void finish(State& state, Character& result)
	{
		if (state.stroke.size() > 1)
			result.strokes.push_back(state.stroke);
		state.stroke.clear();
	}

	static void line_to(State& state, Character& result, glm::dvec2 to)
	{
		if (state.down)
		{
			if (state.stroke.empty() || glm::distance(state.stroke.back(), glm::dvec2(state.position)) > 0.0001f)
			{
				finish(state, result);
				state.stroke.push_back(glm::dvec2(state.position));
			}
			state.stroke.push_back(glm::dvec2(to));
		}
		state.position = to;
	}

	// an arc from the current point: angle of this point seen from the center, and angle swept (positive: counter clockwise)
	static void arc(State& state, Character& result, double radius, double start, double sweep)
	{
		const glm::dvec2 center = state.position - radius * glm::dvec2(std::cos(start), std::sin(start));
		const int pieces = (std::max)(2, (int)std::ceil(std::abs(sweep) / (3.14159265358979 / 36)));
		for (int i = 1; i <= pieces; i++)
		{
			const double a = start + sweep * i / pieces;
			line_to(state, result, center + radius * glm::dvec2(std::cos(a), std::sin(a)));
		}
	}

	// an arc given by its chord and its bulge: 127 is a half circle, positive counter clockwise
	static void bulge(State& state, Character& result, glm::dvec2 chord, int value)
	{
		const double length = glm::length(chord);
		const double b = (std::max)(-127, (std::min)(127, value)) / 127.0;
		if (length == 0 || b == 0)
		{
			line_to(state, result, state.position + chord);
			return;
		}
		const double sweep = 4 * std::atan(b);
		const double radius = length / (2 * std::sin(std::abs(sweep) / 2));
		// the center is on the left of the chord for a positive bulge smaller than a half circle
		const glm::dvec2 left(-chord.y / length, chord.x / length);
		const glm::dvec2 center = state.position + chord * 0.5 + left * (radius * std::cos(sweep / 2)) * (b > 0 ? 1.0 : -1.0);
		arc(state, result, radius, std::atan2(state.position.y - center.y, state.position.x - center.x), sweep);
	}

	void run(unsigned int code, State& state, Character& result, int depth) const
	{
		const auto found = _shapes.find(code);
		if (found == _shapes.end() || depth > 8)
			return;
		const std::vector<int>& d = found->second;
		size_t i = 0;
		bool skip = false;	// the next command is only for vertical text: it is read and not done
		auto next = [&]() { return i < d.size() ? d[i++] : 0; };
		const double eighth = 3.14159265358979 / 4;

		while (i < d.size())
		{
			const int c = next() & 0xFF;
			const bool apply = !skip;
			skip = false;
			if (c >= 0x10)
			{
				static const double dx[16] = { 1, 1, 1, .5, 0, -.5, -1, -1, -1, -1, -1, -.5, 0, .5, 1, 1 };
				static const double dy[16] = { 0, .5, 1, 1, 1, 1, 1, .5, 0, -.5, -1, -1, -1, -1, -1, -.5 };
				if (apply)
					line_to(state, result, state.position + glm::dvec2(dx[c & 15], dy[c & 15]) * ((c >> 4) * state.scale));
				continue;
			}
			switch (c)
			{
			case 0:
				return;
			case 1:
				if (apply) state.down = true;
				break;
			case 2:
				if (apply) { state.down = false; finish(state, result); }
				break;
			case 3:
			case 4:
			{
				const int factor = next() & 0xFF;
				if (apply && factor != 0)
					state.scale = c == 3 ? state.scale / factor : state.scale * factor;
				break;
			}
			case 5:
				if (apply && state.stack.size() < 64) state.stack.push_back(state.position);
				break;
			case 6:
				if (apply && !state.stack.empty()) { finish(state, result); state.position = state.stack.back(); state.stack.pop_back(); }
				break;
			case 7:
			{
				unsigned int sub = (unsigned int)next();
				if (_wide)
					sub = (sub & 0xFF) << 8 | (next() & 0xFF);
				if (apply)
					run(sub, state, result, depth + 1);
				break;
			}
			case 8:
			{
				const int x = signed_byte(next()), y = signed_byte(next());
				if (apply)
					line_to(state, result, state.position + glm::dvec2(x, y) * state.scale);
				break;
			}
			case 9:
				while (i < d.size())
				{
					const int x = signed_byte(next()), y = signed_byte(next());
					if (x == 0 && y == 0)
						break;
					if (apply)
						line_to(state, result, state.position + glm::dvec2(x, y) * state.scale);
				}
				break;
			case 10:
			case 11:
			{
				// octant arc: radius, then the sign of the direction, the first octant and the number of octants (0: all of them).
				// The fractional arc starts and ends inside an octant (offsets in 256th of an octant) and has a radius on two bytes.
				int start_offset = 0, end_offset = 0, high = 0;
				if (c == 11)
				{
					start_offset = next() & 0xFF;
					end_offset = next() & 0xFF;
					high = next() & 0xFF;
				}
				const int radius = high * 256 + (next() & 0xFF);
				int sc = next();
				const bool clockwise = sc < 0 || sc > 127;
				sc = sc < 0 ? -sc : sc & 0x7F;
				const int octant = (sc >> 4) & 7;
				const int count = (sc & 7) == 0 ? 8 : sc & 7;
				const double way = clockwise ? -1.0 : 1.0;
				const double start = (octant + way * start_offset / 256.0) * eighth;
				const double end = (octant + way * (count - 1 + (end_offset == 0 ? 1.0 : end_offset / 256.0))) * eighth;
				if (apply && radius > 0)
					arc(state, result, radius * state.scale, start, end - start);
				break;
			}
			case 12:
			{
				const int x = signed_byte(next()), y = signed_byte(next()), b = signed_byte(next());
				if (apply)
					bulge(state, result, glm::dvec2(x, y) * state.scale, b);
				break;
			}
			case 13:
				while (i < d.size())
				{
					const int x = signed_byte(next()), y = signed_byte(next());
					if (x == 0 && y == 0)
						break;
					const int b = signed_byte(next());
					if (apply)
						bulge(state, result, glm::dvec2(x, y) * state.scale, b);
				}
				break;
			case 14:
				skip = true;
				break;
			default:
				break;
			}
		}
	}
};

#endif
