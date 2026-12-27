# REDRIVER2-X360

[English](README.md) | **Français**

Portage natif de **Driver 2** (PlayStation, 2000) sur Xbox 360, à partir de [REDRIVER2](https://github.com/OpenDriver2/REDRIVER2), le code du jeu reconstitué en C. Ce n'est pas un émulateur : le jeu est compilé pour la console, uniquement avec des outils libres, [xSDK](https://github.com/xenosworks/xsdk) et [vulkan4xenon](https://github.com/xenosworks/vulkan4xenon), sans le kit de développement de Microsoft.

**Le jeu n'est pas fourni :** il faut vos deux disques : européens (PAL) en français, anglais, allemand, italien ou espagnol, ou américains (NTSC). Les versions allemande, italienne et espagnole sont **testées sur PC seulement** ; l'américaine, en partie seulement sur la console. La version japonaise ne fonctionne pas.

C'est un portage non officiel, fait par un fan. Le README d'origine de REDRIVER2 est dans [README.REDRIVER2.md](README.REDRIVER2.md).

## Ce que contient le portage

- Histoire, balades, mini-jeux et écran partagé à deux joueurs
- Vidéos avec sous-titres, musique, bruitages, voix et vibrations de la manette
- Image 16:9 en 1280×720 avec lissage des textures, à la cadence du jeu d'origine : 25 images par seconde avec les disques européens, 30 avec les américains
- Contours plus lisses, arbres et grilles compris, et textes plus nets ; les deux se désactivent dans `config.ini`
- Sauvegardes et replays au même format que REDRIVER2 sur PC
- Textes du jeu dans la langue de la console : français, anglais, allemand, italien ou espagnol
- Menus, voix, vidéos et textes des missions dans la langue de vos disques

## État des tests

| | État |
| --- | --- |
| Console avec ABadAvatar | Testé |
| Consoles RGH et JTAG | **Non testé** |
| Sortie 16:9 | Testé, sur un téléviseur 1080p |
| Sortie 4:3 | **Non testé** |
| Chicago, La Havane | Testé |
| Las Vegas, Rio | Testé |
| Disques français et anglais | Testé, avec leur préparation sur la console |
| Disques allemands, italiens et espagnols | **Testé sur PC seulement** |
| Disques américains (NTSC) | Le début de l'histoire, et la balade à Chicago tiennent 30 images par seconde sur la console, l'écran partagé de 23 à 30 ; le reste est **testé sur PC seulement** |
| Histoire complète | Début testé sur la console ; premières secondes de 21 missions vérifiées sur PC |
| Disques japonais, et premières éditions des autres | Non essayé |

Rien dans le programme n'est propre à ABadAvatar : il devrait donc se lancer aussi sur RGH et JTAG. Si vous l'essayez, dites ce qu'il en est.

## Ce qu'il faut

- Une Xbox 360 capable de lancer des programmes non signés, avec un dashboard comme Aurora et environ 2,3 Go libres sur son disque dur
- Vos propres copies des deux disques du jeu, de la même version, en images brutes `.bin` (MODE2/2352) :
  - européens, français : **SLES-02994** et **SLES-12994**
  - européens, anglais : **SLES-02993** et **SLES-12993**
  - européens, allemand : **SLES-02995** et **SLES-12995**
  - européens, italien : **SLES-02996** et **SLES-12996**
  - européens, espagnol : **SLES-02997** et **SLES-12997**
  - américains : **SLUS-01161** et **SLUS-01318**
- Un moyen de copier des fichiers sur la console, par exemple le FTP

## Installer

1. Téléchargez `REDRIVER2-X360-<version>.zip` sur la page [Releases](https://github.com/Dh0mp5eur/REDRIVER2-X360/releases) et décompressez-le.
2. Copiez son dossier `Driver2` sur le disque dur de la console.
3. Copiez-y vos deux images `.bin`, à côté de `default.xex` :

```text
Driver2/
  default.xex
  config.ini
  DRIVER2/
  disc1.bin        votre premier disque
  disc2.bin        votre deuxième disque
```

Lancez ensuite `default.xex` depuis votre dashboard. À ce premier lancement, la console prépare les fichiers du jeu à partir de vos deux disques, avec une barre de progression, puis le jeu démarre. Cela a pris une minute et demie sur la console de test, et n'arrive qu'une fois.

- Les deux disques doivent être de la même version : pas deux langues, ni un disque américain avec un européen.
- Le nom des images est libre, avec 42 caractères au plus, la limite du disque de la console, et `.bin` à la fin. Les noms habituels sont plus longs : renommez-les, par exemple `disc1.bin` et `disc2.bin`.
- **Les deux fichiers `.bin` sont supprimés de la console quand tout est prêt**, et seulement à ce moment-là. Gardez vos propres copies.
- Il faut environ 2,3 Go libres au départ ; le jeu occupe ensuite environ 1 Go.
- Si la console s'éteint en cours de route, relancez le jeu : le travail reprend où il en était.
- S'il manque un disque, si un fichier ne convient pas ou si la place manque, l'écran l'explique et rien n'est perdu.

Le disque dur interne est testé ; une clé USB ne l'est pas.

## Compiler soi-même

Il faut un PC sous Linux, ou Windows avec WSL, et plusieurs Go libres pour les compilateurs. Tout a été fait sur Debian 13.

Après `cd REDRIVER2-X360`, toutes les commandes de cette page se lancent depuis ce dossier. Deux dossiers sont créés **à côté** de lui : `../deps` pour les compilateurs et `../game` pour les fichiers du jeu.

```bash
sudo apt install build-essential bison flex texinfo libgmp-dev libmpfr-dev libmpc-dev \
  curl xz-utils patch python3 cmake ninja-build git
git clone --recursive https://github.com/Dh0mp5eur/REDRIVER2-X360.git
cd REDRIVER2-X360
port/xbox360/deps.sh
port/xbox360/build.sh
```

`deps.sh` télécharge et construit les compilateurs. Il ne se lance qu'une fois, et a pris environ 40 minutes sur un vieux PC à 4 cœurs. `build.sh` crée ensuite `build-xbox360/default.xex`.

Installez ensuite comme ci-dessus : `default.xex` vient de `build-xbox360/`, `config.ini` et `DRIVER2/` de `data/`. Les scripts ci-dessous peuvent le faire pour vous.

### Tout envoyer par FTP

Un script vérifie vos deux images, puis les envoie avec `default.xex` et les autres fichiers. Elles deviennent `disc1.bin` et `disc2.bin` sur la console, et ne changent pas sur le PC :

```bash
XBOX_HOST=<adresse> XBOX_USER=<nom> XBOX_PASS=<mot de passe> XBOX_DIR=<dossier sur la console> \
  port/xbox360/deploy.py new discs /chemin/vers/disque1.bin /chemin/vers/disque2.bin
```

`new` crée le dossier. Si la copie est coupée, relancez la même commande : elle n'envoie que ce qui manque.

### Ou préparer les fichiers sur un PC

Le PC peut faire le même travail, par exemple si la place manque sur la console. Cette commande prépare tout dans `../game/run`, en une minute environ, et demande 1,5 Go libre. Vos images sont seulement lues.

<!-- prepare -->
```bash
python3 -I port/tools/prepare.py /chemin/vers/disque1.bin /chemin/vers/disque2.bin
```

Sous Windows, double-cliquez sur `port\tools\prepare.bat` et choisissez vos deux disques l'un après l'autre, ou déposez les deux fichiers dessus. Il faut [Python 3](https://www.python.org/downloads/). Pour refaire les fichiers, supprimez ou renommez d'abord `../game/run/DRIVER2`.

Copiez ensuite `default.xex` et tout le contenu de `../game/run` dans un même dossier de la console, sans les `.bin`. `deploy.py new`, sans `discs`, le fait par FTP ; ne mettez plus `new` les fois suivantes.

### Images pour Omni360 et Aurora

Les dashboards n'affichent pas d'image du jeu d'eux-mêmes. Cette commande télécharge sa jaquette, son fond et son logo depuis la [LaunchBox Games Database](https://gamesdb.launchbox-app.com/games/images/499-driver-2-the-wheelman-is-back), les adapte et les envoie par FTP :

```bash
sudo apt install python3-pil     # une fois ; ailleurs : python3 -m pip install Pillow
XBOX_HOST=<adresse> XBOX_USER=<nom> XBOX_PASS=<mot de passe> port/xbox360/deploy.py art both
```

- Écrivez `omni360` ou `aurora` à la place de `both` pour un seul des deux.
- Pour Aurora, laissez-le d'abord détecter le jeu : le script trouve ensuite tout seul le dossier du jeu.
- Seules les images de Driver 2 sont remplacées. Celles déjà présentes sont d'abord copiées dans `../artworks/backup/`, dans les mêmes dossiers que sur la console : renvoyez-les par FTP pour revenir en arrière. Les captures d'écran d'Aurora ne sont pas touchées.
- Si un dashboard n'est pas trouvé, donnez son dossier sur la console dans `OMNI360_DIR` ou `AURORA_DIR`.
- Redémarrez le dashboard pour voir les images.

Ces images appartiennent à leurs ayants droit. Ce dépôt ne contient que leurs liens ; il ne faut les ajouter ni au dépôt, ni à une version publiée.

## Commandes

![Les commandes en voiture (image en anglais)](docs/images/controls-driving.png)

![Les commandes de Tanner à pied (image en anglais)](docs/images/controls-on-foot.png)

| Manette | En voiture | À pied |
| --- | --- | --- |
| Stick gauche ou croix | Tourner | Se déplacer |
| RT | Accélérer | Avancer |
| LT | Freiner, reculer | Reculer |
| A | Frein à main | Agir, monter en voiture |
| B | Faire patiner les roues | |
| Y | Sortir de la voiture | Agir, monter en voiture |
| Stick droit | Regarder à gauche ou à droite | Pareil |
| X, ou stick droit vers le bas | Regarder derrière | Pareil |
| LB | Braquer plus fort | |
| RB | Klaxon, sirène | |
| Back | Changer de vue | |
| Start | Pause | Pause |

Dans les menus, A valide et B revient en arrière. Un bouton quelconque passe les vidéos.

### Changer la disposition

Ouvrez `config.ini`, à côté de `default.xex`, avec un éditeur de texte. Dans `[controls_game]`, chaque ligne est une action du jeu, sous le nom de son bouton PlayStation, suivie de la commande Xbox qui la fait. Changez ce qui suit le `=`, puis relancez le jeu.

| Action | Ligne | Valeur |
| --- | --- | --- |
| Accélérer | `cross` | `righttrigger` |
| Freiner, reculer | `square` | `lefttrigger` |
| Frein à main ; agir à pied | `triangle` | `a` |
| Faire patiner les roues | `circle` | `b` |
| Sortir de la voiture, y monter | `r3` | `y` |
| Regarder à gauche / à droite | `l2` / `r2` | `-rightx` / `rightx` |
| Regarder derrière | `l3` | `x+righty` |
| Braquer plus fort | `l1` | `leftshoulder` |
| Klaxon, sirène | `r1` | `rightshoulder` |
| Changer de vue | `select` | `back` |

- Boutons : `a`, `b`, `x`, `y`, `back`, `start`, `leftshoulder` (LB), `rightshoulder` (RB), `leftstick` et `rightstick` (clics des sticks), `dpup`, `dpdown`, `dpleft`, `dpright` (croix).
- Gâchettes : `lefttrigger` (LT), `righttrigger` (RT).
- Directions des sticks : `rightx` (droite), `-rightx` (gauche), `righty` (bas), `-righty` (haut) ; pareil avec `leftx` et `lefty`.
- `x+righty` veut dire l'un ou l'autre. `none` désactive une action.
- N'écrivez rien après la valeur, pas même un commentaire.

Par exemple, `cross=a` fait accélérer avec A ; donnez alors un autre bouton au frein à main, `triangle`. `[controls_menu]` fait la même chose pour les menus. Les deux joueurs ont la même disposition. Le fichier explique aussi comment revenir à celle de la PlayStation.

Si vous mettez à jour en gardant votre ancien `config.ini`, vous gardez l'ancienne disposition, avec A pour accélérer. Pour changer, copiez les sections `[controls_game]` et `[controls_menu]` du nouveau.

Les pages « manette » des options et la carte plein écran montrent les boutons de la manette Xbox 360, et suivent `config.ini`.

## Sauvegardes et mises à jour

- `Save/` et `Replays/` sont créés à côté de `default.xex`. Faites-en des copies, et gardez-les lors d'une mise à jour.
- Les réglages ne sont gardés que si vous choisissez de les enregistrer dans le menu.
- Pour mettre à jour, remplacez seulement `default.xex`, sauf si la page de la version dit autre chose. Les disques ne servent plus. `deploy.py` ne touche pas aux sauvegardes, mais remplace un `config.ini` modifié sur la console par celui du PC.

## Réglages

Modifiez `config.ini`, à côté de `default.xex`, puis relancez le jeu. Les réglages les plus utiles :

| Section | Réglage | Effet |
| --- | --- | --- |
| `[render]` | `bilinearFiltering` | `1` lisse les textures, `0` les laisse nettes |
| `[render]` | `antialiasing` | Lissage des contours. `2`, par défaut : 4 échantillons par pixel ; il lisse aussi les contours des arbres et des grilles, et les textures et les textes restent nets. `1` : lisse toute l'image finie, textes et vidéos compris. `0` : aucun. `2` aussi si votre `config.ini` n'a pas cette ligne |
| `[render]` | `hdText` | `1`, la valeur du `config.ini` : textes plus nets, avec les polices de REDRIVER2 (les sous-titres des vidéos ne changent pas). `0` : les textes des disques. `0` aussi si votre `config.ini` n'a pas cette ligne |
| `[game]` | `drawDistance` | Distance d'affichage de la ville, de 441 à 1800 |
| `[game]` | `fieldOfView` | Champ de vision, de 128 à 384 ; 256 par défaut |
| `[game]` | `dynamicLights` | `1` active l'éclairage dynamique des lampadaires |
| `[game]` | `fps30` | Disques européens seulement : `1` joue à 30 images par seconde au lieu de 25. Tout le jeu va alors 20 % plus vite, comme la version américaine. `0`, la vitesse d'origine, par défaut |
| `[controls_game]` | | Rôle de chaque bouton : voir [Changer la disposition](#changer-la-disposition) |

Le fichier est commun avec REDRIVER2 sur PC : les réglages de fenêtre, de clavier et d'image disque n'ont pas d'effet ici. `languageId` non plus : la langue est celle de la console.

## En cas de problème

- **Pour changer la langue des disques,** supprimez `DRIVER2/` sur la console, copiez à nouveau celui de `data/` et ajoutez les deux nouveaux `.bin`.
- **Les menus et les autres textes sont dans deux langues différentes.** Les menus, voix, vidéos et missions viennent de vos disques ; les autres textes suivent la langue de la console. Réglez la console dans la langue de vos disques.
- **Les voix entendues en ville n'ont de sous-titres qu'en anglais.** Les disques n'en ont pas. Les sous-titres anglais viennent de REDRIVER2.
- **L'écran partagé ralentit un peu.** Les scènes les plus chargées de Chicago descendent à environ 24,5 images par seconde avec les disques européens. À 30 images par seconde (disques américains, ou `fps30=1`), elles descendent à environ 23.
- **Une vidéo ne se lance pas.** Une vidéo absente est passée : vérifiez `DRIVER2/FMV/` sur la console.
- **Autre chose :** [ouvrez un ticket](https://github.com/Dh0mp5eur/REDRIVER2-X360/issues) en indiquant la ville ou la mission, comment reproduire le problème, et en joignant le fichier `default.log` créé à côté de `default.xex`. Il décrit la dernière partie.

## Améliorations possibles

Rien de ceci n'est commencé ni promis.

- **Version japonaise.** Il faudrait d'abord étudier ses disques.
- **Pédales progressives.** Les gâchettes sont seulement « appuyées » ou « relâchées », car les pédales du jeu étaient des boutons. Il faudrait modifier la conduite et les replays.
- **Plus de 30 images par seconde.** À étudier, et bien plus difficile : la vitesse du jeu est liée à ses images, et le processeur de la console n'a pas assez de temps aujourd'hui.
- **Meilleurs graphismes.** À étudier : ce que la console peut encore ajouter sans perdre d'images par seconde.

Les versions allemande, italienne, espagnole et américaine restent à essayer sur une console. Si vous possédez ces disques et que vous voulez aider, [ouvrez un ticket](https://github.com/Dh0mp5eur/REDRIVER2-X360/issues). Ne publiez jamais les fichiers des disques.

## Pour les développeurs

Ce qui est propre au portage est dans [`port/`](port) ; les modifications du jeu lui-même sont dans `src_rebuild/`, et celles de PsyCross dans [son fork](https://github.com/Dh0mp5eur/PsyCross/tree/xbox360).

Les données de la PlayStation sont en little-endian, la Xbox 360 est big-endian. Le jeu tourne donc aussi sur PC sans fenêtre, en programme x86 et en programme PowerPC, et les deux doivent donner exactement le même résultat. Les tests demandent les fichiers du jeu et quelques paquets de plus :

```bash
sudo apt install gcc-i686-linux-gnu g++-i686-linux-gnu gcc-powerpc-linux-gnu g++-powerpc-linux-gnu qemu-user
port/tests/run_tests.sh     # calculs 3D, son, quatre parties, sauvegardes
port/tests/trace_all.sh     # 74 scénarios, environ 5 minutes ; après run_tests.sh
port/tests/gpu.sh           # sommets envoyés à la puce graphique
port/tests/video.sh         # vidéos
port/tests/prepare.sh       # premier lancement, avec les images anglaises, françaises et celles d'autres versions
port/tests/artwork.py       # deploy.py art, avec une fausse console ; demande Pillow
```

Après un plantage sur la console, `port/xbox360/where.sh default.log` donne les lignes de code en cause. Il faut la compilation qui a planté.

## Crédits

**Le code du jeu**

- [REDRIVER2](https://github.com/OpenDriver2/REDRIVER2), de SoapyMan, Fireboyd78 et ses contributeurs, avec les premiers travaux de Krishty et someone972 sur les formats : le jeu lui-même. Sans lui, ce portage n'existerait pas.
- [PsyCross](https://github.com/OpenDriver2/PsyCross), de la même équipe : la couche qui remplace les bibliothèques de la PlayStation. Elle est partie du code d'émulation de Gh0stBlade dans [TOMB5](https://github.com/TOMB5/TOMB5).
- [ini](https://github.com/rxi/ini) de rxi, qui lit `config.ini`, et les [conversions en demi-flottants](https://gist.github.com/rygorous/2156668) de Fabian Giesen, tous deux inclus dans les projets ci-dessus.

**Le portage Xbox 360**

- [ctr360](https://github.com/dougieprishpreed/ctr360) de dougieprishpreed, portage de Crash Team Racing : le modèle de celui-ci. Des parties de son rendu, de son moteur sonore, de son décodeur vidéo, de son journal de plantage et de son écran de premier lancement sont reprises ici. Il s'appuie sur [CTR Native](https://github.com/CTR-tools/ctr-native) et [CTR-ModSDK](https://github.com/CTR-tools/CTR-ModSDK) de CTR-tools.
- [balatro360](https://github.com/dougieprishpreed/balatro360), aussi de dougieprishpreed : sa méthode de test sur PC.
- [xSDK](https://github.com/xenosworks/xsdk), [vulkan4xenon](https://github.com/xenosworks/vulkan4xenon) et [glslang-xenon](https://github.com/xenosworks/glslang-xenon) de xenosworks : le kit de développement, la couche graphique et le compilateur de shaders. xSDK contient du code de [libxenon](https://github.com/Free60Project/libxenon) (free60.org) et de [Xenia](https://github.com/xenia-project/xenia) (Ben Vanik) ; glslang est celui du [Khronos Group](https://github.com/KhronosGroup/glslang).
- [GCC](https://gcc.gnu.org/), [Binutils](https://www.gnu.org/software/binutils/) et [Newlib](https://sourceware.org/newlib/) : le compilateur et la bibliothèque C sur lesquels repose xSDK.

**Tests et documentation**

- [QEMU](https://www.qemu.org/) et lavapipe, de [Mesa](https://www.mesa3d.org/), pour lancer le jeu et voir ses images sur PC.
- [psx-spx](https://psx-spx.consoledev.net/), la référence sur le matériel de la PlayStation.
- [Portage_Opti](https://github.com/bfggamepassion/Portage_Opti) de bfggamepassion, une méthode de portage en français.
- [Driver-2-N64](https://github.com/Sunshinin11/Driver-2-N64) de Sunshinin11, autre portage big-endian de REDRIVER2, noté comme référence. Aucun code n'en est repris.

Portage réalisé par Dh0mp5eur avec l'aide de [Claude](https://claude.com/claude-code) (Anthropic).

## Licences

- REDRIVER2 et PsyCross sont sous licence MIT : [LICENSE](LICENSE) et `src_rebuild/PsyCross/LICENSE`.
- `port/` reprend du code de ctr360 et est sous **GPL-3.0** : [port/LICENSE](port/LICENSE). Le `default.xex` est donc entièrement sous GPL-3.0 : toute personne qui le diffuse doit aussi fournir ses sources.
- xSDK et vulkan4xenon sont sous licence MIT. Leurs fichiers `THIRD_PARTY_NOTICES.md` donnent les mentions du code qu'ils contiennent.

*Driver 2* et ses fichiers d'origine appartiennent à leurs ayants droit. Ce projet n'est ni lié à eux, à Sony ou à Microsoft, ni approuvé par eux, et ce dépôt ne contient aucun fichier des disques.
