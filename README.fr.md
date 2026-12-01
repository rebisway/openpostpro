# OpenPostPro

**CAO/FAO open source : dessiner, préparer les parcours, générer le programme, le simuler et l'envoyer à la machine.**

Version **1.3** · Windows et Linux · [Télécharger](https://github.com/rebisway/openpostpro/releases/latest) · [Manuel d'utilisation](docs/MANUAL.fr.md) · [English version](README.md)

<table>
<tr><td align="center"><img src="docs/img/readme-nesting.fr.png" width="400" alt="Imbrication automatique"><br>Imbrication automatique de pièces sur un panneau</td><td align="center"><img src="docs/img/readme-vcarve.fr.png" width="400" alt="Gravure en V simulée en 3D"><br>V-carving, simulé en 3D</td></tr>
<tr><td align="center"><img src="docs/img/readme-pocket.fr.png" width="400" alt="Poche avec îlots"><br>Poches avec îlots</td><td align="center"><img src="docs/img/readme-text.fr.png" width="400" alt="Texte déformé"><br>Déformation de texte</td></tr>
<tr><td align="center"><img src="docs/img/readme-plasma.fr.png" width="400" alt="Découpe plasma simulée"><br>Découpe plasma simulée : entrées et sorties en arc</td><td align="center"><img src="docs/img/readme-machine.fr.png" width="400" alt="Pilotage machine"><br>Pilotage machine</td></tr>
</table>

## Fonctionnalités

- **Dessin** : géométrie 2D, texte (sur une courbe ou déformé), groupes, calques, vérification du dessin ; import DXF, SVG, Gerber et Excellon
- **Usinage** : suivi avec compensation de rayon, poches (entrée en rampe ou en hélice, reprise de matière), V-carving, perçage, attaches ; fraises, plasma, jet d'eau, électro-érosion à fil
- **Imbrication automatique** de pièces sur un panneau
- **Post-processeurs** : fraisage et plasma, Mach3, Num 1060, Burny, HPGL
- **Simulation** 3D sur un bloc de matière
- **Pilotage** d'une machine GRBL ou série (une machine virtuelle est fournie ; reste à valider sur du matériel réel)
- **Extensions** Python : post-processeurs, scripts CAO, traducteurs du simulateur, pilotes de machine

8 langues.

## Installation

Windows : récupérez la [dernière version](https://github.com/rebisway/openpostpro/releases/latest), puis lancez l'installeur ou décompressez l'archive. Il faut **Python 3.12 ou plus récent**, installé avec « Add Python to PATH ».

Linux : voir [BUILD-LINUX.md](docs/BUILD-LINUX.md). macOS n'a pas été testé.

## Documentation

[Manuel](docs/MANUAL.fr.md) · [Outils et machines](docs/TOOLS-MACHINES.fr.md) · [Simulateur](docs/SIMULATOR.fr.md) · [Post-processeurs](docs/POSTPROCESSOR.fr.md) · [Scripts CAO](docs/CAD-SCRIPTS.fr.md)

## Compilation

C++20, Dear ImGui, OpenGL, Python embarqué. Windows : ouvrez `openpostpro/openpostpro.sln` dans Visual Studio et compilez en x64. Tests : `python tests/run_tests.py` et les fichiers `build_*.bat` de `tests/cpp`.

## Licence

[AGPL-3.0-or-later](LICENSE) · [Licences des composants](THIRD_PARTY_LICENSES.md)

[openpostpro.rebisway.com](https://openpostpro.rebisway.com) · contact@rebisway.com · Les rapports de bogues et les contributions sont les bienvenus.
