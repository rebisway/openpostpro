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

	// the presets
	using text_warp::Preset;
	const glm::dvec2 box(200, 40);
	const double pi = 3.14159265358979323846;
	for (int p = 1; p < text_warp::preset_count; p++)
	{
		std::vector<glm::dvec2> b(text_warp::preset_anchors((Preset)p), glm::dvec2(0)), t = b;
		text_warp::apply((Preset)p, box, 0.0, b, t);
		bool still = true;
		for (size_t i = 0; i < b.size(); i++)
			still = still && close(b[i], glm::dvec2(0)) && close(t[i], glm::dvec2(0));
		CHECK(still, "no intensity, no deformation");
		text_warp::apply((Preset)p, box, 0.5, b, t);
		bool changed = false;
		for (size_t i = 0; i < b.size(); i++)
			changed = changed || !close(b[i], glm::dvec2(0)) || !close(t[i], glm::dvec2(0));
		CHECK(changed, "a preset deforms");
	}

	// the arc of circle, followed by the splines: distance of the lines to their circles, for several openings and both ways
	for (double k : { 0.25, 0.5, 1.0, -0.5, -1.0 })
		for (double width : { 60.0, 200.0, 1000.0 })
		{
			std::vector<glm::dvec2> b(text_warp::preset_anchors(Preset::Circle), glm::dvec2(0)), t = b;
			const glm::dvec2 s(width, 40);
			text_warp::apply(Preset::Circle, s, k, b, t);
			const double angle = k * glm::min(1.5 * pi, 1.8 * s.x / s.y), radius = s.x / angle;
			const glm::dvec2 center(s.x * 0.5, s.y * 0.5 - radius);
			double error = 0;
			for (int i = 0; i <= 1000; i++)
			{
				const double u = i / 1000.0;
				const glm::dvec2 low = glm::dvec2(s.x * u, 0) + text_warp::evaluate(b, u);
				const glm::dvec2 high = glm::dvec2(s.x * u, s.y) + text_warp::evaluate(t, u);
				error = glm::max(error, std::abs(glm::distance(low, center) - std::abs(radius - s.y * 0.5)));
				error = glm::max(error, std::abs(glm::distance(high, center) - std::abs(radius + s.y * 0.5)));
			}
			std::printf("  arc %5.2f, width %4.0f: %.4f of the height\n", k, width, error / s.y);
			// the natural splines are straighter than the circle at their ends: small beside the radius, and beside the letters
			// of a text of usual length
			CHECK(error < 0.015 * std::abs(radius) && error < (width <= 200 ? 0.02 : 0.05) * s.y, "the arc stays near its circle");
		}

	std::printf("%d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
