# Outils du portage Xbox 360

[English](README.md) | **Français**

Ce dossier contient tout ce qui sert à compiler REDRIVER2 pour la Xbox 360, à l'envoyer sur la console et à lire ce qu'elle a écrit. Le code du portage proprement dit est ailleurs (voir la fin de ce fichier).

Tous les chemins ci-dessous sont relatifs à la racine du dépôt `REDRIVER2/`, sauf mention contraire.

## Vue d'ensemble

| Fichier | Rôle | Lancé sur |
|---|---|---|
| `deps.sh` | Télécharge et compile les outils nécessaires (SDK, compilateurs) | PC, une seule fois |
| `build.sh` | Compile `default.xex`, le programme que la Xbox 360 lance | PC |
| `CMakeLists.txt` | Recette de compilation appelée par `build.sh` | (par `build.sh`) |
| `deploy.py` | Envoie le jeu, ou les images des tableaux de bord, à la console par FTP | PC |
| `artwork.py` | Fabrique les images des tableaux de bord (utilisé par `deploy.py art`) | (par `deploy.py`) |
| `where.sh` | Traduit un rapport de plantage en noms de fonctions et numéros de ligne | PC |
| `prepare_xenon.cpp` | Premier démarrage sur la console : fabrique les fichiers du jeu à partir des disques | Console (dans le jeu) |
| `system_xenon.cpp` | Couche système (fichiers, son, manette, journal) du portage sur le SDK xSDK | Console (dans le jeu) |

## Ordre d'utilisation

1. **Une fois** : `port/xbox360/deps.sh`. Il installe les paquets demandés par la documentation de xSDK (`docs/GETTING_STARTED.md` de xSDK), puis télécharge les sources et compile les outils dans `../deps`.
2. Compiler : `port/xbox360/build.sh`. Le résultat est `build-xbox360/default.xex`.
3. Envoyer : `deploy.py` (voir plus bas), puis lancer le jeu sur la console.
4. En cas de plantage ou pour lire le journal : `deploy.py log`, puis `where.sh` si un rapport `[fault]` apparaît.

## `deps.sh`

Prépare l'environnement de compilation. À lancer une seule fois, ou après un changement de version.

- Télécharge trois dépôts, chacun sur une version fixe (un commit précis) :
  - `xsdk` : le SDK libre pour Xbox 360 ;
  - `vulkan4xenon` : la couche Vulkan utilisée par le rendu ;
  - `glslang-xenon` : le compilateur de shaders, adapté aux limites du processeur graphique de la console.
- Compile la chaîne d'outils PowerPC (`toolchain`), dans `../deps/toolchain`. Le dossier de travail `toolchain-work` est très gros (environ 7 Go).
- Journaux : `../deps/toolchain-build.log` et `../deps/glslang-build.log`.
- Variables : `DEPS` (dossier des dépendances, `../deps` par défaut), `JOBS` (nombre de tâches parallèles, 4 par défaut).

En cas d'échec, le script affiche les dernières lignes du journal et s'arrête.

## `build.sh`

Produit `build-xbox360/default.xex`.

Étapes, dans l'ordre : compile la bibliothèque xSDK, puis `vulkan4xenon`, puis les shaders (`render/shaders/build.sh`), puis lance CMake et Ninja avec `CMakeLists.txt`.

- Tout le détail va dans `build-xbox360/build.log`.
- À l'écran, seuls les avertissements sont affichés, ainsi que la taille du `.xex` si tout va bien. En cas d'échec : les 20 premières erreurs au plus, et le chemin du journal complet.
- Variables : `DEPS`, `XSDK` (dossier de xSDK), `XSDK_TOOLCHAIN` (chaîne d'outils), `XBOX360_BUILD` (dossier de sortie).
- Compilation avec `-j4` au plus : sur une machine à 3,8 Go de mémoire, c'est la limite raisonnable.

## `CMakeLists.txt`

Décrit le programme `default` :

- les sources communes (`../sources.cmake`), le moteur PsyCross pour GPU, et les fichiers propres à la console (`system_xenon.cpp`, `prepare_xenon.cpp`), plus la préparation des disques et le rendu Vulkan ;
- le titre de la console est `0x52443201` (identifiant du jeu, `TITLE_ID`) ; le nom affiché est « REDRIVER2 » ;
- l'option `RENDERER_VK` choisit le rendu Vulkan ; `PROFILE_FOLDER="/Save"` donne le dossier de profil du jeu (`/Save`) ;
- `default.xex` et `default.log` portent le nom de la cible : le journal est écrit à côté du programme sur la console.

## `deploy.py`

Envoie des fichiers à la console par FTP, puis vérifie les tailles. Il ne renvoie que les fichiers absents ou de taille différente : une copie interrompue reprend là où elle s'est arrêtée. `default.xex` est toujours envoyé en dernier.

### Connexion

Trois variables sont obligatoires pour tout ce qui touche à la console :

- `XBOX_HOST` : adresse IP de la console ;
- `XBOX_USER` et `XBOX_PASS` : identifiants du serveur FTP de la console ;
- `XBOX_DIR` : dossier du jeu sur la console (obligatoire sauf pour `art`).

Ne jamais écrire ces identifiants dans un fichier suivi par Git. Les passer en variables d'environnement, sur la ligne de commande.

### Commandes

```
port/xbox360/deploy.py                       # envoie le jeu de ../game/run et default.xex
port/xbox360/deploy.py discs IMAGE1 IMAGE2   # envoie les deux disques ; la console fabrique les fichiers du jeu
port/xbox360/deploy.py log                   # affiche default.log de la console
port/xbox360/deploy.py art omni360|aurora|both
port/xbox360/deploy.py new [...]             # crée XBOX_DIR s'il n'existe pas
```

- **Sans argument** : envoie le dossier du jeu, préparé d'avance avec `port/tools/prepare.py` (dans `XBOX_RUN`, `../game/run` par défaut), et `build-xbox360/default.xex`. Le dossier doit déjà exister.
- **`discs`** : envoie `default.xex`, les fichiers du dépôt et les deux images de disque (`.bin` ou `.cue`, une seule version). Elles deviennent `disc1.bin` et `disc2.bin` sur la console. Au premier démarrage, `prepare_xenon.cpp` fabrique les fichiers du jeu, puis supprime les images. Sur le PC, les images ne sont que lues. Le fichier `config.ini` de la console n'est pas écrasé. Si la console a déjà les fichiers du jeu (et pas de préparation en cours, `DRIVER2/prepare.tmp`), la commande refuse et n'envoie rien.
- **`log`** : affiche `default.log`, le journal de la dernière session.
- **`art`** : télécharge les images des tableaux de bord Omni360 et Aurora (site LaunchBox), les adapte et les envoie. Ces images appartiennent à leurs auteurs : le dépôt ne contient que les liens, jamais les images. Demande Pillow (`python3-pil` sur Debian). Les anciennes images sont d'abord copiées dans `../artworks/backup` (`ARTWORK_DIR` pour changer). Les dossiers des tableaux de bord sont cherchés sur la console ; `OMNI360_DIR` et `AURORA_DIR` donnent leur emplacement si la recherche échoue.
- **`new`** : à placer devant la commande, pour créer `XBOX_DIR` s'il manque.

Un exemple complet, sans vrais identifiants :

```
XBOX_HOST=<ip-de-la-console> XBOX_USER=<utilisateur> XBOX_PASS=<mot-de-passe> \
XBOX_DIR=/Hdd1/Jeux/<dossier> port/xbox360/deploy.py
```

Code de sortie : 0 si tout est en place, 1 s'il reste des fichiers absents ou de mauvaise taille.

## `artwork.py`

Module importé par `deploy.py art`. Il ne se lance pas seul.

- Télécharge sept images (façade, fond, logo, titre, dos, jour et nuit) et vérifie leur empreinte SHA-256 avant de les utiliser.
- Fabrique les fichiers attendus par chaque tableau de bord : images PNG et JPG pour Omni360, et fichier `.asset` pour Aurora. Le `.asset` a un en-tête de 2048 octets en gros-boutiste, puis des textures au format DXT5 alignées sur 4 Ko.
- Ne touche qu'aux fichiers nommés d'après l'identifiant du jeu.

## `where.sh`

Traduit les adresses d'un rapport `[fault]` (dans `default.log`) en noms de fonctions et numéros de lignes.

```
port/xbox360/where.sh default.log
port/xbox360/where.sh 82AB1234 82CD5678
```

Il utilise `addr2line` de la chaîne PowerPC, avec `build-xbox360/default`. **L'exécutable doit être celui qui a planté** : après une recompilation, les adresses ne correspondent plus. Garder donc le `default.xex` et son `default` d'origine, ou relancer le plantage.

## `prepare_xenon.cpp`

Code exécuté sur la console au premier démarrage avec les deux images de disque.

- Affiche un écran avec une barre de progression, à l'aide du texte du SDK.
- Fabrique les fichiers du jeu, avec la même logique que `port/prepare/prepare.cpp` (le code commun) et `port/tools/prepare.py` (sur PC). Les deux doivent donner exactement les mêmes fichiers.
- Relance le jeu une fois fini. Le code vient de `native_xsdk_disc_cook.c` de ctr360 (GPL-3.0).

## `system_xenon.cpp`

Couche système du portage : c'est l'équivalent, pour la console, de `port/host/stubs/system_stub.cpp` sur PC. Il fait le lien entre le moteur PsyCross (fonctions `PsyX_*`) et xSDK : fichiers, threads, son, manette, journal, et gestion des plantages (le rapport `[fault]`).

## Où trouver le reste

- Ce dossier ne couvre que les outils. Le fonctionnement du portage (rendu, mémoire, manette, pièges de la console) est dans `docs/PORTING.md`.
- Les tests sur PC se trouvent dans `port/tests/`, et les versions PC dans `port/host/`.
- Chaque script explique son usage dans ses premières lignes.
