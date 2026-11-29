// MACHINE LINK TEST - the C++ side of the machine control: the link which carries the bytes between the GRBL driver (Python) and
// the virtual machine, and the serial port when there is nothing behind it. No hardware needed.
//
// Build: tests/cpp/build_machine_link.bat   Run: tests/cpp/test_machine_link.exe   (exit code 0 = all checks pass)
#include <machine_link.h>
#include <script.h>
#include <cmath>
#include <cstdio>

static int g_fail = 0, g_run = 0;
#define CHECK(cond, msg) do { g_run++; if (!(cond)) { g_fail++; std::printf("  FAIL line %d: %s\n", __LINE__, msg); } } while (0)

// frames of 16 ms until the notice (or for the whole time)
static bool run(MachineLink& link, double seconds, MachineLink::Notice until, std::vector<MachineLink::Event>& events, double speed = 1)
{
	std::string error;
	for (double t = 0; t < seconds; t += 0.016)
	{
		const size_t before = events.size();
		if (!link.update(0.016, speed, events, error))
		{
			std::printf("  update: %s\n", error.c_str());
			return false;
		}
		for (size_t i = before; i < events.size(); i++)
			if (events[i].notice == until)
				return true;
	}
	return false;
}

int main()
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	Script::initialize_python();
	{
		const std::string folder = DRIVER_DIR;
		std::string error;
		std::vector<MachineLink::Event> events;

		std::puts("a serial port which does not exist");
		SerialPort port;
		CHECK(!port.open("COM251_none", SerialSettings(), error) && !error.empty() && !port.is_open(), "refused with a reason");
		CHECK(!port.write("x", error) && !port.read(error, error), "closed: nothing to write nor read");
		for (const std::string& name : SerialPort::list())
			std::printf("  port found: %s\n", name.c_str());

		MachineLink link;
		MachineSerial none, missing;
		missing.port = "COM251_none";
		CHECK(!link.connect(folder, missing, error) && !link.connected(), "no link on it");
		missing.protocol = MachineProtocol::File;
		CHECK(!link.connect(folder, missing, error) && !link.connected(), "nor to send a file");
		CHECK(!link.connect(folder + "/none", none, error) && !error.empty(), "no driver: refused");

		std::puts("the machine of the table: presets, saved and read again");
		Machine machine;
		machine.name = "router";
		machine.serial.preset(MachineTarget::Num);
		machine.serial.port = "COM7";
		const Machine read = Machine::read(machine.write());
		CHECK(read.serial.port == "COM7" && read.serial.settings.baud == 9600 && read.serial.settings.bits == 7 && read.serial.settings.parity == 'E'
			&& read.serial.settings.flow == "xonxoff" && read.serial.protocol == MachineProtocol::File && read.serial.target == MachineTarget::Num, "kept");
		const Machine old = Machine::read("router;600;400;100;0;0;0;0");
		CHECK(old.serial.port.empty() && old.serial.settings.baud == 115200 && old.serial.protocol == MachineProtocol::Grbl, "an old machine: not linked");

		std::puts("a program on the virtual machine");
		CHECK(link.connect(folder, none, error) && link.is_virtual(), error.c_str());
		CHECK(run(link, 2, MachineLink::Notice::Ready, events), "the machine answers");
		std::vector<std::string> program = { "G21 G90", "G1 X10 F600", "T3 M6", "G1 X10 Y20", "M30" };
		CHECK(link.send(program), "sent");
		CHECK(run(link, 10, MachineLink::Notice::ToolChange, events) && events.back().number == 3 && events.back().line == 3, "tool change");
		CHECK(link.paused() && std::fabs(link.position().x - 10) < 0.001, "waiting after the first move");
		link.resume();
		CHECK(run(link, 10, MachineLink::Notice::Finished, events, 20), "finished");
		CHECK(!link.running() && link.done() == 5 && std::fabs(link.position().y - 20) < 0.001 && link.executing() == 6, "all done");

		std::puts("pause, stop");
		CHECK(link.send({ "G1 X500 F600" }), "sent again");
		run(link, 1, MachineLink::Notice::None, events);
		link.pause();
		run(link, 1, MachineLink::Notice::None, events);
		const double held = link.position().x;
		run(link, 1, MachineLink::Notice::None, events);
		CHECK(link.position().x == held && held > 10 && held < 500, "held");
		link.stop();
		CHECK(!link.running(), "stopped");
		CHECK(run(link, 2, MachineLink::Notice::Ready, events), "ready again");

		std::puts("a refused line");
		CHECK(link.send({ "G21", "G90.1" }), "sent");
		CHECK(run(link, 3, MachineLink::Notice::Error, events) && events.back().line == 2 && events.back().number == 20, "line and code");
		CHECK(link.failed(), "failed");
		link.disconnect();
		CHECK(!link.connected() && !link.running(), "disconnected");
	}
	Script::finalize_python();
	std::printf("%d checks, %d failed\n", g_run, g_fail);
	return g_fail == 0 ? 0 : 1;
}
