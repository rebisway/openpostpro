// OFFSET SCALE TEST - an offset must not depend on the size of the numbers: a drawing in inches, or a small offset, has to give
// the same result as the same drawing 25 times larger. Every closed contour of the drawing files (lines and arcs) and a few shapes
// made here are offset on both sides by small distances, directly and scaled up and back, and the two results are compared.
//
// Build: tests/cpp/build_offset_scale.bat   Run: tests/cpp/test_offset_scale.exe [file.opp ...]   (exit code 0 = no difference)
#include <line.h>
#include <arc.h>
#include <curve.h>
#include <rest_machining.h>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <algorithm>
#include <limits>
#include <string>
#include <vector>

struct TestRenderer : Renderer
{
	Buffer* create_buffer(std::vector<glm::vec3> vertices, std::vector<glm::vec3> normales = std::vector<glm::vec3>(), int usage = 0) override { return new Buffer(); }
};

static bool near(glm::vec2 a, glm::vec2 b) { return glm::distance(a, b) < 0.0005f; }

// the chain of shapes of the application (ModCad::look_for_siblings): the shapes are reversed in place.
// `tolerance` is the distance under which two ends are the same point (1e-6 in the application)
static std::vector<Shape*> look_for_siblings(Shape* s, const std::vector<Shape*>& everything, float tolerance)
{
	std::vector<Shape*> result;
	result.push_back(s);

	std::vector<Shape*> shapes;
	for (Shape* shape : everything)
		if (shape != s)
			shapes.push_back(shape);

	if (shapes.size() > 0)
	{
		glm::vec2 left = s->first(), right = s->last();

		std::vector<Shape*>::iterator it = shapes.begin();
		while (it != shapes.end())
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

	return result;
}

struct Measure
{
	size_t count = 0;
	double length = 0;
	size_t points = 0, wrong = 0;	// points of the result which are not at the distance of the offset
};

static Measure measure(std::vector<Curve>& result, const std::vector<glm::vec2>& source, float r)
{
	Measure m;
	m.count = result.size();
	for (Curve& c : result)
	{
		const std::vector<glm::vec2> line = rest_machining::outline(c);
		for (size_t i = 0; i + 1 < line.size(); i++)
			m.length += glm::distance(line[i], line[i + 1]);
		for (glm::vec2 v : line)
		{
			float nearest = (std::numeric_limits<float>::max)();
			for (size_t i = 0; i + 1 < source.size(); i++)
			{
				const glm::vec2 a = source[i], d = source[i + 1] - a;
				const float l2 = glm::dot(d, d), t = l2 > 0 ? glm::clamp(glm::dot(v - a, d) / l2, 0.0f, 1.0f) : 0.0f;
				const glm::vec2 e = v - (a + d * t);
				nearest = (std::min)(nearest, glm::dot(e, e));
			}
			nearest = std::sqrt(nearest);
			m.points++;
			if (nearest < r * 0.85f || nearest > r * 1.15f)
				m.wrong++;
		}
	}
	return m;
}

static int g_run = 0, g_differ = 0, g_lost = 0;
static size_t g_wrong_direct = 0, g_wrong_scaled = 0;

// OFFSET_STUDY=1: no comparison, one line for each offset (to compare settings): OFFSET_REF (threshold), OFFSET_SHIFT (distance from the origin)
static float env(const char* name, float fallback) { const char* v = std::getenv(name); return v ? (float)std::atof(v) : fallback; }

static void study(const std::string& name, Curve& c, const std::vector<float>& radii)
{
	const std::vector<glm::vec2> source = rest_machining::outline(c);
	const glm::vec2 shift(env("OFFSET_SHIFT", 0));
	std::vector<float> all = radii;
	all.insert(all.end(), { radii.back() * 2.5f, radii.back() * 6, radii.back() * 12 });
	for (float r : all)
		for (int side = -1; side <= 1; side += 2)
		{
			Curve moved = c;
			moved.normalize(-shift, 1.0f);
			auto result = moved.offset(r * side, 0, true);
			for (Curve& piece : result)
				piece.normalize(shift, 1.0f);
			const Measure m = measure(result, source, r);
			std::printf("CASE\t%s %g %d\t%g\t%zu\t%zu\t%zu\n", name.c_str(), r, side, m.length, m.wrong, m.points, m.count);
		}
}

static void compare(const std::string& name, Curve& c, const std::vector<float>& radii)
{
	if (std::getenv("OFFSET_STUDY"))
	{
		study(name, c, radii);
		return;
	}
	const std::vector<glm::vec2> source = rest_machining::outline(c);
	for (float r : radii)
		for (int side = -1; side <= 1; side += 2)
		{
			Curve direct = c;
			auto a = direct.offset(r * side, 0, true);
			const float k = 25.0f;
			Curve large = c;
			large.scale(k);
			auto b = large.offset(r * k * side, 0, true);
			for (Curve& piece : b)
				piece.scale(1 / k);
			const Measure ma = measure(a, source, r), mb = measure(b, source, r);
			g_run++;
			g_wrong_direct += ma.wrong;
			g_wrong_scaled += mb.wrong;
			const bool lost = mb.length > 0 && ma.length < mb.length * 0.5;
			const bool differ = std::fabs(ma.length - mb.length) > 0.02 * (std::max)(ma.length, mb.length) + r || ma.wrong > mb.wrong + ma.points / 50 + 2;
			g_lost += lost;
			if (differ)
			{
				g_differ++;
				if (g_differ <= 40)
					std::printf("  %s r %g side %d: direct %zu curves %.2f long %zu wrong, scaled %zu curves %.2f long %zu wrong\n", name.c_str(), r, side,
						ma.count, ma.length, ma.wrong, mb.count, mb.length, mb.wrong);
			}
		}
}

int main(int argc, char** argv)
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	TestRenderer renderer;
	Camera camera;
	renderer.camera(&camera);
	Curve::offset_reference = env("OFFSET_REF", Curve::offset_reference);
	const std::vector<float> radii = { 0.02f, 0.1f, 0.25f, 0.45f };

	// shapes of a few units, with details smaller than a unit: a drawing in inches
	auto polygon = [](std::initializer_list<glm::vec2> points)
	{
		Curve c;
		for (glm::vec2 p : points)
			c.add(p);
		c.close();
		return c;
	};
	std::vector<std::pair<std::string, Curve>> made = {
		{ "rectangle", polygon({ {0, 0}, {4, 0}, {4, 3}, {0, 3} }) },
		{ "neck", polygon({ {0, 0}, {2, 0}, {2, 0.9f}, {2.3f, 0.9f}, {2.3f, 0}, {4.3f, 0}, {4.3f, 2}, {2.3f, 2}, {2.3f, 1.1f}, {2, 1.1f}, {2, 2}, {0, 2} }) },
		{ "comb", polygon({ {0, 0}, {3, 0}, {3, 2}, {2.5f, 2}, {2.5f, 0.5f}, {2, 0.5f}, {2, 2}, {1.5f, 2}, {1.5f, 0.5f}, {1, 0.5f}, {1, 2}, {0, 2} }) },
		{ "star", polygon({ {0, 2}, {0.45f, 0.62f}, {1.9f, 0.62f}, {0.73f, -0.24f}, {1.18f, -1.62f}, {0, -0.76f}, {-1.18f, -1.62f}, {-0.73f, -0.24f}, {-1.9f, 0.62f}, {-0.45f, 0.62f} }) } };
	Curve disc;
	disc.add(glm::vec2(1, 1), 0.8f, false);
	made.push_back({ "circle", disc });
	for (auto& m : made)
	{
		compare(m.first, m.second, radii);
		Curve inches = m.second;
		inches.scale(1 / 25.4f);
		compare(m.first + " /25.4", inches, { 0.002f, 0.008f, 0.02f });
	}

	for (int f = 1; f < argc; f++)
	{
		std::vector<Shape*> remaining;
		std::ifstream input(argv[f]);
		std::string text;
		bool shapes = false;
		while (std::getline(input, text))
		{
			if (text.size() && text[0] == '{')
			{
				shapes = text == "{SHAPES}";
				continue;
			}
			if (!shapes)
				continue;
			if (text.rfind("103;", 0) == 0)
			{
				Line* l = new Line(&renderer);
				l->read(text, 0.1f);
				remaining.push_back(l);
			}
			else if (text.rfind("102;", 0) == 0)
			{
				Arc* a = new Arc(&renderer);
				a->read(text, 0.1f);
				remaining.push_back(a);
			}
		}
		const std::vector<Shape*> everything = remaining;
		int contour = 0;
		const int before = g_differ;
		while (!remaining.empty())
		{
			std::vector<Shape*> chain = look_for_siblings(remaining.front(), everything, 0.01f);
			for (Shape* s : chain)
				remaining.erase(std::remove(remaining.begin(), remaining.end(), s), remaining.end());
			if (geometry::distance(chain.front()->first(), chain.back()->last()) >= 0.01f)
				continue;
			Curve c;
			for (Shape* s : chain)
			{
				if (s->type() == GraphicType::Line)
					c.add(((Line*)s)->p1());
				else
					c.add(((Arc*)s)->start(), ((Arc*)s)->center(), ((Arc*)s)->radius(), ((Arc*)s)->cw());
			}
			c.close();
			contour++;
			compare(std::string(argv[f]) + " #" + std::to_string(contour), c, { 0.1f, 0.25f, 0.45f });
			// the same contour as a drawing in inches
			Curve inches = c;
			inches.scale(1 / 25.4f);
			compare(std::string(argv[f]) + " /25.4 #" + std::to_string(contour), inches, { 0.01f });
		}
		std::printf("%s: %d contours, %d differences\n", argv[f], contour, g_differ - before);
	}
	std::printf("%d offsets, %d differ (%d lost), wrong points: %zu direct, %zu scaled\n", g_run, g_differ, g_lost, g_wrong_direct, g_wrong_scaled);
	return g_differ == 0 ? 0 : 1;
}
