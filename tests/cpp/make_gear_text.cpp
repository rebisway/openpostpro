// OpenPostPro - www.rebisway.com - contact@rebisway.com
// Copyright (C) 2024-2026 Thomas Gourgnier
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Makes a test drawing for the pockets: a wheel whose teeth are the letters of "OpenPostPro", joined to a disc, with nine rings of
// small texts which stay as islands, and an offset pocket of radius 1.3 on the whole.
//
// Build: tests/cpp/build_gear_text.bat   Run: tests/cpp/make_gear_text.exe output.opp
#include <text.h>
#include <pocket.h>
#include <curve.h>
#include <cstdio>
#include <cmath>
#include <fstream>
#include <string>
#include <vector>

struct TestRenderer : Renderer
{
	Buffer* create_buffer(std::vector<glm::vec3> vertices, std::vector<glm::vec3> normales = std::vector<glm::vec3>(), int usage = 0) override { return new Buffer(); }
};

typedef std::vector<glm::dvec2> Contour;

static double area(const Contour& c)
{
	double sum = 0;
	for (size_t i = 0; i < c.size(); i++)
	{
		const glm::dvec2 a = c[i], b = c[(i + 1) % c.size()];
		sum += (double)a.x * b.y - (double)b.x * a.y;
	}
	return sum / 2;
}

// the contours of one letter, centered on its width, the baseline at y = 0, then rotated and moved
static std::vector<Contour> letter(Renderer* r, char c, float height, glm::dvec2 place, float angle)
{
	Text t(r);
	t.set(std::string(1, c), "arial", false, true, height);
	t.point(glm::dvec2(0, 0));
	t.compute();
	std::vector<Contour> result = t.coordinates();
	float left = 1e30f, right = -1e30f;
	for (Contour& line : result)
		for (glm::dvec2 p : line)
		{
			left = (std::min)(left, p.x);
			right = (std::max)(right, p.x);
		}
	const float cs = std::cos(angle), sn = std::sin(angle);
	std::vector<Contour> placed;
	for (Contour& line : result)
	{
		Contour out;
		for (glm::dvec2 p : line)
		{
			p.x -= (left + right) / 2;
			const glm::dvec2 q = place + glm::dvec2(p.x * cs - p.y * sn, p.x * sn + p.y * cs);
			if (out.empty() || glm::distance(out.back(), q) > 0.001f)
				out.push_back(q);
		}
		if (out.size() > 1 && glm::distance(out.front(), out.back()) < 0.001f)
			out.pop_back();
		if (out.size() > 2)
			placed.push_back(out);
	}
	return placed;
}

static Curve to_curve(Contour c, bool counter_clockwise)
{
	if ((area(c) > 0) != counter_clockwise)
		std::reverse(c.begin(), c.end());
	Curve curve;
	for (glm::dvec2 p : c)
		curve.add(p);
	curve.add(c.front());
	return curve;
}

int main(int argc, char** argv)
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	if (argc < 2)
		return 2;
	static TestRenderer renderer;
	static Camera camera;
	renderer.camera(&camera);

	// the disc, then the letters of the teeth joined to it one after the other
	const float radius = 350;
	Contour disc;
	for (int i = 0; i < 720; i++)
		disc.push_back(radius * glm::dvec2(std::cos(6.28318530718f * i / 720), std::sin(6.28318530718f * i / 720)));
	Curve wheel = to_curve(disc, true);
	std::vector<Curve> holes;
	const std::string name = "OpenPostPro";
	for (size_t i = 0; i < name.size(); i++)
	{
		// clockwise from the top left, the baseline a little inside the disc
		const float angle = 3.14159265359f * 0.5f + 0.95f - (float)i * 6.28318530718f / name.size();
		const glm::dvec2 way(std::cos(angle), std::sin(angle));
		const float height = 170;
		// a letter with a descender goes down to the disc by its tail
		const float sink = name[i] == 'p' ? -16.0f : 6.0f;
		auto contours = letter(&renderer, name[i], height, way * (radius - sink), angle - 3.14159265359f / 2);
		if (contours.empty())
			continue;
		// the outline of a letter is its largest contour, the others are its counters
		size_t outer = 0;
		for (size_t k = 1; k < contours.size(); k++)
			if (std::fabs(area(contours[k])) > std::fabs(area(contours[outer])))
				outer = k;
		for (size_t k = 0; k < contours.size(); k++)
		{
			if (k != outer)
			{
				// a counter which stays out of the disc is a hole of the wheel
				bool out = true;
				for (glm::dvec2 p : contours[k])
					out = out && glm::length(p) > radius + 1;
				if (out)
					holes.push_back(to_curve(contours[k], false));
				continue;
			}
			Curve outline = to_curve(contours[k], true);
			auto merged = wheel.boolean_union(outline);
			size_t best = 0;
			for (size_t m = 1; m < merged.size(); m++)
				if (merged[m].bounds().width() * std::fabs(merged[m].bounds().height()) > merged[best].bounds().width() * std::fabs(merged[best].bounds().height()))
					best = m;
			if (merged.empty())
				std::printf("letter %c not joined\n", name[i]);
			else
			{
				// the other curves are the gaps closed between the letter and the disc: they are holes too
				for (size_t m = 0; m < merged.size(); m++)
					if (m != best)
						holes.push_back(merged[m]);
				wheel = merged[best];
			}
			std::printf("letter %c: %zu curves after the union\n", name[i], merged.size());
		}
	}

	std::vector<Curve> curves = { wheel };
	curves.insert(curves.end(), holes.begin(), holes.end());

	// nine rings of text, which stay in place
	const std::string ring = "Take the test ";
	for (int n = 0; n < 9; n++)
	{
		const float place = 6.28318530718f * n / 8 + 0.39f;
		const glm::dvec2 center = n == 8 ? glm::dvec2(0) : 225.0f * glm::dvec2(std::cos(place), std::sin(place));
		for (size_t i = 0; i < ring.size(); i++)
		{
			if (ring[i] == ' ')
				continue;
			const float angle = 3.14159265359f / 2 - (float)i * 6.28318530718f / ring.size() + n * 0.7f;
			const glm::dvec2 at = center + 52.0f * glm::dvec2(std::cos(angle), std::sin(angle));
			for (Contour& c : letter(&renderer, ring[i], 30, at, angle - 3.14159265359f / 2))
				curves.push_back(to_curve(c, true));
		}
	}
	std::printf("%zu contours\n", curves.size());

	// the outlines of the font have far more points than needed
	for (Curve& c : curves)
		c.simplify(0.03f);
	std::vector<Curve> shapes = curves;
	Pocket pocket(&renderer);
	// same sequence as ModCad::cad_tree()
	// the toolpath owns its tree and deletes it
	TreeCurve* tree = new TreeCurve(shapes);
	tree->sort();
	tree->cw_alter();
	pocket.tree(tree);
	pocket.radius(1.3f);
	pocket.id(100000);
	pocket.name("Pocket_1");
	pocket.parent("Groupe_1");

	std::ofstream out(argv[1], std::ios::binary);
	out << "{OPENPOSTPRO}\n0;version;0.1\n0;output;\n0;unit;0\n0;camera;0.750811;1.000000;0.000000;741.490479;382.260132;0;0.000000;0.000000\n";
	out << "{LAYERS}\n1;1;0;(0:0:0:1);1;0\n{GROUPS}\n2;2;Groupe_1;(0.173:0.271:0.631:1);1;1.3;1000;500;-3;1000;-1;0.5;0;-1;;;0;0;0;0;0;1;0;1;0;\n{SHAPES}\n";
	int id = 10;
	std::vector<int> ids;
	for (Curve& c : shapes)
		for (size_t i = 0; i + 1 < c.size(); i++)
		{
			const Segment& s = c[i];
			const glm::dvec2 to = c[i + 1].point;
			ids.push_back(id);
			char text[256];
			if (s.type == SegmentType::Line)
				std::snprintf(text, sizeof(text), "103;%d;0;LINE_%d;%.8g;%.8g;%.8g;%.8g;;", id, id, s.point.x, s.point.y, to.x, to.y);
			else
				std::snprintf(text, sizeof(text), "102;%d;0;ARC_%d;%.8g;%.8g;%.8g;%.8g;%.8g;%.8g;%d;;", id, id, s.point.x, s.point.y, s.center.x, s.center.y, to.x, to.y, (int)s.cw);
			id++;
			out << text << "\n";
		}
	pocket.references(ids);
	pocket.update();
	out << "{TOOLPATH}\n" << pocket.write() << "\n";
	std::printf("pocket: %zu curves, %zu shapes written to %s\n", pocket.coordinates().size(), ids.size(), argv[1]);
	return 0;
}
