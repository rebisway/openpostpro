// TEXT ON A PATH TESTS - the letters of a text linked to a curve (cad/text.cpp, reference_path and reference_pos), without any window.
//
// What for:
//   A text can be linked to a line, an arc, a circle or any chain of shapes: the letters follow the curve. This test measures where the
//   letters really are (the bounds of each contour of the outlines) to see how the feature behaves in the usual cases and in the
//   limit cases: a text longer than the curve, a closed curve, the position along the curve.
//
// Run: test_text_on_path.exe   (it prints what it measures; the exit code is 0 when all the checks pass)
#include <text.h>
#include <curve.h>
#include <renderer.h>
#include <cmath>
#include <cstdio>
#include <algorithm>

static int g_fail = 0, g_run = 0;
#define CHECK(cond, msg) do { g_run++; if (!(cond)) { g_fail++; std::printf("  FAIL line %d: %s\n", __LINE__, msg); } } while (0)

struct TestRenderer : Renderer
{
	Buffer* create_buffer(std::vector<glm::vec3> vertices, std::vector<glm::vec3> normales = std::vector<glm::vec3>(), int usage = 0) override { return new Buffer(); }
};

struct Box
{
	glm::dvec2 min, max;
	glm::dvec2 center() const { return (min + max) * 0.5; }
};

static std::vector<Box> boxes(Text& t)
{
	std::vector<Box> result;
	for (auto& contour : t.coordinates())
	{
		if (contour.empty())
			continue;
		Box b{ contour[0], contour[0] };
		for (auto& p : contour)
		{
			b.min = glm::min(b.min, p);
			b.max = glm::max(b.max, p);
		}
		result.push_back(b);
	}
	return result;
}

static Text* make(Renderer* r, const std::string& text, const std::vector<glm::dvec2>& path, bool closed, double pos, double height = 10.0)
{
	Text* t = new Text(r);
	t->set(text, "arial", false, false, height);
	t->point(glm::dvec2(0, 0));
	t->reference(1);
	t->reference_path(path, closed);
	t->reference_pos(pos);
	t->compute();
	return t;
}

static std::vector<glm::dvec2> line(double length)
{
	return { glm::dvec2(0, 0), glm::dvec2(length, 0) };
}

static std::vector<glm::dvec2> circle(double radius, int points = 360)
{
	std::vector<glm::dvec2> path;
	for (int i = 0; i <= points; i++)
		path.push_back(glm::dvec2(radius * std::cos(glm::two_pi<double>() * i / points), radius * std::sin(glm::two_pi<double>() * i / points)));
	return path;
}

// width of the text without path
static double natural_width(Renderer* r, const std::string& text, double height)
{
	Text t(r);
	t.set(text, "arial", false, false, height);
	t.point(glm::dvec2(0, 0));
	double right = 0;
	for (auto& b : boxes(t))
		right = std::max(right, b.max.x);
	return right;
}

int main()
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	TestRenderer renderer;
	Camera camera;
	renderer.camera(&camera);

	double width = natural_width(&renderer, "HELLO", 10.0);
	std::printf("width of HELLO at height 10: %.2f\n", width);
	CHECK(width > 20 && width < 60, "the font is available");

	std::puts("a straight path, the text at the start");
	{
		Text* t = make(&renderer, "HELLO", line(200), false, 0);
		auto b = boxes(*t);
		CHECK(b.size() >= 5, "contours of the letters");
		double left = 1e9, right = -1e9, bottom = 1e9, top = -1e9;
		for (auto& x : b)
		{
			left = std::min(left, x.min.x); right = std::max(right, x.max.x);
			bottom = std::min(bottom, x.min.y); top = std::max(top, x.max.y);
		}
		std::printf("  extent x %.2f .. %.2f, y %.2f .. %.2f\n", left, right, bottom, top);
		CHECK(left > -1.0 && left < 2.0, "the text starts at the start of the path");
		CHECK(std::fabs((right - left) - width) < 2.0, "the text keeps its width on a straight path");
		CHECK(top - bottom < 12.0, "the text keeps its height");
		delete t;
	}

	std::puts("the position along the path");
	{
		// the start of the text for a position of 0, 30 and 100
		for (double pos : { 0.0, 20.0, 30.0, 100.0 })
		{
			Text* t = make(&renderer, "HELLO", line(200), false, pos);
			double left = 1e9;
			for (auto& x : boxes(*t))
				left = std::min(left, x.min.x);
			std::printf("  position %.0f -> the text starts at x = %.2f (width of the text %.2f)\n", pos, left, width);
			delete t;
		}
		Text* t = make(&renderer, "HELLO", line(200), false, 100);
		double left = 1e9;
		for (auto& x : boxes(*t))
			left = std::min(left, x.min.x);
		CHECK(std::fabs(left - 100.0) < 3.0, "a position of 100 puts the start of the text at 100 along the path");
		delete t;
	}

	std::puts("a text which is longer than the path");
	{
		Text* t = make(&renderer, "HELLO WORLD", line(30), false, 0);
		auto b = boxes(*t);
		double right = -1e9;
		for (auto& x : b)
			right = std::max(right, x.max.x);
		// the letters which do not fit must go on in a straight line, not pile up on the last position: the outlines which are not
		// the inside of a letter (the hole of an O) must follow each other
		std::vector<Box> outer;
		for (auto& x : b)
		{
			bool inside = !outer.empty() && x.min.x >= outer.back().min.x && x.max.x <= outer.back().max.x && x.min.y >= outer.back().min.y && x.max.y <= outer.back().max.y;
			if (!inside)
				outer.push_back(x);
		}
		int piled = 0;
		for (size_t i = 0; i + 1 < outer.size(); i++)
			if (outer[i + 1].center().x - outer[i].center().x < 1.0)
				piled++;
		double natural = natural_width(&renderer, "HELLO WORLD", 10.0);
		std::printf("  path 30, text %.2f wide: right end at %.2f, %d letters not in order, %zu letters\n", natural, right, piled, outer.size());
		CHECK(outer.size() == 10, "ten letters");
		CHECK(piled == 0, "the letters follow each other");
		CHECK(std::fabs(right - natural) < 2.0, "the text keeps its width beyond the end of the path");
		delete t;
	}

	std::puts("a circle");
	{
		double radius = 50.0;
		auto path = circle(radius);
		double length = glm::two_pi<double>() * radius;
		Text* t = make(&renderer, "HELLO", path, true, 0);
		bool on_circle = true;
		for (auto& b : boxes(*t))
		{
			double d = glm::length(b.center());
			// the letters stand on the circle, inside or outside according to the direction of the circle
			if (d < radius - 12.0 || d > radius + 12.0)
				on_circle = false;
		}
		CHECK(on_circle, "the letters stand on the circle");
		delete t;

		// a text which starts near the end of the circle must go on at the start: it is a closed curve
		Text* wrap = make(&renderer, "HELLO", path, true, length - 20.0);
		int outside = 0;
		for (auto& b : boxes(*wrap))
		{
			double d = glm::length(b.center());
			if (d < radius - 12.0 || d > radius + 12.0)
				outside++;
		}
		std::printf("  a start 20 before the end of the circle: %d letters out of the circle\n", outside);
		CHECK(outside == 0, "the letters go on at the start of a closed curve");
		delete wrap;
	}

	std::puts("the curve is moved: the application gives the new path and the same position (refresh)");
	{
		Text* t = make(&renderer, "HELLO", line(200), false, 10);
		// the curve moved by (30, 20): the path of the same length, the position is kept
		std::vector<glm::dvec2> moved = { glm::dvec2(30, 20), glm::dvec2(230, 20) };
		double position = t->reference_pos();
		t->reference_path(moved, false);
		t->reference_pos(position);
		t->compute();
		double left = 1e9, bottom = 1e9;
		for (auto& x : boxes(*t))
		{
			left = std::min(left, x.min.x);
			bottom = std::min(bottom, x.min.y);
		}
		std::printf("  after the move the text starts at (%.2f, %.2f)\n", left, bottom);
		CHECK(std::fabs(left - 40.59) < 1.0 && std::fabs(bottom - 20.0) < 1.0, "the text is on the moved curve, at the same position along it");
		delete t;
	}

	std::puts("the position of the files written before: it was the end of the text");
	{
		Text* t = make(&renderer, "HELLO", line(200), false, 100);
		// the file of an older version: the position is the end of the text, and there is no marker after the path
		std::string written = t->write();
		std::vector<std::string> fields;
		size_t from = 0;
		for (size_t at; (at = written.find(';', from)) != std::string::npos; from = at + 1)
			fields.push_back(written.substr(from, at - from));
		// the last field is the block (empty here), the marker is before it
		CHECK(fields.size() > 19 && fields[fields.size() - 2] == "1", "a marker is written after the path");
		fields.pop_back();
		fields.pop_back();
		fields[12] = std::to_string(100.0 + width);
		std::string old;
		for (auto& f : fields)
			old += f + ";";
		Text* legacy = new Text(&renderer);
		legacy->read(old);
		double left = 1e9;
		for (auto& x : boxes(*legacy))
			left = std::min(left, x.min.x);
		std::printf("  the old file puts the start of the text at x = %.2f\n", left);
		CHECK(std::fabs(left - 100.0) < 3.0, "an old position is the end of the text: the start is the same as before");
		// the new file keeps the position as it is
		Text* again = new Text(&renderer);
		again->read(t->write());
		left = 1e9;
		for (auto& x : boxes(*again))
			left = std::min(left, x.min.x);
		CHECK(std::fabs(left - 100.0) < 3.0, "a file written now is read back with the same position");
		delete t;
		delete legacy;
		delete again;
	}

	std::puts("deformation between two lines");
	{
		auto same = [](Text* a, Text* b)
		{
			auto x = a->coordinates(), y = b->coordinates();
			if (x.size() != y.size())
				return false;
			for (size_t i = 0; i < x.size(); i++)
			{
				if (x[i].size() != y[i].size())
					return false;
				for (size_t k = 0; k < x[i].size(); k++)
					if (glm::distance(x[i][k], y[i][k]) > 0.01)
						return false;
			}
			return true;
		};
		Text* t = new Text(&renderer);
		t->set("HELLO", "arial", false, false, 10.0);
		t->point(glm::dvec2(5, 5));
		Text* flat = new Text(&renderer);
		flat->read(t->write());
		const std::string before = t->write();
		t->warp(true);
		CHECK(t->warp_anchors() == 5 && same(t, flat), "the deformation starts flat with five anchors");
		auto top = t->warp_line(true);
		top[2] = glm::dvec2(1, 8);
		t->warp_line(true, top);
		CHECK(!same(t, flat), "an anchor deforms the letters");
		Text* back = new Text(&renderer);
		back->read(t->write());
		CHECK(back->warp() && back->warp_anchors() == 5 && same(back, t), "the deformation is saved and read back");
		Text* copy = (Text*)t->clone();
		CHECK(same(copy, t), "a copy is deformed too");
		back->read(before);
		CHECK(!back->warp() && same(back, flat) && back->anchors().size() == 1, "reading the state before (undo) removes the deformation");
		t->move(glm::dvec2(25, 5));
		t->move(glm::dvec2(5, 5));
		CHECK(same(t, copy), "a moved text keeps its shape");
		t->warp_anchors(9);
		CHECK(t->warp_anchors() == 9 && glm::distance(t->warp_line(true)[4], glm::dvec2(1, 8)) < 0.001 && t->anchors().size() == 19, "more anchors keep the line");
		// inches: the text and the displacements are divided together
		const double f = 1.0 / 25.4;
		copy->transform(glm::scale(glm::dmat4(1.0), glm::dvec3(f, f, 1.0)));
		copy->height(copy->height() * f);
		copy->warp_scale(f);
		CHECK(std::fabs(copy->warp_line(true)[2].y - 8 * f) < 0.001, "a change of unit converts the displacements");
		// the machinings read these contours: the deformed ones can be offset on both sides, as the flat ones
		auto offsets = [](Text* text)
		{
			int found = 0;
			for (auto& contour : text->coordinates())
			{
				for (double side : { 0.15, -0.15 })
				{
					Curve c;
					for (size_t i = 0; i < contour.size(); i++)
						if (i == 0 || glm::distance(contour[i], contour[i - 1]) > 0.00001)
							c.add(contour[i]);
					c.close();
					if (!c.offset(side, 0, true).empty())
						found++;
				}
			}
			return found;
		};
		const int deformed = offsets(t), plain = offsets(flat);
		std::printf("  offsets: %d on the flat contours, %d on the deformed ones\n", plain, deformed);
		CHECK(plain > 0 && deformed >= plain, "the deformed contours are offset");
		t->warp_reset();
		CHECK(same(t, flat), "reset gives the flat letters");
		delete t; delete flat; delete back; delete copy;
	}

	std::printf("%d checks, %d failed\n", g_run, g_fail);
	return g_fail == 0 ? 0 : 1;
}
