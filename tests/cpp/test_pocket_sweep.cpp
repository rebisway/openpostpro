// OpenPostPro - www.rebisway.com - contact@rebisway.com
// Copyright (C) 2024-2026 Thomas Gourgnier
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Computes the pockets of a document for a range of radii and looks for the radius which fails: the length of the toolpath times the
// radius is about the cleared area, so it changes slowly from a radius to the next one. A radius whose value is far from its two
// neighbours (or a pocket which loses most of it) is reported.
//
// Build: tests/cpp/build_pocket_sweep.bat   Run: tests/cpp/test_pocket_sweep.exe file.opp [from to step]
// (exit code 0 = nothing suspect)
#include <cstdlib>
#include <cmath>
#include <algorithm>
#include <unordered_map>
#include <vector>
#include <pocket.h>
#include <rest_machining.h>
#include <travel_sort.h>
#include <cstdio>
#include <chrono>
#include <algorithm>
#include <fstream>
#include <string>
#include <vector>

struct TestRenderer : Renderer
{
	Buffer* create_buffer(std::vector<glm::vec3> vertices, std::vector<glm::vec3> normales = std::vector<glm::vec3>(), int usage = 0) override { return new Buffer(); }
};

// The part of the pocket (in percent) which no pass reaches: points of the pocket where the center of the tool can go, farther than
// the radius from every pass
static double uncovered(Pocket& pocket, std::vector<Curve>& curves, double radius)
{
	const auto contours = pocket.boundaries();
	glm::dvec2 low(1e30), high(-1e30);
	for (const auto& line : contours)
		for (glm::dvec2 p : line)
		{
			low = glm::min(low, p);
			high = glm::max(high, p);
		}
	// the points of the passes, by squares of the size of the radius
	std::unordered_map<long long, std::vector<glm::dvec2>> squares;
	auto key = [&](int x, int y) { return (long long)x * 1000003 + y; };
	for (Curve& c : curves)
	{
		const auto line = rest_machining::outline(c);
		for (size_t i = 0; i + 1 < line.size(); i++)
		{
			const int n = (std::max)(1, (int)std::ceil(glm::distance(line[i], line[i + 1]) / (radius * 0.25)));
			for (int k = 0; k <= n; k++)
			{
				const glm::dvec2 p = glm::mix(line[i], line[i + 1], (double)k / n);
				squares[key((int)std::floor(p.x / radius), (int)std::floor(p.y / radius))].push_back(p);
			}
		}
	}
	const double spacing = (std::max)(high.x - low.x, high.y - low.y) / 300;
	size_t inside = 0, missed = 0;
	for (double y = low.y; y < high.y; y += spacing)
		for (double x = low.x; x < high.x; x += spacing)
		{
			const glm::dvec2 p(x, y);
			const int cx = (int)std::floor(x / radius), cy = (int)std::floor(y / radius);
			bool reached = false;
			for (int dx = -2; dx <= 2 && !reached; dx++)
				for (int dy = -2; dy <= 2 && !reached; dy++)
				{
					auto found = squares.find(key(cx + dx, cy + dy));
					if (found != squares.end())
						for (glm::dvec2 q : found->second)
							reached = reached || glm::distance(p, q) <= radius * 1.15;
				}
			bool in = false, clear = true;
			for (const auto& line : contours)
				for (size_t k = 0; k + 1 < line.size(); k++)
				{
					const glm::dvec2 a = line[k], b = line[k + 1];
					if ((a.y > p.y) != (b.y > p.y) && p.x < a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y))
						in = !in;
					if (!reached && clear && (std::min)(a.x, b.x) - radius * 2 < p.x && (std::max)(a.x, b.x) + radius * 2 > p.x)
					{
						const glm::dvec2 e = b - a;
						const double l = glm::dot(e, e), t = l > 0 ? glm::clamp(glm::dot(p - a, e) / l, 0.0, 1.0) : 0.0;
						clear = glm::distance(p, a + e * t) > radius * 1.5;
					}
				}
			if (in)
			{
				inside++;
				if (!reached && clear)
					missed++;
			}
		}
	return inside ? 100.0 * missed / inside : 0.0;
}

int main(int argc, char** argv)
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	if (argc < 2)
	{
		std::puts("usage: test_pocket_sweep <file.opp> [from to step]");
		return 2;
	}
	const double from = argc > 2 ? (double)std::atof(argv[2]) : 0.5, to = argc > 3 ? (double)std::atof(argv[3]) : 2.0;
	const double step = argc > 4 ? (double)std::atof(argv[4]) : 0.05;
	static TestRenderer renderer;
	static Camera camera;
	renderer.camera(&camera);
	if (const char* v = std::getenv("REF")) Curve::offset_reference = (double)std::atof(v);

	std::ifstream in(argv[1]);
	std::string line;
	int suspects = 0;
	while (std::getline(in, line))
	{
		if (!line.empty() && line.back() == '\r') line.pop_back();
		if (line.rfind("205;", 0) != 0) continue;
		Pocket pocket(&renderer);
		pocket.read(line);
		struct Row { double radius; size_t curves; double area; };
		std::vector<Row> rows;
		for (int i = 0; from + i * step <= to + step * 0.01; i++)
		{
			const double r = from + i * step;
			pocket.radius(r);
			pocket.update();
			auto curves = pocket.coordinates();
			double length = 0;
			for (Curve& c : curves)
				length += c.length();
			rows.push_back({ r, curves.size(), length * r });
			const double missed = uncovered(pocket, curves, r);
			std::printf("radius %6.3f  curves %6zu  length x radius %10.0f  not reached %5.2f %%\n", r, curves.size(), length * r, missed);
			if (missed > 0.2)
			{
				std::printf("SUSPECT radius %.3f: %.2f %% of the pocket not reached\n", r, missed);
				suspects++;
			}
		}
		for (size_t i = 0; i < rows.size(); i++)
		{
			const double before = rows[i > 0 ? i - 1 : i + 1].area, after = rows[i + 1 < rows.size() ? i + 1 : i - 1].area;
			const double expected = (before + after) / 2;
			if (std::fabs(rows[i].area - expected) > 0.04 * expected && std::fabs(rows[i].area - before) > 0.04 * before)
			{
				std::printf("SUSPECT radius %.3f: %.0f, the neighbours give %.0f\n", rows[i].radius, rows[i].area, expected);
				suspects++;
			}
		}
	}
	std::printf("%d suspect radius\n", suspects);
	return suspects == 0 ? 0 : 1;
}
