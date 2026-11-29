// the deformation of the texts between two lines (text_warp.h): no window needed
#include <text_warp.h>
#include <cstdio>
#include <cmath>

static int checks = 0, failed = 0;
#define CHECK(c, text) { checks++; if (!(c)) { failed++; std::printf("  FAIL line %d: %s\n", __LINE__, text); } }

static bool close(glm::dvec2 a, glm::dvec2 b, double eps = 0.001) { return glm::distance(a, b) < eps; }

int main()
{
	std::vector<glm::dvec2> flat(5, glm::dvec2(0)), top = flat;
	text_warp::Envelope e;
	e.low = glm::dvec2(10, 20);
	e.size = glm::dvec2(200, 40);
	e.bottom = &flat;
	e.top = &top;

	std::vector<glm::dvec2> square = { {10, 20}, {210, 20}, {210, 60}, {10, 60}, {10, 20} };
	auto same = e.map(square, 0.01);
	bool identity = true;
	for (glm::dvec2 p : same)
		identity = identity && (std::fabs(p.x - 10) < 0.001 || std::fabs(p.x - 210) < 0.001 || std::fabs(p.y - 20) < 0.001 || std::fabs(p.y - 60) < 0.001);
	CHECK(identity, "flat lines do not deform");

	top[2] = glm::dvec2(3, 15);
	for (int i = 0; i < 5; i++)
		CHECK(close(text_warp::evaluate(top, i / 4.0), top[i]), "the line goes through its anchors");
	CHECK(close(e.map(glm::dvec2(110, 60)), glm::dvec2(113, 75)), "a point of the top line follows its anchor");
	CHECK(close(e.map(glm::dvec2(110, 40)), glm::dvec2(111.5, 47.5)), "half way, half of the displacement");
	CHECK(close(e.map(glm::dvec2(110, 20)), glm::dvec2(110, 20)), "the bottom line does not move");

	auto stem = e.map(std::vector<glm::dvec2>{ {110, 20}, {110, 60} }, 0.01);
	CHECK(stem.size() == 2, "a vertical segment stays straight, it is not cut");
	auto bar = e.map(std::vector<glm::dvec2>{ {10, 60}, {210, 60} }, 0.01);
	CHECK(bar.size() > 20, "a horizontal segment is cut to follow the curve");
	double worst = 0;
	for (size_t i = 1; i < bar.size(); i++)
	{
		const glm::dvec2 m = (bar[i - 1] + bar[i]) * 0.5;
		double d = 1e9;
		for (int k = 0; k <= 20000; k++)
			d = glm::min(d, glm::distance(m, e.map(glm::dvec2(10 + k * 0.01, 60))));
		worst = glm::max(worst, d);
	}
	std::printf("  %zu points, worst distance to the curve %.4f\n", bar.size(), worst);
	CHECK(worst < 0.02, "the polyline stays near the curve");

	std::vector<glm::dvec2> line = { {0, 0}, {1, 2}, {2, 4} };
	CHECK(close(text_warp::evaluate(line, 0.3), glm::dvec2(0.6, 1.2)), "aligned anchors give a straight line");
	auto more = text_warp::resample(top, 9);
	CHECK(more.size() == 9 && close(more[4], top[2]) && close(more[2], top[1]), "more anchors stay on the curve");
	CHECK(text_warp::resample(top, 2).size() == 2, "two anchors are possible");

	std::printf("%d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
