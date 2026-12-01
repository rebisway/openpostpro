# Manuel d'utilisation d'OpenPostPro

*English version: [MANUAL.en.md](MANUAL.en.md).*

OpenPostPro est un logiciel de CAO/FAO. Dessinez une pièce (ou importez un dessin), préparez les opérations d'usinage, générez le programme de la machine avec un post-processeur, puis vérifiez-le en 3D avant de l'envoyer. Pour programmer en Python, reportez-vous aux guides cités au chapitre 13.

## Sommaire

1. [Le chemin du dessin à la machine](#1-le-chemin-du-dessin-à-la-machine)
2. [Premier démarrage et organisation de l'interface](#2-premier-démarrage-et-organisation-de-linterface)
3. [Les menus](#3-les-menus)
4. [Dessiner](#4-dessiner)
5. [Machines et outils](#5-machines-et-outils)
6. [Les opérations](#6-les-opérations)
7. [Les types d'usinage](#7-les-types-dusinage)
8. [Le post-processeur](#8-le-post-processeur)
9. [Les scripts](#9-les-scripts)
10. [Le simulateur](#10-le-simulateur)
11. [Exemples pas à pas](#11-exemples-pas-à-pas)
12. [L'imbrication automatique](#12-limbrication-automatique)
13. [Pour aller plus loin](#13-pour-aller-plus-loin)

## 1. Le chemin du dessin à la machine

1. **Dessiner** : tracer les formes, ou importer un fichier DXF, SVG, Gerber ou Excellon, ou lancer un script CAO.
2. **Préparer la machine et les outils** : choisir la machine (table, zéro, sens des axes) et les outils (diamètre, avances).
3. **Créer les opérations** : une opération est un outil avec sa profondeur, sa hauteur de passe et ses avances, auquel s'ajoutent des usinages (suivre un trait, poche, perçage...).
4. **Générer** le fichier de sortie avec le post-processeur de votre commande numérique.
5. **Simuler** le fichier sur un bloc de matière en 3D, et corriger ce qui doit l'être.
6. **Envoyer** le fichier à la machine.

Le schéma montre qui fait quoi : les boîtes vertes sont du code Python que vous écrivez, les violettes du code Python fourni (les moteurs), les grises l'application elle-même.

```mermaid
flowchart TB
  subgraph CAD["CAO"]
    s["Script CAO<br/>(Python utilisateur)"]:::user -->|"core.line(...), core.circle(...)"| cc["cadcore.py<br/>(Python moteur fourni)"]:::eng
    cc -->|"commandes texte<br/>M:id:A:... D:id G:texte Y:calque"| doc["Application : lit les commandes,<br/>modifie le Document"]:::app
    doc --> par["Parcours<br/>(poches, contours)"]:::app
  end
  subgraph PP["Post-processeur"]
    app2["Application : parcourt<br/>les parcours"]:::app -->|"start_loop, rapid, linear..."| pc["postcore.py<br/>(Python moteur fourni)<br/>état : position, n° de ligne, avance"]:::eng
    pc <-->|"appelle les méthodes,<br/>reçoit du texte"| post["Post-processeur<br/>(Python utilisateur, un par machine)"]:::user
    pc --> out["Fichier de sortie<br/>(G-code, HPGL)"]:::app
  end
  subgraph SIM["Simulateur"]
    app3["Application : donne<br/>une ligne à la fois"]:::app -->|"start, next, close, extensions"| tr["Traducteur<br/>(Python utilisateur, un par format)"]:::user
    tr -->|"dictionnaires"| cv["Application : commandes simples<br/>(sim_translator.cpp)"]:::app
    cv --> pl["Lecteur"]:::app --> mat["Modèle de matière<br/>(grille ou tuiles)"]:::app --> vue["Vue 3D"]:::app
  end
  par --> app2
  out ==>|"frontière : machine | vérification"| app3
  classDef user fill:#99d5cf,stroke:#0f766e,color:#052e2b
  classDef eng fill:#d9ccf2,stroke:#6d4fc2,color:#2a1a5c
  classDef app fill:#d9dde2,stroke:#5b6670,color:#1f2933
```

Le fichier de sortie fait la jonction entre la génération du programme (le post-processeur) et sa vérification (le simulateur).

### Le projet d'exemple

Tout le manuel utilise une plaque de 400 × 200 mm, usinée avec une fraiseuse de 600 × 400 mm : un contour à coins arrondis, quatre trous de fixation, une rosace (deux anneaux gravés, une étoile à 12 branches creusée en poche) et deux rainures. Les formes sont rangées en cinq **calques** (Contour, Trous, Anneaux, Étoile, Rainures) et usinées par cinq **opérations** :

| Opération | Outil | Profondeur | Usinage |
|---|---|---|---|
| Poche étoile | T2, fraise de 3 mm | −3 mm | poche en décalages |
| Gravure anneaux | T1, fraise de 1 mm | −0,5 mm | suivre le trait, centré |
| Rainures | T2, fraise de 3 mm | −3 mm | poche en zigzag |
| Perçage | T2, fraise de 3 mm | −4 mm | quatre perçages |
| Découpe | T3, fraise de 6 mm | −8 mm | suivre le trait à l'extérieur, quatre attaches |

## 2. Premier démarrage et organisation de l'interface

Au tout premier démarrage, une fenêtre **Bienvenue** demande la **langue** de l'interface et l'**unité** par défaut des nouveaux documents (millimètre ou pouce). La langue de l'interface change dès que vous la choisissez ; le bouton **Ok** valide. La case **Vérifier les mises à jour**, cochée au départ, fait demander à chaque démarrage la dernière version publiée sur la page GitHub du projet ; une fenêtre propose de la télécharger quand elle est plus récente. Aucune donnée vous concernant n'est envoyée. Ces choix pourront être modifiés plus tard dans **Édition / Préférences**.

![L'écran d'OpenPostPro avec le projet d'exemple](img/ui-overview.fr.png)

L'écran est composé de :

- **La barre de menus** en haut (chapitre 3).
- **Les onglets de module**, sous la barre de menus : **Dessin** (la CAO et la FAO), **Sortie** (le programme généré), **Simulation** (la simulation 3D) et **Journal** (les événements, les avertissements et les erreurs, par exemple celles d'un script ou d'un post-processeur). Le journal peut aussi s'afficher en bas de l'écran (**Affichage / Journal**).
- **La fenêtre Projet**, en haut à gauche, avec deux onglets : **Calque** (les calques et leurs formes) et **Opération** (les opérations et leurs usinages).
- **La fenêtre des propriétés**, juste dessous : elle montre les réglages de ce qui est sélectionné dans le projet ou dans le dessin.
- **La zone de dessin**, au centre. Bouton gauche : sélectionner et dessiner ; bouton droit : déplacer la vue ; molette, ou touches **+** et **-** : zoom. Le rectangle jaune est la table de la machine choisie, le repère en bas à gauche est le zéro de la machine.
- **Les barres d'icônes** : en haut au centre (affichage) et à droite (dessin, modification, usinage), voir ci-dessous.
- **La barre d'état**, en bas : position de la souris dans le dessin (dans l'unité du document) et niveau de zoom.
- À droite de la barre d'état : le **calque courant**, écrit dans sa couleur, puis la **machine** du document quand il en a une.

### La fenêtre Projet

![Le projet : calques et formes](img/ui-layers.fr.png)

L'onglet **Calque** liste les calques (le triangle replie ou déplie) et leurs formes. Un clic sélectionne une forme et ses propriétés apparaissent en dessous ; **Ctrl-clic** ajoute une forme à la sélection et **Maj-clic** en retire une. Les boutons **+**, **−**, **▲** et **▼** ajoutent, suppriment et déplacent les calques. Un calque a un nom et une couleur ; il peut être visible ou caché, verrouillé ou non. Les formes d'un calque verrouillé ne peuvent plus être déplacées, modifiées, supprimées, coupées ni prolongées, mais l'aimant s'accroche encore à elles. Les formes d'un calque caché ou verrouillé ne se sélectionnent plus à la souris (voir « Les groupes », chapitre 4).

![Les opérations et leurs usinages](img/ui-operations.fr.png)

L'onglet **Opération** liste les opérations et, en dessous de chacune, ses usinages (poche, suivre le trait, perçage...). Les boutons **+**, **−**, **▲** et **▼** ajoutent, suppriment et réordonnent les opérations ; **l'ordre des opérations est l'ordre du programme**.

### Les barres d'icônes

<img src="img/ui-toolbar-top.fr.png" alt="Barre d'affichage" width="240">

La barre du haut agit sur l'affichage : **cadrer le dessin** dans la fenêtre (touche Début), **afficher ou cacher tous les usinages**, afficher le **sens** des usinages, afficher leur **départ**, et **mettre à jour** : recalculer les textes liés à une courbe, puis les usinages à partir de leurs formes (utile après une modification du dessin). Une icône **Grouper** les suit : elle rassemble la sélection en un groupe, puis devient **Dégrouper** (cochée) quand la sélection est un groupe (voir « Les groupes », chapitre 4). Quand un texte est sélectionné, une icône **Lier** apparaît à la suite : elle lie le texte à une courbe et reste cochée tant qu'il l'est ; un clic la décoche et supprime le lien.

<img src="img/ui-toolbar-right.fr.png" alt="Barre des outils de dessin" width="70">

La colonne de droite regroupe trois séries d'icônes, séparées par un trait :

1. **Créer** : point, ligne, cercle, arc, ellipse, polyligne, rectangle, texte.
2. **Modifier** : déplacer l'origine, décaler, symétrie, échelle, rotation, congé / chanfrein, prolonger, couper.
3. **Usiner** : déplacer à la position, perçage, suivre le trait, contourner le trait, usinage de poche.

Une icône grisée n'est pas disponible : par exemple, l'opération courante utilise une torche, qui ne perce pas et ne creuse pas de poche. Laissez la souris sur une icône un instant pour afficher son nom.

## 3. Les menus

### Fichier

![Menu Fichier](img/menu-file.fr.png)

**Nouveau**, **Ouvrir** et **Enregistrer** (documents `.opp`) ; **Ouvrir un récent** liste les dix derniers documents ; **Exemples** ouvre les projets d'exemple du manuel, comme une copie à enregistrer sous un autre nom. **Importer** ouvre un fichier DXF ; **Exporter** écrit au format DXF les formes (seulement la sélection, s'il y en a une). L'import et l'export SVG, Gerber et Excellon sont des scripts (chapitre 9). **Quitter** : Ctrl+Q.

En fermant un dessin modifié, le logiciel demande s'il faut l'enregistrer (**Oui**, **Non**, **Annuler**). La **sauvegarde automatique**, décochée au départ, se règle dans les préférences avec son intervalle en minutes : une copie du dessin est écrite à côté de lui, et proposée à la réouverture quand elle est plus récente que le fichier. Elle disparaît quand le dessin est enregistré.

### Édition

![Menu Édition](img/menu-edit.fr.png)

**Annuler / Refaire** (Ctrl+Z, Ctrl+Y), **Couper / Copier / Coller / Supprimer**. **Dupliquer** copie la sélection un peu plus loin ; **Copie en réseau...** en fait une grille de copies (colonnes, lignes et écarts). Le sous-menu **Sélection** contient : *Tout* (Ctrl+A), *Les objets du calque courant*, *Le calque* (choisit un calque par son nom), *Contour* (sélectionne toutes les formes reliées à la sélection) et *Inverser la sélection*. **Préférences** ouvre les préférences (langue, unité, aspect).

**Ctrl+E**, ou un **double clic** sur une forme, sélectionne tout son contour (avec Ctrl, il s'ajoute à la sélection).

### Dessin

![Menu Dessin](img/menu-drawing.fr.png)

Ajouter, supprimer et renommer un calque (F2) ; **Vérifier le dessin** (voir le chapitre 4) ; inverser le sens des objets sélectionnés ; convertir tout le dessin en pouces (ou en millimètres). Avec une sélection, le menu propose aussi de couper aux intersections, les opérations booléennes (fusion, intersection, soustraction), la conversion en spline, et le lien d'un texte à une courbe. Il propose aussi **Grouper / Dégrouper** (voir « Les groupes », chapitre 4).

### Usinage

![Menu Usinage](img/menu-machining.fr.png)

Ajouter, supprimer et renommer une **opération** ; ouvrir la table des **machines** et la table des **outils** (chapitre 5) ; créer les usinages (déplacer à la position, perçage, suivre le trait, contourner le trait, poche), comme avec les icônes ; supprimer l'usinage sélectionné ; **Compensation de rayon automatique** et **Organiser les usinages** (chapitre 7) ; **Imbrication...** (chapitre 12).

### Post-processeur

![Menu Post-processeur](img/menu-postprocessor.fr.png)

**Générer** écrit le fichier de sortie avec le post-processeur choisi (son nom est entre parenthèses) ; **Lancer et simuler** le génère et le joue dans le simulateur ; **Configurer** ouvre ses réglages ; **Gérer** regroupe l'édition, le clonage (une copie modifiable) et l'ouverture du dossier ; **Sélectionner** choisit le post-processeur par catégorie. Voir le chapitre 8.

### Scripts

![Menu Scripts](img/menu-scripts.fr.png)

Les scripts livrés sont rangés par catégorie : *Import*, *Modification*, *Génération*, *Géométrie*, *Exemples*, *Export*. **Cloner un script** en fait une copie modifiable. Voir le chapitre 9.

### Affichage et Aide

![Menu Affichage](img/menu-display.fr.png)

**Affichage** cadre le dessin (Début), montre ou cache la grille, les usinages, leur sens et leur départ, choisit le style de l'interface (classique, sombre, clair) et montre ou cache les fenêtres Sortie et Journal. **Aide** ouvre le manuel en ligne, la liste des raccourcis clavier, le site d'OpenPostPro et le site du projet (GitHub), et donne la version et la date de compilation dans **À propos**.

**Affichage / Mesures de la sélection** ouvre une fenêtre flottante : longueur et encombrement des formes sélectionnées ; pour des usinages, longueur de coupe par passe, nombre de passes, coupe totale, déplacements et temps de coupe.

![Les préférences](img/win-preferences.fr.png)

Dans les préférences : ouvrir le dernier fichier au démarrage, vérifier les mises à jour, afficher le menu Exemples, axe réduit, grille, traits de construction, croix à la place des points, affichage du sens et du départ des usinages, langue et unité par défaut ; l'onglet **Couleur** règle les couleurs du dessin, des usinages et de la simulation.

## 4. Dessiner

### Choisir et saisir

Cliquez une icône de la colonne de droite, puis cliquez dans le dessin. Un **aimant** accroche la souris aux points remarquables du dessin (extrémités, centres, intersections) : un petit carré indique le point visé. Les valeurs numériques se tapent dans la fenêtre des propriétés, qui montre la forme dès qu'elle existe. **Échap** annule la création en cours.

### Les formes

| Icône | Forme | Comment la créer |
|---|---|---|
| ▪ | **Point** | un clic |
| ╱ | **Ligne** | deux clics : début et fin |
| ◯ | **Cercle** | le centre, puis un point du cercle |
| ◜ | **Arc** | *par le centre* ou *par trois points* (choix dans la fenêtre qui s'ouvre) |
| ⬭ | **Ellipse** | quelques clics, puis les valeurs dans les propriétés (centre, axes majeur et mineur, angles) |
| ⬡ | **Polyligne** | une suite de clics ; **barre d'espace** ou le bouton *Ajouter* valide |
| ▭ | **Rectangle** | un clic pour le coin inférieur gauche, puis la largeur et la longueur dans la fenêtre ; les quatre lignes forment un groupe |
| T | **Texte** | un clic, puis le texte et la police dans les propriétés |

Un texte a une police, une **taille**, une **hauteur** en pour cent (elle allonge les lettres sans changer leur largeur), gras et italique, une position par rapport à la ligne (au-dessus, aligné, en dessous), un espacement entre les lettres et un miroir. Il peut **suivre une courbe** (ligne, arc, cercle ou suite de formes reliées) : sélectionnez le texte puis **Dessin / Lier le texte à l'objet** et cliquez la courbe ; le début du texte se règle avec un curseur.

Un texte peut être **déformé** entre une ligne basse et une ligne haute : cochez *Déformer* dans ses propriétés, choisissez le nombre d'**ancres** et déplacez-les à la souris ; le bouton à côté remet les lignes à plat. Un texte lié à une courbe ne se déforme pas.

La liste *Forme* calcule les deux lignes : *Arc de cercle*, *Arche*, *Dôme* courbe ou droit, *Bombé / pincé*, *Vague*, *Perspective*, *Montée*, *Nœud papillon* droit ou courbé. Le curseur *Intensité* règle l'effet (une valeur négative l'inverse ; pour l'arc, il donne l'ouverture). La forme suit les changements du texte tant qu'aucune ancre n'est déplacée à la souris ; la liste revient alors à *Libre*.

![Texte déformé entre deux lignes](img/readme-text.fr.png)

Les polices **monolignes** d'AutoCAD (`.shp` et `.shx`) placées dans le dossier `fonts` de l'application apparaissent dans la liste des polices. Leurs traits restent ouverts : ils conviennent à la gravure avec *suivre le trait*.

### Les propriétés d'une forme

![Propriétés d'un arc](img/ui-prop-arc.fr.png)

Chaque forme affiche ses grandeurs dans des champs numériques modifiables : une **ligne** a ses deux points P1, P2 et sa longueur ; un **cercle** son centre, son rayon et son diamètre ; un **arc** son début, sa fin, son centre, son rayon, son angle, son sens, sa longueur et sa corde. Les points s'écrivent `x;y`.

![Propriétés d'un cercle](img/ui-prop-circle.fr.png)


### Modifier

Les icônes de la deuxième série agissent sur la sélection :

- **Déplacer l'origine** : choisit le point qui devient le zéro du dessin.
- **Décaler** : copie la sélection à une distance donnée (de chaque côté).
- **Symétrie** : miroir par rapport à un axe à désigner.
- **Échelle** : agrandit ou réduit d'un facteur.
- **Rotation** : tourne de l'angle saisi autour d'un point.
- **Congé / chanfrein** : arrondit ou coupe un angle entre deux lignes (le rayon se règle dans la fenêtre qui s'ouvre).
- **Prolonger** : allonge une ligne ou un arc, depuis l'extrémité la plus proche de la souris, jusqu'à la forme la plus proche ; le résultat s'affiche sous la souris avant le clic.
- **Couper** : coupe une ligne, un arc, un cercle, une polyligne ou une ellipse au point cliqué (l'aimant reste actif) ou à l'intersection des formes sous le clic.

### Les groupes

Un **groupe** rassemble des formes sous un nom : cliquer sur une forme d'un groupe, la survoler, la déplacer, la tourner ou la mettre en symétrie agit sur tout le groupe. Un groupe sert à déclarer qu'un ensemble de formes constitue **une pièce** (un contour et ses trous, par exemple) : l'imbrication (chapitre 12) travaille sur des groupes.

- **Grouper** : sélectionnez au moins deux formes, puis cliquez l'icône **Grouper** de la barre du haut, ou **Dessin / Grouper**. Le groupe s'appelle *Bloc_1*, *Bloc_2*... ; **F2** sur un groupe de la liste du projet le renomme.
- **Dégrouper** : quand la sélection est un groupe, la même icône (cochée) et la même entrée du menu libèrent ses formes.
- Dans la fenêtre **Projet**, les formes d'un groupe ne sont plus listées une à une : c'est le groupe qui apparaît, avec son nombre de formes (`[Plaque] (9)`), sous le calque de sa première forme. Chaque forme reste dans son calque.
- Un groupe se copie et se colle comme un tout.
- Les groupes sont enregistrés dans le fichier `.opp`.

Les formes d'un calque **caché** ou **verrouillé** ne sont sélectionnées ni par un rectangle de sélection, ni par un clic, ni par *Tout sélectionner* ou *Inverser la sélection*. Le sous-menu **Édition / Sélection / Le calque** n'est pas concerné : il permet de choisir les formes d'un calque verrouillé pour les usiner.

### Vérifier le dessin

**Dessin / Vérifier le dessin** cherche les problèmes qui gênent l'usinage et les marque sur le dessin : formes de **longueur nulle**, formes **en double**, **extrémités libres** (contour ouvert), **ouvertures** (deux extrémités libres proches, un contour presque fermé), **extrémités sur une forme** (un trait qui s'arrête au milieu d'un autre), **croisements** et **auto-intersections**. Un usinage « suivre le trait » ou « poche » attend des contours fermés, et un V-carving des contours qui ne se croisent pas. Le journal affiche « le dessin est prêt pour l'usinage » quand rien n'est trouvé ; *Effacer les marqueurs* les retire.

### Import et export

**Fichier / Importer** lit un DXF : lignes, points, cercles, arcs, ellipses, polylignes, splines (B-splines et NURBS), textes et blocs (avec position, échelle et rotation). Les extrémités éloignées de moins de 0,01 sont reliées. **Fichier / Exporter en DXF** écrit un DXF AutoCAD R12. Les scripts du menu **Scripts / Import** et **Export** lisent et écrivent SVG, Gerber (RS-274X) et Excellon.

## 5. Machines et outils

### Les machines

![La fenêtre des machines](img/win-machines.fr.png)

**Usinage / Machines...** ouvre la table des machines : la liste à gauche, les réglages de la machine choisie à droite. Une machine donne :

- la **course** en X, Y et Z : la surface de la table s'affiche sous le dessin (rectangle jaune), et un usinage qui en sort est signalé par « Hors de la zone de la machine » ;
- l'**origine** (le zéro de la machine) : en bas à gauche, en bas à droite, en haut à gauche, en haut à droite ou au centre ;
- le **sens des axes** : « X croît de droite à gauche », « Y croît de haut en bas », « Z croît vers le bas ». Les sens sont ceux de l'opérateur devant le dessin. Un axe inversé change le signe des valeurs du programme ; un seul axe inversé change le sens de rotation des arcs. Le post-processeur et le simulateur en tiennent compte.

**Appliquer** associe la machine au document ; **Aucune machine** retire la machine du document.

La même fenêtre règle la **liaison série** de la machine, utilisée par le pilotage (chapitre 10) : *Contrôleur* (GRBL, Num 1060, Burny, HPGL ou personnalisé), port, vitesse, bits de données, parité, bits de stop, contrôle de flux et *Envoi* (GRBL ou fichier). Choisir un contrôleur remplit les autres champs ; ces valeurs sont un point de départ, à vérifier dans la notice de la machine.

### Les outils

![La table des outils](img/win-tools.fr.png)

**Usinage / Outils...** ouvre la table des outils : la liste (T1, T2...) et les réglages de l'outil choisi :

| Champ | Rôle |
|---|---|
| Numéro | le numéro `Tn` du programme ; unique |
| Nom | texte libre |
| Type | fraise, torche plasma, jet d'eau, électro-érosion |
| Diamètre | diamètre de la fraise, ou **largeur de coupe** d'une torche |
| Diamètre de queue | diamètre de la partie tenue par la broche (affichage dans le simulateur) |
| Embout | fraise plate, hémisphérique, torique ou conique (V) |
| Rayon du coin | fraise torique |
| Angle, Longueur de pointe, Diamètre de pointe | fraise conique : l'angle ou la longueur de la pointe (l'un donne l'autre), et le plat au bout |
| Avance, Descente | avance de coupe et avance de plongée (mm/min) |
| Hauteur de passe | profondeur retirée à chaque passe |
| Rotation, Sens horaire, Refroidissement | broche et arrosage (fraise seulement) |
| Nombre de dents, Matériau usiné | pour **Calculer depuis l'abaque** : le logiciel propose la vitesse de rotation et l'avance selon le diamètre, le nombre de dents et le matériau (valeurs indicatives pour des fraises en carbure, à ajuster) |

Les changements sont enregistrés tout de suite. Les détails (torches, descente oblique, abaque) sont dans [TOOLS-MACHINES.fr.md](TOOLS-MACHINES.fr.md).

## 6. Les opérations

Une **opération** rassemble les réglages d'un outil et les usinages qui l'utilisent. Créez-en une avec **Usinage / Ajouter une opération**, puis choisissez-la dans l'onglet **Opération** : ses propriétés s'affichent.

![Propriétés d'une opération](img/ui-group.fr.png)

| Réglage | Effet |
|---|---|
| Visible | montre ou cache les usinages de l'opération dans le dessin |
| Générer | si coché, l'opération est écrite dans le programme ; décochée, elle est ignorée |
| Couleur | couleur des usinages dans le dessin |
| Contour horaire | sens de parcours des contours fermés (horaire ou anti-horaire) |
| Outil | l'outil de la table ; ses réglages sont copiés dans l'opération, où ils restent modifiables |
| Rayon | rayon de l'outil (sert aux décalages, aux poches et à la compensation) |
| Rotation, Sens horaire | vitesse et sens de la broche |
| Refroidissement | aucun, arrosage ou brouillard |
| Avance, Descente | avance de coupe, avance de plongée |
| Corr. longueur | numéro de correcteur de longueur (laisser vide sinon) |
| Origine | hauteur Z de la surface de la matière |
| Profondeur | profondeur finale (négative, sous l'origine) |
| Hauteur de passe | profondeur retirée à chaque passe : la profondeur est atteinte en plusieurs passes |
| Embout | la forme du bout de la fraise, reprise de l'outil ; avec l'angle et le diamètre de pointe (conique) ou le rayon du coin (torique). Le V-carving et le simulateur la suivent |
| Rampes | longueur sur laquelle l'outil descend au début et remonte à la fin des traits ouverts d'un *suivre le trait* (0 : aucune) ; *Congé* arrondit le raccord, automatique par défaut |
| Entrée de poche | *Verticale*, *Rampe* ou *Hélice* pour les fraises qui ne plongent pas, avec l'angle de descente et le rayon de l'hélice |
| Pré-commande, Post-commande | texte libre écrit avant et après l'opération (par exemple un M8 / M9) |
| Départ | où commencent les parcours fermés : normal, ou décalé |

Les usinages d'une opération sont faits dans l'ordre de la liste. **Usinage / Supprimer l'usinage** retire celui qui est sélectionné.

### Créer un usinage

1. Choisissez l'opération dans l'onglet **Opération**.
2. Sélectionnez les formes (un clic, un rectangle, ou **Édition / Sélection / Le calque**).
3. Cliquez l'icône de l'usinage dans la colonne de droite.

L'usinage apparaît sous l'opération, avec son propre jeu de propriétés. Si vous modifiez ensuite les formes du dessin, le bouton *mettre à jour* de la barre du haut recalcule les usinages.

## 7. Les types d'usinage

### Suivre le trait

![Propriétés de « suivre le trait »](img/ui-follow.fr.png)

Fait suivre à l'outil les formes sélectionnées. Un usinage « suivre le trait » est créé **pour chaque forme ou chaîne de formes reliées** : les deux anneaux de l'exemple donnent deux usinages. Réglages :

- **Déplacement horaire** : sens de parcours.
- **Compensation rayon** : *Centré* (l'axe de l'outil est sur le trait, par exemple pour graver), *Extérieur* ou *Intérieur* (l'outil reste à l'extérieur ou à l'intérieur de la forme : c'est la coupe d'un contour). Le côté est déduit du sens de parcours. Le post-processeur écrit G41 / G42, et pour une torche la largeur de coupe est compensée de la même façon.
- **Position de départ** : où le parcours commence sur la forme.
- **Entrée et sortie** : une ligne ou un quart de cercle, pour entrer dans la matière et en sortir sans marquer la pièce.

Sur une sélection qui a des **trous** (des contours à l'intérieur d'un autre, à n'importe quelle profondeur : un trou, un îlot dans le trou, un trou dans l'îlot...) ou sur un groupe, l'entrée et la sortie sont **à l'intérieur des trous** et à l'extérieur des contours extérieurs et des îlots : la case **Intérieur** est cochée pour les trous, décochée pour les autres. Elle n'apparaît que si le **Départ** de l'opération est *Ligne* ou *Arc* (chapitre 6). La compensation de rayon reste *Centré* : elle se règle à part, un usinage après l'autre ou avec le menu ci-dessous.

#### Compensation de rayon automatique et ordre d'usinage

Deux entrées du menu **Usinage** règlent un ensemble d'usinages d'un coup. Elles agissent sur les usinages sélectionnés, sinon sur ceux des opérations sélectionnées, sinon sur tous.

- **Compensation de rayon automatique** : pour chaque *suivre le trait* et *contourner le trait* dont le contour est fermé, l'outil est placé **à l'extérieur** d'un contour extérieur ou d'un îlot et **à l'intérieur** d'un trou. Le niveau d'un contour est le nombre de contours qui l'entourent dans son opération. Cette entrée remplace le choix fait à la création de l'usinage. Un Ctrl+Z la défait en une fois.
- **Organiser les usinages** : range les usinages de chaque opération dans l'ordre d'usinage d'une pièce : chaque contour passe après ceux qu'il contient, à n'importe quelle profondeur (les îlots, puis les trous, puis le contour extérieur). Seuls les contours qui se suivent sont triés : les perçages, les poches et les déplacements gardent leur place, et les contours de même profondeur gardent leur ordre. Cette entrée ne se défait pas par Ctrl+Z.

Le journal indique le nombre d'usinages modifiés.

![Les attaches d'une découpe](img/ui-follow-tabs.fr.png)

Sur un contour fermé, les **attaches** (ponts) retiennent la pièce pour qu'elle ne bouge pas à la fin de la découpe : *Nombre d'attaches*, *Longueur*, *Hauteur*, puis *Attache sélectionnée* (avec ses flèches haut et bas) et sa *position*, réglable avec un curseur. L'outil remonte à la hauteur de l'attache et la redescend ensuite. Dans le programme, la découpe de la plaque se lit :

```
(TOOLPATH [Suivre le trait_1])
G41
F530
G1Z-8
F1326
G2X100Y125J25
G1Y230.305054
Z-7.7
Y230.425049
Z-8
```

`G41` est la compensation de rayon, `Z-7.7` le passage sur une attache (hauteur 0,3 mm).

### Poche

Vide l'intérieur d'une forme fermée, **îlots** respectés (le disque central de l'étoile reste en place). Trois stratégies, au choix dans *Mode* :

![Propriétés d'une poche](img/ui-pocket.fr.png)

| Mode | Principe |
|---|---|
| **Zigzag** | lignes parallèles dans la forme, à un angle quelconque ; réglages : *Pas* (écart entre deux lignes), *Angle*, et *Contours* (avec ou sans repasser sur le contour) |
| **Décalage** (offset) | contours concentriques qui rétrécissent vers le centre |
| **Spirale** | une spirale vers l'intérieur ou vers l'extérieur |

*Finition* ajoute une dernière passe de finition le long du contour, usinée en dernier. Un usinage de poche utilise les réglages de l'opération (rayon, profondeur, hauteur de passe) : une poche de 3 mm de profondeur avec 1,5 mm de hauteur de passe est faite en deux passes. L'icône est grisée quand l'opération utilise une torche.

**Reprise de matière** : dans une seconde poche faite avec une fraise plus petite, *Reprise après Ø* indique le diamètre de la fraise de la première poche. Seul ce que la grosse fraise n'a pas pu atteindre est alors usiné (les angles, les passages étroits). La seconde poche porte sur les mêmes formes, dans une opération qui utilise la petite fraise. La valeur 0 vide toute la poche.

### V-carving

Une fraise en **V** suit le milieu des contours fermés sélectionnés, à la profondeur que demande la largeur de chaque trait. Choisissez l'embout *Conique (V)* dans l'opération, puis l'icône **V-carving** ou **Usinage / V-carving**, et un des trois modes : *V entier*, *V contours* ou *Fond plat (fraise droite)*. La profondeur de l'opération est la profondeur maximale. Les modes et leurs réglages sont détaillés avec l'exemple D (chapitre 11).

### Perçage

![Propriétés d'un perçage](img/ui-drilling.fr.png)

Cliquez l'icône de **perçage**, puis cliquez les points à percer dans le dessin (l'aimant vise les centres des cercles) ; chaque clic crée un perçage. Réglages : le **point**, le **mode** (*Manuel*, *Perçage*, *Débourrage*, *Taraudage*, *Alésage*), le **retrait** (hauteur de remontée) et la **pause**. Les modes utilisent des cycles fixes du programme :

```
(TOOLPATH [Perçage_1])
G0Y280
G81G99Z-4R0
```

Appuyez sur **Échap** après le dernier point pour quitter la création de perçages.

### Déplacer à

Ajoute à l'opération un déplacement de positionnement vers un point cliqué dans le dessin.

### Contourner le trait et spirale

*Contourner le trait* crée des décalages intérieurs ou extérieurs de la forme choisie ; *spirale* crée des parcours en spirale.

## 8. Le post-processeur

Le **post-processeur** transforme les usinages en programme pour votre commande numérique. Il est écrit en Python et se modifie sans toucher au logiciel (voir [POSTPROCESSOR.fr.md](POSTPROCESSOR.fr.md)).

### Choisir

**Post-processeur / Sélectionner** liste les post-processeurs par catégorie : *Mill / Router* (fraisage générique), *Plasma* (découpe plasma générique) et des variantes de commandes : **Mach3** (fichier `.tap`, centres d'arc absolus avec `G90.1`), **Num 1060** (espaces entre les mots, pas de `G64`, temporisation avec `F`), **Burny 2.5** (chaque arc donne `X Y I J`) pour le fraisage et pour le plasma, et **HPGL** pour les traceurs et les découpeuses de vinyle (le numéro d'outil est le stylo). Ce sont des points de départ : relisez la sortie et adaptez-la à votre machine avant usage.

### Configurer

![Les réglages du post-processeur](img/win-postconfig.fr.png)

**Post-processeur / Configurer** ouvre les réglages du post-processeur choisi. Pour le fraisage générique :

| Réglage | Effet sur le fichier |
|---|---|
| Numéroter les lignes | ajoute un numéro `N` au début de chaque ligne |
| Incrémentation | pas entre deux numéros (`N5`, `N10`, ...) |
| Condensé | sans espace entre les mots : `G1X10Y5` au lieu de `G1 X10 Y5` |
| Nombre de décimales | maximum de décimales des nombres écrits |
| Extension du fichier | extension du fichier de sortie (`nc`, `tap`...) |
| Générer les commentaires | écrit les lignes `(OPERATION [...])` et `(TOOLPATH [...])` |
| Début de fichier, Fin du fichier | caractères écrits en tête et en fin de fichier (souvent `%`) |
| IJK relatif | le centre des arcs est donné relativement au départ (coché), ou en absolu |

Les post-processeurs de plasma ajoutent des réglages de torche (commandes d'allumage, temps de perçage, référence, gestion de l'axe Z). Les réglages sont conservés d'une session à l'autre.

### L'ordre des contours

Pour qu'une pièce découpée ne bouge pas avant la fin de la découpe, le post-processeur usine **les contours qui sont à l'intérieur d'un autre avant lui**, à n'importe quelle profondeur : les îlots, puis les trous, puis le contour extérieur de la pièce. Les *suivre le trait*, *contourner le trait* et perçages qui se suivent sont toujours triés pour raccourcir les déplacements rapides, mais un contour n'est jamais usiné avant ceux qu'il contient. Avec plusieurs passes en profondeur, la règle est respectée à chaque passe. Le menu **Usinage / Organiser les usinages** (chapitre 7) range la liste de l'opération dans le même ordre, pour le voir dans la fenêtre Projet.

### Générer

**Post-processeur / Générer** écrit le fichier à l'emplacement de sortie du document (son nom et son extension viennent du réglage *Extension du fichier*), et l'onglet **Sortie** en affiche le contenu :

![L'onglet Sortie](img/ui-output.fr.png)

Le programme de l'exemple commence ainsi :

```
%
(Created with OpenPostPro 0.6.0)
G90G64G94G21
G0Z5
X0Y0
(OPERATION [Poche étoile])
M6T2
S20000
(TOOLPATH [Usinage de poche_1])
X317Y200
F440
G1Z-1.5
F1100
G3I-17
```

Le programme montre trois niveaux : l'opération (`M6T2` : l'outil 2 ; `S20000` : la broche), l'usinage (le commentaire), puis les déplacements. Les opérations sont écrites dans l'ordre de la liste de l'onglet **Opération**, et l'outil est changé à chaque opération.

Le menu **Post-processeur / Cloner** copie un post-processeur livré (en lecture seule) sous un nouveau nom pour l'adapter à votre commande, avec l'éditeur intégré (**Compiler** vérifie la syntaxe).

## 9. Les scripts

Un **script** est un petit programme Python qui crée ou modifie des formes dans le dessin : un rectangle, un engrenage, un réseau, un congé, une vectorisation d'image... Les scripts livrés sont dans le menu **Scripts** :

- **Génération** : rectangle (coins vifs ou arrondis), polygone régulier, étoile, trou oblong, rayons de roue, roue dentée à denture droite extérieure, profil d'aile depuis un fichier de coordonnées, grille de trous.
- **Modification** : réseau linéaire et polaire de la sélection, chanfrein, congé.
- **Géométrie** : centre de gravité, échelle des cercles.
- **Import / Export** : SVG, Gerber et Excellon (pastilles, pistes, régions, trous), vectorisation d'image avec Potrace.
- **Exemples** : petits scripts pour apprendre (milieu des lignes, rectangle, perçages en cercle avec une fenêtre `tkinter`...).

Lancer un script : choisissez-le dans le menu ; une fenêtre demande ses paramètres (par exemple la largeur et la hauteur d'un rectangle), **Ok** le lance. Le script reçoit la sélection, la position de la souris et l'unité du document ; la forme est créée à la position de la souris. **Chaque exécution s'annule en une seule étape** (Ctrl+Z).

Les scripts livrés sont en lecture seule : **Scripts / Cloner un script** en fait une copie modifiable, avec l'éditeur intégré (**Enregistrer**, **Compiler**). Une erreur Python s'écrit dans le journal avec la trace et la ligne. Pour écrire un script, voir [CAD-SCRIPTS.fr.md](CAD-SCRIPTS.fr.md).

## 10. Le simulateur

Le **simulateur** joue le programme sur un bloc de matière en 3D, avant de l'envoyer à la machine. **Post-processeur / Lancer et simuler** génère le programme du document et l'ouvre dans l'onglet **Simulation** ; **Programme actuel** recharge la sortie du document, **Ouvrir...** charge un fichier de G-code quelconque (un fichier peut aussi être glissé sur la fenêtre).

![La simulation de l'exemple, résultat](img/sim-result.fr.png)

L'écran se lit ainsi :

- **La vue 3D**, au centre : le bloc de matière, les déplacements d'avance (verts) et rapides (rouges), l'outil. Bouton gauche : tourner ; bouton droit : déplacer ; molette, ou touches **+** et **-** : zoom.
- **Les cartes**, à gauche : temps écoulé et longueur parcourue, vitesse d'avance, outil, position X Y Z, état (usinage, broche, arrosage, pause) et dimensions de la zone usinée.
- **Le programme**, à droite : la ligne jouée est en couleur (rouge pour une erreur, jaune pour un avertissement) ; un clic sur une ligne va à cette ligne.
- **Les boutons de lecture**, en bas : lecture / pause (barre d'espace), retour au début, **pas** (jusqu'à la fin du prochain mouvement), **ligne** (jusqu'à la fin de la ligne suivante) et **résultat** (va à la fin du programme). Le curseur de droite règle la vitesse, de ×1 (la vitesse réelle de la machine) à ×500, ou pleine vitesse.
- **La barre en haut** : le traducteur (*Auto*, ou un traducteur forcé), le nom du programme, le nombre de commandes, et le temps total.

![Vue de dessus](img/sim-top.fr.png)

Les icônes de la barre du dessus montrent ou cachent la **matière**, les déplacements d'**usinage** et **rapides**, l'**outil** et les **axes**, et choisissent la vue **dessus**, **face** ou **iso**.

![Les réglages du simulateur](img/sim-settings.fr.png)

Le dernier groupe d'icônes ouvre les **réglages** : la forme de l'outil (fraise plate, hémisphérique, torique, conique, torche plasma), son diamètre, le rayon du coin d'une fraise torique ou l'angle d'une fraise conique, le dessus de la matière (Z), l'épaisseur (0 = automatique), la précision en pourcentage du rayon de l'outil, et l'arrêt facultatif `M1`. Changer un réglage refait le bloc et rejoue le programme.

Ce que le simulateur vérifie et ne vérifie pas : il joue le trajet programmé, tel que la commande le suivra, signale les erreurs et les avertissements du programme et calcule la durée d'usinage à partir des avances. Ce n'est pas un modèle complet de la machine : la compensation de rayon (G41 / G42) n'est pas appliquée, et les axes A, B, C sont ignorés. Le traducteur (Python) qui lit le programme est choisi d'après l'extension du fichier, ou forcé dans la liste ; voir [SIMULATOR.fr.md](SIMULATOR.fr.md) pour écrire le vôtre.

### Piloter une machine

**Simulation / Pilotage machine** envoie le programme affiché à une machine, et le simulateur enlève la matière à mesure qu'elle avance.

![Le pilotage avec la machine virtuelle](img/readme-machine.fr.png)

1. Choisissez la **machine GRBL virtuelle**, ou une machine qui a un port série (chapitre 5), puis **Connecter**.
2. **Envoyer** démarre le programme ; **Pause**, **Reprendre** et **Arrêter** agissent sur la machine.
3. À un changement d'outil (`M6`), GRBL attend : changez l'outil puis reprenez. Une ligne refusée arrête l'envoi et est marquée dans le programme.

La liaison avec une vraie machine reste à valider : faites le premier essai sans outil, la main sur l'arrêt d'urgence. Les détails sont dans [SIMULATOR.fr.md](SIMULATOR.fr.md).

## 11. Exemples pas à pas

Quatre projets d'exemple complètent la plaque : `examples/medaillon.fr.opp`, `examples/enseigne.fr.opp`, `examples/bac.fr.opp` et `examples/gravure.fr.opp` (ouvrez-les avec **Fichier / Ouvrir**). Ils illustrent **les poches de texte**, **le texte autour d'un cercle**, **les attaches**, **les départs décalés** et **les poches avec îlots**. Ils utilisent la même table routeur et les mêmes outils que la plaque.

### Exemple A : un médaillon, texte autour d'un cercle

![Le médaillon : texte circulaire, texte central et contour](img/ex-medal-view.fr.png)

Le dessin tient en quatre calques : **Bord** (le cercle extérieur, qui sera découpé), **Guide** (le cercle gris, de rayon 88 mm, sur lequel le texte s'enroule), **Anneau** (le cercle gravé au centre) et **Texte** (le texte circulaire et le texte central « OPP »).

**1. Le texte autour du cercle.**

1. Créez le cercle guide, puis un texte avec l'outil **T** (police Arial, gras, taille 16 mm).
2. Sélectionnez le texte, choisissez **Dessin / Lier le texte à l'objet** (ou l'icône de la barre du haut) et cliquez le cercle guide. Le texte épouse la courbe ; ses lettres gardent leur taille.
3. Dans les propriétés du texte, **Position** choisit le côté : *Au-dessus* place les lettres à l'extérieur du cercle, *En dessous* à l'intérieur. **Début** décale le départ du texte le long de la courbe, **Inter-espace** écarte les lettres. Sur une courbe fermée, le texte fait le tour ; sur une courbe ouverte, il continue en ligne droite après le bout.
4. Le texte suit sa courbe quand elle est déplacée à la souris ou quand l'origine ou l'unité change ; dans les autres cas, le bouton *mettre à jour* de la barre du haut relit la courbe. Un texte plus court que le cercle laisse un vide : l'exemple répète son motif pour faire le tour complet.

**2. La poche des textes.** Créez l'opération *Poche des textes* (outil T1, fraise de 1 mm, profondeur −0,8 mm). Sélectionnez les deux textes (**Édition / Sélection / Le calque / Texte**), puis l'icône de poche, mode **Zigzag**.

![Poche des textes du médaillon](img/ex-medal-textpocket.fr.png)

Les lettres sont creusées en gardant leurs contours : l'outil doit être **plus petit que le trait des lettres**, sinon elles ne sont pas vidées. Avec une fraise de 1 mm, un texte de 16 mm de haut se vide sans problème.

**3. Un départ décalé.** L'opération *Gravure de l'anneau* suit le cercle central (*suivre le trait*, *Centré*). Un cercle n'a pas de début naturel : le **départ** est l'endroit où l'outil descend. La *Position de départ* le déplace le long du contour avec un curseur ; ici il est décalé, ce qui se voit à la flèche de sens et au repère de départ sur le dessin.

![Gravure de l'anneau, départ décalé](img/ex-medal-ring.fr.png)

**4. La découpe avec attaches.** L'opération *Découpe* (outil T3, fraise de 6 mm, profondeur −6 mm) suit le cercle extérieur, *Extérieur*, avec **trois attaches** de 12 mm de long et 2 mm de haut. Elles se répartissent sur le contour, et chacune se déplace avec le curseur *Position de l'attache*.

![Découpe du médaillon, trois attaches](img/ex-medal-cut.fr.png)

### Exemple B : une enseigne

![L'enseigne : poche de texte, cadre gravé, trous, contour](img/ex-sign-view.fr.png)

Quatre calques : **Contour**, **Texte** (« ATELIER »), **Cadre** et **Trous**. Quatre opérations :

| Opération | Outil | Profondeur | Usinage |
|---|---|---|---|
| Poche du texte | T2, 3 mm | −2 mm | poche **zigzag** du texte |
| Gravure du cadre | T1, 1 mm | −0,5 mm | suivre le trait, *Centré*, **départ décalé** |
| Perçage | T2, 3 mm | −4 mm | poche en **spirale** dans chaque trou |
| Découpe | T3, 6 mm | −6 mm | suivre le trait *Extérieur*, **4 attaches**, entrée en **arc** |

**Poche de texte.** Le texte « ATELIER » (Arial gras, 55 mm) est vidé en zigzag ; avec des lettres de cette taille, la fraise de 3 mm convient.

![Poche du texte de l'enseigne](img/ex-sign-textpocket.fr.png)

**Cadre gravé, départ décalé.** Le cadre est un rectangle à coins arrondis fait de lignes et d'arcs reliés : *suivre le trait* en fait un seul parcours. La position de départ a été déplacée le long du cadre, loin des coins, pour que la marque d'entrée de l'outil soit au milieu d'un côté.

![Gravure du cadre](img/ex-sign-frame.fr.png)

**Trous en poche spirale.** Les quatre trous de fixation sont de petits cercles vidés par une poche en **spirale** (*Mode : Spirale*, vers l'intérieur ou vers l'extérieur) : la fraise de 3 mm décrit une spirale dans un trou de 8 mm.

![Trous en spirale](img/ex-sign-holes.fr.png)

**Découpe avec attaches et entrée en arc.**

![Découpe de l'enseigne](img/ex-sign-cut.fr.png)

Quatre attaches de 15 mm de long retiennent la plaque. L'entrée de l'outil se règle dans l'**opération** :

![Opération Découpe : départ en arc](img/ex-sign-start.fr.png)

- **Départ** : *Normal* (l'outil descend sur le premier point du contour), *Ligne* ou *Arc* (l'outil arrive sur le contour par une ligne ou par un arc, ce qui évite de marquer le bord de la pièce).
- **Décalage** : la taille de cette entrée (8 mm ici).
- **Sortie** : la même chose à la fin du contour.
- **Descente oblique** : l'outil descend en biais le long de l'entrée au lieu de plonger.
- **Entrée de poche**, pour les fraises qui ne plongent pas : *Verticale*, *Rampe* (la fraise descend en suivant le début du parcours, en aller-retour s'il le faut, ou en faisant des tours sur un petit contour fermé) ou *Hélice* (elle descend en tournant à côté du point de départ). **Angle** règle la pente (5° par défaut), **Rayon d'hélice** vaut par défaut les trois quarts du rayon de l'outil. Là où l'hélice ne tient pas dans la poche, la descente se fait en rampe. La descente utilise l'avance de plongée.

![Les réglages de l'opération Découpe](img/ex-sign-group.fr.png)

Ne confondez pas le *Départ* de l'opération (comment l'outil arrive sur le contour) et la *Position de départ* d'un usinage (l'endroit du contour où il commence).

### Exemple C : un bac, poche en décalages avec îlots

![Le bac : une poche avec quatre îlots](img/ex-tray-view.fr.png)

Le projet `examples/bac.fr.opp` est un bac de 340 × 220 mm. Le calque **Poche** contient le contour de la poche (un rectangle à coins arrondis) et, **à l'intérieur**, quatre formes qui doivent rester en place : deux cercles, un rectangle arrondi et un triangle. Ces formes sont des **îlots**.

1. Créez l'opération *Poche à îlots* (outil T2, fraise de 3 mm, profondeur −4 mm, hauteur de passe 2 mm).
2. Sélectionnez **toutes** les formes du calque **Poche** : le contour et les îlots (**Édition / Sélection / Le calque / Poche**). Il n'y a rien d'autre à indiquer : une forme fermée **à l'intérieur** d'une autre est reconnue comme un îlot, une forme à l'intérieur d'un îlot redevient de la matière à vider, et ainsi de suite.
3. Cliquez l'icône de poche et choisissez le mode **Décalage** (*offset*).

![La poche en décalages autour des îlots](img/ex-tray-pocket.fr.png)

La fraise vide la poche par **contours concentriques** : elle suit le contour vers l'intérieur, contourne chaque îlot à distance du rayon de l'outil, et les parcours se rejoignent entre les îlots. Les îlots restent intacts, y compris les angles du triangle et du rectangle arrondi.

Réglages utiles : *Finition* ajoute une dernière passe le long des parois et des îlots ; le **rayon de l'outil** doit être plus petit que la plus petite largeur à vider (entre deux îlots, ou entre un îlot et la paroi), sinon l'espace n'est pas usiné.

L'opération *Découpe* (outil T3, fraise de 6 mm, profondeur −8 mm) suit le contour extérieur, *Extérieur*, avec quatre attaches de 15 mm.

![Découpe du bac](img/ex-tray-cut.fr.png)

### Exemple D : une enseigne gravée en V (V-carving)

Le projet `examples/gravure.fr.opp` est une enseigne de 360 × 200 mm. Le calque **Contour** dessine le bord, le calque **Gravure** contient deux textes et une étoile.

En **V-carving**, une fraise en V suit le milieu de chaque trait et s'enfonce d'autant plus que le trait est large : les angles restent vifs, jusqu'à la surface. L'opération utilise une fraise à 90°, de 12 mm, avec une pointe de 1 mm, et une profondeur de 3 mm en deux passes. Les traits trop larges pour cette profondeur, comme le centre de l'étoile, ont un fond plat.

Pour refaire l'usinage :

1. Dans la table des outils (**Usinage / Outils**), créez une fraise à embout **Conique (V)** avec son angle, et choisissez-la dans l'opération. L'**opération** reprend son embout, son angle et son diamètre de pointe, qu'on peut y modifier : les V-carving de l'opération suivent.
2. Sélectionnez les formes à graver. Seuls les contours fermés sont pris.
3. Cliquez l'icône **V-carving**, ou le menu **Usinage / V-carving**, et choisissez le mode.

Trois modes permettent de graver en une ou deux opérations :

| Mode | Ce qui est usiné | Outil de l'opération |
|---|---|---|
| **V entier** | les traits, les flancs et le fond plat | fraise en V |
| **V contours** | les traits et les flancs, sans vider le fond | fraise en V |
| **Fond plat (fraise droite)** | le fond plat seul | fraise droite |

Pour deux opérations : créez le **fond plat** dans une opération avec la fraise droite, et les **V contours** dans une opération avec la fraise en V. Créez les contours d'abord : le fond reprend leur angle et leur profondeur maxi. Placez ensuite l'opération du fond avant celle des contours, pour finir par les flancs. Les endroits plats trop étroits pour la fraise droite ne sont pas vidés.

| Propriété | Rôle |
|---|---|
| Angle (fond plat seulement) | l'angle des flancs laissés par la fraise en V |
| Prof. maxi | profondeur à ne pas dépasser, reprise de l'opération ; 0 : sans limite |
| Pas du fond | écart des passes qui vident le fond plat ; 0 : seuls ses flancs sont faits |
| Précision | écart des points pris sur les contours ; 0 : calculé d'après la taille du dessin |

Dans le simulateur, donnez à l'outil la forme conique pour voir les traits en V.

## 12. L'imbrication automatique

L'**imbrication** (*nesting*) place des copies de pièces sur un panneau pour en perdre le moins possible. Elle se lance depuis **Usinage / Imbrication...** et crée de nouveaux calques : le dessin d'origine n'est pas modifié.

L'exemple `docs/examples/imbrication.fr.opp` contient six types de pièces (un groupe chacun) pour essayer l'imbrication.

### Préparer les pièces

1. Dessinez ou importez chaque pièce, avec ses trous.
2. **Groupez** les formes de chaque pièce (voir « Les groupes », chapitre 4). Une pièce est un groupe.
3. Sélectionnez les groupes à imbriquer (un rectangle autour du dessin, ou **Édition / Sélection / Tout**) puis choisissez **Usinage / Imbrication...**. S'il n'y a aucun groupe dans la sélection, un message vous le signale.

Pour chaque groupe, le **plus grand contour fermé** est le contour de la pièce, et les contours fermés qui sont à l'intérieur sont ses trous, ses îlots dans les trous, et ainsi de suite : une pièce peut être placée dans le trou d'une autre. Les formes ouvertes d'un groupe sont copiées avec lui mais ne comptent pas pour le placement.

### La fenêtre

![La fenêtre d’imbrication](img/nesting-window.fr.png)

Laissez la souris sur le **(?)** à côté d'un réglage pour lire son explication.

| Réglage | Rôle |
|---|---|
| Largeur, Hauteur | Dimensions du panneau, dans l'unité du dessin. Son coin bas gauche est en (0, 0). |
| Marge au bord | Distance minimale entre les pièces et le bord du panneau. |
| Distance entre pièces | Distance minimale entre deux pièces : au moins la largeur de coupe de l'outil. |
| Algorithme | *Rapide (glouton)*, *Recherche* ou *Minimisation du chevauchement* (voir plus bas). |
| Durée de la recherche (s) | Pour les deux derniers algorithmes : le temps donné au calcul, que vous pouvez interrompre avant. |
| Rotations | Les angles essayés pour chaque pièce : aucune, 0 et 180 degrés, tous les 90, 15, 5 ou 1 degré. Plus il y en a, meilleur peut être le résultat, mais plus le calcul est long : 90 degrés suffit pour des pièces rectangulaires ; 15, 5 ou 1 degré pour des pièces en biais. 1 degré est très lent. |
| Utiliser les trous des pièces | Autorise une pièce à être placée dans les trous des autres. |
| Pas de recherche | Distance entre deux positions essayées quand le programme parcourt le panneau pour placer une pièce. Plus elle est petite, plus il trouve de petits emplacements (dans un trou, entre deux pièces), mais plus c'est lent. La position trouvée est ensuite affinée par pas de plus en plus petits, jusqu'à 0,1. |
| Pièces | Une ligne par groupe : son nom, les dimensions de son contour et la **quantité** à placer. |

Les réglages ne sont pas enregistrés dans le document : le fichier `.opp` ne garde que le dessin.

### Les algorithmes

- **Rapide (glouton)** : place les pièces une par une, de la plus grande à la plus petite, chacune à sa meilleure place, les rotations étant essayées en parallèle. Quelques secondes. Le résultat est toujours le même pour les mêmes données.
- **Recherche** : part du résultat rapide, puis essaie de nombreux autres ordres de pièces pendant la durée choisie, sur tous les cœurs du processeur, et garde la disposition qui utilise le moins de longueur de panneau.
- **Minimisation du chevauchement** : part du résultat rapide, raccourcit le panneau, ce qui fait se chevaucher des pièces, puis déplace et tourne celles qui se chevauchent vers les endroits où elles chevauchent le moins, jusqu'à ne plus rien chevaucher. Une disposition n'est gardée que si un test exact des contours la confirme, et si elle est plus courte. C'est le plus efficace, aussi sur tous les cœurs, et il essaie au plus 36 angles.

Pour donner un ordre de grandeur, sur un jeu de 85 pièces mélangées, la recherche a raccourci le panneau d'environ 2,6 % par rapport au résultat rapide, et la minimisation d'environ 5 % en une à deux minutes. Le résultat dépend des pièces : des cercles emboîtés se placent moins bien que des rectangles. Les deux algorithmes de recherche utilisent le hasard : deux calculs ne donnent pas exactement le même résultat.

### Pendant le calcul

![La fenêtre d’attente](img/nesting-wait.fr.png)

Le calcul se fait en arrière-plan : une fenêtre s'affiche avec un cercle qui tourne, la progression, la **longueur de panneau utilisée** par la meilleure disposition trouvée et le nombre d'essais. Le dessin ne peut pas être modifié pendant ce temps. Deux boutons :

- **Arrêter et garder le résultat** : le calcul s'arrête et la meilleure disposition trouvée est mise dans le dessin (pour l'algorithme rapide, les pièces qui ne sont pas encore placées restent non placées).
- **Annuler** : le calcul s'arrête et rien n'est ajouté.

### Le résultat

![Un résultat d’imbrication](img/nesting-result.fr.png)

- Un calque **Panneau_LxH** (par exemple `Panneau_1000x500`) est créé une fois : il porte le rectangle du panneau, de (0, 0) à (largeur, hauteur). Il est visible et **verrouillé**. Un panneau de la même taille réutilise ce calque.
- Les copies des pièces sont dans un nouveau calque **Imbrication_1**, puis *Imbrication_2*... Chaque copie est un groupe, nommé comme la pièce suivi d'un numéro.
- Tous les autres calques sont **cachés** pour voir le résultat seul : cochez leur case *Visible* pour les revoir. Les formes d'origine ne sont pas modifiées.
- Un seul Ctrl+Z retire les copies et les nouveaux calques ; il ne remet pas la visibilité des calques cachés.
- Le journal donne le nombre de pièces placées et non placées, le taux d'utilisation du panneau, la longueur utilisée et la durée du calcul. Une forme qui ne peut pas être copiée est signalée.

### Après l'imbrication

Pour usiner le résultat : créez les usinages sur le calque *Imbrication_n* (*suivre le trait* sur la sélection des groupes), puis réglez-les avec **Usinage / Compensation de rayon automatique** et **Usinage / Organiser les usinages** (chapitre 7). Le post-processeur usine les trous de chaque pièce avant son contour extérieur (chapitre 8).

## 13. Pour aller plus loin

- [CAD-SCRIPTS.fr.md](CAD-SCRIPTS.fr.md) : écrire un script CAO en Python.
- [POSTPROCESSOR.fr.md](POSTPROCESSOR.fr.md) : écrire ou adapter un post-processeur.
- [SIMULATOR.fr.md](SIMULATOR.fr.md) : le simulateur et l'écriture d'un traducteur.
- [TOOLS-MACHINES.fr.md](TOOLS-MACHINES.fr.md) : outils, torches, machines et abaque de coupe.

Les post-processeurs génériques sont des points de départ : clonez-en un et adaptez-le à votre commande. Le simulateur permet de jouer le fichier de sortie avant de l'envoyer à la machine.
