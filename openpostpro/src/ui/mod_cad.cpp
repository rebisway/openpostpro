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

#include "mod_cad.h"
#include <lang.h>
#include <config.h>
#include <logger.h>
#include <geometry.h>
#include <imgui_internal.h>
#include <anchor.h>
#include <glm/gtx/transform.hpp>

#include <point.h>
#include <line.h>
#include <circle.h>
#include <arc.h>
#include <ellipse.h>
#include <polyline.h>
#include <text.h>
#include <environment.h>
#include "stringex.h"
#include <clipboard.h>
#include <cad.h>
#include <extend_shape.h>
#include <cut_shape.h>
#include <diagnostic.h>
#include <moveTo.h>
#include <follow.h>
#include <offset.h>
#include <drill.h>
#include <pocket.h>
#include <vcarve.h>
#include <tool.h>
#include <tool.h>
#include<chrono>
#include <functional>
#include <cmath>
#include <algorithm>
#include <nesting.h>
#include <map>

ModCad::ModCad(Window* window) : Module(window)
{
	Text::on_link_request = [this](Text* text) { _link_text = text; };
	// the icons of the properties of a text, 15 pixels like the ones of the Project window; each one is alone on its line of the counter of the toolbars
	Text::on_button = [this](const std::string& code) { _shortcut_column = 0; return set_shortcut(code, ImVec2(15, 15)); };
	Text::on_refresh_request = [this](Text* text) { refresh_texts(std::vector<Text*>({ text })); };

	_code = "MOD_CAD";
	_index = 0;
	_title = Lang::l("WINDOW_CAD");
	_full_screen_ui = false;
	_selected = true;

	_camera = new OrthoCamera();

	_render = new SceneRenderer();
	_render->initialize();
	_render->initialize_GLFW();
	_render->blend(true);
	_render->camera(_camera);

	std::vector<glm::vec3> axe{ glm::vec3(_width * 2, 0.0f, 0.0f), glm::vec3(-_width * 2, 0.0f, 0.0f), glm::vec3(0.0f, -_height * 2, 0.0f), glm::vec3(0.0f, _height * 2, 0.0f) };
	_b_axe = _render->create_buffer(axe);
	_b_grid = _render->create_buffer(axe);
	_b_decoration = _render->create_buffer(axe);
	_b_selection = _render->create_buffer(axe);
	_b_cursor = _render->create_buffer(axe);
	_b_magnet = _render->create_buffer(axe);

	// loading icon textures
	_textures["CAD_POINT"] = _render->load_texture("point.png");
	_textures["CAD_LINE"] = _render->load_texture("line.png");
	_textures["CAD_CIRCLE"] = _render->load_texture("circle.png");
	_textures["CAD_ARC"] = _render->load_texture("arc.png");
	_textures["CAD_ELLIPSE"] = _render->load_texture("ellipse.png");
	_textures["CAD_POLYLINE"] = _render->load_texture("polyline.png");
	_textures["CAD_RECTANGLE"] = _render->load_texture("rectangle.png");
	_textures["CAD_TEXT"] = _render->load_texture("text.png");
	_textures["CAD_ORIGIN"] = _render->load_texture("origin.png");
	_textures["CAD_OFFSET"] = _render->load_texture("cad-offset.png");
	_textures["CAD_SYMMETRY"] = _render->load_texture("symmetry.png");
	_textures["CAD_SCALE"] = _render->load_texture("scale.png");
	_textures["CAD_ROTATION"] = _render->load_texture("rotation.png");
	_textures["CAD_CHAMFER"] = _render->load_texture("chamfer.png");
	_textures["CAD_EXTEND"] = _render->load_texture("extend.png");
	_textures["CAD_CUT"] = _render->load_texture("cut.png");
	_textures["CAM_MOVETO"] = _render->load_texture("move_to.png");
	_textures["CAM_DRILL"] = _render->load_texture("drill.png");
	_textures["CAM_FOLLOW"] = _render->load_texture("follow.png");
	_textures["CAM_OFFSET"] = _render->load_texture("offset.png");
	_textures["CAM_POCKET"] = _render->load_texture("pocket.png");
	_textures["CAM_VCARVE"] = _render->load_texture("vcarve.png");
	_textures["CAM_TOOLPATHS_VISIBLE"] = _render->load_texture("eye.png");
	_textures["CAM_TOOLPATHS_HIDDEN"] = _render->load_texture("eye_off.png");
	_textures["CAM_SHOW_DIRECTION"] = _render->load_texture("direction.png");
	_textures["CAM_SHOW_START"] = _render->load_texture("start.png");
	_textures["CAM_REFRESH"] = _render->load_texture("refresh.png");
	_textures["DRAWING_BLOCK_CREATE"] = _render->load_texture("block.png");
	_textures["DRAWING_BLOCK_EXPLODE"] = _render->load_texture("block.png");
	_textures["CAD_FIT"] = _render->load_texture("fit.png");
	_textures["BTN_ADD"] = _render->load_texture("plus.png");
	_textures["BTN_REMOVE"] = _render->load_texture("minus.png");
	_textures["BTN_UP"] = _render->load_texture("up.png");
	_textures["BTN_DOWN"] = _render->load_texture("down.png");
	_textures["TEXT_LINK_PICK"] = _render->load_texture("link.png");
	_textures["TEXT_REFRESH"] = _render->load_texture("refresh.png");
	_textures["TEXT_WARP_RESET"] = _render->load_texture("warp-reset.png");
	_textures["DRAWING_REMOVE_REFERENCE_TO_TEXT"] = _render->load_texture("link.png");
}

ModCad::~ModCad()
{
	// the calculation of the nesting must not go on without its window
	_nest_progress.stop = true;
	if (_nest_thread.joinable())
		_nest_thread.join();

	delete _b_grid;
	delete _b_decoration;
	delete _b_selection;
	delete _b_magnet;
	delete _b_extend;
	delete _b_diag;
	delete _b_axe;
	delete _render;
	delete _camera;
}

/// ***************************************************************************************************
/// 
///	SELECTION/UNSELECTION
/// 
/// ***************************************************************************************************

bool ModCad::show()
{
	return true;
}

bool ModCad::closable()
{
	return false;
}

void ModCad::unselect()
{
	_document->unselect_all();
}

void ModCad::unselect(Graphic* g)
{
	_document->unselect(g);
}

void ModCad::select(Graphic* g)
{
	_document->unselect_all();
	_document->select(g);

	if (g->type() == GraphicType::Layer)
		_document->current_layer((Layer*)g);

	if (g->type() == GraphicType::Group)
		_document->current_group((Group*)g);

	// choosing a toolpath makes its operation the current one
	if (g->toolpath())
		for (Group* group : _document->groups())
			if (group->name() == ((Toolpath*)g)->parent())
				_document->current_group(group);
}

void ModCad::select(std::vector<Graphic*> graphics)
{
	_document->select(graphics);
}

void ModCad::select(std::vector<Shape*> shapes)
{
	_document->unselect_all();
	for (Shape* s : shapes)
		_document->select(s);
}

void ModCad::select(std::vector<int> ids)
{
	_document->unselect_all();
	for (Layer* l : _document->layers())
	{
		for (Shape* s : l->shapes())
		{
			if (std::find(ids.begin(), ids.end(), s->id()) != ids.end())
				_document->select(s);
		}
	}
}

// the kind of an item of the project tree: a selection mixes only items of the same kind
static int tree_kind(Graphic* g)
{
	return g->type() == GraphicType::Layer ? 0 : g->type() == GraphicType::Group ? 1 : g->toolpath() ? 2 : 3;
}

// a click on an item of the project tree: Ctrl adds it to the selection (or removes it), Shift selects the items between the last
// click and this one (done by tree_range, once the list is complete)
void ModCad::tree_select(Graphic* g)
{
	const ImGuiIO& io = ImGui::GetIO();
	bool same = !_document->selected().empty() && tree_kind(_document->selected()[0]) == tree_kind(g);
	if (io.KeyCtrl && same)
	{
		if (g->selected())
			_document->unselect(g);
		else
			_document->select(g);
		_tree_anchor = g;
	}
	else if (io.KeyShift && same && _tree_anchor != nullptr)
		_tree_target = g;
	else
	{
		select(g);
		_tree_anchor = g;
	}
}

void ModCad::tree_range()
{
	Graphic* target = _tree_target;
	_tree_target = nullptr;
	if (target == nullptr || _tree_anchor == nullptr)
		return;
	auto a = std::find(_tree_order.begin(), _tree_order.end(), _tree_anchor);
	auto b = std::find(_tree_order.begin(), _tree_order.end(), target);
	if (a == _tree_order.end() || b == _tree_order.end())
		return;
	if (a > b)
		std::swap(a, b);
	_document->unselect_all();
	for (auto it = a; it <= b; ++it)
		_document->select(*it);
}

void ModCad::selecting(Shape* shape)
{
	if (_shift) // if shift pressed, unselect the shape
	{
		shape->selected(false);
		auto it = std::find(_document->selected().begin(), _document->selected().end(), shape);
		if (it != _document->selected().end())
		{
			_document->selected().erase(it);
		}
	}
	else if (_ctrl || _shape_hovered == nullptr ) // select the shape
	{
		shape->selected(true);
		auto it = std::find(_document->selected().begin(), _document->selected().end(), shape);
		if (it == _document->selected().end())
		{
			_document->selected().push_back(shape);
		}
	}
	else // select only the shape
		select(shape);
}

/// ***************************************************************************************************
/// 
///	ADD/Removing shapes
/// 
/// ***************************************************************************************************

bool ModCad::polyline_click_repeated()
{
	glm::dvec2 last;
	return ((Polyline*)_construction_shape)->last_placed(last) && glm::distance(last, _magnet_point) < 0.0001f;
}

void ModCad::construct_shape()
{
	ArcMode _arc_mode = ArcMode::Center;
	_construction_shape->done(true);
	_document->current_layer()->add(_construction_shape);
	
	// history
	//push_action(DoActionType::Add, _construction_shape->write());
	History::undo(HistoryActionType::Add, _construction_shape->write());
	
	select(_construction_shape);
	PolylineMode mode;
	switch (_construction_shape->type())
	{
	case GraphicType::Circle:
		_construction_shape = new Circle(_render);
		break;
	case GraphicType::Point:
		_construction_shape = new Point(_render);
		break;
	case GraphicType::Arc:
		_arc_mode = ((Arc*)_construction_shape)->mode();
		_construction_shape = new Arc(_render);
		((Arc*)_construction_shape)->mode(_arc_mode);
		break;
	case GraphicType::Ellipse:
		_construction_shape = new Ellipse(_render);
		break;
	case GraphicType::Line:
		_construction_shape = new Line(_render);
		break;
	case GraphicType::Polyline:
		mode = ((Polyline*)_construction_shape)->mode();
		_construction_shape = new Polyline(_render);
		((Polyline*)_construction_shape)->mode(mode);
		break;
	case GraphicType::Text:
		_construction_shape = nullptr;
		_cad_creation = GraphicType::None;
		_creation_done = true;
		break;
	}
}

void ModCad::remove(std::vector<Shape*> shapes)
{
	std::string data = "";
	for (Shape* s : shapes)
		data += s->write() + '\n';

	History::undo(HistoryActionType::Delete, data);

	for (Shape* s : shapes)
	{
		if (s->selected())
			unselect(s);
		_document->layer_of(s)->remove(s);
	}
}

void ModCad::add(std::vector<Shape*> shapes)
{
	std::string data = "";
	for (Shape* s : shapes)
		data += s->write() + '\n';

	History::undo(HistoryActionType::Add, data);

	for (Shape* s : shapes)
	{
		_document->layer_of(s)->add(s);
	}
}


void ModCad::document(Document* document)
{
	// the shapes of the previous document are gone: nothing is hovered, no magnet is on them
	_shape_hovered = nullptr;
	_magnet_shapes.clear();

	Module::document(document);

	document->render(_render);
}

void ModCad::document_loaded()
{
	// updating groups
	for (auto g : _document->groups())
	{
		for (auto t : g->toolpaths())
		{
			auto  references = t->references();
			if (references.size() > 0)
			{
				select(t->references());
				TreeCurve* tree = cad_tree();
				// a pocket which was just calculated from the same curves is not calculated again (it is the longest toolpath)
				const bool same = t->type() == GraphicType::CamPocket && ((Pocket*)t)->calculated() && t->same_geometry(tree);
				t->tree(cad_tree());
				if (!same)
					t->compute();
				delete tree;
			}
		}
	}
	_document->unselect_all();

	if (_document->has_view())
	{
		// the view saved with the document: applied now if the size of the drawing area is known, otherwise when it is
		_view_pending = true;
		_initialized = true;
		if (_camera->width() > 0)
			apply_view();
	}
	else if (_document->view_scale() != 1.0f)
	{
		// a file written before the view was saved: the zoom is kept as it is
		_initialized = true;
		_camera->set_size(_camera->width(), _camera->height());
		Shape::precision = PRECISION / _camera->scale();
	}
	else
		_camera->center();
}

void ModCad::apply_view()
{
	_view_pending = false;
	_camera->view((float)_document->view_scale(), _document->view_zoom(), _document->view_middle());
	view_changed();
}

void ModCad::view_changed()
{
	// everything which depends on the camera follows: the precision of the mouse detection, the axes, the grid, the cursor and
	// the position of the mouse
	Shape::precision = PRECISION / _camera->scale();
	_last_mouse_pos = _camera->getPosition(_camera->xpos(), _camera->ypos());
	updateAxe();
	updateGrid();
	updateCursor();
}

// The box of a shape, when it has one: a shape which was never computed has the empty box (-max, -max), and a box which is being
// built has its corners the wrong way round. Such a box must not be used (it would be out of every area, and would spoil a fit).
static bool shape_box(Shape* shape, glm::dvec2& low, glm::dvec2& high)
{
	// the box of a text is the one of the mouse: it holds the insertion point too, which is far from a text on an arc. The letters give the box
	if (shape->type() == GraphicType::Text)
	{
		bool any = false;
		low = glm::dvec2((std::numeric_limits<float>::max)());
		high = glm::dvec2(-(std::numeric_limits<float>::max)());
		for (const auto& polygon : ((Text*)shape)->coordinates())
			for (const glm::dvec2& p : polygon)
			{
				if (!std::isfinite(p.x) || !std::isfinite(p.y))
					continue;
				low = glm::min(low, p);
				high = glm::max(high, p);
				any = true;
			}
		return any;
	}
	auto& b = shape->bounds();
	const float limit = 1e9f;
	if (!std::isfinite(b.top_left.x) || !std::isfinite(b.top_left.y) || !std::isfinite(b.bottom_right.x) || !std::isfinite(b.bottom_right.y))
		return false;
	if (std::fabs(b.top_left.x) > limit || std::fabs(b.top_left.y) > limit || std::fabs(b.bottom_right.x) > limit || std::fabs(b.bottom_right.y) > limit)
		return false;
	// the top left corner is at the left and at the top
	if (b.top_left.x > b.bottom_right.x || b.top_left.y < b.bottom_right.y)
		return false;
	low = glm::dvec2(b.top_left.x, b.bottom_right.y);
	high = glm::dvec2(b.bottom_right.x, b.top_left.y);
	return true;
}

// the length of a curve which may be open: Curve::length also counts the way back from its end to its start
static double open_length(Curve& curve)
{
	if (curve.size() < 2)
		return curve.size() == 1 && curve[0].type == SegmentType::Circle ? curve.length() : 0.0;
	double length = curve.length();
	if (!curve.closed() && curve.back().type == SegmentType::Line)
		length -= glm::distance(curve.front().point, curve.back().point);
	return length;
}

// the length of what a shape draws
static double shape_length(Shape* shape)
{
	auto line = [](const std::vector<glm::dvec2>& points)
	{
		double length = 0;
		for (size_t i = 1; i < points.size(); i++)
			length += glm::distance(points[i - 1], points[i]);
		return length;
	};
	switch (shape->type())
	{
	case GraphicType::Line:
		return glm::distance(((Line*)shape)->p1(), ((Line*)shape)->p2());
	case GraphicType::Circle:
		return glm::two_pi<double>() * ((Circle*)shape)->radius();
	case GraphicType::Arc:
	{
		Arc* arc = (Arc*)shape;
		return (double)arc->radius() * geometry::oriented_angle(arc->start(), arc->stop(), arc->center(), arc->cw());
	}
	case GraphicType::Polyline:
		return line(((Polyline*)shape)->coordinates());
	case GraphicType::Ellipse:
		return line(((Ellipse*)shape)->coordinates());
	case GraphicType::Spline:
	{
		Curve curve = ((Spline*)shape)->curve();
		return open_length(curve);
	}
	case GraphicType::Text:
	{
		double length = 0;
		for (const auto& contour : ((Text*)shape)->coordinates())
			length += line(contour);
		return length;
	}
	default:
		return 0;
	}
}

void ModCad::selection_measure()
{
	SelectionInfo info;
	std::vector<Toolpath*> toolpaths;
	glm::dvec2 low((std::numeric_limits<float>::max)()), high(-(std::numeric_limits<float>::max)());

	for (Graphic* g : _document->selected())
	{
		if (g->shape())
		{
			Shape* shape = (Shape*)g;
			info.shapes++;
			info.length += shape_length(shape);
			glm::dvec2 a, b;
			bool known = shape_box(shape, a, b);
			// the box of a horizontal or vertical line is widened for the mouse: its ends give the exact one
			if (shape->type() == GraphicType::Line)
			{
				a = glm::min(((Line*)shape)->p1(), ((Line*)shape)->p2());
				b = glm::max(((Line*)shape)->p1(), ((Line*)shape)->p2());
				known = true;
			}
			if (known)
			{
				low = glm::min(low, a);
				high = glm::max(high, b);
				info.box = true;
			}
		}
		else if (g->type() == GraphicType::Group)
		{
			for (Toolpath* t : ((Group*)g)->toolpaths())
				toolpaths.push_back(t);
		}
		else if (g->type() >= GraphicType::CamMoveTo && g->type() <= GraphicType::CamVCarve)
			toolpaths.push_back((Toolpath*)g);
	}
	info.low = low;
	info.high = high;

	// a toolpath selected with its operation is counted once
	std::sort(toolpaths.begin(), toolpaths.end());
	toolpaths.erase(std::unique(toolpaths.begin(), toolpaths.end()), toolpaths.end());

	for (Group* group : _document->groups())
	{
		// the passes in depth, as the post-processor makes them (a torch cuts in one pass)
		int passes = 1;
		if (!group->is_torch() && group->pass() > 0)
		{
			double z = std::max(group->origin() - group->pass(), group->depth());
			while (z > group->depth() && passes < 100000)
			{
				z = std::max(z - group->pass(), group->depth());
				passes++;
			}
		}
		// in the order of the operation, not of the selection
		for (Toolpath* t : group->toolpaths())
		{
			if (std::find(toolpaths.begin(), toolpaths.end(), t) == toolpaths.end() || t->type() == GraphicType::CamDrill || t->type() == GraphicType::CamMoveTo)
				continue;
			double length = 0, travel = 0;
			bool started = false;
			glm::dvec2 last(0);
			for (Curve& curve : t->coordinates())
			{
				if (curve.size() < 2)
					continue;
				length += open_length(curve);
				if (started)
					travel += glm::distance(last, curve.front().point);
				last = curve.back().point;
				started = true;
			}
			info.toolpaths++;
			info.cut_pass += length;
			info.cut += length * passes;
			info.travel += travel * passes;
			info.passes = std::max(info.passes, passes);
			if (group->feed() > 0)
				info.minutes += length * passes / group->feed();
		}
	}
	_selection_info = info;
}

void ModCad::draw_selection_info()
{
	if (!config.show_measures)
		return;
	const std::vector<Graphic*>& selected = _document->selected();

	// a big selection is only measured when it is asked: reading all its segments again and again would slow the display
	size_t weight = 0;
	for (Graphic* g : selected)
		weight += g->type() == GraphicType::Group ? ((Group*)g)->toolpaths().size() * 100 : 1;
	const bool changed = _selection_measured != selected;
	const bool heavy = weight > 3000;

	// the place of the first display: at the right of the drawing, then where the user left it
	ImGui::SetNextWindowPos(ImVec2(_width - 360.0f, 110.0f), ImGuiCond_FirstUseEver);
	// a minimum size: the title stays readable when there is nothing to measure
	ImGui::SetNextWindowSizeConstraints(ImVec2(260.0f, 70.0f), ImVec2(FLT_MAX, FLT_MAX));
	if (ImGui::Begin((Lang::t("SEL_INFO") + "###MEASURES").c_str(), &config.show_measures, ImGuiWindowFlags_AlwaysAutoResize))
	{
		if (changed && heavy)
		{
			_selection_info = SelectionInfo();
			_selection_measured.clear();
		}
		bool measure = false;
		if (!heavy)
			measure = changed || ImGui::GetTime() - _selection_time > 0.5;
		else if (ImGui::Button(Lang::l("SEL_COMPUTE"), ImVec2(-FLT_MIN, 0)))
			measure = true;
		if (measure)
		{
			selection_measure();
			_selection_measured = selected;
			_selection_time = ImGui::GetTime();
		}

		const SelectionInfo& info = _selection_info;
		// nothing selected, or only things without measure (a layer, an empty operation)
		const bool measured = !selected.empty() && _selection_measured == selected;
		if (selected.empty() || (measured && info.shapes == 0 && info.toolpaths == 0))
			ImGui::TextUnformatted(Lang::l("SEL_NONE"));
		else if (measured && ImGui::BeginTable("##SELECTION_INFO", 2, ImGuiTableFlags_SizingFixedFit))
		{
			auto row = [](const char* key, const char* format, auto... values)
			{
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::TextUnformatted(Lang::l(key));
				ImGui::TableSetColumnIndex(1);
				ImGui::Text(format, values...);
			};
			if (info.shapes > 0)
			{
				row("SEL_SHAPES", "%d", info.shapes);
				row("SEL_LENGTH", "%.3f", info.length);
				if (info.box)
					row("SEL_BOX", "%.3f x %.3f", info.high.x - info.low.x, info.high.y - info.low.y);
			}
			if (info.toolpaths > 0)
			{
				row("SEL_TOOLPATHS", "%d", info.toolpaths);
				row("SEL_CUT_PASS", "%.1f", info.cut_pass);
				row("SEL_PASSES", "%d", info.passes);
				row("SEL_CUT_TOTAL", "%.1f", info.cut);
				row("SEL_TRAVEL", "%.1f", info.travel);
				const int seconds = (int)(info.minutes * 60 + 0.5);
				row("SEL_TIME", "%d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
			}
			ImGui::EndTable();
		}
	}
	ImGui::End();
}

void ModCad::draw_machine()
{
	if (_document == nullptr || !_document->has_machine() || _camera->width() <= 0)
		return;
	const Machine& machine = _document->machine();
	glm::dvec2 low, high;
	machine.area(low, high);

	// the coordinates of the drawing in the window: the area of the drawing starts at (_left, _top)
	const float scale = _camera->scale();
	auto screen = [&](glm::dvec2 p) { return ImVec2((float)(_left + _camera->xcenter() + p.x * scale), (float)(_top + _camera->ycenter() - p.y * scale)); };
	ImDrawList* list = ImGui::GetBackgroundDrawList();

	// a shape out of the area makes the outline red: the machine can not reach it
	bool outside = false;
	for (Layer* l : _document->layers())
	{
		if (!l->visible() || outside)
			continue;
		for (Shape* s : l->shapes())
		{
			glm::dvec2 box_low, box_high;
			if (!shape_box(s, box_low, box_high))
				continue;
			// the box of a line which is straight is a little wider than the line (the precision of the mouse): the tolerance is that width
			const double tolerance = Shape::precision * 2.0f;
			if (box_low.x < low.x - tolerance || box_high.x > high.x + tolerance || box_low.y < low.y - tolerance || box_high.y > high.y + tolerance)
			{
				outside = true;
				break;
			}
		}
	}

	// the top left corner and the bottom right one on the screen (Y goes the other way than on the drawing): ImGui draws nothing
	// when they are swapped
	ImVec2 a = screen(glm::dvec2(low.x, high.y)), b = screen(glm::dvec2(high.x, low.y));
	list->AddRectFilled(a, b, IM_COL32(255, 255, 255, 12));
	list->AddRect(a, b, outside ? IM_COL32(255, 70, 60, 230) : IM_COL32(230, 200, 80, 170), 0.0f, 2.0f);
	if (outside)
		list->AddText(ImVec2((std::min)(a.x, b.x) + 6, (std::min)(a.y, b.y) + 4), IM_COL32(255, 90, 80, 255), Lang::l("MACHINE_OUTSIDE"));

	// the zero of the machine, and the directions of X and Y as the operator sees them (reversed axes point to the other side)
	ImVec2 zero = screen(glm::dvec2(0, 0));
	const float length = 46.0f, head = 7.0f;
	auto arrow = [&](glm::dvec2 direction, ImU32 color, const char* name)
	{
		// screen directions: Y goes up on the screen
		ImVec2 d((float)direction.x, (float)-direction.y);
		ImVec2 tip(zero.x + d.x * length, zero.y + d.y * length);
		list->AddLine(zero, tip, color, 2.0f);
		ImVec2 n(-d.y, d.x);
		list->AddTriangleFilled(tip, ImVec2(tip.x - d.x * head + n.x * head * 0.5f, tip.y - d.y * head + n.y * head * 0.5f),
			ImVec2(tip.x - d.x * head - n.x * head * 0.5f, tip.y - d.y * head - n.y * head * 0.5f), color);
		list->AddText(ImVec2(tip.x + d.x * 8 - 4, tip.y + d.y * 8 - 7), color, name);
	};
	arrow(glm::dvec2(machine.invert_x ? -1.0f : 1.0f, 0.0f), IM_COL32(255, 90, 80, 255), "X");
	arrow(glm::dvec2(0.0f, machine.invert_y ? -1.0f : 1.0f), IM_COL32(100, 220, 110, 255), "Y");
	list->AddCircleFilled(zero, 4.0f, IM_COL32(255, 255, 255, 255));
}

void ModCad::fit_view()
{
	if (_camera->width() <= 0 || _camera->height() <= 0)
		return;

	// the box of the shapes of the visible layers
	const float inf = std::numeric_limits<float>::max();
	float min_x = inf, min_y = inf, max_x = -inf, max_y = -inf;
	for (Layer* l : _document->layers())
	{
		if (!l->visible())
			continue;
		for (Shape* s : l->shapes())
		{
			glm::dvec2 box_low, box_high;
			if (!shape_box(s, box_low, box_high))
				continue;
			min_x = (std::min)(min_x, (float)box_low.x); max_x = (std::max)(max_x, (float)box_high.x);
			min_y = (std::min)(min_y, (float)box_low.y); max_y = (std::max)(max_y, (float)box_high.y);
		}
	}

	// the table of the machine is part of what is shown (it is the frame of the drawing)
	if (_document->has_machine())
	{
		glm::dvec2 low, high;
		_document->machine().area(low, high);
		min_x = (std::min)(min_x, (float)low.x); min_y = (std::min)(min_y, (float)low.y);
		max_x = (std::max)(max_x, (float)high.x); max_y = (std::max)(max_y, (float)high.y);
	}

	float scale = 1.0f;
	glm::dvec2 middle(0.0f);
	if (min_x <= max_x && min_y <= max_y)
	{
		middle = glm::dvec2((min_x + max_x) / 2, (min_y + max_y) / 2);
		// a margin around the drawing; a drawing without width or height (a point, a horizontal line) is fitted by the other side
		const float margin = 1.12f;
		float sx = (max_x - min_x) > 1e-6f ? _camera->width() / ((max_x - min_x) * margin) : inf;
		float sy = (max_y - min_y) > 1e-6f ? _camera->height() / ((max_y - min_y) * margin) : inf;
		scale = (std::min)(sx, sy);
		if (scale == inf || scale <= 0.0f)
			scale = 1.0f;
	}
	// the zoom steps of the wheel are a factor of 1.1: the nearest step is kept for the wheel and for the file
	int steps = (int)std::lround(std::log(scale) / std::log(1.1f));
	_camera->view(scale, steps, middle);
	view_changed();
}

void ModCad::display(float left, float top, float width, float height)
{

	Module::display(left, top, width, height);

	// the drawing area can end above a docked panel: the viewport starts at the bottom of the window
	_render->set_bottom((std::max)(0.0f, _window->height() - top - height));
	_render->set_size(width, height);
	_camera->set_size(width, height);

	if (_view_pending)
		apply_view();

	if ( !_initialized )
	{ 
		_initialized = true;
		_camera->center();
	}

	updateAxe();
	updateGrid();
}

/// ***************************************************************************************************
///
///                                         MOUSE
///
/// ***************************************************************************************************
void ModCad::left_button_down() {
	_left_down = true;
	_camera->mouseLeftDown();
	_left_mouse_pos = _last_mouse_pos;
	_left_mouse_mag = _magnet_point;

	// a double click is two clicks close in time and in position
	double now = glfwGetTime();
	glm::dvec2 screen(_camera->xpos(), _camera->ypos());
	_double_click = now - _last_click_time < 0.4 && glm::distance(screen, _last_click_screen) < 8.0f;
	_last_click_time = now;
	_last_click_screen = screen;

	// the curve a text must follow is chosen by a click on it, a click elsewhere cancels
	if (_link_text != nullptr)
	{
		Text* text = _link_text;
		_link_text = nullptr;
		if (_shape_hovered != nullptr && _shape_hovered != (Shape*)text && _shape_hovered->type() != GraphicType::Text)
		{
			link_text(text, _shape_hovered);
			_link_done = true;
		}
		return;
	}

	if (_cad_creation == GraphicType::None && _shape_hovered != nullptr)
	{
		if (_shape_hovered->type() == GraphicType::Point)
			_left_mouse_mag = ((Point*)_shape_hovered)->p1();
		else {
			auto a = _shape_hovered->anchor(_magnet_point);
			if (a != nullptr)
				_left_mouse_mag = a->point();
		}
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////
	// if we are constructing a new shape
	if (_cad_creation == GraphicType::CadExtend)
	{
		cad_extend(_last_mouse_pos);
	}
	else if (_cad_creation == GraphicType::CadCut)
	{
		cad_cut(_last_mouse_pos, _magnet_point);
	}
	else if (_cad_creation == GraphicType::CadRectangle)
	{
		// the point is taken, the sizes are asked: another click while the window is open moves the corner
		_rectangle_corner = _magnet_point;
		_display_rectangle = true;
	}
	else if (_cad_creation != GraphicType::None && _cad_creation != GraphicType::CadSymmetry && _cad_creation != GraphicType::CadRotation)
	{
		if (_construction_shape != nullptr)	// if true then new shape is fully constructed
		{
			if (_double_click && _construction_shape->type() == GraphicType::Polyline && ((Polyline*)_construction_shape)->mode() != PolylineMode::Bezier)
			{
				// double click: the polyline is validated and ends at the point of the first click. The second click, which
				// is a little moved, is ignored. With less than two points placed there is nothing to validate
				{
						// (the first click of the double click may have placed a point on the previous one)
						((Polyline*)_construction_shape)->remove_repeated_last();
					}
					if (((Polyline*)_construction_shape)->points().size() > 2)
					construct_shape();
				_last_click_time = 0;
			}
			else if (_double_click && line_in_progress())
			{
				// double click: the chain of segments ends. The second click, which is a little moved, is ignored
				restart_line();
				_last_click_time = 0;
			}
			else if (line_in_progress() && glm::distance(((Line*)_construction_shape)->p1(), _magnet_point) < 0.0001f)
			{
				// a click on the start of the segment would make a segment of length zero
			}
			else if (_construction_shape->type() == GraphicType::Polyline && ((Polyline*)_construction_shape)->mode() != PolylineMode::Bezier && polyline_click_repeated())
				{
					// a click on the last placed point would add the same point twice
				}
				else if (_construction_shape->point(_magnet_point))
			{
				construct_shape();
				// depending on shape type, we may start another one of same type
				if (_construction_shape != nullptr && _construction_shape->type() == GraphicType::Polyline && ((Polyline*)_construction_shape)->mode() != PolylineMode::Bezier)
					_construction_shape->point(_magnet_point);
				else if (_construction_shape != nullptr && _construction_shape->type() == GraphicType::Line)
					_construction_shape->point(_magnet_point);	// the next segment starts where the previous one ends
			}
		}
		else if (_cad_creation == GraphicType::CadOrigin)
			cad_origin();
		else if (_cad_creation == GraphicType::CamMoveTo)
			cam_moveto();
		else if (_cad_creation == GraphicType::CamDrill)
			cam_drill();
	}
	else if (_double_click && _cad_creation == GraphicType::None && _shape_hovered != nullptr && _shape_hovered->anchor(_magnet_point) == nullptr)
	{
		// a double click on a shape takes its whole contour (added to the selection with Ctrl)
		_document->select(_shape_hovered);
		select_contour();
		_shape_hovered->modification(nullptr);
		_last_click_time = 0;
	}
	else
	{
		// the anchor under the mouse is found before the unselection: some anchors are only taken on a selected shape
		Anchor* pressed = _shape_hovered != nullptr ? _shape_hovered->anchor(_magnet_point) : nullptr;

		// if controle and shift keys are not pressed, we unselect everything
		if (!_ctrl && !_shift)
			_document->unselect_all();

		// if the mouse is over a shape, we select it if shift key is not pressed, otherwise we unselect it
		if (_shape_hovered != nullptr)
		{
			// if mouse is over an anchor, we do not change
			Anchor* a = pressed;
			if (a == nullptr)
			{
				if (_shift)
					_document->unselect(_shape_hovered);
				else
					_document->select(_shape_hovered);
			}
			else if (!_ctrl && !_shift)
				_document->select(_shape_hovered);

			_shape_hovered->modification(a);

			if (a != nullptr && _shape_hovered->type() == GraphicType::Text && ((Text*)_shape_hovered)->reference() != -1)
				_disable_magnet = true;
		}
	}
}

void ModCad::left_button_up() {
	_left_down = false;
	_start_moving = false;
	_camera->mouseLeftUp();
	_mode_selection = false;
	_magnet_shapes.clear();
	bool moved = _modification_started;
	_modification_started = false;
	// the click which chose the curve of a text: the text, selected by the link, stays selected
	bool link_done = _link_done;
	_link_done = false;
	// the click which placed a text ended the creation: releasing the button must not select again (it would unselect the new text)
	bool creation_done = _creation_done;
	_creation_done = false;

	// the shapes have been moved or modified: the texts follow their curves
	if (moved)
		refresh_texts();

	if (!link_done && !creation_done && (_cad_creation == GraphicType::None || _cad_creation == GraphicType::CadSymmetry))
	{
		std::vector<Shape*> selection;
		// cursor is not over a shape, so we are looking for every shapes inside the region
		// described from _left_mous_pos to _last_mouse_pos
		if (_shape_hovered == nullptr)
		{
			auto left_down = glm::dvec2(glm::min(_left_mouse_pos.x, _last_mouse_pos.x), glm::max(_left_mouse_pos.y, _last_mouse_pos.y));
			auto left_up = glm::dvec2(glm::max(_left_mouse_pos.x, _last_mouse_pos.x), glm::min(_left_mouse_pos.y, _last_mouse_pos.y));
			
			for (Layer* layer : _document->layers())
			{
				// the shapes of a hidden or locked layer are not framed
				if (!layer->selectable())
					continue;
				for (Shape* shape : layer->shapes())
				{
					if (geometry::rectangle_contains(left_down, left_up, shape->topLeft(), shape->bottomRight()))
						selection.push_back(shape);
				}
			}
		}
		else // otherwise, we are dealing only with the shape under mouse
		{
			selection.push_back(_shape_hovered);
			_shape_hovered->modification(nullptr);
		}

		if (!_ctrl && !_shift && !(_document->selected().size() > 0 && _document->selected()[0]->toolpath()))
			_document->unselect_all();

		for (Shape* s : selection)
		{
			if (_shift)
				_document->unselect(s);
			else
				_document->select(s);
		}
	}

	_magnet_point = _magnet_point_v = _magnet_point_h = _last_mouse_pos;
	_disable_magnet = false;
}

void ModCad::mouseMouve(double x_pos, double y_pos)
{
	_camera->mouseMove((float)x_pos - _left, (float)y_pos - _top);
	auto previous_mouse_pos = _last_mouse_pos;

	// hold the last mouse position with camera scale applied
	_last_mouse_pos = _camera->getPosition(_camera->xpos(), _camera->ypos());

	// screen clipping coordinates
	auto top_left = _camera->getPosition(0.0f, 0.0f);
	auto bottom_right = _camera->getPosition((float)_render->width(), (float)_render->height());

	if (_right_down)
	{
		updateAxe();
		updateGrid();
		updateMagnet();
	}

	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Magnet computation
	// tested points are magnets() points returned from shapes stored in _magnet_shapes list
	// _magnet_shapes list is filled when the mouse passes over a shape when
	// we modify, move or create a shape - see _left_down section in this method
	// _magnet_point_v will store the vertical coordinates
	// _magnet_point_h will store the horizontal coordinates
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

	_magnet_point = _magnet_point_v = _magnet_point_h = _last_mouse_pos;
	// no magnet with the extend tool: the cursor must stay on the shape to prolong, not jump to its end or center points
	if (!_disable_magnet && (_left_down || (_cad_creation != GraphicType::None && _cad_creation != GraphicType::CadSymmetry && _cad_creation != GraphicType::CadExtend)))
	{
		if (!_mode_selection)
		{
			///
			auto itl = _document->layers().rbegin();
			bool end_loop = false;
			while (!end_loop && itl != _document->layers().rend())
			{
				auto its = (*itl)->shapes().rbegin();
				while (!end_loop && its != (*itl)->shapes().rend())
				{
					if ((*its)->bounds().contains(_last_mouse_pos))
					{
						if ((*its)->is_over(_last_mouse_pos))
						{
							if (std::find(_magnet_shapes.begin(), _magnet_shapes.end(), *its) == _magnet_shapes.end())
								_magnet_shapes.push_back(*its);
							end_loop = true;
						}
					}
					++its;
				}
				++itl;
			}
		}

		std::vector<glm::dvec2> magnets;

		if (config.use_grid)
		{
			float inc_grid = config.inc_grid;
			if (inc_grid != 0)
			{
				auto cx = ((int)(_last_mouse_pos.x / inc_grid)) * inc_grid;
				if (cx > _last_mouse_pos.x)
					cx -= inc_grid;
				auto cy = ((int)(_last_mouse_pos.y / inc_grid)) * inc_grid;
				if (cy > _last_mouse_pos.y)
					cy -= inc_grid;
				// (cx;cy) represents the ref_point on the grid which is on the bottom_left corner of _last_mouse_pos, so we need to include the four points around
				magnets.push_back(glm::dvec2(cx, cy));
				magnets.push_back(glm::dvec2(cx + inc_grid, cy));
				magnets.push_back(glm::dvec2(cx + inc_grid, cy + inc_grid));
				magnets.push_back(glm::dvec2(cx, cy + inc_grid));
			}
		}
		else
		{
			magnets.push_back(glm::dvec2(0.0f, 0.0f)); // origin
			for (Shape* ms : _magnet_shapes)
			{
				auto p = ms->magnets();
				magnets.insert(magnets.end(), p.begin(), p.end());
			}

			if (_construction_shape != nullptr && _construction_shape->magnets().size() > 0)
			{
				auto points = _construction_shape->magnets();
				magnets.insert(magnets.end(), points.begin(), points.end());
			}
		}

		// now that we have candidates, we test
		double precision = 2 * PRECISION / _camera->scale(), d_v, d_h, v, h, p_v = _last_mouse_pos.y, p_h = _last_mouse_pos.x;
		v = h = d_v = d_h = std::numeric_limits<float>::max();
		
		for (auto m : magnets)
		{
			auto dh = glm::abs(m.x - _last_mouse_pos.x);
			auto dv = glm::abs(m.y - _last_mouse_pos.y);

			if (dh < precision) // if the distance between _last_mouse_pos.x and m.x is less than precision, we deal with x
			{
				if (dh < d_h) // if the distance is less than previous detection, we use this magnet ref_point
				{
					d_h = dh;
					p_h = m.x;
					_magnet_point_h = m;
				}
				if (dv < v)	// if the y distance is less than previous y position, we use this y coordinate
				{
					v = dv;
					_magnet_point_h.y = m.y;
				}
			}
			if (dv < precision) // same for vertical magnet
			{
				if (dv < d_v)
				{
					d_v = dv;
					p_v = m.y;
					_magnet_point_v = m;
				}
				if (dh < h)
				{
					h = dh;
					_magnet_point_v.x = m.x;
				}
			}
		}

		_magnet_point = glm::dvec2(p_h, p_v);
	}


	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// End of magnet part
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

	if (_cad_creation != GraphicType::None && _cad_creation != GraphicType::CadSymmetry && _cad_creation != GraphicType::CadRotation)
	{
		// we can be in CONSTRUCTION
		if (_construction_shape != nullptr)
			_construction_shape->move(_magnet_point);

		if (_cad_creation == GraphicType::CadExtend)
			extend_preview(_last_mouse_pos);

		updateMagnet();
	}
	// left button is up, so we are detecting if the mouse is over a shape
	else if (!_left_down)
	{
		// the shape under the mouse is the closest one: with tight segments, the first one within the precision is often not the
		// one which is aimed at
		Shape* found = nullptr;

		// an anchor of the single selected shape has the priority, so it can still be dragged when other shapes are close
		if (_document->selected().size() == 1 && _document->selected()[0]->shape())
		{
			auto shape = (Shape*)_document->selected()[0];
			if (shape->anchor(_last_mouse_pos) != nullptr)
				found = shape;
		}

		if (found == nullptr)
		{
			double best = FLT_MAX;
			double current = FLT_MAX;
			// from the top: at equal distance the shape which is above is kept
			for (auto itl = _document->layers().rbegin(); itl != _document->layers().rend(); ++itl)
			{
				// the shapes of a hidden or locked layer are not hovered
				if (!(*itl)->selectable())
					continue;
				for (auto its = (*itl)->shapes().rbegin(); its != (*itl)->shapes().rend(); ++its)
				{
					if (!(*its)->bounds().offset(Shape::precision).contains(_last_mouse_pos) || !(*its)->is_over(_last_mouse_pos))
						continue;
					const double d = (*its)->distance(_last_mouse_pos);
					if (*its == _shape_hovered)
						current = d;
					if (found == nullptr || d < best)
					{
						found = *its;
						best = d;
					}
				}
			}
			// at almost the same distance (a shared end for instance) the hovered shape does not change: no flickering
			if (current < FLT_MAX && current <= best + Shape::precision * 0.1f)
				found = _shape_hovered;
		}

		if (_shape_hovered != nullptr && _shape_hovered != found)
		{
			_shape_hovered->anchor(_last_mouse_pos);	// its anchors are no longer highlighted
			_shape_hovered->over(false);
		}
		_shape_hovered = found;
		if (_shape_hovered != nullptr)
			_shape_hovered->anchor(_last_mouse_pos);

		if (_shape_hovered != nullptr)
			_shape_hovered->over(true);
		hover_block();
	}
	// left button is down, we are in the following mode : selection, multiple selection, modification, move, construction
	else
	{
		if (_shape_hovered != nullptr)
		{
			// _start_moving is used to avoid micro-displacements
			if (!_start_moving)
			{
				_start_moving = geometry::distance(_left_mouse_pos, _last_mouse_pos) > 1;
				if (_start_moving)
					previous_mouse_pos = _left_mouse_pos; // as the shapes/anchors are not yet moved, we set the start coordinates to _left_mouse_pos to have the correct coordinates diff
			}
			if (_start_moving)
			{
				std::string modify;
				auto a = _shape_hovered->modification();
				// mouse over an anchor so the shape is in modification mode
				// otherwise the shape is in moving mode
				if (a != nullptr && is_locked(_shape_hovered))
				{
					// the shape is on a locked layer: its anchors can not be moved
				}
				else if (a != nullptr)
				{
					if (!_modification_started)	modify = _shape_hovered->write(); // for history modification record, stores original value

					_shape_hovered->move(_magnet_point);	// processing shape modification from anchor
				}
				else
				{
					auto diff = _last_mouse_pos - previous_mouse_pos;
					auto m = glm::translate(glm::vec3(diff.x, diff.y, 1.0f));
					for (Graphic* g : _document->selected())
					{
						if (g->shape() && !is_locked((Shape*)g))
						{
							if (!_modification_started)
								modify += ((Shape*)g)->write() + "\n"; // for history modification record, stores original value

							if (((Shape*)g)->type() == GraphicType::Text && ((Text*)g)->reference() != -1)
								((Shape*)g)->move(_last_mouse_pos); // processing shape move
							else
								((Shape*)g)->transform(m); // processing shape move
						}
					}
				}
				updateMagnet();

				if (!_modification_started)
				{
					_modification_started = true;
					if (!modify.empty())
						History::undo(HistoryActionType::Modify, modify);
				}
			}
		}
		else // selection mode
			updateSelection();
	}

	updateCursor();
}

bool ModCad::polyline_in_progress()
{
	return _cad_creation == GraphicType::Polyline && _construction_shape != nullptr && _construction_shape->type() == GraphicType::Polyline &&
		((Polyline*)_construction_shape)->mode() != PolylineMode::Bezier && ((Polyline*)_construction_shape)->points().size() > 2;
}

// true while a chain of segments is being drawn and the start of the next segment is placed
bool ModCad::line_in_progress()
{
	return _cad_creation == GraphicType::Line && _construction_shape != nullptr && _construction_shape->type() == GraphicType::Line &&
		((Line*)_construction_shape)->p1() != geometry::vec2_empty;
}

// drops the segment which is being drawn and starts again with no point placed
void ModCad::restart_line()
{
	delete _construction_shape;
	_construction_shape = new Line(_render);
}

// called when left button is down
void ModCad::right_button_down() {
	_right_down = true;
	_camera->mouseRightDown();
	_right_down_screen = glm::dvec2(_camera->xpos(), _camera->ypos());
	_mode_selection = false;
	// a polyline or a chain of segments which is being drawn is not cancelled: the right button ends it (see right_button_up)
	if (_cad_creation != GraphicType::None && _construction_shape != nullptr && !polyline_in_progress() && !line_in_progress())
	{
		delete _construction_shape;
		_construction_shape = nullptr;
		_cad_creation = GraphicType::None;
		reset_display_boxes();
		unselect();
	}
}

// called when left button is down
void ModCad::right_button_up() {
	_right_down = false;

	if (polyline_in_progress() || line_in_progress())
	{
		// a click of the right button validates the polyline, or ends the chain of segments (the segment which is being drawn
		// is dropped). The tool stays active, a second right click ends it. If the mouse moved, it was a move of the view:
		// the drawing goes on
		_camera->mouseRightUp();
		if (glm::distance(glm::dvec2(_camera->xpos(), _camera->ypos()), _right_down_screen) < 4.0f)
		{
			if (polyline_in_progress())
				construct_shape();
			else
				restart_line();
		}
		updateCursor();
		_magnet_shapes.clear();
		return;
	}

	_cad_creation = GraphicType::None;
	reset_display_boxes();
	_camera->mouseRightUp();
	updateCursor();
	_magnet_shapes.clear();
}

void ModCad::scroll(double xdelta, double ydelta)
{
	_camera->mouseWheel((float)xdelta, (float)ydelta);

	// we set the new pixel dependent precision factor for mouse detection
	Shape::precision = PRECISION / _camera->scale();

	updateAxe();
	updateCursor();
	updateGrid();

	for (auto l : _document->layers())
		l->scaled();

	for (auto g : _document->groups())
		g->scaled();
}

// all the shapes of the hovered block are drawn as hovered
void ModCad::hover_block()
{
	std::string hovered = _shape_hovered != nullptr ? _shape_hovered->block() : "";
	// the table of the blocks gives the shapes without a search in the layers
	for (const std::string& name : _document->blocks())
		for (Shape* s : _document->block_shapes(name))
			s->over(name == hovered);
}

//***************************************************************************************************
//
//                                         KEYBOARD
//
//***************************************************************************************************


void ModCad::key_pressed(int key, int scancode, int action, int mods)
{
	if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
		_link_text = nullptr;

	auto k = glfwGetKeyName(key, scancode);

	// + and - zoom (the keys of the keypad too), also while they are kept pressed; the zoom is centered on the mouse, as with the wheel
	if ((action == GLFW_PRESS || action == GLFW_REPEAT) && !_ctrl)
	{
		const bool in = key == GLFW_KEY_KP_ADD || (k != nullptr && (*k == '+' || *k == '='));
		const bool out = key == GLFW_KEY_KP_SUBTRACT || (k != nullptr && *k == '-');
		if (in || out)
		{
			scroll(0.0, in ? 1.0 : -1.0);
			return;
		}
	}

	if (action == GLFW_PRESS)
	{
		// DELETE Key pressed, deleting selected shapes
		if (key == GLFW_KEY_DELETE && _document->selected().size() > 0)
		{
			remove();
		}
		else if (key == GLFW_KEY_HOME)
		{
			fit_view();
		}
		else if (key == GLFW_KEY_SPACE ) // Space bar pressed, used for ending polyline construction
		{
			// only a polyline is validated by the space bar: a segment which has only its start would be a segment of length zero
			if (polyline_in_progress())
				construct_shape();

			config.field_space_toggled = !config.field_space_toggled;
		}
		else if (k != nullptr && *k == 'a' && _ctrl)
		{
			select_all();
		}
		else if (k != nullptr && *k == 'z' && _ctrl)
		{
			undo();
		}
		else if (k != nullptr && *k == 'y' && _ctrl)
		{
			redo();
		}
		else if (k != nullptr && *k == 'x' && _ctrl)
		{
			cut();
		}
		else if (k != nullptr && *k == 'c' && _ctrl)
		{
			copy();
		}
		else if (k != nullptr && *k == 'e' && _ctrl)
		{
			select_contour();
		}
		else if (k != nullptr && *k == 'v' && _ctrl)
		{
			paste();
		}
		// rename layer, group, shape or toolpath
		else if (key == GLFW_KEY_F1)
		{
			config.field_f1_toggled = !config.field_f1_toggled;
		}
		else if (key == GLFW_KEY_F2)
		{
			_f2 = true;
			config.field_f2_toggled = !config.field_f2_toggled;
		}
		else if (key == GLFW_KEY_F3)
		{
			config.field_f3_toggled = !config.field_f3_toggled;
		}
		else if (key == GLFW_KEY_F4)
		{
			config.field_f4_toggled = !config.field_f4_toggled;
		}
		else if (key == GLFW_KEY_F5)
		{
			config.field_f5_toggled = !config.field_f5_toggled;
		}
		else if (key == GLFW_KEY_F6)
		{
			config.field_f6_toggled = !config.field_f6_toggled;
		}
		else if (key == GLFW_KEY_F7)
		{
			config.field_f7_toggled = !config.field_f7_toggled;
		}
		else if (key == GLFW_KEY_F8)
		{
			config.field_f8_toggled = !config.field_f8_toggled;
		}
		else if (key == GLFW_KEY_F9)
		{
			config.field_f9_toggled = !config.field_f9_toggled;
		}
		// rename layer, group, shape or toolpath
		else if (key == GLFW_KEY_ESCAPE)
		{
			_f2 = false;
		}
	}

	if (action == GLFW_PRESS)
	{
		if (key == GLFW_KEY_LEFT_CONTROL || key == GLFW_KEY_RIGHT_CONTROL) // CTRL and SHIFT keys for shapes' selection
			_ctrl = true;
		else if (key == GLFW_KEY_LEFT_SHIFT || key == GLFW_KEY_RIGHT_SHIFT)
			_shift = true;
	}
	else if (action == GLFW_RELEASE)
	{
		if (key == GLFW_KEY_LEFT_CONTROL || key == GLFW_KEY_RIGHT_CONTROL)
			_ctrl = false;
		else if (key == GLFW_KEY_LEFT_SHIFT || key == GLFW_KEY_RIGHT_SHIFT)
			_shift = false;
	}
	 
}

//***************************************************************************************************
//
//                                         RENDERING/UI
//
//***************************************************************************************************



void ModCad::render_frame()
{
	// clear opengl window
	_render->clear(config.background2DColor.r, config.background2DColor.g, config.background2DColor.b, 1.0f);

	// set the projecton/modelview matrix computed by camera
	_render->use_program("vertices");
	_render->set_uniform("projection", _camera->projection());
	_render->set_uniform("modelview", _camera->modelview());
	
	// draw axes
	if (config.use_grid)
	{
		_render->set_uniform("inner_color", config.gridColor);
		_b_grid->draw(primitive::points);
	}
	_render->set_uniform("inner_color", config.axeColor);
	_b_axe->draw(primitive::lines);

	// draw document
	if (_document) 
	{
		_document->draw();
		_document->anchors();

		if (_construction_shape != nullptr)
			_construction_shape->draw();
	}

	// draw magnets or selection box
	if (!config.use_grid && (_magnet_point_v != _last_mouse_pos || _magnet_point_h != _last_mouse_pos))
	{
		_render->set_uniform("inner_color", config.decorationColor);
		_b_magnet->draw(primitive::lines);
	}

	if (!_diag_points.empty())
	{
		// a cross in a square for each problem, of a size on the screen
		float size = 8.0f / _camera->scale();
		std::vector<glm::vec3> vertices;
		for (glm::dvec2 p : _diag_points)
		{
			glm::vec3 c[4] = { { p.x - size, p.y - size, 0 }, { p.x + size, p.y - size, 0 }, { p.x + size, p.y + size, 0 }, { p.x - size, p.y + size, 0 } };
			for (int i = 0; i < 4; i++)
			{
				vertices.push_back(c[i]);
				vertices.push_back(c[(i + 1) % 4]);
			}
			vertices.push_back(c[0]);
			vertices.push_back(c[2]);
			vertices.push_back(c[1]);
			vertices.push_back(c[3]);
		}
		if (_b_diag == nullptr)
			_b_diag = _render->create_buffer(vertices);
		else
			_b_diag->flush(vertices);
		_render->set_uniform("inner_color", config.decorationColor);
		_b_diag->draw(primitive::lines);
	}

	if (_cad_creation == GraphicType::CadExtend && _extend_preview && _b_extend != nullptr)
	{
		_render->set_uniform("inner_color", config.decorationColor);
		_b_extend->draw(primitive::lines);
	}

	if (_mode_selection)
	{
		_render->set_uniform("inner_color", config.decorationColor);
		_b_selection->draw(primitive::lines);
	}

	// draw cursor
	_render->set_uniform("inner_color", config.cursorColor);
	_b_cursor->draw(primitive::lines);

}

void ModCad::render_GUI()
{
	_window->push_font("properties");

	if (ImGui::IsWindowHovered(ImGuiHoveredFlags_AnyWindow))
		ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);
	else
		ImGui::SetMouseCursor(ImGuiMouseCursor_None);

	// display the window listing layers/groups
	// properties are displayed directly by layers/shapes/groups/toolpaths
	ImGui::Begin((Lang::t("PROJECT")+"###PROJECT").c_str());
	ImGuiTabBarFlags tab_bar_flags = ImGuiTabBarFlags_None;
	if (ImGui::BeginTabBar("L&G_TAB_BAR", tab_bar_flags))
	{
		ImGuiTreeNodeFlags header_flag = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow;
		ImGuiTreeNodeFlags node_flags = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
		if (ImGui::BeginTabItem(Lang::l("LAYER")))
		{
			// the icons of the toolbars share a column counter: it must not leave the first icon on the line of the tabs
			_shortcut_column = 0;
			if (set_shortcut("BTN_ADD", ImVec2(15, 15)))
			{
				add_layer();
			}
			ImGui::SameLine();
			if (set_shortcut("BTN_REMOVE", ImVec2(15, 15)))
			{
				delete_layer();
			}
			ImGui::SameLine();
			if (set_shortcut("BTN_UP", ImVec2(15, 15)))
			{
				if (_document->selected().size() > 0 && (_document->selected()[0]->type() == GraphicType::Layer || _document->selected()[0]->shape()))
					_document->up(_document->selected()[0]);
			}
			ImGui::SameLine();
			if (set_shortcut("BTN_DOWN", ImVec2(15, 15)))
			{
				if (_document->selected().size() > 0 && (_document->selected()[0]->type() == GraphicType::Layer || _document->selected()[0]->shape()))
					_document->down(_document->selected()[0]);
			}

			_tree_order.clear();
			for (Layer* l : _document->layers())
			{
				// Layer name is displayed if not in edition mode (F2 pressed)
				ImGuiTreeNodeFlags hflags = header_flag;
				std::string name = l->name();
				if (l->selected())
				{
					if (_f2) // F2 is pressed, we edit the name
						name = "##LAYER_NAME_" + l->name();
					else
						hflags |= ImGuiTreeNodeFlags_Selected; // otherwise we display node as selected
				}
				// a locked layer is marked in the list (the id of the node stays the name of the layer)
				if (l->locked() && !(l->selected() && _f2))
					name = l->name() + " (" + Lang::t("LOCKED") + ")###" + l->name();

				if (_collapse_layers)
					ImGui::SetNextItemOpen(false, ImGuiCond_Always);
				bool layer_open = ImGui::TreeNodeEx(name.c_str(), hflags);
				_tree_order.push_back(l);
				if (layer_open)
				{
					if (ImGui::IsItemClicked())
						tree_select(l);

					// if F2 key pressed, display InputText instead
					if (_f2 && l->selected())
					{
						ImGui::SameLine();
						char input[20];
						sprintf_s(input, "%s", l->name().c_str());
						ImGui::SetKeyboardFocusHere();
						if (ImGui::InputText("##_F2_INPUT", input, 20 * sizeof(char), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll))
						{
							l->name(input);
							for (Shape* s : l->shapes())
								s->parent(input);
							_f2 = false;
						}
					}
					ImGui::TreePop(); // we close tree to keep shapes on the same left position, not really a tree but more a list showned
					
					// the shapes of a block are not listed: the block is, once, after the free shapes of the layer of its first shape
					std::vector<std::string> listed;
					for (Shape* s : l->shapes())
					{
						if (!s->block().empty())
						{
							// the block is listed once, under the layer of its first shape (the table gives the shapes in the order of the layers)
							if (_document->block_shapes(s->block()).front()->parent() != l->name())
								continue;
							if (std::find(listed.begin(), listed.end(), s->block()) != listed.end())
								continue;
							listed.push_back(s->block());
							ImGuiTreeNodeFlags bflags = node_flags;
							std::string block = s->block();
							std::string shown = "[" + block + "] (" + std::to_string(_document->block_shapes(block).size()) + ")###BLOCK_" + block;
							if (s->selected())
							{
								if (_f2)
									shown = "##BLOCK_NAME_" + block;
								else
									bflags |= ImGuiTreeNodeFlags_Selected;
							}
							if (ImGui::TreeNodeEx(shown.c_str(), bflags))
							{
								_tree_order.push_back(s);
								if (ImGui::IsItemClicked())
									tree_select(s);
								if (_f2 && s->selected())
								{
									ImGui::SameLine();
									char input[20];
									sprintf_s(input, "%s", block.c_str());
									ImGui::SetKeyboardFocusHere();
									if (ImGui::InputText("##_F2_INPUT", input, 20 * sizeof(char), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll))
									{
										std::string renamed = input;
										if (!renamed.empty() && renamed != block)
										{
											renamed = _document->unique_block(renamed);
											// a copy: block_set changes the table of the blocks while the shapes are visited
											std::vector<Shape*> members = _document->block_shapes(block);
											History::begin_undo_record();
											for (Shape* m : members)
											{
												History::undo(HistoryActionType::Modify, m->write());
												_document->block_set(m, renamed);
											}
											History::end_undo_record();
										}
										_f2 = false;
									}
								}
							}
							continue;
						}
						ImGuiTreeNodeFlags nflags = node_flags;
						std::string name = s->name();
						if (s->selected())
						{
							if (_f2) // name edition, else treenode name
								name = "##SHAPE_NAME_" + s->name();
							else
								nflags |= ImGuiTreeNodeFlags_Selected;
						}
						if (ImGui::TreeNodeEx(name.c_str(), nflags))
						{
							_tree_order.push_back(s);
							if (ImGui::IsItemClicked())
								tree_select(s);

							// if F2 key pressed, display InputText instead
							if (_f2 && s->selected())
							{
								ImGui::SameLine();
								char input[20];
								sprintf_s(input, "%s", s->name().c_str());
								ImGui::SetKeyboardFocusHere();
								if (ImGui::InputText("##_F2_INPUT", input, 20 * sizeof(char), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll))
								{
									s->name(input);
									_f2 = false;
								}
							}
						}
					}
				}
			}
			_collapse_layers = false;
			tree_range();
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem(Lang::l("GROUP"), 0, _tab_flags))
		{
			// the icons of the toolbars share a column counter: it must not leave the first icon on the line of the tabs
			_shortcut_column = 0;
			if (set_shortcut("BTN_ADD", ImVec2(15,15)))
			{
				add_group();
			}
			ImGui::SameLine();
			if (set_shortcut("BTN_REMOVE", ImVec2(15, 15)))
			{
				delete_group();
			}
			ImGui::SameLine();
			if (set_shortcut("BTN_UP", ImVec2(15, 15)))
			{
				if (_document->selected().size() > 0 && (_document->selected()[0]->type() == GraphicType::Group || _document->selected()[0]->toolpath()))
					_document->up(_document->selected()[0]);
			}
			ImGui::SameLine();
			if (set_shortcut("BTN_DOWN", ImVec2(15, 15)))
			{
				if (_document->selected().size() > 0 && (_document->selected()[0]->type() == GraphicType::Group || _document->selected()[0]->toolpath()))
					_document->down(_document->selected()[0]);
			}

			_tab_flags = 0;
			_tree_order.clear();
			for (Group* g : _document->groups())
			{
				// Group name is displayed if not in edition mode (F2 pressed)
				ImGuiTreeNodeFlags hflags = header_flag;
				std::string name = g->name();
				if (g->selected())
				{
					if (_f2) // F2 is pressed, we edit the name
						name = "##GROUP_NAME_" + g->name();
					else
						hflags |= ImGuiTreeNodeFlags_Selected; // otherwise we display node as selected

				}
	
				bool group_open = ImGui::TreeNodeEx(name.c_str(), hflags);
				_tree_order.push_back(g);
				if (group_open)
				{
					if (ImGui::IsItemClicked())
						tree_select(g);

					// if F2 key pressed, display InputText instead
					if (_f2 && g->selected())
					{
						ImGui::SameLine();
						char input[20];
						sprintf_s(input, "%s", g->name().c_str());
						ImGui::SetKeyboardFocusHere();
						if (ImGui::InputText("##_F2_INPUT", input, 20 * sizeof(char), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll))
						{
							g->name(input);
							for (Toolpath* t : g->toolpaths())
								t->parent(input);
							_f2 = false;
						}
					}
					ImGui::TreePop(); // we close tree to keep shapes on the same left position, not really a tree but more a list showned
					
					for (Toolpath* t : g->toolpaths())
					{
						ImGuiTreeNodeFlags nflags = node_flags;
						// two toolpaths can have the same name (a file written by an older version): the identifier of the line is its own
						const std::string identifier = "##TOOLPATH_" + std::to_string((uintptr_t)t);
						std::string name = t->name() + identifier;
						if (t->selected())
						{
							if (_f2) // name edition, else treenode name
								name = "##TOOLPATH_NAME_" + t->name() + identifier;
							else
								nflags |= ImGuiTreeNodeFlags_Selected;
						}
						if (ImGui::TreeNodeEx(name.c_str(), nflags))
						{
							_tree_order.push_back(t);
							if (ImGui::IsItemClicked())
								tree_select(t);

							// if F2 key pressed, display InputText instead
							if (_f2 && t->selected())
							{
								ImGui::SameLine();
								char input[20];
								sprintf_s(input, "%s", t->name().c_str());
								ImGui::SetKeyboardFocusHere();
								if (ImGui::InputText("##_F2_INPUT", input, 20 * sizeof(char), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll))
								{
									t->name(input);
									_f2 = false;
								}
							}
						}
					}
				}
			}
			tree_range();
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
	}
	ImGui::End();

	if (_document->selected().size() == 0)
	{
		ImGui::Begin("###OBJECT");
		ImGui::End();
	}

	// display of the toolpaths, at the top center of the drawing, on the line of the first icon of the right column: all of them at once
	// (the icon is the state), the machining direction and the starts (options of the preferences, the decorations are drawn again when
	// they change), and the computation of all the toolpaths again
	{
		// a button is the icon and its frame (1 pixel on each side); the window adds its padding
		const float size = 20.0f, space = ImGui::GetStyle().ItemSpacing.x;
		const ImVec2 pad = ImGui::GetStyle().WindowPadding;
		// the link of a text to a curve: one more icon when a single text is selected, checked when the text is linked
		Text* linkable = _document->selected().size() == 1 && _document->selected()[0]->type() == GraphicType::Text ? (Text*)_document->selected()[0] : nullptr;
		const int icons = linkable != nullptr ? 7 : 6;
		const float box_w = icons * (size + 2) + (icons - 1) * space + 2 * pad.x, box_h = size + 2 + 2 * pad.y;
		ImGui::SetNextWindowPos(ImVec2((_width - box_w) / 2, 60.0f));
		ImGui::SetNextWindowSize(ImVec2(box_w, box_h));
		ImGui::Begin("###CAM_DISPLAY", 0, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoResize);
		_shortcut_column = 0;
		// the view: the whole drawing in the drawing area (also the key Home)
		if (set_shortcut("CAD_FIT", ImVec2(size, size)))
			fit_view();
		ImGui::SameLine();
		if (set_shortcut(_document->show_toolpaths() ? "CAM_TOOLPATHS_VISIBLE" : "CAM_TOOLPATHS_HIDDEN", ImVec2(size, size)))
			_document->show_toolpaths(!_document->show_toolpaths());
		ImGui::SameLine();
		if (set_shortcut("CAM_SHOW_DIRECTION", ImVec2(size, size), config.show_cam_arrow))
		{
			config.show_cam_arrow = !config.show_cam_arrow;
			for (Group* g : _document->groups())
				g->scaled();
		}
		ImGui::SameLine();
		if (set_shortcut("CAM_SHOW_START", ImVec2(size, size), config.show_cam_start))
		{
			config.show_cam_start = !config.show_cam_start;
			for (Group* g : _document->groups())
				g->scaled();
		}
		ImGui::SameLine();
		if (set_shortcut("CAM_REFRESH", ImVec2(size, size)))
			cam_refresh();
		ImGui::SameLine();
		// one icon: checked when the selection is a group, a click then releases the shapes
		int selected_shapes = 0;
		bool grouped = selection_grouped(selected_shapes);
		if (set_shortcut(grouped ? "DRAWING_BLOCK_EXPLODE" : "DRAWING_BLOCK_CREATE", ImVec2(size, size), grouped, grouped || selected_shapes > 1))
		{
			if (grouped)
				cad_block_explode();
			else
				cad_block_create();
		}
		if (linkable != nullptr)
		{
			ImGui::SameLine();
			bool linked = linkable->reference() != -1;
			if (set_shortcut(linked ? "DRAWING_REMOVE_REFERENCE_TO_TEXT" : "TEXT_LINK_PICK", ImVec2(size, size), linked))
			{
				if (linked)
				{
					auto before = linkable->write();
					linkable->reference(-1);
					linkable->compute();
					History::undo(HistoryActionType::Modify, before);
				}
				else
					_link_text = linkable;
			}
		}
		ImGui::End();
	}

	// icon shortcuts
	ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoResize;
	ImGui::SetNextWindowPos(ImVec2(_width - 68.0f, 60.0f));
	ImGui::SetNextWindowSize(ImVec2(66.0f, _height));
	ImGui::Begin("###SHORTCUTS", 0, window_flags);
	_shortcut_column = 0;

	if (set_shortcut("CAD_POINT", ImVec2(20, 20)))
	{
		reset_display_boxes();
		unselect();
		if (_construction_shape != nullptr) delete _construction_shape;
		_construction_shape = new Point(_render);
		_cad_creation = GraphicType::Point;
	}
	if (set_shortcut("CAD_LINE", ImVec2(20, 20)))
	{
		reset_display_boxes();
		unselect();
		if (_construction_shape != nullptr) delete _construction_shape;
		_construction_shape = new Line(_render);
		_cad_creation = GraphicType::Line;
	}
	if (set_shortcut("CAD_CIRCLE", ImVec2(20, 20)))
	{
		reset_display_boxes();
		unselect();
		if (_construction_shape != nullptr) delete _construction_shape;
		_construction_shape = new Circle(_render);
		_cad_creation = GraphicType::Circle;
	}
	if (set_shortcut("CAD_ARC", ImVec2(20, 20)))
	{
		reset_display_boxes();
		unselect();
		//if (_construction_shape != nullptr) delete _construction_shape;
		//_construction_shape = new Arc(_render);
		//_cad_creation = GraphicType::Arc;
		if (_construction_shape != nullptr)
		{
			delete _construction_shape;
			_construction_shape = nullptr;
		}
		_cad_creation = GraphicType::None;
		_display_arc_box = true;
		_btn_pos = ImGui::GetCursorScreenPos();
	}
	if (set_shortcut("CAD_ELLIPSE", ImVec2(20, 20)))
	{
		reset_display_boxes();
		unselect();
		if (_construction_shape != nullptr) delete _construction_shape;
		_construction_shape = new Ellipse(_render);
		_cad_creation = GraphicType::Ellipse;
	}
	if (set_shortcut("CAD_POLYLINE", ImVec2(20, 20)))
	{
		reset_display_boxes();
		if (_construction_shape != nullptr)
		{
			delete _construction_shape;
			_construction_shape = nullptr;
		}
		_cad_creation = GraphicType::None;
		_display_poly_box = true;
		_btn_pos = ImGui::GetCursorScreenPos();
	}
	if (set_shortcut("CAD_RECTANGLE", ImVec2(20, 20)))
	{
		reset_display_boxes();
		unselect();
		if (_construction_shape != nullptr) delete _construction_shape;
		_construction_shape = nullptr;	// the rectangle is created by its window
		_cad_creation = GraphicType::CadRectangle;
	}
	if (set_shortcut("CAD_TEXT", ImVec2(20, 20)))
	{
		reset_display_boxes();
		if (_construction_shape != nullptr) delete _construction_shape;
		_construction_shape = new Text(_render);
		_cad_creation = GraphicType::Text;
	}

	_shortcut_column = 0;
	ImGui::NewLine();
	ImGui::Separator();
	ImGui::NewLine();

	if (set_shortcut("CAD_ORIGIN", ImVec2(20, 20)))
	{
		reset_display_boxes();
		_cad_creation = GraphicType::CadOrigin;
	}

	if (set_shortcut("CAD_OFFSET", ImVec2(20, 20)))
	{
		reset_display_boxes();
		if (_document->selected().size() == 0)
		{
			_message_box.display(Lang::t("ERROR") + "###MSG_BOX", Lang::l("ERR_SELECTION"));
		}
		else
		{
			_cad_creation = GraphicType::CadOffset;
			_message_box.input(Lang::t("CAD_OFFSET"), Lang::t("MESSAGE_BOX_INPUT_OFFSET"));
		}
	}

	if (set_shortcut("CAD_SYMMETRY", ImVec2(20, 20)))
	{
		reset_display_boxes();
		if (_document->selected().size() == 0)
		{
			_message_box.display(Lang::t("ERROR") + "###MSG_BOX", Lang::l("ERR_SELECTION"));
		}
		else
		{
			store_operation();
			_cad_creation = GraphicType::CadSymmetry;
			_message_box.display(Lang::t("CAD_SYMMETRY"), Lang::t("MESSAGE_BOX_SELECT_AXE"));
		}
	}

	if (set_shortcut("CAD_SCALE", ImVec2(20, 20)))
	{
		reset_display_boxes();
		if (_document->selected().size() == 0)
		{
			_message_box.display(Lang::t("ERROR") + "###MSG_BOX", Lang::l("ERR_SELECTION"));
		}
		else
		{
			_display_poly_box = _display_arc_box = false;
			_cad_creation = GraphicType::CadScale;
			_message_box.input(Lang::t("CAD_SCALE"), Lang::t("MESSAGE_BOX_INPUT_SCALE"));
		}
	}

	if (set_shortcut("CAD_ROTATION", ImVec2(20, 20)))
	{
		reset_display_boxes();
		if (_document->selected().size() == 0)
		{
			_message_box.display(Lang::t("ERROR") + "###MSG_BOX", Lang::l("ERR_SELECTION"));
		}
		else
		{
			store_operation();
			_cad_creation = GraphicType::CadRotation;
			_message_box.input(Lang::t("CAD_ROTATION"), Lang::t("MESSAGE_BOX_SELECT_ROTATION"));
		}
	}


	if (set_shortcut("CAD_CHAMFER", ImVec2(20, 20)))
	{
		reset_display_boxes();
		if (_document->selected().size() == 0)
		{
			_message_box.display(Lang::t("ERROR") + "###MSG_BOX", Lang::l("ERR_SELECTION"));
		}
		else
		{
			_btn_pos = ImGui::GetCursorScreenPos();
			_display_chamfer_box = true;
		}
	}

	if (set_shortcut("CAD_EXTEND", ImVec2(20, 20)))
	{
		// no selection needed: the shape to prolong is the one which is clicked
		reset_display_boxes();
		// the shape which was being drawn with the previous tool must not catch the clicks
		delete _construction_shape;
		_construction_shape = nullptr;
		_extend_preview = false;
		_extend_target = nullptr;
		_cad_creation = GraphicType::CadExtend;
	}

	if (set_shortcut("CAD_CUT", ImVec2(20, 20)))
	{
		// no selection needed: the shapes cut are the ones under the click. The magnet stays active to aim at a precise point
		reset_display_boxes();
		delete _construction_shape;
		_construction_shape = nullptr;
		_cad_creation = GraphicType::CadCut;
	}

	_shortcut_column = 0;
	ImGui::NewLine();
	ImGui::Separator();
	ImGui::NewLine();

	if (set_shortcut("CAM_MOVETO", ImVec2(20, 20)))
	{
		reset_display_boxes();
		_cad_creation = GraphicType::CamMoveTo;
	}
	// a torch (plasma, water jet, EDM) does not drill and does not clear a pocket
	const bool mill = _document->current_group() == nullptr || !_document->current_group()->is_torch();
	if (set_shortcut("CAM_DRILL", ImVec2(20, 20), false, mill))
	{
		reset_display_boxes();
		_cad_creation = GraphicType::CamDrill;
	}
	if (set_shortcut("CAM_FOLLOW", ImVec2(20, 20)))
	{
		reset_display_boxes();
		cam_follow();
	}
	if (set_shortcut("CAM_OFFSET", ImVec2(20, 20)))
	{
		reset_display_boxes();
		_btn_pos = ImGui::GetCursorScreenPos();
		_display_offset_box = true;
	}
	if (set_shortcut("CAM_POCKET", ImVec2(20, 20), false, mill))
	{
		reset_display_boxes();
		_btn_pos = ImGui::GetCursorScreenPos();
		_display_pocket_box = true;
	}
	if (set_shortcut("CAM_VCARVE", ImVec2(20, 20), false, mill))
	{
		reset_display_boxes();
		_btn_pos = ImGui::GetCursorScreenPos();
		_display_vcarve_box = true;
	}
	ImGui::End();


	// display the context menu for arc creation
	if (_display_arc_box)
	{
		ImGui::SetNextWindowPos(ImVec2(_btn_pos.x - _last_size.x - 5.0f, _btn_pos.y));
		ImGui::Begin("##ARC_TYPE_SELECTION", 0, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize);
		_last_size = ImGui::GetWindowSize();

		const char* items[]{ Lang::l("CAD_ARC_CENTER"), Lang::l("CAD_ARC_3P") };
		int selected_item = -1;
		if (_cad_creation == GraphicType::None && ImGui::ListBox("##ARC_MODE", &selected_item, items, IM_ARRAYSIZE(items)))
		{
			unselect();
			if (_construction_shape != nullptr) delete _construction_shape;
			_construction_shape = new Arc(_render);
			_cad_creation = GraphicType::Arc;
			((Arc*)_construction_shape)->mode((ArcMode)selected_item);
			_display_arc_box = false;
		}
		ImGui::End();
	}


	// display the context menu for polyline type selection
	if (_display_poly_box)
	{
		ImGui::SetNextWindowPos(ImVec2(_btn_pos.x - _last_size.x - 5.0f, _btn_pos.y));
		ImGui::Begin("##POLY_TYPE_SELECTION", 0, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize);
		_last_size = ImGui::GetWindowSize();

		const char* items[]{ "Poly","Bezier"/*,"BSpline"*/, "Natural Cubic", "Lagrange" };
		int selected_item = -1;
		if (_cad_creation == GraphicType::None && ImGui::ListBox("##POLY_MODE", &selected_item, items, IM_ARRAYSIZE(items)))
		{
			unselect();
			if (_construction_shape != nullptr) delete _construction_shape;
			_construction_shape = new Polyline(_render);
			_cad_creation = GraphicType::Polyline;
			((Polyline*)_construction_shape)->mode((PolylineMode)selected_item);
		}
		ImGui::End();

		// a polyline is validated with a double click or the right button, and a second right click ends the tool
	}

	if (_display_chamfer_box)
	{
		ImGui::SetNextWindowPos(ImVec2(_btn_pos.x - _last_size.x - 5.0f, _btn_pos.y));
		ImGui::Begin("##CHAMFER_BOX_SELECTION", 0, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize);
		_last_size = ImGui::GetWindowSize();

		const char* items[]{ Lang::l("CAD_CHAMFER"), Lang::l("CAD_ROUNDED_CHAMFER") };
		int selected_item = -1;
		if (ImGui::ListBox("##CHAMFER_LIST", &selected_item, items, IM_ARRAYSIZE(items)))
		{
			//if (selected_item == 0)
			//	_cad_creation = GraphicType::CadSChamfer;
			//if (selected_item == 1)
			//	_cad_creation = GraphicType::CadRChamfer;
		}
	
		char input[20];
		sprintf_s(input, "%.3f", config.chamfer_radius);
		if (ImGui::InputText(Lang::l("RADIUS"), input, 20 * sizeof(char), NULL))
		{
			try
			{
				config.chamfer_radius = std::stof(input);
			}
			catch (const std::exception& e)
			{
				Logger::log(e.what());
			}
		}

		if (selected_item != -1)
		{
			if (selected_item == 0)
				cad_chamfer(config.chamfer_radius);
			else
				cad_fillet(config.chamfer_radius);
			reset_display_boxes();
		}
		
		ImGui::End();
	}

	if (_display_offset_box)
	{
		ImGui::SetNextWindowPos(ImVec2(_btn_pos.x - _last_size.x - 5.0f, _btn_pos.y));
		ImGui::Begin("##OFFSET_BOX_SELECTION", 0, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize);
		_last_size = ImGui::GetWindowSize();

		const char* items[]{ Lang::l("CAM_OFFSET_INTERIOR"), Lang::l("CAM_OFFSET_EXTERIOR") };
		int selected_item = -1;
		if (ImGui::ListBox("##OFFSET_LIST", &selected_item, items, IM_ARRAYSIZE(items)))
		{
			cam_offset(selected_item == 0);
			_display_offset_box = false;
		}
		ImGui::End();
	}

	_tools_window.draw();
	_machines_window.draw(_document);
	draw_nesting();
	draw_array();
	draw_rectangle();
	draw_machine();
	draw_link_hint();

	if (_display_pocket_box)
	{
		ImGui::SetNextWindowPos(ImVec2(_btn_pos.x - _last_size.x - 5.0f, _btn_pos.y));
		ImGui::Begin("##POCKET_BOX_SELECTION", 0, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize);
		_last_size = ImGui::GetWindowSize();

		const char* items[]{ "Zigzag", "Offset", "Spiral" };
		int selected_item = -1;
		if (ImGui::ListBox("##POCKET_LIST", &selected_item, items, IM_ARRAYSIZE(items)))
		{
			cam_pocket((PocketMode)selected_item);
			_display_pocket_box = false;
			_display_vcarve_box = false;
		}
		ImGui::End();
	}

	if (_display_vcarve_box)
	{
		ImGui::SetNextWindowPos(ImVec2(_btn_pos.x - _last_size.x - 5.0f, _btn_pos.y));
		ImGui::Begin("##VCARVE_BOX_SELECTION", 0, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize);
		_last_size = ImGui::GetWindowSize();

		const char* items[]{ Lang::l("VCARVE_COMPLETE"), Lang::l("VCARVE_CONTOURS"), Lang::l("VCARVE_BOTTOM") };
		int selected_item = -1;
		ImGui::SetNextItemWidth(220.0f);
		if (ImGui::ListBox("##VCARVE_LIST", &selected_item, items, IM_ARRAYSIZE(items)))
		{
			cam_vcarve((VCarveMode)selected_item);
			_display_vcarve_box = false;
		}
		ImGui::End();
	}

	if (_message_box.show() == MessageBoxStatus::Ok)
	{
		if (_cad_creation == GraphicType::CadSymmetry)
			cad_symmetry();
		else if (_cad_creation == GraphicType::CadOffset || _cad_creation == GraphicType::CadScale || _cad_creation == GraphicType::CadRotation)
		{
			float value = 0;
			try
			{
				value = std::stof(_message_box.result());
				if (value != 0)
				{
					if (_cad_creation == GraphicType::CadOffset)
						cad_offset(value);
					else if (_cad_creation == GraphicType::CadScale)
						cad_scale(value);
					else if (_cad_creation == GraphicType::CadRotation)
						cad_rotation(value);
					_cad_creation = GraphicType::None;
				}
			}
			catch (const std::exception&) {}
		}
	}

	if (_display_delete_layer)
	{
		MessageBox dlg;
		dlg.display(Lang::t("BTN_REMOVE"), Lang::t("DELETE_VALIDATION"), MessageBoxButtons::YesNo);
		auto result = dlg.show();
		if (result == MessageBoxStatus::Yes)
		{
			_display_delete_layer = false;

			std::vector<Graphic*> selection(_document->selected());
			if (!selection.empty() && selection[0]->type() == GraphicType::Layer)
			{
				History::begin_undo_record();
				for (Graphic* g : selection)
				{
					Layer* layer = (Layer*)g;
					std::string undo = "";
					// History management
					for (Shape* s : layer->shapes())
						undo += s->write() + '\n';
					History::undo(HistoryActionType::Delete, undo + layer->write());
					_document->remove_layer(layer);
				}
				History::end_undo_record();
				// the deleted ones must not stay selected: the layer which takes their place is selected
				_document->selected().clear();
				select(_document->current_layer());
			}
			else
				remove();
		}
		else if (result == MessageBoxStatus::No)
			_display_delete_layer = false;
	}

	if (_display_delete_group)
	{
		MessageBox dlg;
		dlg.display(Lang::t("BTN_REMOVE"), Lang::t("DELETE_VALIDATION"), MessageBoxButtons::YesNo);
		auto result = dlg.show();
		if (result == MessageBoxStatus::Yes)
		{
			_display_delete_group = false;

			std::vector<Graphic*> selection(_document->selected());
			if (!selection.empty() && selection[0]->type() == GraphicType::Group)
			{
				History::begin_undo_record();
				for (Graphic* g : selection)
				{
					Group* group = (Group*)g;
					std::string undo = "";
					// History management
					for (Toolpath* t : group->toolpaths())
						undo += t->write() + '\n';
					History::undo(HistoryActionType::Delete, undo + group->write());
					_document->remove_group(group);
				}
				History::end_undo_record();
				_document->selected().clear();
				select(_document->current_group());
			}
			else
				remove();
		}
		else if (result == MessageBoxStatus::No)
			_display_delete_group = false;
	}

	// display the properties of selected element
	for (Graphic* graphic : _document->selected())
	{
		// the properties of a shape on a locked layer can be read, not edited
		bool locked = graphic->shape() && is_locked((Shape*)graphic);
		if (locked)
			ImGui::BeginDisabled();
		graphic->ui();
		if (locked)
			ImGui::EndDisabled();
	}

	draw_selection_info();

	_window->pop_font();

	// display bottom line info
	auto p = _camera->getPosition(_camera->xpos(), _camera->ypos());
	const float bar_top = (float)_height + ImGui::GetItemRectSize().y + 4;
	keep_above_bar("###PROJECT", bar_top, _project_height);
	keep_above_bar("###OBJECT", bar_top, _object_height);
	ImGui::SetNextWindowPos(ImVec2(0, bar_top), 0);
	ImGui::SetNextWindowSize(ImVec2((float)_width, ImGui::GetItemRectSize().y));
	ImGui::Begin("mod_cad_internal", 0, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize);
	ImGui::Text("(%0.3f;%0.3f), zoom %f", p.x, p.y, _camera->scale());
	ImGui::SameLine();
	if (!Logger::trace().empty()) ImGui::Text("Trace: %s", Logger::trace().c_str()); // display trace content
	// the current layer, at the right of the bar and written with its colour, then the machine of the document when it has one
	if (Layer* layer = _document->current_layer())
	{
		const std::string name = layer->name();
		const std::string machine = _document->has_machine() ? "|  " + _document->machine().name : "";
		const glm::vec4 color = layer->color();
		float width = ImGui::CalcTextSize(name.c_str()).x;
		if (!machine.empty())
			width += ImGui::GetStyle().ItemSpacing.x + ImGui::CalcTextSize(machine.c_str()).x;
		ImGui::SameLine(ImGui::GetWindowWidth() - width - ImGui::GetStyle().WindowPadding.x);
		ImGui::TextColored(ImVec4(color.r, color.g, color.b, 1.0f), "%s", name.c_str());
		if (!machine.empty())
		{
			ImGui::SameLine();
			ImGui::TextUnformatted(machine.c_str());
		}
	}
	ImGui::End();
}

// a panel which goes under the coordinates bar is shortened (and moved up when almost nothing would remain). The height of the
// user comes back when there is room again
void ModCad::keep_above_bar(const char* name, float bar_top, PanelHeight& height)
{
	ImGuiWindow* window = ImGui::FindWindowByName(name);
	if (window == nullptr || window->Collapsed)
		return;

	const float minimum = 60.0f;
	if (window->Pos.y > bar_top - minimum)
		ImGui::SetWindowPos(name, ImVec2(window->Pos.x, ImTrunc(bar_top - minimum)));

	const float current = window->SizeFull.y;
	// resized by the user while it was shortened: this is the new wanted height
	if (height.wanted > 0 && glm::abs(current - height.given) > 1.0f)
		height = PanelHeight();

	const float wanted = height.wanted > 0 ? height.wanted : current;
	const float room = ImTrunc(glm::max(minimum, bar_top - window->Pos.y));
	const float target = glm::min(wanted, room);
	if (target != current)
		ImGui::SetWindowSize(name, ImVec2(window->SizeFull.x, target));
	if (target < wanted)
		height = { wanted, target };
	else
		height = PanelHeight();
}

void ModCad::render_menu()
{
	if (ImGui::BeginMenu(Lang::l("DRAWING")))
	{
		if (ImGui::MenuItem(Lang::l("DRAWING_ADD_LAYER")))
		{
			add_layer();
		}
		if (ImGui::MenuItem(Lang::l("DRAWING_DELETE_LAYER")))
		{
			delete_layer();
		}
		if (ImGui::MenuItem(Lang::l("DRAWING_RENAME"), "F2"))
		{
			key_pressed(GLFW_KEY_F2, 0, GLFW_PRESS, 0);
		}
		ImGui::Separator();
			if (ImGui::MenuItem(Lang::l("DRAWING_CHECK")))
			{
				check_drawing();
			}
			if (!_diag_points.empty() && ImGui::MenuItem(Lang::l("DRAWING_CHECK_CLEAR")))
			{
				_diag_points.clear();
			}
			ImGui::Separator();
			if (ImGui::MenuItem(Lang::l("DRAWING_REVERSE")))
		{
			if (_document->selected().size() > 0)
			{
				reverse();
			}
		}
		if (ImGui::MenuItem(_document->unit() == Unit::Millimeter ? Lang::l("DRAWING_CONVERT_TO_INCH") : Lang::l("DRAWING_CONVERT_TO_MM")))
		{
			convert_unit();
		}
		if (_document->selected().size() > 0)
		{
			if (ImGui::BeginMenu(Lang::l("DRAWING_MOVE_TO")))
			{
				History::begin_undo_record();
				for (Layer* l : _document->layers())
				{
					if (ImGui::MenuItem(l->name().c_str()))
					{
						for (Graphic* g : _document->selected())
						{
							if (g->shape())
							{
								Shape* s = (Shape*)g;
								if (s->parent() != l->name())
								{
									History::undo(HistoryActionType::Delete, s->write());
									_document->layer_of(s)->remove(s);
									l->add(s);
									History::undo(HistoryActionType::Add, s->write());
								}
							}
						}
					}
					History::end_undo_record();
				}
				ImGui::EndMenu();
			}
			// the same as the icon: checked when the selection is a group
			int selected_shapes = 0;
			bool grouped = selection_grouped(selected_shapes);
			if (ImGui::MenuItem(Lang::l("DRAWING_BLOCK_CREATE"), nullptr, grouped, grouped || selected_shapes > 1))
			{
				if (grouped)
					cad_block_explode();
				else
					cad_block_create();
			}
			if (ImGui::BeginMenu(Lang::l("DRAWING_BOOLEAN")))
			{
				if (ImGui::MenuItem(Lang::l("DRAWING_UNION")))
				{
					cad_weiler(CAD_UNION);
				}
				if (ImGui::MenuItem(Lang::l("DRAWING_SUBSTRACT")))
				{
					cad_weiler(CAD_SUBSTRACT);
				}
				if (ImGui::MenuItem(Lang::l("DRAWING_INTERSECT")))
				{
					cad_weiler(CAD_INTERSECT);
				}
				ImGui::EndMenu();
			}
			if (ImGui::MenuItem(Lang::l("DRAWING_CUT_AT_INTERSECTIONS")))
			{
				cut_at_intersections();
			}
			for (Graphic* g : _document->selected())
			{
				if (g->type() == GraphicType::Text)
				{
					if (((Text*)g)->reference() == -1)
					{
						if (_document->selected().size() > 1)
						{
							if (ImGui::MenuItem(Lang::l("DRAWING_SET_REFERENCE_TO_TEXT")))
								set_reference_to_text();
						}
						else if (ImGui::MenuItem(Lang::l("TEXT_LINK_PICK")))
							_link_text = (Text*)g;
					}
					else if (ImGui::MenuItem(Lang::l("DRAWING_REMOVE_REFERENCE_TO_TEXT")))
					{
						auto before = ((Text*)g)->write();
						((Text*)g)->reference(-1);
						((Text*)g)->compute();
						History::undo(HistoryActionType::Modify, before);
					}
					if (ImGui::MenuItem(Lang::l("DRAWING_CONVERT_TO_SPLINE")))
					{
						std::vector<Shape*> splines;
						auto coordinates = ((Text*)g)->coordinates();
						for (std::vector<glm::dvec2> points : coordinates)
						{
							Spline* s = cad::to_spline(points, _render);
							if (s->size() > 1)
							{
								splines.push_back(s);
							}
						}
						if (splines.size() > 0)
						{
							History::begin_undo_record();
							_document->layer_of(((Text*)g))->remove((Text*)g);
							for (Shape* s : splines)
							{
								_document->current_layer()->add(s);
								History::undo(HistoryActionType::Add, s->write());
							}
							History::end_undo_record();
							select(splines);
						}
					}
					break;
				}
				//else if (g->shape())
				//{
				//	if (ImGui::MenuItem(Lang::l("DRAWING_CONNECT_SHAPES")))
				//	{
				//		connect_shapes();
				//	}
				//	if (ImGui::MenuItem(Lang::l("DRAWING_LOOK_FOR_SIBLINGS")))
				//	{
				//		auto shapes = look_for_siblings((Shape*)_document->selected()[0]);
				//		select(shapes);
				//		info(shapes);
				//	}
				//	break;
				//}
				/*else if (g->shape())
				{
					if (ImGui::MenuItem(Lang::l("DRAWING_MAKE_CW")))
					{
						select(look_for_siblings((Shape*)_document->selected()[0]));
					}
					break;
				}*/
			}

			//if (ImGui::MenuItem(Lang::l("DRAWING_CONVERT_TO_SPLINE")))
			//{
			//	auto shapes = look_for_siblings((Shape*)_document->selected()[0]);
			//	std::vector<Shape*> splines;

			//	if (shapes[0]->type() == GraphicType::Text)
			//	{
			//		auto coordinates = ((Text*)shapes[0])->coordinates();
			//		for (std::vector<glm::dvec2> points : coordinates)
			//		{
			//			Spline* s = cad::to_spline(points, _render);
			//			if (s->size() > 1)
			//				splines.push_back(s);
			//		}
			//	}
			//	else
			//	{
			//		Spline* s = cad::to_spline(shapes, _render);

			//		if (s != nullptr)
			//		{
			//			splines.push_back(s);
			//		}
			//	}

			/*	if (splines.size() > 0)
				{
					History::begin_undo_record();
					remove(shapes);
					for (Shape* s : splines)
					{
						_document->current_layer()->add(s);
						History::undo(HistoryActionType::Add, s->write());
					}
					History::end_undo_record();
					select(splines);*/
			//	}
			//}
		}
		ImGui::EndMenu();
	}

	if (ImGui::BeginMenu(Lang::l("WORKSHOP")))
	{
		if (ImGui::MenuItem(Lang::l("WORKSHOP_ADD_GROUP")))
		{
			add_group();
		}
		if (ImGui::MenuItem(Lang::l("WORKSHOP_DELETE_GROUP")))
		{
			delete_group();
		}
		if (ImGui::MenuItem(Lang::l("WORKSHOP_RENAME"), "F2"))
		{
			key_pressed(GLFW_KEY_F2, 0, GLFW_PRESS, 0);
		}
		ImGui::Separator();
		if (ImGui::MenuItem(Lang::l("WORKSHOP_MACHINES")))
		{
			_machines_window.show();
		}
		if (ImGui::MenuItem(Lang::l("WORKSHOP_TOOLS")))
		{
			_tools_window.show();
		}
		ImGui::Separator();
		// the machinings: the same as the icons of the right column (a torch does not drill and does not clear a pocket)
		const bool mill = _document->current_group() == nullptr || !_document->current_group()->is_torch();
		if (ImGui::MenuItem(Lang::l("CAM_MOVETO")))
		{
			reset_display_boxes();
			_cad_creation = GraphicType::CamMoveTo;
		}
		if (ImGui::MenuItem(Lang::l("CAM_DRILL"), NULL, false, mill))
		{
			reset_display_boxes();
			_cad_creation = GraphicType::CamDrill;
		}
		if (ImGui::MenuItem(Lang::l("CAM_FOLLOW")))
		{
			reset_display_boxes();
			cam_follow();
		}
		if (ImGui::BeginMenu(Lang::l("CAM_OFFSET")))
		{
			if (ImGui::MenuItem(Lang::l("CAM_OFFSET_INTERIOR")))
				cam_offset(true);
			if (ImGui::MenuItem(Lang::l("CAM_OFFSET_EXTERIOR")))
				cam_offset(false);
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu(Lang::l("CAM_POCKET"), mill))
		{
			if (ImGui::MenuItem("Zigzag"))
				cam_pocket(PocketMode::Zigzag);
			if (ImGui::MenuItem("Offset"))
				cam_pocket(PocketMode::Offset);
			if (ImGui::MenuItem("Spiral"))
				cam_pocket(PocketMode::Spiral);
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu(Lang::l("CAM_VCARVE"), mill))
		{
			if (ImGui::MenuItem(Lang::l("VCARVE_COMPLETE")))
				cam_vcarve(VCarveMode::Complete);
			if (ImGui::MenuItem(Lang::l("VCARVE_CONTOURS")))
				cam_vcarve(VCarveMode::Contours);
			if (ImGui::MenuItem(Lang::l("VCARVE_BOTTOM")))
				cam_vcarve(VCarveMode::FlatBottom);
			ImGui::EndMenu();
		}
		ImGui::Separator();
		if (ImGui::MenuItem(Lang::l("WORKSHOP_COMPENSATION")))
		{
			cam_compensation();
		}
		if (ImGui::MenuItem(Lang::l("WORKSHOP_ORGANIZE")))
		{
			cam_organize();
		}
		if (ImGui::MenuItem(Lang::l("WORKSHOP_DELETE_TOOLPATH")))
		{
			if (_document->selected().size() == 1 && _document->selected()[0]->toolpath())
			{
				Toolpath* t = (Toolpath*)_document->selected()[0];
				_document->group(t->parent())->remove(t);
			}
		}
		ImGui::Separator();
		if (ImGui::MenuItem(Lang::l("DRAWING_NESTING")))
		{
			cad_nesting();
		}
		ImGui::EndMenu();
	}
}

// the same choices as the icons of the top toolbar, and the grid of the preferences
void ModCad::render_display_menu()
{
	if (ImGui::MenuItem(Lang::l("DISPLAY_FIT"), "Home"))
		fit_view();
	if (ImGui::MenuItem(Lang::l("DISPLAY_GRID"), NULL, config.use_grid))
	{
		config.use_grid = !config.use_grid;
		updateGrid();
	}
	if (ImGui::MenuItem(Lang::l("DISPLAY_MEASURES"), NULL, config.show_measures))
		config.show_measures = !config.show_measures;
	ImGui::Separator();
	if (ImGui::MenuItem(Lang::l("DISPLAY_TOOLPATHS"), NULL, _document->show_toolpaths()))
		_document->show_toolpaths(!_document->show_toolpaths());
	if (ImGui::MenuItem(Lang::l("DISPLAY_DIRECTION"), NULL, config.show_cam_arrow))
	{
		config.show_cam_arrow = !config.show_cam_arrow;
		for (Group* g : _document->groups())
			g->scaled();
	}
	if (ImGui::MenuItem(Lang::l("DISPLAY_START"), NULL, config.show_cam_start))
	{
		config.show_cam_start = !config.show_cam_start;
		for (Group* g : _document->groups())
			g->scaled();
	}
}

void ModCad::updateAxe()
{
	// change axe line following scale factor
	float w = (config.small_axe ? 50 : 2 * (float)_width) / _camera->scale();
	float h = (config.small_axe ? 50 : 2 * (float)_height) / _camera->scale();
	std::vector<glm::vec3> axe {
		glm::vec3(w, 0.0f, 0.0f),
		glm::vec3(-w, 0.0f, 0.0f),
		glm::vec3(0.0f, -h, 0.0f),
		glm::vec3(0.0f, h, 0.0f) };
	_b_axe->update(axe);
}

void ModCad::updateCursor()
{
	// change axe line following scale factor
	float scale = _camera->scale();
	std::vector<glm::vec3> cursor;
	if (_cad_creation != GraphicType::None)
	{
		float offset = 5.0f;
		cursor.push_back(glm::vec3((float)_magnet_point.x - offset / scale, (float)_magnet_point.y, 0.0f));
		cursor.push_back(glm::vec3((float)_magnet_point.x + offset / scale, (float)_magnet_point.y, 0.0f));
		cursor.push_back(glm::vec3((float)_magnet_point.x, (float)_magnet_point.y - offset / scale, 0.0f));
		cursor.push_back(glm::vec3((float)_magnet_point.x, (float)_magnet_point.y + offset / scale, 0.0f));
	}
	else
	{
		float offset = 3.0f;
		cursor.push_back(glm::vec3((float)_magnet_point.x - offset / scale, (float)_magnet_point.y - offset / scale, 0.0f));
		cursor.push_back(glm::vec3((float)_magnet_point.x - offset / scale, (float)_magnet_point.y + offset / scale, 0.0f));
		cursor.push_back(glm::vec3((float)_magnet_point.x - offset / scale, (float)_magnet_point.y + offset / scale, 0.0f));
		cursor.push_back(glm::vec3((float)_magnet_point.x + offset / scale, (float)_magnet_point.y + offset / scale, 0.0f));
		cursor.push_back(glm::vec3((float)_magnet_point.x + offset / scale, (float)_magnet_point.y + offset / scale, 0.0f));
		cursor.push_back(glm::vec3((float)_magnet_point.x + offset / scale, (float)_magnet_point.y - offset / scale, 0.0f));
		cursor.push_back(glm::vec3((float)_magnet_point.x + offset / scale, (float)_magnet_point.y - offset / scale, 0.0f));
		cursor.push_back(glm::vec3((float)_magnet_point.x - offset / scale, (float)_magnet_point.y - offset / scale, 0.0f));
	}
	if (_b_cursor->size() != cursor.size())
	{
		delete _b_cursor;
		_b_cursor = _render->create_buffer(cursor);
	}
	else
		_b_cursor->update(cursor);
}

void ModCad::updateGrid()
{
	glm::dvec2 top_left = _camera->getPosition(0,0);
	glm::dvec2 bottom_right = _camera->getPosition((float)_width, (float)_height);

	if (config.use_grid)
	{
		float inc_grid = config.inc_grid;

		std::vector<glm::vec3> vertices;

		// start from (0,0) coordinates x+ y+
		for (float x = 0; x < bottom_right.x; x += inc_grid)
			for (float y = 0; y < top_left.y; y += inc_grid)
				vertices.push_back(glm::vec3(x, y, 0.0f));
		// x+ y-
		for (float x = 0; x < bottom_right.x; x += inc_grid)
			for (float y = -inc_grid; y > bottom_right.y; y -= inc_grid)
				vertices.push_back(glm::vec3(x, y, 0.0f));
		// x- y-
		for (float x = -inc_grid; x > top_left.x; x -= inc_grid)
			for (float y = -inc_grid; y > bottom_right.y; y -= inc_grid)
				vertices.push_back(glm::vec3(x, y, 0.0f));
		// x- y+
		for (float x = -inc_grid; x > top_left.x; x -= inc_grid)
			for (float y = 0; y < top_left.y; y += inc_grid)
				vertices.push_back(glm::vec3(x, y, 0.0f));

		if (vertices.size() != _b_grid->size())
		{
			delete _b_grid;
			_b_grid = _render->create_buffer(vertices);
		}
		else
			_b_grid->update(vertices);
	}
}

void ModCad::updateSelection()
{
	_mode_selection = true;

	std::vector<glm::vec3> vertices;
	
	vertices.insert(vertices.end(), {
		glm::vec3(_left_mouse_pos.x, _left_mouse_pos.y, 0.0f),
		glm::vec3(_last_mouse_pos.x, _left_mouse_pos.y, 0.0f),
		glm::vec3(_last_mouse_pos.x, _left_mouse_pos.y, 0.0f),
		glm::vec3(_last_mouse_pos.x, _last_mouse_pos.y, 0.0f),
		glm::vec3(_last_mouse_pos.x, _last_mouse_pos.y, 0.0f),
		glm::vec3(_left_mouse_pos.x, _last_mouse_pos.y, 0.0f),
		glm::vec3(_left_mouse_pos.x, _last_mouse_pos.y, 0.0f),
		glm::vec3(_left_mouse_pos.x, _left_mouse_pos.y, 0.0f)
			});
	_b_selection->flush(vertices);
}

void ModCad::updateMagnet()
{
	std::vector<glm::vec3> vertices;

	auto precision = PRECISION / _camera->scale();

	if (_magnet_point_h != _last_mouse_pos)
	{
		float start = (float)(glm::min(_magnet_point_h.y, _magnet_point.y));
		float end = (float)(glm::max(_magnet_point_h.y, _magnet_point.y));
		for (float y = start; y < end; y += (float)(2 * precision))
		{	// makes simple dashed line
			vertices.push_back(glm::vec3(_magnet_point_h.x, y, 0.0f));
			vertices.push_back(glm::vec3(_magnet_point_h.x, (float)glm::min((double)(y + precision), (double)end), 0.0f));
		}
		vertices.push_back(glm::vec3(_magnet_point_h.x - ANCHOR_SIZE / _camera->scale(), _magnet_point_h.y - ANCHOR_SIZE / _camera->scale(), 0.0f));
		vertices.push_back(glm::vec3(_magnet_point_h.x + ANCHOR_SIZE / _camera->scale(), _magnet_point_h.y + ANCHOR_SIZE / _camera->scale(), 0.0f));
		vertices.push_back(glm::vec3(_magnet_point_h.x - ANCHOR_SIZE / _camera->scale(), _magnet_point_h.y + ANCHOR_SIZE / _camera->scale(), 0.0f));
		vertices.push_back(glm::vec3(_magnet_point_h.x + ANCHOR_SIZE / _camera->scale(), _magnet_point_h.y - ANCHOR_SIZE / _camera->scale(), 0.0f));
	}

	if (_magnet_point_v != _last_mouse_pos)
	{
		float start = (float)(glm::min(_magnet_point_v.x, _magnet_point.x));
		float end = (float)(glm::max(_magnet_point_v.x, _magnet_point.x));
		for (float x = start; x < end; x += (float)(2 * precision))
		{	// makes simple dashed line
			vertices.push_back(glm::vec3(x, _magnet_point_v.y, 0.0f));
			vertices.push_back(glm::vec3((float)glm::min((double)(x + precision), (double)end), _magnet_point_v.y, 0.0f));
		}
		vertices.push_back(glm::vec3(_magnet_point_v.x - ANCHOR_SIZE / _camera->scale(), _magnet_point_v.y - ANCHOR_SIZE / _camera->scale(), 0.0f));
		vertices.push_back(glm::vec3(_magnet_point_v.x + ANCHOR_SIZE / _camera->scale(), _magnet_point_v.y + ANCHOR_SIZE / _camera->scale(), 0.0f));
		vertices.push_back(glm::vec3(_magnet_point_v.x - ANCHOR_SIZE / _camera->scale(), _magnet_point_v.y + ANCHOR_SIZE / _camera->scale(), 0.0f));
		vertices.push_back(glm::vec3(_magnet_point_v.x + ANCHOR_SIZE / _camera->scale(), _magnet_point_v.y - ANCHOR_SIZE / _camera->scale(), 0.0f));
	}

	if (vertices.size() > 0)
		_b_magnet->flush(vertices);
}

void ModCad::update()
{
	updateAxe();
	updateGrid();
	for (auto l : _document->layers())
		l->scaled();
	for (auto g : _document->groups())
		g->scaled();
}


bool ModCad::set_shortcut(std::string code, ImVec2 size, bool active, bool enabled)
{
	Texture* t = _textures[code];
	if (t != NULL)
	{
		// the icons are in two columns: the second one stays on the line of the previous icon
		if (_shortcut_column == 1)
			ImGui::SameLine();
		_shortcut_column ^= 1;
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, { 1, 1 });
		ImVec4 background = active ? ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive) : ImVec4(0, 0, 0, 1);
		// a disabled button is dimmed and does not answer (an operation which the tool of the group can not do)
		ImGui::BeginDisabled(!enabled);
		bool click = ImGui::ImageButton(code.c_str(), (ImTextureID)(intptr_t)t->id(), size, ImVec2(0, 0), ImVec2(1.0f, 1.0f), background) && enabled;
		ImGui::EndDisabled();
		ImGui::PopStyleVar();
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && GImGui->HoveredIdTimer > 1)
			ImGui::SetTooltip(Lang::l(code));
		return click;
	}
	return false;
}

//***************************************************************************************************
//
//                                         EDITION
//
//***************************************************************************************************


void ModCad::select_all()
{
	_document->selected().clear();
	for (Layer* l : _document->layers())
	{
		if (!l->selectable())
			continue;
		for (Shape* s : l->shapes())
		{
			s->selected(true);
			_document->selected().push_back(s);
		}
	}
}

void ModCad::unselect_all()
{
	_document->selected().clear();
	for (Layer* l : _document->layers())
	{
		for (Shape* s : l->shapes())
		{
			s->selected(false);
			_document->selected().push_back(s);
		}
	}
}

void ModCad::reverse_selection()
{
	_document->selected().clear();
	for (Layer* l : _document->layers())
	{
		if (!l->selectable())
			continue;
		for (Shape* s : l->shapes())
		{
			if (!s->selected())
			{
				s->selected(true);
				_document->selected().push_back(s);
			}
			else
				s->selected(false);
		}
	}
}

void ModCad::cut()
{
	copy();

	// the shapes of a locked layer are copied but stay in the drawing
	std::vector<Graphic*> graphics;
	for (Graphic* g : _document->selected())
		if (!(g->shape() && is_locked((Shape*)g)))
			graphics.push_back(g);

	std::string clip = "";


	for (Graphic* g : graphics)
	{
		clip += g->write() + '\n';
		g->selected(false);
	}
	unselect();

	Clipboard::text(clipboard_header() + clip);

	History::undo(HistoryActionType::Delete, clip);

	for (Graphic* g : graphics)
	{
		if (g->shape())
			_document->layer_of(((Shape*)g))->remove((Shape*)g);
	}
}

void ModCad::copy()
{
	std::string clip = "";

	for (Graphic* g : _document->selected())
		clip += g->write() + '\n';

	Clipboard::text(clipboard_header() + clip);
}

// the first line of the clipboard gives the unit of the document the shapes come from: the clipboard is shared with the other instances of
// the program, which can have a document in the other unit
std::string ModCad::clipboard_header()
{
	return "UNIT;" + std::to_string((int)_document->unit()) + "\n";
}

void ModCad::paste()
{
	std::string clip = Clipboard::text();
	float x = (std::numeric_limits<float>::max)(), y = (std::numeric_limits<float>::min)();

	if (!clip.empty())
	{
		auto list = stringex::split(clip, '\n');
		std::vector<Graphic*> graphics;
		std::map<std::string, std::string> block_names;

		// the shapes are converted when the clipboard comes from a document in the other unit
		float factor = 1.0f;

		for (std::string v : list)
		{
			if (v.empty())
				continue;
			auto data = stringex::split(v, ';');
			if (data[0] == "UNIT")
			{
				if (data.size() > 1 && std::atoi(data[1].c_str()) != (int)_document->unit())
					factor = _document->unit() == Unit::Inch ? 1.0f / 25.4f : 25.4f;
				continue;
			}
			GraphicType type = (GraphicType)std::stoi(data[0]);
			Graphic* g = nullptr;
			switch (type)
			{
			case GraphicType::None:
				break;
			case GraphicType::Layer:
				break;
			case GraphicType::Group:
				break;
			case GraphicType::Circle:
				g = new Circle(_render);
				break;
			case GraphicType::Point:
				g = new Point(_render);
				break;
			case GraphicType::Arc:
				g = new Arc(_render);
				break;
			case GraphicType::Line:
				g = new Line(_render);
				break;
			case GraphicType::Ellipse:
				g = new Ellipse(_render);
				break;
			case GraphicType::Polyline:
				g = new Polyline(_render);
				break;
			case GraphicType::Text:
				g = new Text(_render);
				break;
			case GraphicType::Spline:
				g = new Spline(_render);
				break;
			case GraphicType::CamMoveTo:
				break;
			case GraphicType::CamFollow:
				break;
			case GraphicType::CamOffset:
				break;
			case GraphicType::CamSpiral:
				break;
			default:
				break;
			}

			if (g != nullptr)
			{
				auto id = g->id();
				g->read(v);
				g->id(id);
				if (factor != 1.0f && g->shape())
				{
					// as when the unit of a document is changed
					((Shape*)g)->transform(glm::scale(glm::mat4(1.0f), glm::vec3(factor, factor, 1.0f)));
					if (type == GraphicType::Text)
					{
						auto text = (Text*)g;
						text->height(text->height() * factor);
						text->inter(text->inter() * factor);
						text->warp_scale(factor);
					}
				}
				if (g->shape())
				{
					x = glm::min(x, (float)((Shape*)g)->topLeft().x);
					y = glm::max(y, (float)((Shape*)g)->topLeft().y);
					// a pasted block is a new block, not more shapes in the block it was copied from
					Shape* pasted = (Shape*)g;
					if (!pasted->block().empty())
					{
						auto found = block_names.find(pasted->block());
						if (found == block_names.end())
							found = block_names.emplace(pasted->block(), _document->unique_block(pasted->block())).first;
						pasted->block(found->second);
					}
				}

				graphics.push_back(g);
			}
		}

		// if a mouse up is recorded after selection, then we paste new element top_left corner of selection to last mouse position
		// otherwise, shapes are pasted on source shapes
		auto mat = _mode_selection ? glm::translate(glm::vec3(0, 0, 0)) : glm::translate(glm::vec3(_last_mouse_pos.x - x, _last_mouse_pos.y - y, 0));
		for (Graphic* g : graphics)
		{
			if (g->shape())
			{
				((Shape*)g)->transform(mat);
				_document->current_layer()->add((Shape*)g);
			}
		}

		select(graphics);
		
		clip = "";
		for (Graphic* g : graphics)
			clip += g->write() + '\n';
		History::undo(HistoryActionType::Add, clip);
	}

}

void ModCad::remove()
{
	std::vector graphics(_document->selected());
	std::string undo = "";
	int locked = 0;
	for (Graphic* g : graphics)
	{
		if (g->shape() && is_locked((Shape*)g))
		{
			locked++;
			continue;
		}
		if (g->shape())
		{
			Layer* l = _document->layer_of(((Shape*)g));
			if (l != nullptr)
			{
				g->selected(false);
				undo += g->write() + '\n';
				l->remove((Shape*)g);
			}
		}
		if (g->toolpath())
		{
			Group* t = _document->group(((Toolpath*)g)->parent());
			if (t != nullptr)
			{
				g->selected(false);
				undo += g->write() + '\n';
				t->remove((Toolpath*)g);
			}
		}
	}
	// what has been deleted is not selected any more, the locked shapes stay selected
	auto& selection = _document->selected();
	selection.erase(std::remove_if(selection.begin(), selection.end(), [&](Graphic* g) { return !(g->shape() && is_locked((Shape*)g)); }), selection.end());
	if (locked > 0)
		Logger::log(Lang::t("LOCKED_NOT_DELETED"));
	if (!undo.empty())
		History::undo(HistoryActionType::Delete, undo.substr(0, undo.size() - 1));
}

// true if the shape is on a locked layer
bool ModCad::is_locked(Shape* shape)
{
	Layer* layer = _document->layer_of(shape);
	return layer != nullptr && layer->locked();
}

void ModCad::add_layer()
{
	auto layer = _document->layer();

	select(layer);

	// History management
	History::undo(HistoryActionType::Add, layer->write());
}

void ModCad::delete_layer()
{
	// the selected layers, or the selected shapes: after a confirmation
	if (!_document->selected().empty() && (_document->selected()[0]->type() == GraphicType::Layer || _document->selected()[0]->shape()))
		_display_delete_layer = true;
}

void ModCad::add_group()
{
	auto group = _document->group();
	// the new operation is the current one: the next toolpaths go into it
	_document->current_group(group);
	_document->selected().clear();
	_document->selected().push_back(group);
	group->selected(true);

	// History management
	History::undo(HistoryActionType::Add, group->write());
}

void ModCad::delete_group()
{
	// the selected operations, or the selected machinings: after a confirmation
	if (!_document->selected().empty() && (_document->selected()[0]->type() == GraphicType::Group || _document->selected()[0]->toolpath()))
		_display_delete_group = true;
}

std::vector<Shape*> ModCad::get_selection()
{
	std::vector<Shape*> shapes;

	for (Graphic* g : _document->selected())
	{
		if (g->shape())
			shapes.push_back((Shape*)g);
	}

	return shapes;
}


std::vector<int> ModCad::get_references(std::vector<Graphic*> shapes)
{
	std::vector<int> result;

	for (auto s : shapes)
	{
		if (std::find(result.begin(), result.end(), s->id()) == result.end())
			result.push_back(s->id());
	}

	return result;
}

//***************************************************************************************************
//
//                                         HISTORY
//
//***************************************************************************************************



HistoryAction ModCad::process_action(HistoryAction action)
{
	// get actual state and injects it into _redo
	if (action.type == HistoryActionType::Add)
	{
		// we delete actual shapes
		auto list = stringex::split(action.value, '\n');
		for (std::string v : list)
		{
			auto data = stringex::split(v, ';');
			GraphicType type = (GraphicType)std::stoi(data[0]);
			switch (type)
			{
			case GraphicType::Layer:
				_document->remove_layer(data[2]);
				break;
			case GraphicType::Group:
				_document->remove_group(data[2]);
				break;
			case GraphicType::Circle:
			case GraphicType::Point:
			case GraphicType::Arc:
			case GraphicType::Line:
			case GraphicType::Ellipse:
			case GraphicType::Polyline:
			case GraphicType::Text:
			case GraphicType::Spline:
				_document->layer(data[2])->remove(std::stoi(data[1]));
				break;
			case GraphicType::CamMoveTo:
			case GraphicType::CamFollow:
			case GraphicType::CamOffset:
			case GraphicType::CamSpiral:
				break;
			}
		}
		return HistoryAction(HistoryActionType::Delete, action.value);
	}
	else if (action.type == HistoryActionType::Delete)
	{
		// we delete actual shapes
		auto list = stringex::split(action.value, '\n');
		Shape* s = nullptr;
		Toolpath* m = nullptr;
		Graphic* g = nullptr;
		for (std::string v : list)
		{
			auto data = stringex::split(v, ';');
			GraphicType type = (GraphicType)std::stoi(data[0]);
			switch (type)
			{
			case GraphicType::Layer:
				g = _document->layer(data[2]);
				g->read(v);
				break;
			case GraphicType::Group:
				g = _document->group(data[2]);
				g->read(v);
				break;
			case GraphicType::Circle:
				s = new Circle(_render);
				break;
			case GraphicType::Point:
				s = new Point(_render);
				break;
			case GraphicType::Arc:
				s = new Arc(_render);
				break;
			case GraphicType::Line:
				s = new Line(_render);
				break;
			case GraphicType::Ellipse:
				s = new Ellipse(_render);
				break;
			case GraphicType::Polyline:
				s = new Polyline(_render);
				break;
			case GraphicType::Text:
				s = new Text(_render);
				break;
			case GraphicType::Spline:
				s = new Spline(_render);
				break;
			case GraphicType::CamMoveTo:
			case GraphicType::CamFollow:
			case GraphicType::CamOffset:
			case GraphicType::CamSpiral:
				break;
			}

			if (s != nullptr)
			{
				s->read(v);
				_document->layer_of(s)->add(s);
				s->compute();
				s = nullptr;
			}

			if (m != nullptr)
			{
				m->read(v);
				_document->group(m->parent())->add(m);
				m->compute();
				m = nullptr;
			}
		}
		return HistoryAction(HistoryActionType::Add, action.value);
	}
	else if (action.type == HistoryActionType::Modify)
	{
		// we delete actual shapes
		auto list = stringex::split(action.value, '\n');
		std::string output = "";
		Graphic* g = nullptr;
		for (std::string v : list)
		{
			g = nullptr;
			auto data = stringex::split(v, ';');
			GraphicType type = (GraphicType)std::stoi(data[0]);
			switch (type)
			{
			case GraphicType::Layer:
				break;
			case GraphicType::Group:
				break;
			case GraphicType::Circle:
			case GraphicType::Point:
			case GraphicType::Arc:
			case GraphicType::Line:
			case GraphicType::Ellipse:
			case GraphicType::Polyline:
			case GraphicType::Text:
			case GraphicType::Spline:
				g = _document->layer(data[2])->shape(std::stoi(data[1]));
				break;
			case GraphicType::CamMoveTo:
			case GraphicType::CamFollow:
			case GraphicType::CamOffset:
			case GraphicType::CamSpiral:
			case GraphicType::CamPocket:
			case GraphicType::CamVCarve:
			case GraphicType::CamDrill:
				g = _document->group(data[2])->toolpath(std::stoi(data[1]));

				break;
			}

			if (g != nullptr)
			{
				output += g->write() + '\n';
				// the block of a shape can change: the table of the blocks follows
				Shape* shape = g->shape() ? (Shape*)g : nullptr;
				if (shape != nullptr)
					_document->block_remove(shape);
				g->read(v);
				if (shape != nullptr)
					_document->block_add(shape);
			}
		}

		if (!output.empty())
			return HistoryAction(HistoryActionType::Modify, output);
		else 
			return HistoryAction(HistoryActionType::None, "");
	}
	else 
		return action;
}

void ModCad::convert_unit()
{
	auto target = _document->unit() == Unit::Millimeter ? Unit::Inch : Unit::Millimeter;
	float factor = target == Unit::Inch ? 1.0f / 25.4f : 25.4f;
	auto scale = glm::scale(glm::mat4(1.0f), glm::vec3(factor, factor, 1.0f));

	// only the drawing is converted, the toolpaths are defined afterwards
	for (Layer* layer : _document->layers())
	{
		for (Shape* shape : layer->shapes())
		{
			shape->transform(scale);
			if (shape->type() == GraphicType::Text)
			{
				auto text = (Text*)shape;
				text->height(text->height() * factor);
				text->inter(text->inter() * factor);
				text->warp_scale(factor);
				// the position along the curve is a length
				if (text->reference() != -1)
					text->reference_pos(text->reference_pos() * factor);
			}
		}
	}
	refresh_texts();

	_document->unit(target);
	_document->modified(true);

	// the unit change cannot be undone, the history starts again
	clear_history();
}

void ModCad::undo()
{
	HistoryAction action = History::undo();
	if (action.type == HistoryActionType::EndRecord)
	{
		History::begin_redo_record();
		action = History::undo();

		do
		{
			HistoryAction next = process_action(action);
			History::redo(next);
			action = History::undo(); 
		} while (action.type != HistoryActionType::BeginRecord);

		History::end_redo_record();
	}
	else
	{
		HistoryAction next = process_action(action);
		History::redo(next);
	}
}

void ModCad::redo()
{
	HistoryAction action = History::redo();
	if (action.type == HistoryActionType::EndRecord)
	{
		History::begin_undo_record(false);
		action = History::redo();

		do
		{
			HistoryAction next = process_action(action);
			History::undo(next, false);
			action = History::redo();
		} while (action.type != HistoryActionType::BeginRecord);

		History::end_undo_record(false);
	}
	else
	{
		HistoryAction next = process_action(action);
		History::undo(next, false);
	}
}

void ModCad::clear_history()
{
	History::clear();
}

bool ModCad::can_undo()
{
	return History::has_undo();
}

bool ModCad::can_redo()
{
	return History::has_redo();
}

//***************************************************************************************************
//
//                                         CAD PROCESSING
//
//***************************************************************************************************


void ModCad::reverse()
{
	bool proceed = false;
	for (Graphic* g : _document->selected())
	{
		if (g->shape())
		{
			proceed = true;
			break;
		}
	}
	if (proceed)
	{
		History::begin_undo_record();
		
		for (Graphic* g : _document->selected())
		{
			if (g->shape())
				((Shape*)g)->reverse();
		}

		History::end_undo_record();
	}
}

void ModCad::cut_at_intersections()
{
	std::vector<Shape*> original, shapes, removed;
	for (Graphic* g : _document->selected())
	{
		if (g->shape())
		{
			original.push_back((Shape*)g);
		}
	}
	
	for(Shape* s : original)
	{
		if (s->type() == GraphicType::Polyline)
		{// check for self-intersection
			auto result = cad::split(((Polyline*)s)->coordinates());
			if (result.size() > 1)
			{
				removed.push_back(s);
				for (std::vector<glm::dvec2> points : result)
				{
					Shape* p = nullptr;
					if (points.size() == 2)
					{
						p = new Line(_render);
						((Line*)p)->set(points[0], points[1]);
					}
					else
					{
						p = new Polyline(_render);
						((Polyline*)p)->points(points);
					}
					p->parent(s->parent());
					shapes.push_back(p);
				}
			}
			else
				shapes.push_back(s);
		}
		else
			shapes.push_back(s);
	}

	std::vector<std::vector<glm::dvec2>> list_points;
	list_points.reserve(shapes.size());
	for (size_t i = 0; i < shapes.size(); i++)
		list_points.push_back(std::vector<glm::dvec2>());

	for (size_t i = 0; i < shapes.size(); i++)
	{
		for (size_t j = i+1; j < shapes.size(); j++)
		{
			Shape* a = shapes[i], * b = shapes[j];

			if (geometry::rectangle_intersect(a->topLeft(), a->bottomRight(), b->topLeft(), b->bottomRight()) ||
				geometry::rectangle_contains(a->topLeft(), a->bottomRight(), b->topLeft(), b->bottomRight()) ||
				geometry::rectangle_contains(b->topLeft(), b->bottomRight(), a->topLeft(), a->bottomRight()))
			{
				// a spline (lines and arcs) crosses any other shape: the crossings of the two curves
				if (a->type() == GraphicType::Spline || b->type() == GraphicType::Spline)
				{
					Curve ca = cad_extend::curve_of(a), cb = cad_extend::curve_of(b);
					for (glm::dvec2 p : cad_cut::intersections(ca, cb))
					{
						list_points[i].push_back(p);
						list_points[j].push_back(p);
					}
					continue;
				}

				if (a->type() == GraphicType::Circle && b->type() == GraphicType::Line
					|| a->type() == GraphicType::Arc && b->type() == GraphicType::Line
					|| a->type() == GraphicType::Arc && b->type() == GraphicType::Circle
					|| a->type() == GraphicType::Polyline && b->type() == GraphicType::Line
					|| a->type() == GraphicType::Ellipse && b->type() == GraphicType::Line
					|| a->type() == GraphicType::Polyline && b->type() == GraphicType::Circle
					|| a->type() == GraphicType::Ellipse && b->type() == GraphicType::Circle
					|| a->type() == GraphicType::Polyline && b->type() == GraphicType::Arc
					|| a->type() == GraphicType::Ellipse && b->type() == GraphicType::Arc)
				{
					Shape* c = a;
					a = b; b = c;
				}

				if (a->type() == GraphicType::Line)
				{
					if (b->type() == GraphicType::Line)
					{
						glm::dvec2 p = glm::dvec2();
						if (geometry::segment_segment_intersect(((Line*)a)->p1(), ((Line*)a)->p2(), ((Line*)b)->p1(), ((Line*)b)->p2(), p))
						{
							list_points[i].push_back(p);
							list_points[j].push_back(p);
						}
					}
					else if (b->type() == GraphicType::Circle)
					{
						glm::dvec2 p[2] = { glm::dvec2(),glm::dvec2() };
						int count = geometry::segment_circle_intersect(((Line*)a)->p1(), ((Line*)a)->p2(), ((Circle*)b)->center(), ((Circle*)b)->radius(), p);
						if (count > 0)
						{
							for (int index = 0; index < count; index++)
							{
								list_points[i].push_back(p[index]);
								list_points[j].push_back(p[index]);
							}
						}
					}
					else if (b->type() == GraphicType::Arc)
					{
						Arc* s = (Arc*)b;
						glm::dvec2 p[2] = { glm::dvec2(),glm::dvec2() };
						bool reversed = false;
						if (reversed = s->cw())
							s->reverse();
						int count = geometry::segment_arc_intersect(((Line*)a)->p1(), ((Line*)a)->p2(), s->start_angle(), s->center(), s->stop_angle(), s->radius(), s->cw(), p);
						if (count > 0)
						{
							for (int index = 0; index < count; index++)
							{
								list_points[i].push_back(p[index]);
								list_points[j].push_back(p[index]);
							}
						}
						if (reversed)
							s->reverse();
					}
					else if (b->type() == GraphicType::Ellipse || b->type() == GraphicType::Polyline)
					{
						auto coordinates = b->type() == GraphicType::Ellipse ? ((Ellipse*)b)->coordinates() : ((Polyline*)b)->coordinates();
						std::vector<glm::dvec2> points = std::vector<glm::dvec2>();
						if (geometry::segment_polyline_intersect(((Line*)a)->p1(), ((Line*)a)->p2(), coordinates, points))
						{
							for (glm::dvec2 p : points)
							{
								list_points[i].push_back(p);
								list_points[j].push_back(p);
							}
						}
					}
				}
				else if (a->type() == GraphicType::Circle)
				{
					if (b->type() == GraphicType::Circle)
					{
						Circle* c1 = (Circle*)a;
						Circle* c2 = (Circle*)b;
						glm::dvec2 p[2] = { glm::dvec2(),glm::dvec2() };
						int count = geometry::circle_circle_intersect(c1->center(), c1->radius(), c2->center(), c2->radius(), p);
						if (count > 0)
						{
							for (int index = 0; index < count; index++)
							{
								list_points[i].push_back(p[index]);
								list_points[j].push_back(p[index]);
							}
						}
					}
					else if (b->type() == GraphicType::Arc)
					{
						Circle* c = (Circle*)a;
						Arc* s = (Arc*)b;
						bool reversed = false;
						if (reversed = s->cw())
							s->reverse();
						glm::dvec2 p[2] = { glm::dvec2(),glm::dvec2() };
						int count = geometry::arc_circle_intersect(s->start_angle(), s->center(), s->stop_angle(), s->radius(), s->cw(), c->center(), c->radius(), p);
						if (count > 0)
						{
							for (int index = 0; index < count; index++)
							{
								list_points[i].push_back(p[index]);
								list_points[j].push_back(p[index]);
							}
						}
						if (reversed)
							s->reverse();
					}
					else if (b->type() == GraphicType::Ellipse || b->type() == GraphicType::Polyline)
					{
						auto coordinates = b->type() == GraphicType::Ellipse ? ((Ellipse*)b)->coordinates() : ((Polyline*)b)->coordinates();
						std::vector<glm::dvec2> points = std::vector<glm::dvec2>();
						if (geometry::circle_polyline_intersect(((Circle*)a)->center(), ((Circle*)a)->radius(), coordinates, points))
						{
							for (glm::dvec2 p : points)
							{
								list_points[i].push_back(p);
								list_points[j].push_back(p);
							}
						}
					}
				}
				else if (a->type() == GraphicType::Arc)
				{
					if (b->type() == GraphicType::Arc)
					{
						Arc* c1 = (Arc*)a;
						Arc* c2 = (Arc*)b;
						bool reversed1 = false;
						if (reversed1 = c1->cw())
							c1->reverse();
						bool reversed2 = false;
						if (reversed2 = c2->cw())
							c2->reverse();
						glm::dvec2 p[2] = { glm::dvec2(),glm::dvec2() };
						int count = geometry::arc_arc_intersect(c1->start_angle(),c1->center(),  c1->stop_angle(), c1->radius(), c1->cw(), c2->start_angle(), c2->center(), c2->stop_angle(), c2->radius(), c2->cw(), p);
						if (count > 0)
						{
							for (int index = 0; index < count; index++)
							{
								list_points[i].push_back(p[index]);
								list_points[j].push_back(p[index]);
							}
						}
						if (reversed1)
							c1->reverse();
						if (reversed2)
							c2->reverse();
					}
					else if (b->type() == GraphicType::Ellipse || b->type() == GraphicType::Polyline)
					{
						bool reversed = false;
						if (reversed = ((Arc*)a)->cw())
							((Arc*)a)->reverse();
						auto coordinates = b->type() == GraphicType::Ellipse ? ((Ellipse*)b)->coordinates() : ((Polyline*)b)->coordinates();
						std::vector<glm::dvec2> points = std::vector<glm::dvec2>();
						if (geometry::arc_polyline_intersect(((Arc*)a)->start_angle(), ((Arc*)a)->center(), ((Arc*)a)->stop_angle(), ((Arc*)a)->radius(), ((Arc*)a)->cw(), coordinates, points))
						{
							for (glm::dvec2 p : points)
							{
								list_points[i].push_back(p);
								list_points[j].push_back(p);
							}
						}
						if (reversed)
							((Arc*)a)->reverse();
					}
				}
				else if (a->type() == GraphicType::Polyline || a->type() == GraphicType::Ellipse)
				{
					if (b->type() == GraphicType::Ellipse || b->type() == GraphicType::Polyline)
					{
						auto coord1 = a->type() == GraphicType::Ellipse ? ((Ellipse*)a)->coordinates() : ((Polyline*)a)->coordinates();
						auto coord2 = b->type() == GraphicType::Ellipse ? ((Ellipse*)b)->coordinates() : ((Polyline*)b)->coordinates();
						std::vector<glm::dvec2> points = std::vector<glm::dvec2>();
						if (geometry::polyline_polyline_intersect(coord1, coord2, points))
						{
							for (glm::dvec2 p : points)
							{
								list_points[i].push_back(p);
								list_points[j].push_back(p);
							}
						}
					}
				}
			}
		}
	}

	// we look for new created shapes
	std::vector<Shape*> new_shapes;
	for (int i = 0; i < shapes.size(); i++)
	{
		if (list_points[i].size() > 0)
		{
			//if (shapes[i]->type() == GraphicType::Line)
			//{
				std::vector<Shape*> r = cad::split(shapes[i], list_points[i]);

				// we get sure that a is from original shape list before including it into removed list
				if (std::find(original.begin(), original.end(), shapes[i]) != original.end())
					removed.push_back(shapes[i]);
				new_shapes.insert(new_shapes.end(), r.begin(), r.end());
			//}
		}
		else if(std::find(original.begin(), original.end(), shapes[i]) == original.end())
			new_shapes.push_back(shapes[i]);
	}

	if (removed.size() > 0 || new_shapes.size() > 0)
	{
		History::begin_undo_record();
		
		remove(removed);
		add(new_shapes);

		History::end_undo_record();
	}

	// put back unmodified shapes to new_shape list to set the new selected list
	for (Shape* s : original)
	{
		if (std::find(removed.begin(), removed.end(), s) == removed.end())
			new_shapes.push_back(s);
	}

	unselect_all();
	select(new_shapes);
}

void ModCad::set_reference_to_text()
{
	Text* t = nullptr;
	Shape* s = nullptr;

	for (int i = 0; i < 2 && i < (int)_document->selected().size(); i++)
	{
		if (_document->selected()[i]->type() == GraphicType::Text)
			t = (Text*)_document->selected()[i];
		else if (_document->selected()[i]->shape())
			s = (Shape*)_document->selected()[i];
	}

	if (s != nullptr && t != nullptr)
		link_text(t, s);
}

void ModCad::link_text(Text* t, Shape* s)
{
	if (s == nullptr || t == nullptr || s->type() == GraphicType::Text)
		return;

	auto before = t->write();
	t->reference_path(std::vector<glm::dvec2>(), false);

	bool closed = false;
	std::vector<glm::dvec2> coordinates = chain_coordinates(s, closed);

	t->reference(s->id());
	t->reference_path(coordinates, closed);
	t->reference_pos(0);
	t->compute();
	History::undo(HistoryActionType::Modify, before);

	// the text stays selected: its properties show the position and the side
	unselect_all();
	select(std::vector<Shape*>({ t }));
}

std::vector<glm::dvec2> ModCad::chain_coordinates(Shape* s, bool& closed)
{
	std::vector<Shape*> shapes = look_for_siblings(s);
	std::vector<glm::dvec2> coordinates = cad::get_raw_coordinates(shapes);

	closed = false;
	if (shapes.size() == 1)
	{
		if (shapes[0]->type() == GraphicType::Circle || shapes[0]->type() == GraphicType::Ellipse)
			closed = true;
	}
	return coordinates;
}

Shape* ModCad::find_shape(int id)
{
	for (Layer* l : _document->layers())
	{
		Shape* s = l->shape((unsigned int)id);
		if (s != nullptr)
			return s;
	}
	return nullptr;
}

int ModCad::refresh_texts(const std::vector<Text*>& only)
{
	std::vector<Text*> texts = only;
	if (texts.empty())
	{
		for (Layer* l : _document->layers())
			for (Shape* s : l->shapes())
				if (s->type() == GraphicType::Text && ((Text*)s)->reference() != -1)
					texts.push_back((Text*)s);
	}

	int updated = 0;
	for (Text* t : texts)
	{
		if (t->reference() == -1)
			continue;
		// the curve the text is linked to: a text whose curve has been deleted keeps its last path
		Shape* s = find_shape(t->reference());
		if (s == nullptr)
			continue;

		bool closed = false;
		auto coordinates = chain_coordinates(s, closed);
		if (coordinates.size() < 2)
			continue;
		double position = t->reference_pos();
		t->reference_path(coordinates, closed);
		t->reference_pos(position);
		t->compute();
		updated++;
	}
	return updated;
}

// the hint displayed while the click on the curve is expected
void ModCad::draw_link_hint()
{
	if (_link_text == nullptr)
		return;
	const char* text = Lang::l("TEXT_LINK_HINT");
	ImDrawList* list = ImGui::GetForegroundDrawList();
	ImVec2 size = ImGui::CalcTextSize(text);
	ImVec2 position(_left + (_width - size.x) / 2.0f, _top + 12.0f);
	list->AddRectFilled(ImVec2(position.x - 10, position.y - 6), ImVec2(position.x + size.x + 10, position.y + size.y + 6), IM_COL32(20, 20, 20, 220), 4.0f);
	list->AddText(position, IM_COL32(255, 220, 90, 255), text);
}

std::vector<Shape*> ModCad::look_for_siblings(Shape* s)
{
	std::vector<Shape*> result;
	result.push_back(s);

	if (s->type() == GraphicType::Line || s->type() == GraphicType::Arc || s->type() == GraphicType::Polyline || s->type() == GraphicType::Spline)
	{
		// two ends are the same point under this distance: the drawings imported from a DXF are rarely exact (a gap of 0.001
		// is common), and a contour which does not close can not be machined. The ends of the lines are moved onto each other.
		const double tolerance = geometry::ERR_FLOAT2;

		std::vector<Shape*> shapes;
		for (Shape* shape : _document->layer_of(s)->shapes())
			if (shape != s && (shape->type() == GraphicType::Line || shape->type() == GraphicType::Arc || shape->type() == GraphicType::Polyline || shape->type() == GraphicType::Spline))
				shapes.push_back(shape);

		if (shapes.size() > 0)
		{
			glm::dvec2 left = s->first(), right = s->last();

			std::vector<Shape*>::iterator it = shapes.begin();
			while(it != shapes.end())
			{
				if (geometry::distance((*it)->last(), right) < tolerance)
				{
					if ((*it)->type() == GraphicType::Line)
						((Line*)(*it))->p2(right);
					(*it)->reverse();
				}

				if (geometry::distance((*it)->first(), left) < tolerance)
				{
					if ((*it)->type() == GraphicType::Line)
						((Line*)(*it))->p1(left);
					(*it)->reverse();
				}

				if (geometry::distance((*it)->first(), right) < tolerance)
				{
					right = (*it)->last();
					result.push_back((*it));
					shapes.erase(it);
					it = shapes.begin();
				}
				else if (geometry::distance((*it)->last(), left) < tolerance)
				{
					left = (*it)->first();
					result.insert(result.begin(), (*it));
					shapes.erase(it);
					it = shapes.begin();
				}
				else
					it++;
			}
		}
	}

	return result;
}

#ifdef _DEBUG
// development helpers, called from the Debug menu (debug build only)
void ModCad::debug_offset()
{
	if (_document->selected().empty() || !_document->selected()[0]->shape())
		return;

	auto shapes = look_for_siblings((Shape*)_document->selected()[0]);
	std::vector<Shape*> splines;

	float o = -6.4f;
	if (shapes[0]->type() == GraphicType::Text)
	{
		auto coordinates = ((Text*)shapes[0])->coordinates();
		int count = 0;
		for (std::vector<glm::dvec2> points : coordinates)
		{
			Spline* s = cad::to_spline(points, _render);
			if (s->size() > 1 && count == 3)
			{
				s->offset(o);
				splines.push_back(s);
			}
			count++;
		}
	}
	else
	{
		Spline* s = cad::to_spline(shapes, _render);

		if (s != nullptr)
		{
			s->offset(o);
			splines.push_back(s);
		}
	}
	if (splines.size() > 0)
	{
		History::begin_undo_record();
		remove(shapes);
		for (Shape* s : splines)
		{
			_document->current_layer()->add(s);
			History::undo(HistoryActionType::Add, s->write());
		}
		History::end_undo_record();
		select(splines);
	}
}

void ModCad::debug_convert_toolpath_to_spline()
{
	if (_document->selected().empty() || !_document->selected()[0]->toolpath())
		return;

	Toolpath* t = (Toolpath*)(Shape*)_document->selected()[0];
	std::vector<Shape*> splines;
	History::begin_undo_record();
	for (Curve& c : t->coordinates())
	{
		Spline* s = new Spline(_render);
		s->add(c);
		s->done(true);
		s->compute();
		_document->current_layer()->add(s);
		splines.push_back(s);
		History::undo(HistoryActionType::Add, s->write());
	}
	History::end_undo_record();
	_document->current_group()->remove(t);
	select(splines);
}
#endif

void ModCad::connect_shapes()
{
	double precision = geometry::ERR_FLOAT3;

	for (Layer* l : _document->layers())
	{
		std::list<Shape*> shapes;
		for (Shape* s : l->shapes())
		{
			if (s->type() == GraphicType::Line || s->type() == GraphicType::Arc || s->type() == GraphicType::Polyline)
				shapes.push_back(s);
		}

		if (shapes.size() < 2)
			return;

		bool end = false, found = false;
		std::list<Shape*>::iterator it = shapes.begin(), previous;
		std::vector<Shape*> construction;
		construction.push_back(*it);
		shapes.pop_front();
		it = shapes.begin();
		int i = 0, j = 0;

		while (shapes.size() > 0)
		{
			i++;
			j = (int)shapes.size();
			Shape* s1 = construction.back();
			Shape* s2 = (*it);

			if (are_shapes_connected(s1, s2, precision, true))
			{
				construction.push_back(s2);
				previous = it;
				it = std::next(it);
				if (it == shapes.end())
				{
					it = shapes.begin();
					shapes.pop_back();
				}
				else
				{
					shapes.erase(previous);
				}
				if (construction.size() > 1)
				{
					if (are_shapes_connected(construction.back(),construction.front(), precision, false))
						end = true;
				}
				found = true;
			}
			else
			{
				it = std::next(it);
				if (it == shapes.end())
				{
					if (found && shapes.size() > 0)
					{
						it = shapes.begin();
						found = false;
					}
					else
						end = true;
				}
			}

			if (end)
			{
				found = false;
				construction.clear();
				j = (int)shapes.size();
				if (shapes.size() > 0)
				{
					construction.push_back(shapes.front());
					shapes.pop_front();
					it = shapes.begin();
					end = false;
				}
			}
		}


	}
}

bool ModCad::are_shapes_connected(Shape* s1, Shape* s2, double precision, bool reverse)
{

	if (s1->last() == s2->first())
	{
		return true;
	}
	else if (geometry::distance(s1->last(), s2->first()) < precision)
	{
		if (s1->type() == GraphicType::Line || s1->type() == GraphicType::Polyline) // try to not modify arcs
		{
			s1->last(s2->first());
			return true;
		}
		else
		{
			s2->first(s1->last());
			return true;
		}
	}
	else if (s1->last() == s2->last())
	{
		s2->reverse();
		return true;
	}
	else if (geometry::distance(s1->last(), s2->last()) < precision)
	{
		s2->reverse();
		if (s1->type() == GraphicType::Line || s1->type() == GraphicType::Polyline) // try to not modify arcs
		{
			s1->last(s2->first());
			return true;
		}
		else
		{
			s2->first(s1->last());
			return true;
		}
	}
	return false;
}

void ModCad::info(std::vector<Shape*> shapes)
{
	Logger::trace(cad::info(shapes));
}

TreeCurve* ModCad::cad_tree()
{
	std::vector<Shape*> candidates;
	std::vector<Shape*> splines;
	std::vector<Curve> curves;
	std::vector<Graphic*> selection;

	for (Graphic* g : _document->selected())
	{
		if (g->shape())
			candidates.push_back((Shape*)g);
	}

	int tag = 0;

	while (candidates.size() > 0)
	{
		auto shapes = look_for_siblings(candidates[0]);

		// stores shapes which are part of tree
		for (Shape* s : shapes)
			if (std::find(selection.begin(), selection.end(), s) == selection.end())
				selection.push_back(s);

		if (shapes[0]->type() == GraphicType::Text)
		{
			shapes[0]->tag(tag);
			auto coordinates = ((Text*)shapes[0])->coordinates();
			if (!coordinates.empty())
			{
				for (std::vector<glm::dvec2> points : coordinates)
				{
					Curve c = cad::to_curve(points);
					// the strokes of a shape font are open: only a contour which comes back to its start is closed
					if (points.size() > 2 && glm::distance(points.front(), points.back()) < 0.001f)
						c.close();
					c.tag(tag);
					c.reference(shapes.front()->id());
					if (c.size() > 1)
						curves.push_back(c);
				}
			}
		}
		else
		{
			Curve c = cad::to_curve(shapes);
			c.tag(tag);
			c.reference(shapes.front()->id());
			if (c.size() >= 2)
			{
				curves.push_back(c);
			}
		}

		for (Shape* s : shapes)
		{
			s->tag(tag);
			auto it = std::find(candidates.begin(), candidates.end(), s);
			if (it != candidates.end())
				candidates.erase(it);
		}

		tag++;
	}

	TreeCurve* tree = new TreeCurve(curves);
	tree->sort();
	tree->cw_alter();

	_document->unselect_all();
	_document->select(selection);

	return tree;
}

void ModCad::store_operation()
{
	_operation_shapes.clear();
	for (Graphic* g : _document->selected())
	{
		if (g->shape())
			_operation_shapes.push_back((Shape*)g);
	}
}



void ModCad::cad_offset(float value)
{
	auto t = std::chrono::high_resolution_clock::now();

	if (_document->selected().size() > 0 && _document->selected()[0]->shape())
	{
		TreeCurve* tree = cad_tree();

		if (tree->size() > 0)
		{
			std::vector<Shape*> off_splines;
			for (TreeCurve* t : tree->children)
			{
				bool cw = t->curve->cw();
				auto curves = t->curves();

				for (Curve c : curves)
				{
					auto curves = c.offset(c.cw() == cw ? value : -value);

					for (Curve c : curves)
					{
						Spline* spline = new Spline(_render);
						spline->add(c);
						spline->close();
						off_splines.push_back(spline);
						spline->done(true);
						spline->compute();
					}
				}
			}
			
			History::begin_undo_record();
			for (Shape* s : off_splines)
			{
				_document->current_layer()->add(s);
				History::undo(HistoryActionType::Add, s->write());
			}
			History::end_undo_record();
			select(off_splines);
		}
		delete tree;
	}
	Logger::log("cad_offset process time (ms): " + std::to_string(std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(std::chrono::high_resolution_clock::now() - t).count()));
}

void ModCad::cad_weiler(int code)
{
	auto t = std::chrono::high_resolution_clock::now();

	if (_document->selected().size() > 0 && _document->selected()[0]->shape())
	{
		std::vector<int> indices;
		TreeCurve* tree = cad_tree();
		std::vector<Curve> result;

		if (tree->size() > 0)
		{
			std::vector<Curve> curves = tree->curves();

			if (curves.size() > 1)
			{
				std::vector<Curve>::iterator it1 = curves.begin();
				while (it1 != curves.end() && curves.size() > 1)
				{
					bool merged = false;
					std::vector<Curve>::iterator it2 = it1 + 1;
					while (it2 != curves.end())
					{
						std::vector<Curve> merged_curves;
						if (code == 0)
							merged_curves = (*it1).boolean_union((*it2));
						else if (code == 1)
							merged_curves = (*it1).boolean_substract((*it2));
						else if (code == 2)
							merged_curves = (*it1).boolean_intersect((*it2));

						if (merged = merged_curves.size() > 0)
						{
							indices.push_back(it2->tag());
							indices.push_back(it1->tag());
							curves.erase(it2);
							curves.erase(it1);
							curves.insert(curves.begin(), merged_curves.begin(), merged_curves.end());
							break;
						}
						else
							it2++;
					}
					if (merged)
						it1 = curves.begin();
					else
						it1++;
				}
			}

			for(Curve& c : curves)
				if (c.index() == -1)
					result.push_back(c);
		}
		delete tree;

		std::vector<Shape*> off_splines;
		for (Curve c : result)
		{
			Spline* spline = new Spline(_render);
			spline->add(c);
			spline->close();
			off_splines.push_back(spline);
			spline->done(true);
			spline->compute();
		}

		std::vector<Shape*> s_to_remove;
		for (Layer* l : _document->layers())
		{
			for (Shape* s : l->shapes())
				if (s->tag() != -1 && std::find(indices.begin(), indices.end(), s->tag()) != indices.end())
					s_to_remove.push_back(s);
				else
					s->tag(-1);
		}

		History::begin_undo_record();
		for (Shape* s : off_splines)
		{
			_document->current_layer()->add(s);
			History::undo(HistoryActionType::Add, s->write());
		}
		for (Shape* s : s_to_remove)
		{
			History::undo(HistoryActionType::Delete, s->write());
			_document->layer_of(s)->remove(s);
		}
		History::end_undo_record();
		select(off_splines);
	}
	Logger::log("cad_offset process time (ms): " + std::to_string(std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(std::chrono::high_resolution_clock::now() - t).count()));
}

// what a click at this point would extend: 0 if there is no line or arc under the point, 1 if nothing stops the
// prolongation, 2 if found (see cad_extend::find)
int ModCad::extend_find(glm::dvec2 point, Shape*& target, bool& at_start, glm::dvec2& result)
{
	return cad_extend::find(_document->layers(), point, target, at_start, result);
}

void ModCad::cad_extend(glm::dvec2 point)
{
	Shape* target = nullptr;
	bool at_start = false;
	glm::dvec2 result;
	int status = extend_find(point, target, at_start, result);

	_extend_preview = false;
	_extend_target = nullptr;

#ifdef _DEBUG
	// development trace of what the click found
	Logger::log("extend: click (" + std::to_string(point.x) + ";" + std::to_string(point.y) + ") status " + std::to_string(status));
	if (target != nullptr && target->type() == GraphicType::Arc)
	{
		Arc* a = (Arc*)target;
		Logger::log("extend: arc start (" + std::to_string(a->start().x) + ";" + std::to_string(a->start().y) + ") stop (" + std::to_string(a->stop().x) + ";" + std::to_string(a->stop().y) +
			") center (" + std::to_string(a->center().x) + ";" + std::to_string(a->center().y) + ") radius " + std::to_string(a->radius()) + " cw " + std::to_string(a->cw()) + " at_start " + std::to_string(at_start));
	}
#endif

	if (status == 0)
	{
		Logger::log(Lang::t("CAD_EXTEND_SELECT"));
		return;
	}
	if (status == 1)
	{
		Logger::log(Lang::t("CAD_EXTEND_NONE"));
		return;
	}

	History::undo(HistoryActionType::Modify, target->write()); // stores the original value
	if (at_start)
		target->first(result);
	else
		target->last(result);
}

// preview of the prolongation under the mouse: the part which would be added, drawn over the drawing
void ModCad::extend_preview(glm::dvec2 point)
{
	Shape* target = nullptr;
	bool at_start = false;
	glm::dvec2 result;

	// the same line or arc, with the same end, gives the same preview: it is not computed again at each mouse move
	if (_extend_target != nullptr && _extend_target->is_over(point))
	{
		bool start = glm::distance(point, _extend_target->first()) <= glm::distance(point, _extend_target->last());
		if (start == _extend_at_start)
			return;
	}

	int status = extend_find(point, target, at_start, result);
	_extend_target = target;
	_extend_at_start = at_start;
	_extend_preview = status == 2;
	if (status != 2)
		return;

	std::vector<glm::vec3> vertices;
	std::vector<glm::dvec2> path;
	if (target->type() == GraphicType::Line)
		path = { at_start ? target->first() : target->last(), result };
	else
	{
		Arc* arc = (Arc*)target;
		path = at_start ? geometry::arc(result, arc->center(), arc->start(), arc->cw()) : geometry::arc(arc->stop(), arc->center(), result, arc->cw());
	}
	for (size_t i = 0; i + 1 < path.size(); i++)
	{
		vertices.push_back(glm::vec3(path[i], 0.0f));
		vertices.push_back(glm::vec3(path[i + 1], 0.0f));
	}

	// a cross on the point reached
	double size = ANCHOR_SIZE / _camera->scale();
	vertices.push_back(glm::vec3(result.x - size, result.y - size, 0.0f));
	vertices.push_back(glm::vec3(result.x + size, result.y + size, 0.0f));
	vertices.push_back(glm::vec3(result.x - size, result.y + size, 0.0f));
	vertices.push_back(glm::vec3(result.x + size, result.y - size, 0.0f));

	if (_b_extend == nullptr)
		_b_extend = _render->create_buffer(vertices);
	else
		_b_extend->flush(vertices);
}

// cut the shapes under the click into two at the clicked point (or at their crossing, when the click aims at one)
void ModCad::cad_cut(glm::dvec2 mouse, glm::dvec2 snapped)
{
	std::vector<Shape*> removed, created;
	for (cad_cut::Cut& cut : cad_cut::find(_document->layers(), mouse, snapped))
	{
		// the tool cuts the shapes itself (a cut on a vertex or on an end is common with the magnet)
		std::vector<Shape*> pieces = cad_cut::split_shape(cut.shape, cut.point);
		if (pieces.empty())
			continue;
		removed.push_back(cut.shape);
		created.insert(created.end(), pieces.begin(), pieces.end());
	}

	if (removed.empty())
	{
		Logger::log(Lang::t("CAD_CUT_NONE"));
		return;
	}

	History::begin_undo_record();
	remove(removed);
	add(created);
	History::end_undo_record();
}

void ModCad::cad_origin()
{
	std::string modify;

	auto m = glm::translate(glm::vec3(-_magnet_point.x, -_magnet_point.y, 1.0f));
	for (Layer* l : _document->layers())
	{
		for(Shape* s : l->shapes())
		{
			modify += s->write() + "\n"; // for history modification record, stores original value
			s->transform(m); // processing shape move
		}
	}
	History::undo(HistoryActionType::Modify, modify);

	// the texts follow their curves
	refresh_texts();

	//_render->camera()->mouseRightDown();
	//_render->camera()->mouseMove(_magnet_point.x - _left, _magnet_point.y - _top);
	//_render->camera()->mouseRightUp();
}

void ModCad::cad_symmetry()
{
	std::vector<Graphic*> created;
	if (_document->selected().size() > 0 && _document->selected()[0]->shape())
	{
		Shape* symetry = (Shape*)_document->selected()[0];
		if (symetry->type() == GraphicType::Line)
		{
			auto p1 = ((Line*)symetry)->p1();
			auto p2 = ((Line*)symetry)->p2();
			for (Shape* s : _operation_shapes)
			{
				Shape* c = s->symmetry(p1, p2);
				_document->current_layer()->add(c);
				created.push_back(c);
			}
		}
		else if (symetry->type() == GraphicType::Point)
		{
			auto p1 = ((Point*)symetry)->p1();
			for (Shape* s : _operation_shapes)
			{
				Shape* c = s->symmetry(p1);
				_document->current_layer()->add(c);
				created.push_back(c);
			}
		}
	}
	if (created.size() > 0)
	{
		History::begin_undo_record();
		for(Graphic* g : created)
			History::undo(HistoryActionType::Add, g->write());
		History::end_undo_record();
	}
	_document->unselect_all();
	_document->select(created);
	_cad_creation = GraphicType::None;
}

void ModCad::cad_scale(float value)
{
	std::vector<Graphic*> created;
	for(Graphic* g : _document->selected())
	{
		if (g->shape())
		{
			auto m = glm::scale(glm::vec3(value, value, 1.0f));
			Shape* s = ((Shape*)g)->clone();
			s->transform(m);
			_document->current_layer()->add(s);
			created.push_back(s);
		}
	}
	if (created.size() > 0)
	{
		History::begin_undo_record();
		for (Graphic* g : created)
			History::undo(HistoryActionType::Add, g->write());
		History::end_undo_record();
	}
	_document->unselect_all();
	_document->select(created);
	_cad_creation = GraphicType::None;
}

void ModCad::cad_rotation(float value)
{
	std::vector<Graphic*> created;
	for (Graphic* g : _operation_shapes)
	{
		if (g->shape())
		{
			auto m = glm::translate(glm::vec3(-_left_mouse_mag.x, -_left_mouse_mag.y, 1.0f));
			m = glm::rotate(glm::radians(value), glm::vec3(0, 0, 1.0f)) * m;
			m = glm::translate(glm::vec3(+_left_mouse_mag.x, +_left_mouse_mag.y, 1.0f)) * m;
			Shape* s = ((Shape*)g)->clone();
			s->transform(m);
			_document->current_layer()->add(s);
			created.push_back(s);
		}
	}
	if (created.size() > 0)
	{
		History::begin_undo_record();
		for (Graphic* g : created)
			History::undo(HistoryActionType::Add, g->write());
		History::end_undo_record();
	}
	_document->unselect_all();
	_document->select(created);
	_cad_creation = GraphicType::None;
}

void ModCad::cad_fillet(float value)
{
	if (_document->selected().size() > 0 && _document->selected()[0]->shape())
	{
		std::vector<Shape*> shapes;
		for (Graphic* g : _document->selected())
		{
			if (g->shape())
				shapes.push_back(((Shape*)g));
		}

		auto result = cad::fillet(shapes, value);

		std::string history_modify = "", history_add = "";

		for (auto s : result)
		{
			bool new_shape = true;
			for (auto c : shapes)
			{
				if (s->id() == c->id())
				{
					history_modify += c->write() + "\n";
					c->read(s->write());
					new_shape = false;
					break;
				}
			}
			if (new_shape)
			{
				_document->current_layer()->add(s);
				history_add += s->write() + "\n";
			}
		}

		History::begin_undo_record();
		History::undo(HistoryActionType::Add, history_add);
		History::undo(HistoryActionType::Modify, history_modify);
		History::end_undo_record();
	}
}

// helpers reading the parameters of the commands sent by the scripts
static glm::dvec2 cmd_point(const std::vector<std::string>& d, size_t i)
{
	return glm::dvec2((float)std::atof(d[i].c_str()), (float)std::atof(d[i + 1].c_str()));
}

static float cmd_float(const std::vector<std::string>& d, size_t i)
{
	return (float)std::atof(d[i].c_str());
}

static GraphicType cmd_type(const std::string& kind)
{
	if (kind == "L") return GraphicType::Line;
	if (kind == "C") return GraphicType::Circle;
	if (kind == "A") return GraphicType::Arc;
	if (kind == "P") return GraphicType::Point;
	if (kind == "E") return GraphicType::Ellipse;
	if (kind == "PL") return GraphicType::Polyline;
	if (kind == "S") return GraphicType::Spline;
	if (kind == "T") return GraphicType::Text;
	return GraphicType::None;
}

// set the parameters of a shape from a command, d[o] is the first parameter. Returns false if the parameters are not valid,
// the shape is not modified in this case
static bool cmd_apply(Shape* s, const std::string& kind, const std::vector<std::string>& d, size_t o)
{
	size_t n = d.size() - o;

	if (kind == "L")
	{
		if (n < 4) return false;
		((Line*)s)->set(cmd_point(d, o), cmd_point(d, o + 2));
	}
	else if (kind == "C")
	{
		if (n < 3 || cmd_float(d, o + 2) <= 0) return false;
		((Circle*)s)->set(cmd_point(d, o), cmd_float(d, o + 2));
	}
	else if (kind == "A")
	{
		if (n < 7) return false;
		((Arc*)s)->set(cmd_point(d, o), cmd_point(d, o + 2), cmd_point(d, o + 4), std::atoi(d[o + 6].c_str()) != 0);
	}
	else if (kind == "P")
	{
		if (n < 2) return false;
		((Point*)s)->p1(cmd_point(d, o));
	}
	else if (kind == "E")
	{
		// center, major, minor, start, stop, angle
		if (n < 7 || cmd_float(d, o + 2) <= 0 || cmd_float(d, o + 3) <= 0) return false;
		((Ellipse*)s)->set(cmd_point(d, o), cmd_float(d, o + 3), cmd_float(d, o + 2), cmd_float(d, o + 4), cmd_float(d, o + 5), cmd_float(d, o + 6));
	}
	else if (kind == "PL")
	{
		// mode, then the points
		static const char* modes[] = { "polyline", "bspline", "natural_cubic", "lagrange", "catmull", "bezier" };
		if (n < 5) return false;
		int mode = -1;
		for (int i = 0; i < 6; i++)
		{
			if (d[o] == modes[i])
				mode = i;
		}
		if (mode < 0) return false;

		std::vector<glm::dvec2> points;
		for (size_t i = o + 1; i + 1 < d.size(); i += 2)
			points.push_back(cmd_point(d, i));

		((Polyline*)s)->mode((PolylineMode)mode);
		((Polyline*)s)->points(points);
	}
	else if (kind == "S")
	{
		// segments: L:x:y for a line, A:x:y:cx:cy:r:cw or C:x:y:cx:cy:r:cw for an arc or a circle
		std::vector<Segment> segments;
		size_t i = o;
		while (i < d.size())
		{
			if (d[i] == "L" && i + 2 < d.size())
			{
				segments.push_back(Segment(cmd_point(d, i + 1)));
				i += 3;
			}
			else if ((d[i] == "A" || d[i] == "C") && i + 6 < d.size())
			{
				segments.push_back(Segment(cmd_point(d, i + 1), cmd_point(d, i + 3), cmd_float(d, i + 5), std::atoi(d[i + 6].c_str()) != 0, d[i] == "A" ? SegmentType::Arc : SegmentType::Circle));
				i += 7;
			}
			else
				return false;
		}
		if (segments.size() < 2) return false;

		auto sp = (Spline*)s;
		sp->curve().clear();
		for (auto& segment : segments)
		{
			if (segment.type == SegmentType::Line)
				sp->add(segment.point);
			else
				sp->add(segment.point, segment.center, segment.radius, segment.cw, segment.type);
		}
	}
	else if (kind == "T")
	{
		// x, y, height, inter, bold, italic, family, then the text (it can contain ':')
		if (n < 7) return false;
		std::string text;
		for (size_t i = o + 7; i < d.size(); i++)
			text += (i > o + 7 ? ":" : "") + d[i];

		auto t = (Text*)s;
		t->set(text, d[o + 6], std::atoi(d[o + 5].c_str()) != 0, std::atoi(d[o + 4].c_str()) != 0, cmd_float(d, o + 2));
		t->inter(cmd_float(d, o + 3));
		t->p1(cmd_point(d, o));
	}
	else
		return false;

	return true;
}

Shape* ModCad::find_shape(unsigned int id)
{
	for (Layer* l : _document->layers())
	{
		for (Shape* s : l->shapes())
		{
			if (s->id() == id)
				return s;
		}
	}
	return nullptr;
}

void ModCad::insert(std::string code)
{
	auto data = stringex::split(code, ':');
	if (data.empty())
		return;

	// G:text -> write in the log
	if (data[0] == "G")
	{
		std::string text;
		for (size_t i = 1; i < data.size(); i++)
			text += (i > 1 ? ":" : "") + data[i];
		Logger::log("Script: " + text);
		return;
	}

	// Y:name -> the next shapes go into this layer, no name goes back to the current layer
	if (data[0] == "Y")
	{
		_script_layer = "";
		for (size_t i = 1; i < data.size(); i++)
			_script_layer += (i > 1 ? ":" : "") + data[i];
		return;
	}

	// D:id -> delete a shape
	if (data[0] == "D" && data.size() > 1)
	{
		auto s = find_shape((unsigned int)std::stoul(data[1]));
		Layer* layer = s != nullptr ? _document->layer_of(s) : nullptr;
		if (layer == nullptr)
		{
			Logger::error("Script: shape " + data[1] + " not found");
			return;
		}

		if (layer->locked())
		{
			Logger::error("Script: shape " + data[1] + " is on a locked layer, it is not deleted");
			return;
		}

		History::undo(HistoryActionType::Delete, s->write());
		s->selected(false);
		auto& selection = _document->selected();
		selection.erase(std::remove(selection.begin(), selection.end(), (Graphic*)s), selection.end());
		layer->remove(s);
		return;
	}

	// KIND:parameters -> add a shape
	// M:id:KIND:parameters -> change the parameters of a shape, the id and the type do not change
	bool modify = data[0] == "M";
	size_t first = modify ? 3 : 1;
	if (data.size() < first)
		return;

	const std::string kind = data[first - 1];
	GraphicType type = cmd_type(kind);
	if (type == GraphicType::None)
	{
		Logger::error("Script: unknown command " + kind);
		return;
	}

	Shape* shape = nullptr;
	if (modify)
	{
		shape = find_shape((unsigned int)std::stoul(data[1]));
		if (shape == nullptr)
		{
			Logger::error("Script: shape " + data[1] + " not found");
			return;
		}
		if (shape->type() != type)
		{
			Logger::error("Script: shape " + data[1] + " keeps its type, cannot apply " + kind);
			return;
		}
		if (is_locked(shape))
		{
			Logger::error("Script: shape " + data[1] + " is on a locked layer, it is not modified");
			return;
		}
	}
	else
	{
		switch (type)
		{
		case GraphicType::Line: shape = new Line(_render); break;
		case GraphicType::Circle: shape = new Circle(_render); break;
		case GraphicType::Arc: shape = new Arc(_render); break;
		case GraphicType::Point: shape = new Point(_render); break;
		case GraphicType::Ellipse: shape = new Ellipse(_render); break;
		case GraphicType::Polyline: shape = new Polyline(_render); break;
		case GraphicType::Spline: shape = new Spline(_render); break;
		case GraphicType::Text: shape = new Text(_render); break;
		}
	}

	// the state before the change goes into the history
	std::string before = modify ? shape->write() : "";

	if (!cmd_apply(shape, kind, data, first))
	{
		Logger::error("Script: invalid parameters for " + kind);
		if (!modify)
			delete shape;
		return;
	}

	shape->done(true);
	shape->compute();

	if (modify)
		History::undo(HistoryActionType::Modify, before);
	else
	{
		Layer* layer = _document->current_layer();
		if (!_script_layer.empty())
		{
			// the layer is created if it does not exist
			bool exists = false;
			for (Layer* l : _document->layers())
				exists = exists || l->name() == _script_layer;
			layer = _document->layer(_script_layer);
			if (!exists)
				History::undo(HistoryActionType::Add, layer->write());
		}
		layer->add(shape);
		History::undo(HistoryActionType::Add, shape->write());
	}
}

void ModCad::cad_chamfer(float value)
{
	if (_document->selected().size() > 0 && _document->selected()[0]->shape())
	{
		std::vector<Shape*> shapes;
		for (Graphic* g : _document->selected())
		{
			if (g->shape())
				shapes.push_back(((Shape*)g));
		}

		auto result = cad::chamfer(shapes, value);

		std::string history_modify = "", history_add = "";

		for (auto s : result)
		{
			bool new_shape = true;
			for (auto c : shapes)
			{
				if (s->id() == c->id())
				{
					history_modify += c->write() + "\n";
					c->read(s->write());
					new_shape = false;
					break;
				}
			}
			if (new_shape)
			{
				_document->current_layer()->add(s);
				history_add += s->write() + "\n";
			}
		}

		History::begin_undo_record();
		History::undo(HistoryActionType::Add, history_add);
		History::undo(HistoryActionType::Modify, history_modify);
		History::end_undo_record();
	}
}

// true if the selection is a group: it has shapes and each one is in a block (the selection takes a block whole); shapes: their number
bool ModCad::selection_grouped(int& shapes)
{
	shapes = 0;
	bool grouped = true;
	for (Graphic* g : _document->selected())
		if (g->shape())
		{
			shapes++;
			if (((Shape*)g)->block().empty())
				grouped = false;
		}
	return shapes > 0 && grouped;
}

// the selected shapes are gathered in a new block (the blocks they were part of are included whole: the selection takes them whole)
void ModCad::cad_block_create()
{
	std::vector<Shape*> shapes;
	for (Graphic* g : _document->selected())
		if (g->shape() && !is_locked((Shape*)g))
			shapes.push_back((Shape*)g);

	if (shapes.size() < 2)
	{
		_message_box.display(Lang::t("ERROR") + "###MSG_BOX", Lang::l("ERR_BLOCK_SELECTION"));
		return;
	}

	auto names = _document->blocks();
	std::string name;
	for (int i = 1; name.empty() || std::find(names.begin(), names.end(), name) != names.end(); i++)
		name = Lang::t("CAD_BLOCK") + "_" + std::to_string(i);

	History::begin_undo_record();
	for (Shape* s : shapes)
	{
		History::undo(HistoryActionType::Modify, s->write());
		_document->block_set(s, name);
	}
	History::end_undo_record();
}

// the shapes of the selected blocks are free again
// the shapes of the selected blocks are free again
void ModCad::cad_block_explode()
{
	std::vector<Shape*> shapes;
	for (Graphic* g : _document->selected())
		if (g->shape() && !((Shape*)g)->block().empty() && !is_locked((Shape*)g))
			shapes.push_back((Shape*)g);

	if (shapes.empty())
		return;

	History::begin_undo_record();
	for (Shape* s : shapes)
	{
		History::undo(HistoryActionType::Modify, s->write());
		_document->block_set(s, "");
	}
	History::end_undo_record();
}

// nesting: the polygon of a closed contour, and the contour moved away from its inside or towards it
// polygon of a closed curve, the arcs are cut so that the chord is at most 0.1 from the arc
static nesting::Ring nest_ring(Curve& curve)
{
	const float pi = 3.14159265358979f;
	nesting::Ring ring;
	size_t count = curve.size();
	for (size_t i = 0; i < count; i++)
	{
		Segment& s = curve[i];
		if (s.type == SegmentType::Line)
		{
			ring.push_back(s.point);
			continue;
		}
		bool circle = s.type == SegmentType::Circle;
		if (!circle && i + 1 >= count)
			break;
		double radius = s.radius;
		float step = radius > 0.2 ? (float)(2 * std::acos(std::max(0.0, 1 - 0.1 / radius))) : pi / 4;
		step = std::clamp(step, 0.035f, 0.26f);
		glm::dvec2 end = circle ? s.point : curve[i + 1].point;
		double a1 = std::atan2(s.point.y - s.center.y, s.point.x - s.center.x);
		double a2 = std::atan2(end.y - s.center.y, end.x - s.center.x);
		double sweep = s.cw ? a1 - a2 : a2 - a1;
		while (sweep < 0)
			sweep += 2 * pi;
		if (circle || sweep < 1e-6f)
			sweep = 2 * pi;
		int n = std::max(2, (int)std::ceil(sweep / step));
		for (int k = 0; k < n; k++)
		{
			double a = a1 + (s.cw ? -1 : 1) * sweep * k / n;
			ring.push_back(s.center + glm::dvec2(std::cos(a), std::sin(a)) * (double)radius);
		}
		if (circle)
			break;
	}
	// the closing point repeats the first one
	if (ring.size() > 1 && glm::distance(ring.front(), ring.back()) < 1e-4f)
		ring.pop_back();
	return ring;
}

static float nest_ring_area(const nesting::Ring& r)
{
	double s = 0;
	for (size_t i = 0, j = r.size() - 1; i < r.size(); j = i++)
		s += (double)r[j].x * r[i].y - (double)r[i].x * r[j].y;
	return (float)std::fabs(s * 0.5);
}

// the ring moved away from its inside (grow) or towards it by the distance
static nesting::Ring nest_grown(Curve& curve, float distance, bool grow)
{
	nesting::Ring base = nest_ring(curve);
	if (distance <= 0 || base.size() < 3)
		return base;
	float area = nest_ring_area(base);
	nesting::Ring best;
	float best_gap = 0;
	for (float sign : { 1.0f, -1.0f })
	{
		Curve c = curve;
		std::vector<Curve> result = c.offset(sign * distance);
		for (Curve& r : result)
		{
			nesting::Ring ring = nest_ring(r);
			if (ring.size() < 3)
				continue;
			float gap = nest_ring_area(ring) - area;
			if (!grow)
				gap = -gap;
			if (gap > best_gap)
			{
				best_gap = gap;
				best = ring;
			}
		}
	}
	// a hole too small to survive the offset is dropped by the caller (empty ring)
	if (best.empty() && grow)
		return base;
	return best;
}

// the parts are the groups of the selection: the largest closed contour of a group is its outline, the closed contours inside it
// are its holes, the ones inside the holes its islands, and so on
void ModCad::cad_nesting()
{
	_nest_parts.clear();

	std::vector<std::string> names;
	for (Graphic* g : _document->selected())
		if (g->shape() && !((Shape*)g)->block().empty() && std::find(names.begin(), names.end(), ((Shape*)g)->block()) == names.end())
			names.push_back(((Shape*)g)->block());

	if (names.empty())
	{
		_message_box.display(Lang::t("ERROR") + "###MSG_BOX", Lang::l("ERR_NESTING_SELECTION"));
		return;
	}

	// cad_tree() works on the selection: each group is selected in turn, then the selection comes back
	std::vector<Graphic*> selection = _document->selected();
	for (const std::string& name : names)
	{
		std::vector<Shape*> shapes = _document->block_shapes(name);
		_document->unselect_all();
		for (Shape* shape : shapes)
			_document->select(shape);

		TreeCurve* tree = cad_tree();
		TreeCurve* outline = nullptr;
		for (TreeCurve* t : tree->children)
			if (t->curve != nullptr && t->curve->closed() && t->curve->size() >= 2 && (outline == nullptr || std::fabs(t->curve->area()) > std::fabs(outline->curve->area())))
				outline = t;

		if (outline != nullptr)
		{
			NestPartInfo info;
			info.name = name;
			info.shapes = shapes;
			info.curves.push_back(*outline->curve);
			std::function<void(TreeCurve*, int)> inside = [&](TreeCurve* node, int depth)
			{
				for (TreeCurve* child : node->children)
				{
					if (child->curve != nullptr && child->curve->closed() && child->curve->size() >= 2)
					{
						info.curves.push_back(*child->curve);
						info.depths.push_back(depth);
					}
					inside(child, depth + 1);
				}
			};
			inside(outline, 1);

			glm::dvec2 mn(1e30f), mx(-1e30f);
			for (glm::dvec2 p : nest_ring(info.curves[0]))
			{
				mn = glm::min(mn, p);
				mx = glm::max(mx, p);
			}
			info.width = (float)(mx.x - mn.x);
			info.height = (float)(mx.y - mn.y);
			_nest_parts.push_back(info);
		}
		delete tree;
	}
	_document->unselect_all();
	_document->select(selection);

	_display_nesting = !_nest_parts.empty();
}

// the settings window, where the nesting is started
// the explanation of a setting: a mark after it, the text appears when the mouse is over it
static void nest_help(const char* key)
{
	ImGui::SameLine();
	ImGui::TextDisabled("(?)");
	if (ImGui::IsItemHovered())
	{
		ImGui::BeginTooltip();
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28);
		ImGui::TextUnformatted(Lang::l(key));
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
	}
}

// two buttons at the bottom of a window: centered, below a separator and a margin
static void nest_buttons(const char* first, const char* second, bool& first_clicked, bool& second_clicked)
{
	ImGui::Spacing();
	ImGui::Separator();
	ImGui::Spacing();
	float width = ImGui::CalcTextSize(first).x + ImGui::CalcTextSize(second).x + ImGui::GetStyle().FramePadding.x * 4 + ImGui::GetStyle().ItemSpacing.x;
	ImGui::SetCursorPosX(std::max(ImGui::GetStyle().WindowPadding.x, (ImGui::GetWindowWidth() - width) / 2));
	first_clicked = ImGui::Button(first);
	ImGui::SameLine();
	second_clicked = ImGui::Button(second);
}

// the calculation of the nesting: a window which blocks the others, the time it takes, and the way to stop it
void ModCad::draw_nesting_wait()
{
	if (!_nest_thread.joinable())
		return;

	if (_nest_finished)
	{
		_nest_thread.join();
		if (!_nest_discard)
			cad_nesting_end();
		return;
	}

	const char* popup = "###NESTING_WAIT";
	ImGui::OpenPopup(popup);
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
	if (ImGui::BeginPopupModal((std::string(Lang::l("NESTING_WAIT_TITLE")) + popup).c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
	{
		ImGui::TextUnformatted(Lang::l("NESTING_WAIT"));
		ImGui::ProgressBar((float)_nest_progress.done, ImVec2(320, 0));
		float length = (float)_nest_progress.length;
		if (length > 0)
			ImGui::Text("%s : %.1f", Lang::l("NESTING_BEST"), length);
		if (_nest_job_options.algorithm != nesting::Algorithm::Greedy)
			ImGui::Text("%s : %d", Lang::l("NESTING_TRIES"), _nest_progress.tries.load());
		bool stop, cancel;
		nest_buttons(Lang::l("NESTING_STOP"), Lang::l("BTN_CANCEL"), stop, cancel);
		if (stop)
			_nest_progress.stop = true;
		if (cancel)
		{
			_nest_discard = true;
			_nest_progress.stop = true;
		}
		ImGui::EndPopup();
	}
}

void ModCad::draw_nesting()
{
	draw_nesting_wait();
	if (!_display_nesting || _nest_thread.joinable())
		return;

	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
	if (!ImGui::Begin((std::string(Lang::l("NESTING")) + "###NESTING_WINDOW").c_str(), &_display_nesting, ImGuiWindowFlags_AlwaysAutoResize))
	{
		ImGui::End();
		return;
	}

	ImGui::SeparatorText(Lang::l("NESTING_SHEET"));
	ImGui::InputFloat(Lang::l("NESTING_WIDTH"), &_nest_width, 0, 0, "%.1f");
	nest_help("NESTING_HELP_SIZE");
	ImGui::InputFloat(Lang::l("NESTING_HEIGHT"), &_nest_height, 0, 0, "%.1f");
	ImGui::InputFloat(Lang::l("NESTING_MARGIN"), &_nest_margin, 0, 0, "%.1f");
	nest_help("NESTING_HELP_MARGIN");
	ImGui::InputFloat(Lang::l("NESTING_SPACING"), &_nest_spacing, 0, 0, "%.1f");
	nest_help("NESTING_HELP_SPACING");

	ImGui::SeparatorText(Lang::l("NESTING_OPTIONS"));
	const char* algorithms[] = { Lang::l("NESTING_ALGO_GREEDY"), Lang::l("NESTING_ALGO_SEARCH"), Lang::l("NESTING_ALGO_OVERLAP") };
	ImGui::Combo(Lang::l("NESTING_ALGORITHM"), &_nest_algorithm, algorithms, IM_ARRAYSIZE(algorithms));
	nest_help("NESTING_HELP_ALGORITHM");
	if (_nest_algorithm >= 1)
	{
		ImGui::InputFloat(Lang::l("NESTING_TIME"), &_nest_time, 0, 0, "%.0f");
		_nest_time = std::max(1.0f, _nest_time);
		nest_help("NESTING_HELP_TIME");
	}
	const char* rotations[] = { Lang::l("NESTING_ROT_NONE"), Lang::l("NESTING_ROT_180"), Lang::l("NESTING_ROT_90"), Lang::l("NESTING_ROT_15"),
		Lang::l("NESTING_ROT_5"), Lang::l("NESTING_ROT_1") };
	ImGui::Combo(Lang::l("NESTING_ROTATIONS"), &_nest_rotation, rotations, IM_ARRAYSIZE(rotations));
	nest_help("NESTING_HELP_ROTATIONS");
	ImGui::Checkbox(Lang::l("NESTING_FILL_HOLES"), &_nest_fill_holes);
	nest_help("NESTING_HELP_FILL_HOLES");
	ImGui::InputFloat(Lang::l("NESTING_STEP"), &_nest_step, 0, 0, "%.1f");
	nest_help("NESTING_HELP_STEP");

	ImGui::SeparatorText(Lang::l("NESTING_PARTS"));
	if (ImGui::BeginTable("##NEST_PARTS", 3, ImGuiTableFlags_SizingStretchProp))
	{
		ImGui::TableSetupColumn(Lang::l("NESTING_NAME"));
		ImGui::TableSetupColumn(Lang::l("NESTING_SIZE"));
		ImGui::TableSetupColumn(Lang::l("NESTING_QUANTITY"));
		ImGui::TableHeadersRow();
		for (size_t i = 0; i < _nest_parts.size(); i++)
		{
			NestPartInfo& p = _nest_parts[i];
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(p.name.c_str());
			ImGui::TableNextColumn();
			ImGui::Text("%.1f x %.1f", p.width, p.height);
			ImGui::TableNextColumn();
			ImGui::SetNextItemWidth(90);
			ImGui::InputInt(("##NEST_Q" + std::to_string(i)).c_str(), &p.quantity);
			p.quantity = std::clamp(p.quantity, 0, 999);
		}
		ImGui::EndTable();
	}

	bool run, cancel;
	nest_buttons(Lang::l("NESTING_RUN"), Lang::l("BTN_CANCEL"), run, cancel);
	if (run)
	{
		cad_nesting_run();
		_display_nesting = false;
	}
	if (cancel)
		_display_nesting = false;
	ImGui::End();
}

// the copy of the shapes, moved by the offset, on the layer of each one: a group is copied as a new group
std::vector<Graphic*> ModCad::cad_copy(const std::vector<Shape*>& source, glm::dvec2 offset)
{
	std::vector<Graphic*> created;
	std::map<std::string, std::string> blocks;
	glm::mat4 m = glm::translate(glm::vec3(offset.x, offset.y, 0.0f));
	for (Shape* shape : source)
	{
		Layer* layer = _document->layer_of(shape);
		if (layer == nullptr || layer->locked())
			continue;
		Shape* s = shape->clone();
		if (s == nullptr)
			continue;
		s->transform(m);
		layer->add(s);
		if (!shape->block().empty())
		{
			auto it = blocks.find(shape->block());
			if (it == blocks.end())
				it = blocks.emplace(shape->block(), _document->unique_block(shape->block())).first;
			_document->block_set(s, it->second);
		}
		created.push_back(s);
	}
	return created;
}

// the copies are selected, one undo removes all of them
void ModCad::cad_array(int columns, int rows, float dx, float dy)
{
	std::vector<Shape*> source = get_selection();
	std::vector<Graphic*> created;
	for (int j = 0; j < rows; j++)
		for (int i = 0; i < columns; i++)
		{
			if (i == 0 && j == 0)
				continue;
			std::vector<Graphic*> cell = cad_copy(source, glm::dvec2(i * dx, j * dy));
			created.insert(created.end(), cell.begin(), cell.end());
		}
	if (created.empty())
		return;
	History::begin_undo_record();
	for (Graphic* g : created)
		History::undo(HistoryActionType::Add, g->write());
	History::end_undo_record();
	_document->unselect_all();
	_document->select(created);
}

void ModCad::duplicate()
{
	std::vector<Shape*> source = get_selection();
	std::vector<Graphic*> created = cad_copy(source, glm::dvec2(10.0f, 10.0f));
	if (created.empty())
		return;
	History::begin_undo_record();
	for (Graphic* g : created)
		History::undo(HistoryActionType::Add, g->write());
	History::end_undo_record();
	_document->unselect_all();
	_document->select(created);
}

void ModCad::array_window()
{
	_display_array = true;
}

void ModCad::draw_array()
{
	if (!_display_array)
		return;
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	if (!ImGui::Begin((Lang::t("ARRAY_TITLE") + "###ARRAY_WINDOW").c_str(), &_display_array, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse))
	{
		ImGui::End();
		return;
	}
	ImGui::InputInt(Lang::l("ARRAY_COLUMNS"), &_array_columns);
	ImGui::InputInt(Lang::l("ARRAY_ROWS"), &_array_rows);
	_array_columns = std::clamp(_array_columns, 1, 200);
	_array_rows = std::clamp(_array_rows, 1, 200);
	ImGui::InputFloat(Lang::l("ARRAY_DX"), &_array_dx, 0, 0, "%.1f");
	ImGui::InputFloat(Lang::l("ARRAY_DY"), &_array_dy, 0, 0, "%.1f");
	bool run, cancel;
	nest_buttons(Lang::l("BTN_OK"), Lang::l("BTN_CANCEL"), run, cancel);
	if (run)
	{
		cad_array(_array_columns, _array_rows, _array_dx, _array_dy);
		_display_array = false;
	}
	if (cancel)
		_display_array = false;
	ImGui::End();
}

void ModCad::draw_rectangle()
{
	// the window goes with the tool: a right click or another tool closes it
	if (_cad_creation != GraphicType::CadRectangle)
		_display_rectangle = false;
	if (!_display_rectangle)
		return;
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	if (!ImGui::Begin((Lang::t("CAD_RECTANGLE") + "###RECTANGLE_WINDOW").c_str(), &_display_rectangle, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse))
	{
		ImGui::End();
		return;
	}
	ImGui::Text("X %.3f   Y %.3f", _rectangle_corner.x, _rectangle_corner.y);
	if (ImGui::IsWindowAppearing())
		ImGui::SetKeyboardFocusHere();
	ImGui::InputFloat(Lang::l("RECTANGLE_WIDTH"), &_rectangle_width, 0, 0, "%.3f");
	ImGui::InputFloat(Lang::l("RECTANGLE_LENGTH"), &_rectangle_length, 0, 0, "%.3f");
	bool run, cancel;
	nest_buttons(Lang::l("BTN_OK"), Lang::l("BTN_CANCEL"), run, cancel);
	// a flat rectangle is not created
	if (run && glm::abs(_rectangle_width) >= 0.0001f && glm::abs(_rectangle_length) >= 0.0001f)
	{
		cad_rectangle(_rectangle_corner, _rectangle_width, _rectangle_length);
		_display_rectangle = false;
	}
	if (cancel)
		_display_rectangle = false;
	ImGui::End();
}

// four lines from the corner (a negative size goes to the left or downwards), gathered in a block
void ModCad::cad_rectangle(glm::dvec2 corner, float width, float length)
{
	const glm::dvec2 points[4] = { corner, corner + glm::dvec2(width, 0), corner + glm::dvec2(width, length), corner + glm::dvec2(0, length) };

	auto names = _document->blocks();
	std::string name;
	for (int i = 1; name.empty() || std::find(names.begin(), names.end(), name) != names.end(); i++)
		name = Lang::t("CAD_RECTANGLE") + "_" + std::to_string(i);

	std::vector<Graphic*> created;
	History::begin_undo_record();
	for (int i = 0; i < 4; i++)
	{
		Line* line = new Line(_render);
		line->set(points[i], points[(i + 1) % 4]);
		line->done(true);
		line->compute();
		_document->current_layer()->add(line);
		_document->block_set(line, name);
		History::undo(HistoryActionType::Add, line->write());
		created.push_back(line);
	}
	History::end_undo_record();
	_document->unselect_all();
	_document->select(created);
}

// the parts and the options of the window, as the calculation wants them
void ModCad::nesting_job()
{
	std::vector<nesting::Part> parts;
	for (NestPartInfo& info : _nest_parts)
	{
		nesting::Part part;
		part.quantity = info.quantity;
		part.outer = nest_grown(info.curves[0], _nest_spacing / 2, true);
		// a hole (odd depth) shrinks, an island (even depth) grows: the material grows by half of the spacing
		if (_nest_fill_holes)
			for (size_t i = 1; i < info.curves.size(); i++)
			{
				nesting::Ring ring = nest_grown(info.curves[i], _nest_spacing / 2, info.depths[i - 1] % 2 == 0);
				if (ring.size() >= 3)
					part.inner.push_back(ring);
			}
		parts.push_back(part);
	}

	nesting::Options options;
	options.width = _nest_width;
	options.height = _nest_height;
	// the parts are inflated by half of the spacing: the border is kept at the same distance
	options.margin = _nest_margin + _nest_spacing / 2;
	options.step = std::max(1.0f, _nest_step);
	switch (_nest_rotation)
	{
	case 0: options.angles = { 0 }; break;
	case 1: options.angles = { 0, 180 }; break;
	case 2: options.angles = { 0, 90, 180, 270 }; break;
	default:
	{
		// 15, 5 or 1 degree
		int step = _nest_rotation == 3 ? 15 : _nest_rotation == 4 ? 5 : 1;
		options.angles.clear();
		for (int a = 0; a < 360; a += step)
			options.angles.push_back((float)a);
	}
	}
	options.algorithm = _nest_algorithm == 2 ? nesting::Algorithm::Overlap : _nest_algorithm == 1 ? nesting::Algorithm::Search : nesting::Algorithm::Greedy;
	options.time = _nest_time;

	_nest_job_parts = parts;
	_nest_job_options = options;
}

// the calculation starts in a thread of its own: draw_nesting_wait takes the result
void ModCad::cad_nesting_run()
{
	nesting_job();
	_nest_progress.stop = false;
	_nest_progress.done = 0;
	_nest_progress.length = 0;
	_nest_progress.tries = 0;
	_nest_finished = false;
	_nest_discard = false;
	_nest_job_begin = std::chrono::high_resolution_clock::now();
	_nest_thread = std::thread([this]
	{
		_nest_job_result = nesting::nest(_nest_job_parts, _nest_job_options, &_nest_progress);
		_nest_finished = true;
	});
}

// the shapes of the parts are copied to their place, the originals stay where they are
void ModCad::cad_nesting_end()
{
	std::vector<nesting::Part>& parts = _nest_job_parts;
	nesting::Options& options = _nest_job_options;
	std::vector<nesting::Placement>& placements = _nest_job_result;
	auto t = _nest_job_begin;

	// The sheet is drawn once, in a locked layer named after its size. The result goes in a new layer, and the other layers are
	// hidden to see them alone.
	Layer* result = nullptr;
	Layer* sheet = nullptr;
	std::vector<Graphic*> sheet_shapes;
	auto exists = [this](const std::string& n) { for (Layer* l : _document->layers()) if (l->name() == n) return true; return false; };
	for (const nesting::Placement& p : placements)
		if (p.placed)
		{
			char size[40];
			sprintf_s(size, "%gx%g", _nest_width, _nest_height);
			std::string sheet_name = std::string(Lang::t("NESTING_SHEET")) + "_" + size;
			bool draw_sheet = !exists(sheet_name);
			sheet = _document->layer(sheet_name);
			if (draw_sheet)
			{
				glm::dvec2 corner[4] = { glm::dvec2(0, 0), glm::dvec2(_nest_width, 0), glm::dvec2(_nest_width, _nest_height), glm::dvec2(0, _nest_height) };
				for (int i = 0; i < 4; i++)
				{
					Line* line = new Line(_render);
					line->set(corner[i], corner[(i + 1) % 4]);
					line->done(true);
					line->compute();
					sheet->add(line);
					sheet_shapes.push_back(line);
				}
				sheet->locked(true);
			}

			std::string name = Lang::t("NESTING");
			for (int i = 1; name == Lang::t("NESTING") || exists(name); i++)
				name = Lang::t("NESTING") + "_" + std::to_string(i);
			for (Layer* l : _document->layers())
				l->visible(l == sheet);
			result = _document->layer(name);
			result->visible(true);
			_document->current_layer(result);
			break;
		}

	std::vector<Graphic*> created;
	int placed = 0, missing = 0, not_copied = 0;
	for (const nesting::Placement& p : placements)
	{
		if (!p.placed)
		{
			missing++;
			continue;
		}
		placed++;
		// the copy of a part is a group, like the part
		std::string group_name = _document->unique_block(_nest_parts[p.part].name);
		glm::dmat4 m = glm::translate(glm::dvec3(p.offset.x, p.offset.y, 0.0)) * glm::rotate(glm::radians(p.angle), glm::dvec3(0, 0, 1.0));
		for (Shape* shape : _nest_parts[p.part].shapes)
		{
			Shape* s = shape->clone();
			if (s == nullptr)
			{
				not_copied++;
				continue;
			}
			s->transform(m);
			result->add(s);
			_document->block_set(s, group_name);
			created.push_back(s);
		}
	}

	if (!created.empty())
	{
		History::begin_undo_record();
		if (!sheet_shapes.empty())
		{
			History::undo(HistoryActionType::Add, sheet->write());
			for (Graphic* g : sheet_shapes)
				History::undo(HistoryActionType::Add, g->write());
		}
		History::undo(HistoryActionType::Add, result->write());
		for (Graphic* g : created)
			History::undo(HistoryActionType::Add, g->write());
		History::end_undo_record();
	}
	_document->unselect_all();
	_document->select(created);
	// the layers are folded in the project tree: the result is in the drawing
	_collapse_layers = true;

	// a shape which can not be copied is missing in the parts: it is said, not hidden
	if (not_copied > 0)
		Logger::log("Warning: nesting: " + std::to_string(not_copied) + " shapes could not be copied");

	double ms = std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(std::chrono::high_resolution_clock::now() - t).count();
	Logger::log(std::string("nesting: ") + std::to_string(placed) + " placed, " + std::to_string(missing) + " not placed, utilisation "
		+ std::to_string((int)(nesting::utilisation(parts, placements, options) * 100)) + " %, length " + std::to_string((int)nesting::length(parts, placements)) + ", " + std::to_string((int)ms) + " ms");
}

// the test bridge: the window of the settings for every shape of the document
void ModCad::cad_nesting_window()
{
	_document->select_all();
	cad_nesting();
}

// the test bridge: the settings are given, every shape of the document is used (see Application::bridge_command)
void ModCad::cad_nesting_bridge(float width, float height, float spacing, int quantity, float seconds, int algorithm)
{
	_document->select_all();
	cad_nesting();
	for (NestPartInfo& p : _nest_parts)
		p.quantity = quantity;
	_nest_width = width;
	_nest_height = height;
	_nest_spacing = spacing;
	_nest_algorithm = seconds > 0 ? algorithm : 0;
	_nest_time = seconds;
	// the test waits for the result: no thread
	nesting_job();
	_nest_job_begin = std::chrono::high_resolution_clock::now();
	_nest_job_result = nesting::nest(_nest_job_parts, _nest_job_options);
	cad_nesting_end();
	_display_nesting = false;
}

//***************************************************************************************************
//
//                                         CAM PROCESSING
//
//***************************************************************************************************


void ModCad::cam_moveto()
{
	MoveTo* m = new	MoveTo(_render);
	Curve c;
	c.add(_magnet_point);
	m->add(c);
	m->compute();
	_tab_flags = ImGuiTabItemFlags_SetSelected;
	ImGui::SetWindowFocus(Lang::l("GROUP"));
	_document->current_group()->add(m);
	_document->unselect_all();
	_document->select(m);
}

void ModCad::cam_drill()
{
	Drill* d = new	Drill(_render);
	Curve c;
	_tab_flags = ImGuiTabItemFlags_SetSelected;
	ImGui::SetWindowFocus(Lang::l("GROUP"));
	c.add(_magnet_point);
	d->add(c);
	d->compute();
	_document->current_group()->add(d);
	_document->unselect_all();
	_document->select(d);
}

void ModCad::cam_spiral()
{
	_tab_flags = ImGuiTabItemFlags_SetSelected;
}

void ModCad::cam_follow()
{
	auto shapes = get_selection();

	if (_document->selected().size() == 0 || !_document->selected()[0]->shape())
	{
		_message_box.display(Lang::t("ERROR") + "###MSG_BOX", Lang::l("ERR_SELECTION"));
	}
	else
	{
			TreeCurve* tree = cad_tree();

			if (tree->size() > 0)
			{
				//Follow* f = new	Follow(_render);

				///*for (auto c : curves)
				//	f->add(c);*/
				//f->references(get_references(_document->selected()));
				//f->cw(_document->current_group()->cw());
				//f->tree(tree);
				//f->compute();
				//_document->current_group()->add(f);
				//_document->unselect_all();
				//_document->select(f);
				//_tab_flags = ImGuiTabItemFlags_SetSelected;

				auto curves = tree->curves();
				for (auto& c : curves)
				{
					Follow* f = new Follow(_render);
					f->add(c);
					f->reference(c.reference());
					bool cw = _document->current_group()->cw();
					f->cw(c.level() % 2 == 0 ? !cw : cw);
					// The entry and the exit are inside of the holes: the level of a contour starts at 1, odd for an outline or an island (not
					// inside), even for a hole (inside).
					f->start_point_inside(c.level() % 2 == 0);
					f->compute();
					_document->current_group()->add(f);
					_document->unselect_all();
					_document->select(f);
					_tab_flags = ImGuiTabItemFlags_SetSelected;
				}
				// several machinings at once: the operation is selected, to set them all
				if (curves.size() > 1)
					select(_document->current_group());
			}
	}
}

void ModCad::select_contour()
{
	std::vector<Shape*> selection = get_selection();
	if (selection.empty())
		return;

	std::vector<Shape*> contour = cad_diag::contour(selection, _document->layers());
	std::vector<Graphic*> graphics(contour.begin(), contour.end());
	_document->unselect_all();
	_document->select(graphics);
}

void ModCad::check_drawing()
{
	// the same distances in a drawing in inches
	auto issues = cad_diag::check(_document->layers(), _document->unit() == Unit::Inch ? 0.01f / 25.4f : 0.01f);

	_diag_points.clear();
	_document->unselect_all();
	std::vector<Graphic*> shapes;
	for (auto& i : issues)
	{
		_diag_points.push_back(i.point);
		if (std::find(shapes.begin(), shapes.end(), i.shape) == shapes.end())
			shapes.push_back(i.shape);
	}
	_document->select(shapes);

	if (issues.empty())
		Logger::log(Lang::t("DRAWING_CHECK_OK"));
	else
		Logger::log(Lang::t("DRAWING_CHECK_RESULT") + " " + cad_diag::summary(issues, Lang::t("DRAWING_CHECK_ZERO"), Lang::t("DRAWING_CHECK_DUPLICATE"), Lang::t("DRAWING_CHECK_FREE_END"),
			Lang::t("DRAWING_CHECK_GAP"), Lang::t("DRAWING_CHECK_ON_SHAPE"), Lang::t("DRAWING_CHECK_CROSSING"), Lang::t("DRAWING_CHECK_SELF")));
}

// The followed and offset contours get the side which suits them: the tool outside of an outline or an island, inside of a hole.
// The level of a contour is the number of contours around it in its operation (even: outline, odd: hole, at any depth). The
// toolpaths to change are the selected ones, the ones of the selected operations, or all of them.
void ModCad::cam_compensation()
{
	std::vector<Toolpath*> targets;
	for (Graphic* g : _document->selected())
	{
		if (g->toolpath())
			targets.push_back((Toolpath*)g);
		else if (g->type() == GraphicType::Group)
			for (Toolpath* t : ((Group*)g)->toolpaths())
				targets.push_back(t);
	}
	bool all = targets.empty();

	// the toolpath, and true if the tool must be inside
	std::vector<std::pair<Toolpath*, bool>> changes;
	for (Group* group : _document->groups())
	{
		std::vector<Toolpath*> contours;
		for (Toolpath* t : group->toolpaths())
			if (t->contour() != nullptr)
				contours.push_back(t);

		for (Toolpath* t : contours)
		{
			if (!all && std::find(targets.begin(), targets.end(), t) == targets.end())
				continue;
			Curve contour = t->original()[0];
			int around = 0;
			for (Toolpath* other : contours)
				if (other != t && contour.inside(other->original()[0]))
					around++;
			bool inside = around % 2 == 1;
			bool now = t->type() == GraphicType::CamFollow ? ((Follow*)t)->tool_side() == ToolSide::Inside : ((Offset*)t)->interior();
			// a followed contour with no compensation is changed too
			if (now != inside || (t->type() == GraphicType::CamFollow && ((Follow*)t)->tool_side() == ToolSide::Centered))
				changes.push_back({ t, inside });
		}
	}

	if (!changes.empty())
	{
		History::begin_undo_record();
		for (auto& change : changes)
		{
			History::undo(HistoryActionType::Modify, change.first->write());
			if (change.first->type() == GraphicType::CamFollow)
				((Follow*)change.first)->tool_side(change.second ? ToolSide::Inside : ToolSide::Outside);
			else
			{
				((Offset*)change.first)->interior(change.second);
				change.first->compute();
			}
		}
		History::end_undo_record();
	}
	Logger::log(Lang::t("CAM_COMPENSATION_DONE") + " " + std::to_string(changes.size()));
}

// The toolpaths of each operation are put in the order of the machining of a part: the contours which are inside of another one before
// it, at any depth (the islands, then the holes, then the outline). Only the contours which follow each other are sorted, the other
// toolpaths keep their place, and the contours of the same depth keep their order. The selected operations, or all of them.
void ModCad::cam_organize()
{
	std::vector<Group*> groups;
	for (Graphic* g : _document->selected())
		if (g->type() == GraphicType::Group)
			groups.push_back((Group*)g);
	if (groups.empty())
		groups = _document->groups();

	int moved = 0;
	for (Group* group : groups)
	{
		std::vector<Toolpath*>& list = group->toolpaths();
		size_t first = 0;
		while (first < list.size())
		{
			if (list[first]->contour() == nullptr)
			{
				first++;
				continue;
			}
			size_t end = first;
			while (end < list.size() && list[end]->contour() != nullptr)
				end++;

			// the depth of a contour: the number of contours of the run around it
			std::vector<int> depth(end - first, 0);
			for (size_t i = first; i < end; i++)
				for (size_t j = first; j < end; j++)
					if (i != j && list[i]->contour()->inside(*list[j]->contour()))
						depth[i - first]++;

			std::vector<size_t> order(end - first);
			for (size_t i = 0; i < order.size(); i++)
				order[i] = i;
			std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return depth[a] > depth[b]; });

			std::vector<Toolpath*> sorted;
			for (size_t i : order)
				sorted.push_back(list[first + i]);
			for (size_t i = 0; i < sorted.size(); i++)
			{
				if (list[first + i] != sorted[i])
					moved++;
				list[first + i] = sorted[i];
			}
			first = end;
		}
	}
	Logger::log(Lang::t("CAM_ORGANIZE_DONE") + " " + std::to_string(moved));
}

void ModCad::cam_refresh()
{
	// the texts linked to a curve first: a toolpath can be made from their letters
	refresh_texts();

	// the toolpaths to update: the selected ones, the ones of the selected groups, or all of them
	std::vector<Graphic*> saved = _document->selected();
	std::vector<Toolpath*> targets;
	for (Graphic* g : saved)
	{
		if (g->toolpath())
			targets.push_back((Toolpath*)g);
		else if (g->type() == GraphicType::Group)
			for (Toolpath* t : ((Group*)g)->toolpaths())
				targets.push_back(t);
	}
	if (targets.empty())
		for (Group* g : _document->groups())
			for (Toolpath* t : g->toolpaths())
				targets.push_back(t);

	int updated = 0;
	for (Toolpath* t : targets)
	{
		// the shapes it was made from (drills and old data have no reference)
		std::vector<Graphic*> shapes;
		for (int id : t->references())
			for (Layer* l : _document->layers())
			{
				Shape* s = l->shape((unsigned int)id);
				if (s != nullptr)
				{
					shapes.push_back(s);
					break;
				}
			}
		if (shapes.empty())
			continue;

		_document->unselect_all();
		_document->select(shapes);
		TreeCurve* tree = cad_tree();	// takes the neighbours of the shapes, like the creation of the toolpath
		if (tree->size() > 0)
		{
			t->refresh(tree);
			updated++;
		}
		else
			delete tree;
	}

	_document->unselect_all();
	_document->select(saved);
	Logger::log(Lang::t("CAM_REFRESH_DONE") + " " + std::to_string(updated));
}

void ModCad::cam_offset(bool interior)
{
	auto shapes = get_selection();

	if (shapes.size() == 0)
	{
		_message_box.display(Lang::t("ERROR") + "###MSG_BOX", Lang::l("ERR_SELECTION"));
	}
	else
	{
		auto t = std::chrono::high_resolution_clock::now();

		if (_document->selected().size() > 0 && _document->selected()[0]->shape())
		{
			TreeCurve* tree = cad_tree();

			if (tree->size() > 0)
			{
				//Offset* o = new Offset(_render);
				//o->references(get_references(_document->selected()));
				//o->interior(interior);
				//o->radius(_document->current_group()->tool_radius());
				//o->cw(_document->current_group()->cw());
				//o->tree(tree);
				//o->compute();
				//_document->current_group()->add(o);
				//_document->unselect_all();
				//_document->select(o);
				//_tab_flags = ImGuiTabItemFlags_SetSelected;
	
				auto curves = tree->curves();
				for (auto& c : curves)
				{
					Offset* o = new Offset(_render);
					//o->references(get_references(_document->selected()));
					o->reference(c.reference());
					o->interior(c.level() % 2 == 0 ? !interior : interior);
					o->radius(_document->current_group()->tool_radius());
					o->cw(_document->current_group()->cw());
					bool cw = _document->current_group()->cw();
					o->cw(c.level() % 2 == 0 ? !cw : cw);
					o->add(c);
					o->compute();
					_document->current_group()->add(o);
					_document->unselect_all();
					_document->select(o);
					_tab_flags = ImGuiTabItemFlags_SetSelected;
				}
				// several machinings at once: the operation is selected, to set them all
				if (curves.size() > 1)
					select(_document->current_group());
			}
		}
		Logger::log("cad_offset process time (ms): " + std::to_string(std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(std::chrono::high_resolution_clock::now() - t).count()));
	}
}

// one V carving of all the closed contours of the selection
void ModCad::cam_vcarve(VCarveMode mode)
{
	if (get_selection().empty() || _document->selected().empty() || !_document->selected()[0]->shape())
	{
		_message_box.display(Lang::t("ERROR") + "###MSG_BOX", Lang::l("ERR_SELECTION"));
		return;
	}
	TreeCurve* tree = cad_tree();
	if (tree->size() == 0)
		return;

	VCarve* carving = new VCarve(_render);
	Group* group = _document->current_group();
	carving->radius(group->tool_radius());
	carving->cw(group->cw());
	// the cutter and the depth come from the operation
	carving->mode(mode);
	carving->tool_specs(group->tool_specs());
	if (mode == VCarveMode::FlatBottom)
	{
		// the straight mill is the one of the operation; the angle and the depth are the ones of the carving whose bottom it
		// clears: the last V carving made in the document
		for (Group* g : _document->groups())
			for (Toolpath* t : g->toolpaths())
				if (t->type() == GraphicType::CamVCarve && ((VCarve*)t)->mode() != VCarveMode::FlatBottom)
				{
					carving->angle(((VCarve*)t)->angle());
					if (((VCarve*)t)->max_depth() > 0)
						carving->max_depth(((VCarve*)t)->max_depth());
				}
	}
	else if (group->tip() != TipShape::Cone)
		Logger::log("Warning: V carving without a V cutter in the operation, an angle of 90 degrees is taken (see the end of the tool in the operation)");
	carving->tree(tree);
	carving->calculate();
	if (carving->coordinates().empty())
	{
		delete carving;
		_message_box.display(Lang::t("ERROR") + "###MSG_BOX", Lang::l(mode == VCarveMode::FlatBottom ? "ERR_VCARVE_BOTTOM" : "ERR_VCARVE"));
		return;
	}
	carving->compute();
	group->add(carving);
	_document->unselect_all();
	_document->select(carving);
	_tab_flags = ImGuiTabItemFlags_SetSelected;
}

void ModCad::cam_pocket(PocketMode mode)
{
	auto shapes = get_selection();

	if (shapes.size() == 0)
	{
		_message_box.display(Lang::t("ERROR") + "###MSG_BOX", Lang::l("ERR_SELECTION"));
	}
	else
	{
		auto t = std::chrono::high_resolution_clock::now();

		if (_document->selected().size() > 0 && _document->selected()[0]->shape())
		{
			TreeCurve* tree = cad_tree();

			if (tree->size() > 0)
			{
				Pocket* o = new Pocket(_render);
				o->mode(mode);
				o->radius(_document->current_group()->tool_radius());
				o->cw(_document->current_group()->cw());
				o->tree(tree);
				o->compute();
				_document->current_group()->add(o);
				_document->unselect_all();
				_document->select(o);
				_tab_flags = ImGuiTabItemFlags_SetSelected;
			}
		}
		Logger::log("cad_offset process time (ms): " + std::to_string(std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(std::chrono::high_resolution_clock::now() - t).count()));
	}
}
