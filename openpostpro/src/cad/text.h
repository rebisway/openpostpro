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

#pragma once
#ifndef _TEXT_H
#define _TEXT_H

#include "shape.h"
#include <functional>
#include <anchor.h>
#include <font.h>

enum class TextPos
{
	Up,
	Middle,
	Down
};


class Text : public Shape
{
private:
	glm::dvec2 _p1 = geometry::vec2_empty;			// coordinates
	glm::dvec2 _pt = geometry::vec2_empty;			// coordinates trasformed when text is linked to another shape
	std::vector<std::vector<glm::dvec2>> _origin;	// hold letters coordinates before transformation
	std::vector<std::vector<glm::dvec2>> _transf;	// hold letters coordinates after transformation
	std::vector<glm::vec3> _vertices;				// hold diplayed coordinates, after transformation
	std::vector<int> _indices;						// array that contains indices of polyline for each character in _vertices
	Anchor* _a1 = nullptr;							// anchor on _p1
	Buffer* _buffer = nullptr;						// vertices buffer for drawing
	std::string _text;								// text to draw
	std::string _family;							// font family name
	bool _italic = false;							// italic font
	bool _bold = false;								// bold font
	double _height = 0.0;							// max for heighest character
	double _stretch = 100.0;						// height of the letters in percent, their width does not change
	Font* _font = nullptr;							// hold font object
	double _inter = 0.0;							// distance between characters, default is 0.0
	std::vector<int> _chars;						//
	std::string _reference_name;
	int _reference = -1;							// reference shape, we will look for all connected shape to reference
	std::vector<glm::dvec2> _reference_path;			// hold reference path coordinates
	double _reference_length = 0.0;					// reference length
	double _reference_pos = 0.0;					// position of the first letter on reference shape
	bool _reference_closed = false;					// if true, the reference polyline is considered closed
	glm::dvec2 _reference_point = geometry::vec2_empty;
	TextPos _position = TextPos::Middle;			// when sticked to another shape, position of text along the reference shape
	bool _mirror;									// reverse the text
	bool _update_origin = false;					// true if it needs to compute outline coordinates
	bool _reference_legacy = false;					// the position was read from a file where it was the end of the text: converted when the text is computed

	// deformation between a bottom line and a top line (see text_warp.h): not used by a text which follows a curve
	bool _warp = false;
	std::vector<glm::dvec2> _warp_bottom, _warp_top;	// displacements of the anchors from their flat place
	glm::dvec2 _warp_low = glm::dvec2(0), _warp_size = glm::dvec2(0);	// box of the flat letters, relative to _p1
	int _warp_preset = 0;							// text_warp::Preset which computes the lines, 0: moved by hand
	double _warp_intensity = 50.0;					// of the preset, from -100 to 100
	std::vector<Anchor*> _warp_anchors;				// the bottom ones, then the top ones
	Buffer* _warp_buffer = nullptr;					// the two lines, drawn for a selected text
	int _warp_samples = 0;							// vertices of each line in _warp_buffer

	// as many anchor objects as displacements
	void warp_sync();
	// flat place of an anchor, relative to _p1
	glm::dvec2 warp_rest(int line, int index) const;

public:
	// called by the properties of a text which is not linked: the application asks the user to click the curve to follow
	static std::function<void(Text*)> on_link_request;
	// called by the properties of a linked text: the application reads the curve again (the curve was moved or modified)
	static std::function<void(Text*)> on_refresh_request;
	// draws an icon button of the application (the code is also the key of its tooltip), true if it is clicked
	static std::function<bool(const std::string&)> on_button;

	//properties
	glm::dvec2 p1() { return _p1; }
	void p1(glm::dvec2 value);
	void text(std::string value);
	std::string text() { return _text; }
	void fontFamily(std::string value);
	std::string fontFamily() { return _family; }
	void italic(bool value);
	bool italic() { return _italic; }
	void bold(bool value);
	bool bold() { return _bold; }
	void inter(double value);
	double inter() { return _inter; }
	void height(double value);
	double height() { return _height; }
	// vertical stretch of the letters, in percent (10 to 1000)
	void stretch(double value);
	double stretch() { return _stretch; }
	void position(TextPos value);
	TextPos position() { return _position; }
	void mirror(bool value);
	bool mirro() { return _mirror; }
	void reference(int value);
	int reference() { return _reference; }
	void reference_path(std::vector<glm::dvec2> path, bool closed);
	void reference_pos(double value);
	double reference_pos() { return _reference_pos; }
	void set(std::string text, std::string family, bool italic, bool bold, double height);
	// deformation: switched on with flat lines, number of anchors of each line (the shape of the lines is kept), flat again
	void warp(bool value);
	bool warp() { return _warp; }
	void warp_anchors(int count);
	int warp_anchors() { return (int)_warp_bottom.size(); }
	void warp_reset();
	// computed shape of the lines (text_warp::Preset), which follows the changes of the text until an anchor is moved by hand
	void warp_preset(int preset);
	int warp_preset() { return _warp_preset; }
	void warp_intensity(double value);
	double warp_intensity() { return _warp_intensity; }
	// the displacements are lengths: they follow a change of unit
	void warp_scale(double factor);
	std::vector<glm::dvec2> warp_line(bool top) { return top ? _warp_top : _warp_bottom; }
	void warp_line(bool top, std::vector<glm::dvec2> value);

	// constructor
	Text(Renderer* r);
	~Text() override;
	Shape* clone() override;

	std::vector<std::vector<glm::dvec2>> coordinates();

	// overrides
	// Shape type
	GraphicType type() override { return GraphicType::Text; }

	// Matrix transformation
	void transform(glm::tmat4x4<double> mat) override;
	//void transform(glm::dvec2 ref_point) override;

	// mouse construction / modification
	void move(glm::dvec2 point) override;
	bool point(glm::dvec2 point) override;

	// ref_point is over shape
	bool is_over(glm::dvec2 point) override;
	double distance(glm::dvec2 point) override;

	// return anchor under ref_point
	Anchor* anchor(glm::dvec2 point) override;

	// return anchor under ref_point
	virtual std::vector<Anchor*> anchors() override;

	// return magnet points
	std::vector<glm::dvec2> magnets() override { return std::vector<glm::dvec2>({ _a1->point() }); }

	// display
	void compute() override;
	void update() override;
	void draw() override;
	void draw_anchors() override;
	void properties() override;
	void properties_toolbar() override;

	// IO
	std::string write() override;
	void read(std::string value, double version = 0) override;
};

#endif