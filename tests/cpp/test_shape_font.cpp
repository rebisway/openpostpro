// the shape fonts (.shp and .shx, shape_font.h): no window needed
// Run: test_shape_font.exe [folder of .shp files]   (the folder: every font of it is read and each character is checked)
#include <shape_font.h>
#include <cstdio>

static int checks = 0, failed = 0;
#define CHECK(c, text) { checks++; if (!(c)) { failed++; std::printf("  FAIL line %d: %s\n", __LINE__, text); } }
static bool close(glm::dvec2 a, glm::dvec2 b) { return glm::distance(a, b) < 0.01; }

int main(int argc, char** argv)
{
	ShapeFont font;
	// A: right 4, up (x,y), pen up, move. B: half circle by a bulge. C: octant arc, half circle counter clockwise from angle 0.
	// D: push, move, pop, sub shape A. E: a vector for vertical text only, then a scaled one
	const char* source =
		"; test\n*0,4,test\n21,7,0,0\n"
		"*65,9,a\n040,8,(0,3),2,8,(2,-3),0\n"
		"*66,6,b\n12,(10,0),127,0\n"
		"*67,4,c\n10,(5,004),0\n"
		"*68,6,d\n5,044,6,7,65,0\n"
		"*69,8,e\n14,044,4,3,020,0\n";
	CHECK(font.read(source) && font.above() == 21 && font.below() == 7, "the description of the font");
	auto a = font.character('A');
	CHECK(a.strokes.size() == 1 && a.strokes[0].size() == 3 && close(a.strokes[0][2], { 4, 3 }) && close(a.advance, { 6, 0 }), "vectors, displacement and pen up");
	auto b = font.character('B');
	double low = 0;
	for (auto p : b.strokes.at(0)) low = glm::min(low, p.y);
	CHECK(close(b.advance, { 10, 0 }) && std::fabs(low + 5) < 0.01, "a positive bulge of 127 is a half circle counter clockwise");
	auto c = font.character('C');
	CHECK(close(c.advance, { -10, 0 }) && std::fabs(c.strokes.at(0)[c.strokes[0].size() / 2].y - 5) < 0.01, "an octant arc");
	auto d = font.character('D');
	CHECK(d.strokes.size() == 2 && close(d.strokes[1][0], { 0, 0 }) && close(d.advance, { 6, 0 }), "push, pop and sub shape");
	auto e = font.character('E');
	CHECK(close(e.advance, { 6, 0 }), "the command for vertical text is skipped, the scale is applied");
	CHECK(font.character('z').strokes.empty(), "a missing character is empty");

	// the same font compiled
	auto word = [](std::string& s, int v) { s += (char)(v & 255); s += (char)(v >> 8); };
	const std::string info = std::string("test\0", 5) + std::string("\x15\x07\x00\x00", 4);
	const std::string shape = std::string("\0", 1) + std::string("\x40\x08\x00\x03\x02\x08\x02\xFD\x00", 9);
	std::string shx = "AutoCAD-86 shapes V1.0\r\n\x1a";
	word(shx, 0); word(shx, 65); word(shx, 2);
	word(shx, 0); word(shx, (int)info.size());
	word(shx, 65); word(shx, (int)shape.size());
	shx += info + shape;
	CHECK(font.read(shx) && close(font.character('A').advance, { 6, 0 }) && close(font.character('A').strokes.at(0)[2], { 4, 3 }), "compiled shapes");
	std::string uni = "AutoCAD-86 unifont V1.0\r\n\x1a";
	word(uni, 2); word(uni, 0);
	word(uni, (int)info.size()); uni += info;
	word(uni, 0x20AC); word(uni, (int)shape.size()); uni += shape;
	CHECK(font.read(uni) && close(font.character(0x20AC).advance, { 6, 0 }), "compiled unifont");
	CHECK(!font.read("*65,2,a\n040,0\n"), "a file without description of font is refused");
	CHECK(!font.read(std::string("AutoCAD-86 shapes V1.0\r\n\x1a\x01", 26)), "a cut file is refused");

	if (argc > 1)
		for (auto& entry : std::filesystem::directory_iterator(argv[1]))
		{
			const std::string path = entry.path().string();
			if (!ShapeFont::is_shape_file(path))
				continue;
			const bool loaded = font.load(path);
			int drawn = 0, odd = 0;
			std::string wrong;
			if (loaded)
				for (int code = 33; code < 127; code++)
				{
					auto ch = font.character(code);
					if (!ch.strokes.empty()) drawn++;
					// a character which ends far from its base line or goes far out of the box of the font is read wrong
					const double h = font.above() + font.below();
					bool bad = std::fabs(ch.advance.y) > 0.06 * h || ch.advance.x < 0 || ch.advance.x > 3 * h;
					for (auto& s : ch.strokes)
						for (auto p : s)
							bad = bad || p.y > 2 * h || p.y < -h || p.x < -h || p.x > 3 * h;
					if (bad) { odd++; wrong += (char)code; std::printf("    %c: advance %g %g\n", code, ch.advance.x, ch.advance.y); }
				}
			std::printf("  %s: %s, above %g below %g, %d characters drawn, %d odd %s\n", entry.path().filename().string().c_str(),
				loaded ? "read" : "REFUSED", font.above(), font.below(), drawn, odd, wrong.c_str());
			CHECK(loaded && drawn > 50 && odd == 0, "a font of the folder is read");
		}

	std::printf("%d checks, %d failed\n", checks, failed);
	return failed ? 1 : 0;
}
