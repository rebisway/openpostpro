// UPDATE CHECK TEST - the version read from the address of a release and the comparison of the versions.
// With the argument "live", the latest release of the project is also asked on the network.
//
// Build: tests/cpp/build_update_check.bat   Run: tests/cpp/test_update_check.exe [live]   (exit code 0 = all checks pass)
#include <update_check.h>
#include <cstdio>
#include <string>

static int g_fail = 0, g_run = 0;
#define CHECK(cond, msg) do { g_run++; if (!(cond)) { g_fail++; std::printf("  FAIL line %d: %s\n", __LINE__, msg); } } while (0)

int main(int argc, char** argv)
{
	using namespace update;
	CHECK(version_of("https://github.com/rebisway/openpostpro/releases/tag/V1.2.0") == "1.2.0", "tag with V");
	CHECK(version_of("https://github.com/rebisway/openpostpro/releases/tag/v2.0") == "2.0", "tag with v");
	CHECK(version_of("https://github.com/rebisway/openpostpro/releases/tag/1.3.1-beta") == "1.3.1", "suffix left out");
	CHECK(version_of("https://github.com/rebisway/openpostpro/releases").empty(), "no release");
	CHECK(version_of("https://github.com/login").empty() && version_of("").empty(), "another page");
	CHECK(newer("1.3.0", "1.2.0") && newer("1.2.1", "1.2.0") && newer("2.0", "1.9.9") && newer("1.10.0", "1.9.0"), "newer");
	CHECK(!newer("1.2.0", "1.2.0") && !newer("1.2", "1.2.0") && !newer("1.1.9", "1.2.0") && !newer("", "1.2.0"), "not newer");
	if (argc > 1 && std::string(argv[1]) == "live")
	{
		std::string error;
		const std::string address = redirection(latest_release, error);
		std::printf("latest release: %s %s\n", address.c_str(), error.c_str());
		CHECK(!version_of(address).empty(), "the latest release has a version");
	}
	std::printf("%d checks, %d failed\n", g_run, g_fail);
	return g_fail == 0 ? 0 : 1;
}
