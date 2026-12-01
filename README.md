# OpenPostPro

**Open-source CAD/CAM: draw, prepare the toolpaths, generate the machine code, simulate and send it.**

Version **1.3** · Windows and Linux · [Download](https://github.com/rebisway/openpostpro/releases/latest) · [User manual](docs/MANUAL.en.md) · [Version française](README.fr.md)

<table>
<tr><td align="center"><img src="docs/img/readme-nesting.en.png" width="400" alt="Automatic nesting"><br>Automatic nesting of parts on a sheet</td><td align="center"><img src="docs/img/readme-vcarve.en.png" width="400" alt="V carving simulated in 3D"><br>V carving, simulated in 3D</td></tr>
<tr><td align="center"><img src="docs/img/readme-pocket.en.png" width="400" alt="Pocket with islands"><br>Pockets with islands</td><td align="center"><img src="docs/img/readme-text.en.png" width="400" alt="Warped text"><br>Text warping</td></tr>
<tr><td align="center"><img src="docs/img/readme-plasma.en.png" width="400" alt="Simulated plasma cutting"><br>Plasma cutting, simulated: arc lead-ins and lead-outs</td><td align="center"><img src="docs/img/readme-machine.en.png" width="400" alt="Machine control"><br>Machine control</td></tr>
</table>

## Features

- **Drawing**: 2D geometry, text (on a curve or warped), groups, layers, drawing check; DXF, SVG, Gerber and Excellon import
- **Machining**: follow with radius compensation, pockets (ramp or helix entry, rest machining), V carving, drilling, tabs; mills, plasma, water jet, wire EDM
- **Automatic nesting** of parts on a sheet
- **Post-processors**: Mill and Plasma, Mach3, Num 1060, Burny, HPGL
- **Simulation** in 3D on a block of material
- **Machine control**: GRBL or serial (a virtual one is included; still to be validated on real hardware)
- **Python extensions**: post-processors, CAD scripts, simulator translators, machine drivers

8 languages.

## Installation

Windows: get the [latest release](https://github.com/rebisway/openpostpro/releases/latest), then run the installer or unzip the archive. **Python 3.12 or later** is needed, installed with "Add Python to PATH".

Linux: see [BUILD-LINUX.md](docs/BUILD-LINUX.md). macOS has not been tested.

## Documentation

[User manual](docs/MANUAL.en.md) · [Tools and machines](docs/TOOLS-MACHINES.en.md) · [Simulator](docs/SIMULATOR.en.md) · [Post-processors](docs/POSTPROCESSOR.en.md) · [CAD scripts](docs/CAD-SCRIPTS.en.md)

## Compilation

C++20, Dear ImGui, OpenGL, embedded Python. Windows: open `openpostpro/openpostpro.sln` in Visual Studio and build x64. Tests: `python tests/run_tests.py` and the `build_*.bat` files of `tests/cpp`.

## License

[AGPL-3.0-or-later](LICENSE) · [Third-party licenses](THIRD_PARTY_LICENSES.md)

[openpostpro.rebisway.com](https://openpostpro.rebisway.com) · contact@rebisway.com · Bug reports and contributions are welcome.
