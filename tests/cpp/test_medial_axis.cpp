// the medial axis of closed contours (medial_axis.h): no window needed
// Run: test_medial_axis.exe [folder]   (with a folder, each shape and its axis are written there in an SVG picture)
#include <medial_axis.h>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <random>
#include <string>

static int checks = 0, failed = 0;
#define CHECK(c, text) { checks++; if (!(c)) { failed++; std::printf("  FAIL line %d: %s\n", __LINE__, text); } }

typedef std::vector<std::vector<glm::vec2>> Shapes;
static std::string folder;

static float distance_to(const Shapes& shapes, glm::vec2 p)
{
	float best = 1e30f;
	for (const auto& c : shapes)
		for (size_t i = 0; i < c.size(); i++)
		{
			const glm::vec2 a = c[i], e = c[(i + 1) % c.size()] - a;
			const float l = glm::dot(e, e), t = l > 0 ? glm::clamp(glm::dot(p - a, e) / l, 0.0f, 1.0f) : 0.0f;
			best = (std::min)(best, glm::distance(p, a + e * t));
		}
	return best;
}

// computes the axis, checks what is true for any shape: inside, radius equal to the distance to the contour
static std::vector<medial::Branch> run(const char* name, const Shapes& shapes, float step)
{
	const auto t0 = std::chrono::steady_clock::now();
	auto branches = medial::axis(shapes, step);
	const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	size_t count = 0;
	float worst = 0, biggest = 0;
	bool within = true;
	for (const auto& b : branches)
		for (const auto& p : b)
		{
			count++;
			worst = (std::max)(worst, std::fabs(p.radius - distance_to(shapes, p.position)));
			biggest = (std::max)(biggest, p.radius);
			within = within && (p.radius == 0 || medial::inside(shapes, p.position));
		}
	std::printf("  %s: %zu branches, %zu points, biggest radius %.3f, radius error %.4f, %.3f s\n", name, branches.size(), count, biggest, worst, seconds);
	CHECK(!branches.empty() && within, "the axis is inside of the region");
	CHECK(worst < step, "the radius is the distance to the contour");
	if (!folder.empty())
	{
		glm::vec2 low(1e30f), high(-1e30f);
		for (const auto& c : shapes)
			for (glm::vec2 p : c) { low = glm::min(low, p); high = glm::max(high, p); }
		std::ofstream out(folder + "/" + name + ".txt");
		for (const auto& c : shapes)
		{
			out << "C";
			for (glm::vec2 p : c) out << ' ' << p.x << ' ' << p.y;
			out << '\n';
		}
		for (const auto& b : branches)
		{
			out << "B";
			for (const auto& p : b) out << ' ' << p.position.x << ' ' << p.position.y << ' ' << p.radius;
			out << '\n';
		}
	}
	return branches;
}

static bool reaches(const std::vector<medial::Branch>& branches, glm::vec2 p, float radius, float tolerance)
{
	for (const auto& b : branches)
		for (const auto& q : b)
			if (glm::distance(q.position, p) < tolerance && std::fabs(q.radius - radius) < tolerance)
				return true;
	return false;
}

static std::vector<glm::vec2> circle(glm::vec2 c, float r, int n)
{
	std::vector<glm::vec2> result;
	for (int i = 0; i < n; i++)
		result.push_back(c + r * glm::vec2(std::cos(6.2831853f * i / n), std::sin(6.2831853f * i / n)));
	return result;
}

int main(int argc, char** argv)
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	if (argc > 1)
		folder = argv[1];

	auto square = run("square", { { {0, 0}, {20, 0}, {20, 20}, {0, 20} } }, 0.2f);
	CHECK(reaches(square, { 10, 10 }, 10, 0.3f), "the middle of a square");
	for (glm::vec2 c : { glm::vec2(0, 0), glm::vec2(20, 0), glm::vec2(20, 20), glm::vec2(0, 20) })
		CHECK(reaches(square, c, 0, 0.05f), "a branch goes into each corner");
	CHECK(reaches(square, { 5, 5 }, 5, 0.3f), "along the diagonal");

	auto bar = run("rectangle", { { {0, 0}, {40, 0}, {40, 10}, {0, 10} } }, 0.2f);
	CHECK(reaches(bar, { 20, 5 }, 5, 0.3f) && reaches(bar, { 10, 5 }, 5, 0.3f) && reaches(bar, { 35, 5 }, 5, 0.3f), "the middle line of a rectangle");

	auto ring = run("ring", { circle({ 0, 0 }, 10, 180), circle({ 0, 0 }, 6, 120) }, 0.2f);
	float low = 100, high = 0;
	for (const auto& b : ring)
		for (const auto& p : b) { low = (std::min)(low, p.radius); high = (std::max)(high, p.radius); }
	CHECK(low > 1.9f && high < 2.1f && reaches(ring, { 8, 0 }, 2, 0.3f) && reaches(ring, { -8, 0 }, 2, 0.3f) && reaches(ring, { 0, 8 }, 2, 0.3f), "a ring: one circle in the middle, no hair");

	auto disk = run("disk", { circle({ 0, 0 }, 10, 180) }, 0.2f);
	size_t far_from_center = 0;
	for (const auto& b : disk)
		for (const auto& p : b) far_from_center += glm::length(p.position) > 1.0f;
	CHECK(reaches(disk, { 0, 0 }, 10, 0.3f) && far_from_center == 0, "a disk: only its center");

	run("letter_L", { { {0, 0}, {20, 0}, {20, 6}, {6, 6}, {6, 30}, {0, 30} } }, 0.15f);

	std::vector<glm::vec2> star;
	for (int i = 0; i < 10; i++)
	{
		const float a = 6.2831853f * i / 10 + 1.5707963f, r = i % 2 ? 5.0f : 14.0f;
		star.push_back(r * glm::vec2(std::cos(a), std::sin(a)));
	}
	auto points = run("star", { star }, 0.15f);
	CHECK(reaches(points, star[0], 0, 0.05f) && reaches(points, star[2], 0, 0.05f), "the points of a star");

	// many random polygons and many points in line or on a circle: the triangulation must not break
	std::mt19937 random(7);
	std::uniform_real_distribution<float> radius(3.0f, 20.0f);
	int broken = 0;
	for (int n = 0; n < 60; n++)
	{
		std::vector<glm::vec2> shape;
		const int sides = 3 + n % 25;
		for (int i = 0; i < sides; i++)
		{
			const float a = 6.2831853f * i / sides, r = n % 3 == 0 ? 10.0f : radius(random);
			shape.push_back(r * glm::vec2(std::cos(a), std::sin(a)));
		}
		for (const auto& b : medial::axis({ shape }, 0.25f))
			for (const auto& p : b)
				if (std::fabs(p.radius - distance_to({ shape }, p.position)) > 0.25f)
					broken++;
	}
	CHECK(broken == 0, "random polygons");
	run("large", { circle({ 0, 0 }, 200, 2000), circle({ 30, 0 }, 90, 900) }, 0.1f);

	// the chaining: fewer paths, every piece of every branch is done, and a path only moves along branches
	{
		auto chain = [](const char* name, const std::vector<medial::Branch>& branches, float longest)
		{
			const auto paths = medial::join(branches, longest);
			typedef std::pair<std::pair<float, float>, std::pair<float, float>> Piece;
			auto piece = [](const medial::Point& a, const medial::Point& b)
			{
				std::pair<float, float> p(a.position.x, a.position.y), q(b.position.x, b.position.y);
				return p < q ? Piece(p, q) : Piece(q, p);
			};
			std::map<Piece, int> wanted, done;
			for (const auto& b : branches)
				for (size_t i = 1; i < b.size(); i++)
					wanted[piece(b[i - 1], b[i])] = 1;
			for (const auto& path : paths)
				for (size_t i = 1; i < path.size(); i++)
					done[piece(path[i - 1], path[i])] = 1;
			std::printf("  %s: %zu branches in %zu paths\n", name, branches.size(), paths.size());
			CHECK(done == wanted, "the paths do every piece of the axis, and nothing else");
			return paths.size();
		};
		CHECK(chain("square chained", square, 100) == 1, "a square is one path");
		CHECK(chain("rectangle chained", bar, 100) == 1, "a rectangle is one path");
		CHECK(chain("star chained", points, 100) == 1, "a star is one path");
		CHECK(chain("square, no way back", square, 0) > 1, "without way back the tool goes up");
		CHECK(chain("ring chained", ring, 100) == 1, "a loop");
	}

	// the lines at a distance of the contours, and the cut of the branches at this distance
	{
		const Shapes rectangle = { { {0, 0}, {40, 0}, {40, 10}, {0, 10} } };
		const medial::Field field(rectangle, 0.1f);
		CHECK(std::fabs(field.biggest() - 5) < 0.1f, "the biggest circle of the rectangle");
		auto lines = field.lines(2);
		float worst = 0;
		for (const auto& l : lines)
			for (const auto& p : l)
				worst = (std::max)(worst, std::fabs(distance_to(rectangle, p.position) - 2));
		CHECK(lines.size() == 1 && worst < 0.03f, "one line at 2 of the sides");
		CHECK(field.lines(6).empty() && field.lines(0).empty(), "nothing further than the biggest circle");

		const Shapes holed = { circle({ 0, 0 }, 10, 180), circle({ 0, 0 }, 4, 90) };
		auto rings = medial::Field(holed, 0.1f).lines(1);
		CHECK(rings.size() == 2, "a ring has two lines, around the hole and along the outline");
		// two squares joined by a narrow neck: further than half of the neck the line is in two parts
		const Shapes neck = { { {0, 0}, {10, 0}, {10, 4}, {20, 4}, {20, 0}, {30, 0}, {30, 10}, {20, 10}, {20, 6}, {10, 6}, {10, 10}, {0, 10} } };
		const medial::Field divided(neck, 0.1f);
		CHECK(divided.lines(0.5f).size() == 1 && divided.lines(2).size() == 2, "a neck divides the bottom");

		auto cut = medial::below(bar, 3);
		float biggest = 0;
		for (const auto& b : cut)
			for (const auto& p : b)
				biggest = (std::max)(biggest, p.radius);
		CHECK(cut.size() == 4 && std::fabs(biggest - 3) < 0.001f, "the branches stop at the limit");
	}

	std::printf("%d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
