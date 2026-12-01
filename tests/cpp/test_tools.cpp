// TOOLS TEST - the table of tools, the tool of a group, and the oblique plunge of the post-processor.
//
// What for:
//   A tool gives its values to a group (diameter, feeds, pass, spindle, cooling) and tells if it is a torch. The table is a text file of
//   the user; the group is saved in the document, and the documents which were saved before these fields exist must still open. The
//   oblique plunge replaces the vertical plunge at the offset start of a toolpath: a mistake here puts the tool into the material
//   at the wrong place, or makes it plunge vertically when it should not.
//
// What is checked: the table (add, number already used, renumber, remove, text and file round trip, a damaged line), the values taken by a
//   group from a tool and the torch, the group saved and read again, an old group (without the new fields), the moves of the plunge
//   (vertical, oblique on a line entry and on an arc entry, the next passes, no room, no segment) through the same code as the
//   post-processor (cut_path.h), with a recording object in place of the Python post-processor.
//
//   The table of the feeds (feeds.h): speed from the cutting speed, feed from the teeth, the limit of the spindle, the interpolation of the
//   feed per tooth, the values given to a tool, and the number of teeth saved in the table of the tools (an old line has two).
//
// Build: tests/cpp/build_tools.bat   Run: tests/cpp/test_tools.exe   (exit code 0 = all checks pass)
// The data folder is a temporary one (OPP_PROFILE): the tools of the user are not touched.
#include <follow.h>
#include <group.h>
#include <tool.h>
#include <feeds.h>
#include <machine.h>
#include <cut_path.h>
#include <vcarve.h>
#include <stringex.h>
#include <environment.h>
#include <filesystem>
#include <cstdlib>
#include <cmath>
#include <cstdio>

static int g_fail = 0, g_run = 0;
#define CHECK(cond, msg) do { g_run++; if (!(cond)) { g_fail++; std::printf("  FAIL line %d: %s\n", __LINE__, msg); } } while (0)

struct TestRenderer : Renderer
{
	Buffer* create_buffer(std::vector<glm::vec3> vertices, std::vector<glm::vec3> normales = std::vector<glm::vec3>(), int usage = 0) override { return new Buffer(); }
};

// Records the calls of the plunge and of the path, in place of the Python post-processor
struct Call
{
	char kind;			// R rapid, L linear, C circular, F feed, S start of the path
	glm::dvec3 to;
	glm::dvec2 center;
	bool cw;
	double feed;
};
struct Recorder
{
	std::vector<Call> calls;
	std::string rapid(glm::dvec3 v) { calls.push_back({ 'R', v, glm::dvec2(), false, 0 }); return "R"; }
	std::string linear(glm::dvec3 v, bool = false) { calls.push_back({ 'L', v, glm::dvec2(), false, 0 }); return "L"; }
	std::string circular(glm::dvec3 v, glm::dvec2 c, bool cw) { calls.push_back({ 'C', v, c, cw, 0 }); return "C"; }
	std::string feed(double f) { calls.push_back({ 'F', glm::dvec3(), glm::dvec2(), false, f }); return "F"; }
	std::string start_single_path() { calls.push_back({ 'S', glm::dvec3(), glm::dvec2(), false, 0 }); return "S"; }
	std::string stop_single_path() { calls.push_back({ 'E', glm::dvec3(), glm::dvec2(), false, 0 }); return "E"; }
	int count(char kind) { int n = 0; for (auto& c : calls) n += c.kind == kind; return n; }
};

static Curve square()
{
	Curve c;
	c.add(glm::dvec2(0, 0)); c.add(glm::dvec2(20, 0)); c.add(glm::dvec2(20, 20)); c.add(glm::dvec2(0, 20)); c.add(glm::dvec2(0, 0));
	return c;
}

static CutPathParams params(double z, double z_top, bool oblique)
{
	CutPathParams p;
	p.z = z; p.z_top = z_top; p.safe = 5; p.plunge_feed = 300; p.feed = 900; p.tab_z = 100; p.oblique = oblique;
	return p;
}

static bool near(double a, double b) { return std::fabs(a - b) < 0.001; }
static bool at(glm::dvec3 p, glm::dvec2 xy) { return glm::distance(glm::dvec2(p), xy) < 0.001; }

int main()
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	// the data folder of the test (before any use of environment::)
	std::filesystem::path profile = std::filesystem::temp_directory_path() / "opp_test_tools_profile";
	std::filesystem::remove_all(profile);
	std::filesystem::create_directories(profile);
	_putenv_s("OPP_PROFILE", profile.string().c_str());

	TestRenderer renderer;
	Camera camera;
	renderer.camera(&camera);

	std::puts("table: add, numbers, remove");
	{
		ToolTable t;
		Tool a; a.number = 3; a.name = "Mill 6"; a.diameter = 6;
		Tool b; b.number = 3; b.name = "duplicate";
		t.add(a);
		int added = t.add(b).number;
		CHECK(t.tools().size() == 2, "two tools");
		CHECK(added != 3 && added >= 1, "a number which is used gives the next free one");
		CHECK(t.find(3) != nullptr && t.find(3)->name == "Mill 6", "the first tool keeps its number");
		CHECK(t.find(99) == nullptr, "unknown number");
		CHECK(!t.renumber(3, added), "renumber to a used number is refused");
		CHECK(t.renumber(3, 10) && t.find(10) != nullptr && t.find(3) == nullptr, "renumber");
		CHECK(t.tools().front().number < t.tools().back().number, "sorted by number");
		CHECK(t.remove(10) && t.tools().size() == 1, "remove");
		CHECK(!t.remove(10), "remove an unknown tool");
	}

	std::puts("table: text and file");
	{
		ToolTable t;
		Tool a; a.number = 1; a.name = "End mill; 6 mm"; a.diameter = 6; a.feed = 1200; a.plunge_feed = 400; a.pass = 1.5; a.spindle_speed = 12000;
		a.spindle_cw = false; a.cooling = CoolingType::Mist;
		Tool p; p.number = 2; p.name = "Plasma 45A"; p.type = ToolType::Plasma; p.diameter = 1.5; p.feed = 2500;
		t.add(a); t.add(p);

		ToolTable r;
		r.read(t.write());
		CHECK(r.tools().size() == 2, "two tools read");
		Tool* ra = r.find(1);
		CHECK(ra && ra->name == "End mill; 6 mm", "name with a separator");
		CHECK(ra && near(ra->diameter, 6) && near(ra->feed, 1200) && near(ra->plunge_feed, 400) && near(ra->pass, 1.5), "values");
		CHECK(ra && near(ra->spindle_speed, 12000) && !ra->spindle_cw && ra->cooling == CoolingType::Mist, "spindle and cooling");
		Tool* rp = r.find(2);
		CHECK(rp && rp->type == ToolType::Plasma && rp->torch(), "the torch is a torch");
		CHECK(ra && !ra->torch(), "the mill is not");

		ToolTable d;
		d.read("5;short line\n\nnot a number;x\n7;ok;1;2;3\n5;duplicate\n");
		CHECK(d.tools().size() == 2, "a damaged line and a duplicate are ignored");
		CHECK(d.find(7) && d.find(7)->type == ToolType::Plasma && near(d.find(7)->diameter, 2), "missing fields keep their default");

		std::string path = (profile / "data" / "tools.txt").string();
		CHECK(t.save(path), "save");
		ToolTable f;
		CHECK(f.load(path) && f.tools().size() == 2, "load");
		CHECK(!f.load((profile / "none.txt").string()), "load of a missing file");
		CHECK(ToolTable::default_path().find("opp_test_tools_profile") != std::string::npos, "the default path is in the profile of the test");
	}

	std::puts("group: values of a tool");
	{
		Group g(&renderer);
		Tool mill; mill.number = 4; mill.diameter = 8; mill.feed = 1500; mill.plunge_feed = 350; mill.pass = 2; mill.spindle_speed = 9000;
		mill.spindle_cw = false; mill.cooling = CoolingType::Flood;
		g.apply_tool(mill);
		CHECK(g.tool_number() == 4 && near(g.tool_radius(), 4) && near(g.feed(), 1500) && near(g.plung_feed(), 350), "number, radius, feeds");
		CHECK(near(g.pass(), 2) && near(g.spindle_speed(), 9000) && !g.spindle_cw() && g.cooling() == CoolingType::Flood, "pass, spindle, cooling");
		CHECK(!g.is_torch(), "a mill");
		Tool torch; torch.number = 9; torch.type = ToolType::WaterJet; torch.diameter = 1;
		g.apply_tool(torch);
		CHECK(g.is_torch() && g.tool_type() == ToolType::WaterJet && near(g.tool_radius(), 0.5), "a water jet is a torch");
	}

	std::puts("group: saved and read again, old document");
	{
		Group g(&renderer);
		Tool plasma; plasma.number = 2; plasma.type = ToolType::Plasma; plasma.diameter = 1.5; plasma.feed = 2500;
		g.apply_tool(plasma);
		g.oblique(true);
		g.pass(3);
		g.spindle_speed(5000);
		g.cooling(CoolingType::Mist);
		std::string text = g.write();

		Group r(&renderer);
		r.read(text);
		CHECK(r.oblique() && r.is_torch() && r.tool_number() == 2, "oblique, torch and number");
		CHECK(near(r.pass(), 3) && near(r.spindle_speed(), 5000) && r.cooling() == CoolingType::Mist, "pass, spindle, cooling");
		CHECK(near(r.tool_radius(), 0.75) && near(r.feed(), 2500), "radius and feed");
		CHECK(r.ramp_fillet_auto() && near(r.ramp_fillet(), 0), "the rounding of the ramps is automatic by default");
		r.ramp_out(5);
		Group ramps(&renderer);
		ramps.read(r.write());
		CHECK(ramps.ramp_fillet_auto() && near(ramps.ramp_fillet(), adapted_ramp_fillet(5, ramps.origin() - ramps.depth())) && ramps.ramp_fillet() > 0, "automatic: from the ramp and the depth");
		CHECK(near(adapted_ramp_fillet(10, 2.5), 10) && near(adapted_ramp_fillet(4, 9), 8) && near(adapted_ramp_fillet(4, 0), 0), "2 x root(ramp x depth), at most twice the ramp");
		r.ramp_fillet(0);
		ramps.read(r.write());
		CHECK(!ramps.ramp_fillet_auto() && near(ramps.ramp_fillet(), 0) && near(ramps.ramp_out(), 5), "a sharp corner is kept");

		// a document written before the new fields: the first 19 fields only
		auto fields = stringex::split(text, ';');
		std::string old;
		for (int i = 0; i < 19; i++)
			old += fields[i] + ";";
		Group o(&renderer);
		o.read(old);
		CHECK(!o.oblique() && !o.is_torch() && o.tool_type() == ToolType::Mill, "old group: no oblique plunge, a mill");
		CHECK(near(o.pass(), 1) && near(o.spindle_speed(), 0) && o.spindle_cw() && o.cooling() == CoolingType::None, "old group: default pass, spindle, cooling");
		CHECK(o.tool_number() == 2 && near(o.tool_radius(), 0.75), "old group: the old fields are read");
	}

	std::puts("feeds: the table");
	{
		const FeedMaterial* aluminium = nullptr;
		for (const FeedMaterial& m : feeds::materials())
			if (std::string(m.key) == "ALUMINIUM")
				aluminium = &m;
		CHECK(aluminium != nullptr, "aluminium is in the table");
		if (aluminium)
		{
			// 6 mm, 2 teeth: n = 250 * 1000 / (pi * 6) = 13263 rpm, fz = 0.05, F = 1326 mm/min
			feeds::Result r = feeds::compute(*aluminium, 6, 2);
			CHECK(near(r.spindle_speed, 13263) && near(r.feed, 1326) && !r.limited, "aluminium 6 mm, 2 teeth");
			CHECK(near(r.pass, 3.0) && near(r.plunge_feed, std::round(1326 * 0.4)) && r.cooling == CoolingType::Mist, "pass, plunge and cooling");
			// the spindle of the machine is slower: the feed follows the speed
			feeds::Result slow = feeds::compute(*aluminium, 6, 2, 10000);
			CHECK(slow.limited && near(slow.spindle_speed, 10000) && near(slow.feed, 1000), "limited by the maximum speed");
			// between two columns of the table: 9 mm is in the middle of 6 and 12
			CHECK(near(feeds::feed_per_tooth(*aluminium, 9), 0.065), "fz is interpolated");
			CHECK(near(feeds::feed_per_tooth(*aluminium, 1), 0.02) && near(feeds::feed_per_tooth(*aluminium, 50), 0.10), "fz outside of the table");
			feeds::Result four = feeds::compute(*aluminium, 6, 4);
			CHECK(near(four.feed, std::round(13263 * 4 * 0.05)), "the feed follows the number of teeth");
			CHECK(feeds::compute(*aluminium, 0, 2).feed == 0 && feeds::compute(*aluminium, 6, 0).feed == 0, "no diameter or no tooth: nothing");

			Tool t;
			feeds::apply(r, t);
			CHECK(near(t.feed, 1326) && near(t.spindle_speed, 13263) && near(t.pass, 3.0), "applied to a tool");
		}
		// a harder material is slower than a softer one at the same diameter
		double previous = 1e9;
		for (const char* key : { "ALUMINIUM", "STEEL", "STAINLESS" })
			for (const FeedMaterial& m : feeds::materials())
				if (std::string(m.key) == key)
				{
					double f = feeds::compute(m, 6, 2).feed;
					CHECK(f < previous, "the harder the material, the slower the feed");
					previous = f;
				}

		ToolTable table;
		Tool a; a.number = 1; a.flutes = 3;
		table.add(a);
		ToolTable back;
		back.read(table.write());
		CHECK(back.find(1) && back.find(1)->flutes == 3, "the number of teeth is saved");
		back.read("5;old tool;0;6;1000;500;1;0;1;0\n");
		CHECK(back.find(5) && back.find(5)->flutes == 2, "an old line has the default number of teeth");
		CHECK(back.find(5) && back.find(5)->tip == TipShape::Flat, "an old line has a flat end");
		ToolTable shaped;
		Tool v; v.tip = TipShape::Cone; v.angle = 60; v.tip_diameter = 0.2; v.corner_radius = 0.5;
		shaped.add(v);
		ToolTable again;
		again.read(shaped.write());
		CHECK(again.find(1) && again.find(1)->tip == TipShape::Cone && near(again.find(1)->angle, 60) && near(again.find(1)->tip_diameter, 0.2) && near(again.find(1)->corner_radius, 0.5), "the end of the mill is saved");
		Tool cone;
		cone.diameter = 6; cone.angle = 90; cone.tip_diameter = 0;
		CHECK(near(cone.tip_length(), 3), "a sharp cone of 90 degrees is as high as its radius");
		cone.tip_length(5.196152);
		CHECK(near(cone.angle, 60), "the height gives the angle");
		cone.tip_diameter = 2; cone.angle = 90;
		CHECK(near(cone.tip_length(), 2), "the flat of the point shortens it");
		cone.tip_length(0);
		CHECK(near(cone.angle, 90), "no height: the angle is kept");
		ToolTable shanks;
		cone.shank_diameter = 8;
		shanks.add(cone);
		again.read(shanks.write());
		CHECK(again.find(1) && near(again.find(1)->shank_diameter, 8), "the shank is saved");
		again.read("1;old;0;4\n");
		CHECK(again.find(1) && near(again.find(1)->shank_diameter, 4), "an old tool has a shank as wide as itself");
	}

	std::puts("machine: area, axes, arcs, table");
	{
		Machine m;
		m.name = "Plasma table";
		m.width = 1200; m.depth = 800; m.height = 150;
		glm::dvec2 low, high;
		m.area(low, high);
		CHECK(near(low.x, 0) && near(low.y, 0) && near(high.x, 1200) && near(high.y, 800), "the area from the bottom left");
		CHECK(m.contains(glm::dvec2(10, 10)) && !m.contains(glm::dvec2(-1, 10)) && !m.contains(glm::dvec2(10, 801)), "contains");
		m.origin = MachineOrigin::BottomRight;
		m.area(low, high);
		CHECK(near(low.x, -1200) && near(high.x, 0) && near(low.y, 0), "the area from the bottom right");
		m.origin = MachineOrigin::TopLeft;
		m.area(low, high);
		CHECK(near(low.y, -800) && near(high.y, 0) && near(low.x, 0), "the area from the top left");
		m.origin = MachineOrigin::TopRight;
		m.area(low, high);
		CHECK(near(low.x, -1200) && near(low.y, -800) && near(high.x, 0) && near(high.y, 0), "the area from the top right");
		m.origin = MachineOrigin::Center;
		m.area(low, high);
		CHECK(near(low.x, -600) && near(high.y, 400), "the area around the center");

		CHECK(!m.reversed(), "no reversed axis");
		glm::dvec3 p(10, 20, -3);
		CHECK(m.to_machine(p) == p, "nothing changes without reversed axis");
		m.invert_x = true;
		CHECK(m.reversed() && m.flips_arcs(), "one reversed axis: reversed, and the arcs turn the other way");
		glm::dvec3 q = m.to_machine(p);
		CHECK(near(q.x, -10) && near(q.y, 20) && near(q.z, -3), "x changes its sign");
		CHECK(m.from_machine(q) == p, "back to the drawing");
		double i = 5, j = 7;
		bool cw = true;
		m.arc_to_machine(i, j, cw);
		CHECK(near(i, -5) && near(j, 7) && !cw, "the center and the direction of an arc");
		m.invert_y = true;
		CHECK(!m.flips_arcs(), "both axes reversed: the arcs keep their direction");
		i = 5; j = 7; cw = true;
		m.arc_to_machine(i, j, cw);
		CHECK(near(i, -5) && near(j, -7) && cw, "the center changes, the direction does not");

		// text and table
		m.invert_z = true;
		Machine back = Machine::read(m.write());
		CHECK(back.name == m.name && near(back.width, 1200) && back.origin == MachineOrigin::Center && back.invert_x && back.invert_y && back.invert_z, "a machine written and read again");
		Machine damaged = Machine::read("Only a name");
		CHECK(damaged.name == "Only a name" && near(damaged.width, 600) && !damaged.reversed(), "a short line keeps the defaults");
		Machine semicolon = Machine::read(Machine().write());
		CHECK(semicolon.name.empty(), "an empty name");
		m.name = "A; B";
		CHECK(Machine::read(m.write()).name == "A; B", "a name with a separator");

		MachineTable table;
		Machine a; a.name = "Router";
		table.add(a);
		CHECK(table.add(a).name == "Router 2", "a name which is used gets a number");
		CHECK(table.find("Router 2") != nullptr && table.find("none") == nullptr, "find");
		CHECK(!table.rename("Router", "Router 2") && table.rename("Router", "Mill") && table.find("Mill"), "rename");
		std::string path = (profile / "data" / "machines.txt").string();
		CHECK(table.save(path), "save");
		MachineTable loaded;
		CHECK(loaded.load(path) && loaded.machines().size() == 2 && loaded.find("Mill"), "load");
		CHECK(table.remove("Mill") && !table.remove("Mill"), "remove");
	}

	std::puts("tabs: a torch goes off before the rise and is lit again after the descent");
	{
		// the second side of the square is a tab
		Curve c = square();
		c[1].tab = true;
		Recorder torch, mill;
		CutPathParams p = params(0, 0, false);
		p.tab_z = 3;
		p.torch = true;
		cut_path(torch, c, p);
		p.torch = false;
		cut_path(mill, c, p);
		CHECK(mill.count('E') == 0 && mill.count('S') == 1, "a cutter does not stop for a tab");
		// the path is lit once at its start, off and lit again around the tab
		CHECK(torch.count('S') == 2 && torch.count('E') == 1, "the torch is switched off and on once");
		int up = -1, off = -1, down = -1, on = -1;
		for (int i = 0; i < (int)torch.calls.size(); i++)
		{
			Call& k = torch.calls[i];
			if (k.kind == 'E' && off < 0) off = i;
			if (k.kind == 'L' && near(k.to.z, 3) && up < 0) up = i;
			if (k.kind == 'L' && near(k.to.z, 0) && up >= 0 && down < 0) down = i;
			if (k.kind == 'S' && off >= 0 && on < 0) on = i;
		}
		CHECK(off >= 0 && up == off + 1, "the torch goes off, then rises");
		CHECK(down > up && on == down + 1, "the torch goes down, then is lit");
	}

	std::puts("plunge: vertical");
	{
		Recorder post;
		Curve c = square();
		cut_path(post, c, params(-1, 0, false));
		CHECK(post.calls.size() > 4, "calls");
		CHECK(post.calls[0].kind == 'F' && near(post.calls[0].feed, 300), "plunge feed first");
		CHECK(post.calls[1].kind == 'L' && at(post.calls[1].to, glm::dvec2(0, 0)) && near(post.calls[1].to.z, -1), "straight down at the first point");
		CHECK(post.calls[2].kind == 'F' && near(post.calls[2].feed, 900), "cutting feed after the plunge");
		CHECK(post.calls[3].kind == 'S', "start of the path");
		CHECK(post.count('L') == 5, "plunge + 4 sides");
	}

	std::puts("follow: the side of the entry is saved");
	{
		// the tool is centered: the side of the entry is the choice of the user, and it comes back from a file
		for (bool inside : { false, true })
		{
			Follow f(&renderer);
			f.add(square());
			f.start_point_type(StartPointType::arc);
			f.start_point_offset(5);
			f.start_point_inside(inside);
			f.update();
			Follow back(&renderer);
			back.read(f.write());
			CHECK((bool)back.start_point_inside() == inside, "the side of the entry is read again");
			CHECK(back.write() == f.write(), "the same data again");
		}
		// an older file has no side: outside, as before
		Follow old(&renderer);
		old.add(square());
		std::string text = old.write();
		size_t at = text.find("[#INSIDE#]");
		CHECK(at != std::string::npos, "the tag is written");
		Follow without(&renderer);
		without.read(text.substr(0, at));
		CHECK(!without.start_point_inside(), "an older file gives outside");
	}

	std::puts("plunge: oblique along a line entry");
	{
		Follow f(&renderer);
		f.add(square());
		f.start_point_type(StartPointType::line);
		f.start_point_offset(5);
		f.update();
		auto curves = f.coordinates();
		CHECK(curves.size() == 1, "one curve");
		Curve c = curves[0];
		glm::dvec2 s0 = c[0].point, s1 = c[1].point;
		CHECK(near(glm::distance(s0, s1), 5), "the first segment is the entry (5 long)");

		Recorder post;
		cut_path(post, c, params(-1, 0, true));
		// feed, rapid to the surface above the entry, entry going down, feed, start, then the contour
		CHECK(post.calls[0].kind == 'F' && near(post.calls[0].feed, 300), "plunge feed");
		CHECK(post.calls[1].kind == 'R' && near(post.calls[1].to.z, 0) && at(post.calls[1].to, s0), "down to the surface above the entry start");
		CHECK(post.calls[2].kind == 'L' && at(post.calls[2].to, s1) && near(post.calls[2].to.z, -1), "the entry goes down to the depth");
		CHECK(post.calls[3].kind == 'F' && near(post.calls[3].feed, 900), "cutting feed");
		CHECK(post.calls[4].kind == 'S', "start of the path");
		bool vertical = false;
		for (auto& m : post.calls)
			if (m.kind == 'L' && at(m.to, s0) && near(m.to.z, -1))
				vertical = true;
		CHECK(!vertical, "no vertical plunge at the start of the entry");
		// the entry is not done twice: one move for it, the others are the contour
		CHECK(post.count('L') == (int)c.size() - 1, "one move per segment, the entry included once");
		CHECK(near(post.calls.back().to.z, -1), "the contour is at the depth");

		// the same curve, vertical: the plunge is at the start of the entry
		Recorder vert;
		cut_path(vert, c, params(-1, 0, false));
		CHECK(vert.calls[1].kind == 'L' && near(vert.calls[1].to.z, -1) && at(vert.calls[1].to, s0), "not oblique: vertical at the start");
		CHECK(vert.count('R') == 0, "not oblique: no rapid move");
	}

	std::puts("plunge: oblique along an arc entry");
	{
		Follow f(&renderer);
		f.add(square());
		f.start_point_type(StartPointType::arc);
		f.start_point_offset(4);
		f.update();
		Curve c = f.coordinates()[0];
		CHECK(c[0].type == SegmentType::Arc, "the entry is an arc");
		Recorder post;
		cut_path(post, c, params(-1, 0, true));
		CHECK(post.calls[2].kind == 'C' && near(post.calls[2].to.z, -1) && glm::distance(post.calls[2].center, c[0].center) < 0.001 && post.calls[2].cw == c[0].cw, "helical move on the arc of the entry");
		CHECK(at(post.calls[2].to, c[1].point), "to the end of the arc");
	}

	std::puts("plunge: next pass, high safe, no room, no segment");
	{
		Follow f(&renderer);
		f.add(square());
		f.start_point_type(StartPointType::line);
		f.start_point_offset(5);
		f.update();
		Curve c = f.coordinates()[0];
		Recorder second;
		cut_path(second, c, params(-2, -1, true));
		CHECK(second.calls[1].kind == 'R' && near(second.calls[1].to.z, -1), "second pass: the entry starts at the depth of the first pass");
		CHECK(second.calls[2].kind == 'L' && near(second.calls[2].to.z, -2), "second pass: down to the new depth");

		// the surface is above the safe height: the tool starts from the safe height, no rapid move
		Recorder high;
		cut_path(high, c, params(-1, 20, true));
		CHECK(high.calls[1].kind == 'L' && near(high.calls[1].to.z, -1) && high.count('R') == 0, "no rapid above the safe height");

		// already at the depth: nothing to go down, a vertical plunge
		Recorder flat;
		cut_path(flat, c, params(-1, -1, true));
		CHECK(flat.count('R') == 0 && flat.calls[1].kind == 'L' && at(flat.calls[1].to, c[0].point), "no room to go down: vertical");

		// a curve of one point
		Curve one; one.add(glm::dvec2(1, 1));
		Recorder tiny;
		cut_path(tiny, one, params(-1, 0, true));
		CHECK(tiny.calls[1].kind == 'L', "a curve without segment: vertical");
	}

	std::puts("V carving: the height of each point, limited by the pass");
	{
		Curve c;
		for (auto p : { glm::dvec3(0, 0, 0), glm::dvec3(5, 5, -3), glm::dvec3(10, 5, -1) })
		{
			Segment s(glm::dvec2(p.x, p.y));
			s.depth = p.z;
			c.push_back(s);
		}
		Recorder post;
		cut_carving(post, c, 1.0, params(-1, 1, false));
		std::vector<Call> m;
		for (auto& call : post.calls)
			if (call.kind == 'L')
				m.push_back(call);
		CHECK(m.size() == 3 && near(m[0].to.z, 1) && near(m[1].to.z, -1) && near(m[2].to.z, 0), "the surface at 1, the pass at -1");
	}

	std::puts("V carving: the three modes on a rectangle of 60 x 20, 90 degrees, 3 deep");
	{
		Curve outline;
		for (auto p : { glm::dvec2(0, 0), glm::dvec2(60, 0), glm::dvec2(60, 20), glm::dvec2(0, 20), glm::dvec2(0, 0) })
			outline.add(p);
		std::vector<Curve> curves = { outline };
		TreeCurve* tree = new TreeCurve(curves);
		tree->sort();
		tree->cw_alter();
		VCarve v(&renderer);
		v.tree(tree);
		v.max_depth(3);
		v.floor_step(1);
		v.radius(2);
		// the smallest distance to the sides and the heights of the toolpath
		auto measure = [&](double& nearest, double& deepest, double& highest, int& lines)
		{
			nearest = 1000; deepest = 0; highest = -1000; lines = 0;
			for (Curve& c : v.coordinates())
			{
				lines++;
				for (const Segment& s : c)
				{
					const double d = (std::min)({ s.point.x, 60 - s.point.x, s.point.y, 20 - s.point.y });
					if (s.depth < -2.999)
						nearest = (std::min)(nearest, d);
					deepest = (std::min)(deepest, s.depth);
					highest = (std::max)(highest, s.depth);
				}
			}
		};
		double nearest, deepest, highest;
		int complete, contours, bottom;
		v.mode(VCarveMode::Complete);
		v.calculate();
		measure(nearest, deepest, highest, complete);
		CHECK(near(deepest, -3) && highest > -0.2 && std::fabs(nearest - 3) < 0.1, "full: from the corners to the maximum depth, the walls at 3 of the sides");
		v.mode(VCarveMode::Contours);
		v.calculate();
		measure(nearest, deepest, highest, contours);
		CHECK(near(deepest, -3) && highest > -0.2 && contours < complete && std::fabs(nearest - 3) < 0.1, "contours: the walls without the lines of the bottom");
		v.mode(VCarveMode::FlatBottom);
		v.calculate();
		measure(nearest, deepest, highest, bottom);
		CHECK(bottom > 0 && near(deepest, -3) && near(highest, -3) && std::fabs(nearest - 5) < 0.1, "flat bottom: flat, the center of the mill at its radius of the foot of the walls");
		VCarve again(&renderer);
		again.read(v.write());
		CHECK(again.mode() == VCarveMode::FlatBottom && near(again.max_depth(), 3) && near(again.floor_step(), 1), "the mode is saved");
		// the V cutter and the depth of the operation are followed
		Group operation(&renderer);
		operation.depth(-3);
		VCarve* linked = new VCarve(&renderer);
		linked->radius(2);
		operation.add(linked);
		Tool cutter;
		cutter.tip = TipShape::Cone; cutter.angle = 45; cutter.tip_diameter = 0.5; cutter.diameter = 12;
		operation.apply_tool(cutter);
		operation.depth(-6);
		CHECK(near(linked->angle(), 45) && near(linked->tip(), 0.5) && near(linked->max_depth(), 6), "the V carving takes the cutter and the depth of its operation");
		Tool straight;
		operation.apply_tool(straight);
		CHECK(near(linked->angle(), 45), "a straight mill does not change the angle");
		operation.tip(TipShape::Cone);
		operation.tool_angle(30);
		operation.tip_diameter(0.2);
		CHECK(near(linked->angle(), 30) && near(linked->tip(), 0.2), "the end of the tool changed in the operation");
		Group read(&renderer);
		read.read(operation.write());
		CHECK(read.tip() == TipShape::Cone && near(read.tool_angle(), 30) && near(read.tip_diameter(), 0.2), "saved with the operation");
		v.radius(20);
		v.calculate();
		CHECK(v.coordinates().empty(), "a mill too wide has nothing to do");
	}

	std::puts("ramps at the ends of an open line");
	{
		Curve open;
		open.add(glm::dvec2(0, 0)); open.add(glm::dvec2(10, 0)); open.add(glm::dvec2(20, 0));
		CutPathParams p = params(-2, 0, false);
		p.ramp_top = 0;
		p.ramp = 4;
		Recorder post;
		cut_path(post, open, p);
		std::vector<Call> m;
		for (auto& call : post.calls)
			if (call.kind == 'L' || call.kind == 'C')
				m.push_back(call);
		CHECK(m.size() == 5 && at(m[0].to, glm::dvec2(0, 0)) && near(m[0].to.z, 0), "the plunge stops at the surface");
		CHECK(m.size() == 5 && at(m[1].to, glm::dvec2(4, 0)) && near(m[1].to.z, -2), "down over the first 4");
		CHECK(m.size() == 5 && at(m[2].to, glm::dvec2(10, 0)) && near(m[2].to.z, -2) && at(m[3].to, glm::dvec2(16, 0)) && near(m[3].to.z, -2), "flat in the middle");
		CHECK(m.size() == 5 && at(m[4].to, glm::dvec2(20, 0)) && near(m[4].to.z, 0), "up over the last 4");

		p.ramp = 100;
		Recorder whole;
		cut_path(whole, open, p);
		Call middle = whole.calls[whole.calls.size() - 2], last = whole.calls.back();
		CHECK(at(middle.to, glm::dvec2(10, 0)) && near(middle.to.z, -2) && near(last.to.z, 0), "a short line gives half of its length to each ramp");

		// a quarter of circle of radius 10: each ramp takes a quarter of its length
		Curve arc;
		arc.add(glm::dvec2(10, 0), glm::dvec2(0, 0), 10, false);
		arc.add(glm::dvec2(0, 10));
		p.ramp = 10 * 3.14159265 / 8;
		Recorder turned;
		cut_path(turned, arc, p);
		int arcs = 0;
		for (auto& call : turned.calls)
			arcs += call.kind == 'C';
		Call b = turned.calls.back(), a = turned.calls[turned.calls.size() - 2];
		CHECK(arcs == 3 && near(a.to.z, -2) && at(a.to, glm::dvec2(3.8268, 9.2388)) && near(b.to.z, 0), "an arc is cut where the ramps end and start");

		// rounded junctions: no point where the slope changes abruptly, the ends stay on the surface and the middle at the depth
		p.ramp = 4;
		p.ramp_fillet = 4;
		Recorder round;
		cut_path(round, open, p);
		std::vector<Call> r;
		for (auto& call : round.calls)
			if (call.kind == 'L')
				r.push_back(call);
		double worst = 0, deepest = 0, previous = 0;
		for (size_t i = 1; i < r.size(); i++)
		{
			const double length = r[i].to.x - r[i - 1].to.x;
			const double slope = (r[i].to.z - r[i - 1].to.z) / length;
			if (i > 1)
				worst = (std::max)(worst, std::fabs(slope - previous));
			previous = slope;
			deepest = (std::min)(deepest, r[i].to.z);
		}
		CHECK(r.size() > 12 && near(r.front().to.z, 0) && near(r.back().to.z, 0) && near(deepest, -2), "the rounded ramps go from the surface to the depth");
		CHECK(worst < 0.15, "the slope changes little by little");
		p.ramp_fillet = 0;

		Recorder closed;
		cut_path(closed, square(), p);
		bool flat = true;
		for (auto& call : closed.calls)
			flat = flat && (call.kind == 'F' || call.kind == 'S' || near(call.to.z, -2));
		CHECK(flat, "a closed curve has no ramp");
	}

	std::puts("pocket entry: ramp and helix");
	{
		auto run = [](const Curve& c, CutPathParams p)
		{
			Recorder post;
			cut_path(post, c, p);
			return post;
		};
		// no move goes down more steeply than the angle, the depth is reached, and the path starts again from its first point
		auto sound = [](Recorder& post, const Curve& c, const CutPathParams& p)
		{
			glm::dvec3 here(c[0].point, p.z_top);
			bool gentle = true, never_below = true;
			double lowest = p.z_top;
			for (const Call& call : post.calls)
			{
				if (call.kind != 'L' && call.kind != 'C')
					continue;
				const double fall = here.z - call.to.z;
				// the chord is shorter than the arc: an arc is at most as steep
				const double way = call.kind == 'C' ? glm::distance(glm::dvec2(here), call.center) * 6.2832 : glm::distance(glm::dvec2(here), glm::dvec2(call.to));
				gentle = gentle && fall <= way * std::tan(glm::radians(p.entry_angle)) + 0.001;
				never_below = never_below && call.to.z >= p.z - 0.001;
				lowest = (std::min)(lowest, call.to.z);
				here = call.to;
			}
			return gentle && never_below && near(lowest, p.z) && at(here, c.back().point) && near(here.z, p.z);
		};

		CutPathParams p = params(-2, 0, false);
		p.entry = EntryMode::Ramp;
		p.entry_angle = 5;
		Recorder closed = run(square(), p);
		CHECK(sound(closed, square(), p), "ramp on a closed contour");
		CHECK(closed.calls[1].kind == 'R' && near(closed.calls[1].to.z, 0), "from the surface");

		Curve open;
		open.add(glm::dvec2(0, 0)); open.add(glm::dvec2(8, 0)); open.add(glm::dvec2(8, 3));
		Recorder forth = run(open, p);
		CHECK(sound(forth, open, p), "ramp forth and back on a short open line");

		Curve ring;
		ring.add(glm::dvec2(5, 0), glm::dvec2(0, 0), 5.0, false);
		ring.add(glm::dvec2(-5, 0), glm::dvec2(0, 0), 5.0, false);
		ring.add(glm::dvec2(5, 0));
		Recorder round = run(ring, p);
		CHECK(sound(round, ring, p), "ramp on arcs");

		std::vector<std::vector<glm::dvec2>> room = { { {-3, -3}, {23, -3}, {23, 23}, {-3, 23} } };
		glm::dvec2 center, other;
		CHECK(find_helix_center(room, glm::dvec2(0, 0), 3, 2, center), "a helix fits in the corner of the pocket");
		CHECK(center.x >= 1.99 && center.y >= 1.99 && glm::distance(center, glm::dvec2(0, 0)) < 8, "inside of it");
		CHECK(find_helix_center(room, glm::dvec2(10, 0), 3, 2, other) && near(glm::distance(other, glm::dvec2(10, 0)), 2), "touching the start along a side");
		std::vector<std::vector<glm::dvec2>> narrow = { { {-3, -3}, {23, -3}, {23, 3}, {-3, 3} } };
		CHECK(!find_helix_center(narrow, glm::dvec2(0, 0), 3, 2, other), "no room in a slot of the width of the tool");
		std::vector<std::vector<glm::dvec2>> island = room;
		island.push_back({ {-0.5, -0.5}, {20.5, -0.5}, {20.5, 20.5}, {-0.5, 20.5} });
		CHECK(!find_helix_center(island, glm::dvec2(-1, -1), 3, 2, other), "not in an island");

		CutPathParams h = p;
		h.entry = EntryMode::Helix;
		h.helix_radius = 2;
		h.helix_center = center;
		Recorder spiral = run(square(), h);
		CHECK(sound(spiral, square(), h), "helix down to the depth");
		CHECK(spiral.count('C') >= 4 && spiral.count('C') % 2 == 0, "half circles");
		h.helix_radius = 0;
		Recorder fallback = run(square(), h);
		CHECK(fallback.count('C') == 0 && sound(fallback, square(), h), "a ramp when the helix does not fit");

		Group saved(&renderer);
		saved.pocket_entry(2); saved.entry_angle(3); saved.helix_radius(1.5);
		Group read(&renderer);
		read.read(saved.write());
		CHECK(read.pocket_entry() == 2 && near(read.entry_angle(), 3) && near(read.helix_radius(), 1.5), "saved with the operation");
	}

	std::printf("%d checks, %d failed\n", g_run, g_fail);
	std::filesystem::remove_all(profile);
	return g_fail == 0 ? 0 : 1;
}
