# Driver 2 pour Xbox 360

Portage natif de *Driver 2* (PlayStation, 2000) sur Xbox 360, à partir de [REDRIVER2](https://github.com/OpenDriver2/REDRIVER2), le code du jeu reconstitué en C. Ce n'est pas un émulateur : le jeu est compilé pour la console avec [xSDK](https://github.com/xenosworks/xsdk), un kit libre, sans celui de Microsoft.

**Aucun fichier du jeu n'est fourni.** Il faut les images de vos propres disques européens (PAL).

Le README d'origine de REDRIVER2 est dans [README.REDRIVER2.md](README.REDRIVER2.md).

## Ce qui marche

- Histoire, balades, mini-jeux et écran partagé à deux manettes
- Vidéos avec sous-titres, musique, bruitages, voix, vibrations
- Sauvegardes et replays, au même format que REDRIVER2 sur PC
- Image en 1280x720, 25 images par seconde, la cadence du jeu PAL
- Textes du jeu dans la langue de la console : français, anglais, allemand, italien, espagnol (pour les menus, voir ci-dessous)
- Menus en anglais, ou en français avec les disques français : ce sont les textes d'origine des disques
- Voix, vidéos et textes des missions en français, avec les disques français

## Ce qui est testé

| | État |
|---|---|
| Console avec ABadAvatar | Testé |
| Console RGH | **Non testé** |
| Console JTAG | **Non testé** |
| Sortie 16:9 en 1080p | Testé |
| Sortie 4:3 | **Non testé** |
| Chicago, La Havane | Testé |
| Las Vegas, Rio | Testé sur PC, **pas sur la console** |
| Histoire complète | Début testé sur la console ; 21 missions vérifiées sur PC, sur leurs premières secondes |
| Disques NTSC (États-Unis, Japon) | Non pris en charge |

Rien dans le programme n'est propre à ABadAvatar : il devrait se lancer aussi sur RGH et JTAG. Si vous l'essayez, dites ce qu'il en est, avec le fichier `default.log`.

Limites connues :

- En écran partagé, les scènes les plus chargées de Chicago descendent à 24,5 images par seconde.
- Les disques n'ont pas de sous-titres pour les voix entendues en ville. Ceux en français sont traduits de l'anglais et leur minutage est estimé : ils peuvent différer de ce qui est dit.

## Ce qu'il faut

- Une Xbox 360 capable de lancer des programmes non signés, et environ 2 Go libres
- Les deux disques européens de *Driver 2*, en images `.bin` (MODE2/2352) : SLES-02993 et SLES-12993
- En plus, pour la version française : SLES-02994 et SLES-12994
- Un PC sous Linux, ou Windows avec WSL, avec environ 5 Go libres pour les fichiers du jeu, plus la place des compilateurs. Tout a été fait sur Debian 13.

Les commandes ci-dessous se lancent depuis le dossier de ce dépôt. Deux dossiers sont créés **à côté** de lui : `../deps` (compilateurs) et `../game` (fichiers du jeu).

## Compiler

```
sudo apt install build-essential bison flex texinfo libgmp-dev libmpfr-dev libmpc-dev curl xz-utils patch python3 cmake ninja-build git
git submodule update --init
port/xbox360/deps.sh
port/xbox360/build.sh
```

`deps.sh` télécharge et construit les compilateurs. Il ne se lance qu'une fois et prend environ 40 minutes. `build.sh` crée `build-xbox360/default.xex`.

## Préparer les fichiers du jeu

Indiquez vos deux images, puis lancez le reste tel quel :

<!-- prepare -->
```
CD1="/chemin/vers/disque1.bin"
CD2="/chemin/vers/disque2.bin"

mkdir -p ../game/run
python3 -I port/tools/extract_disc.py "$CD1" ../game/disc1
python3 -I port/tools/extract_disc.py "$CD2" ../game/disc2
python3 -I port/tools/extract_xa.py "$CD1" ../game/voices
cp -r ../game/disc1/DRIVER2 ../game/disc2/DRIVER2 ../game/run/
cp ../game/voices/*.wav ../game/run/DRIVER2/XA/
cp -r data/DRIVER2 data/config.ini ../game/run/
```

### Version française

À faire après l'étape précédente. Les fichiers anglais restent : le jeu prend les français (menus compris) quand la console est réglée en français.

<!-- french -->
```
FR1="/chemin/vers/disque1-francais.bin"
FR2="/chemin/vers/disque2-francais.bin"

python3 -I port/tools/extract_disc.py "$FR1" ../game/fr1
python3 -I port/tools/extract_disc.py "$FR2" ../game/fr2
python3 -I port/tools/extract_xa.py "$FR1" ../game/frvoices
python3 -I port/tools/language_pack.py ../game/run/DRIVER2 FR ../game/fr1 ../game/fr2 ../game/frvoices
```

Le même outil accepte les codes `IT`, `GE` et `SP` pour des disques italiens, allemands ou espagnols. **Non testé.**

## Installer sur la console

Copiez dans un même dossier de la console `build-xbox360/default.xex` et tout le contenu de `../game/run` :

```
Driver2/
  default.xex
  config.ini
  DRIVER2/
```

Lancez ensuite `default.xex` depuis votre dashboard. Le disque dur interne est testé ; une clé USB ne l'est pas.

La copie peut aussi se faire par FTP. Le script n'envoie que ce qui manque ou a changé de taille :

```
XBOX_HOST=<adresse> XBOX_USER=<nom> XBOX_PASS=<mot de passe> XBOX_DIR=/Hdd1/Jeux/Driver2 port/xbox360/deploy.py new
```

`new` crée le dossier ; il est inutile les fois suivantes. Attention : un `config.ini` modifié sur la console sera remplacé par celui du PC.

## Commandes

| Manette | En voiture | À pied |
|---|---|---|
| A | Accélérer | Avancer |
| X | Freiner, reculer | Reculer |
| B | Faire patiner les roues | Courir |
| Y | Frein à main | Agir, monter en voiture |
| LB | Braquer plus fort | |
| LT, RT | Regarder à gauche, à droite ; les deux : derrière | Pareil |
| Croix haut + Y, ou clic du stick droit | Sortir de la voiture | Monter en voiture |
| Back | Changer de vue | |
| Start | Pause | Pause |

Un bouton passe les vidéos. Les boutons se changent dans `config.ini`, section `[controls_game]`.

## Sauvegardes et journal

- `Save/` et `Replays/` sont créés à côté de `default.xex`. Gardez-les si vous réinstallez le jeu.
- Les réglages ne sont gardés que si vous choisissez d'enregistrer dans le menu.
- `default.log` décrit la dernière partie : joignez-le à tout signalement. Après un plantage, `port/xbox360/where.sh default.log` donne les lignes du code en cause, avec la compilation d'origine.

## Vérifier sur PC

Le jeu tourne aussi sans écran sur PC, en version x86 et en version PowerPC, et les deux doivent donner exactement le même résultat. Il faut les fichiers du jeu et quelques paquets de plus :

```
sudo apt install gcc-i686-linux-gnu g++-i686-linux-gnu gcc-powerpc-linux-gnu g++-powerpc-linux-gnu qemu-user
port/tests/run_tests.sh     # calculs 3D, son, quatre parties, sauvegardes
port/tests/trace_all.sh     # 74 scénarios, environ 5 minutes ; après run_tests.sh
port/tests/gpu.sh           # sommets envoyés à la puce graphique
port/tests/video.sh         # vidéos
```

## Licences et crédits

- REDRIVER2 et PsyCross : licence MIT ([LICENSE](LICENSE), `src_rebuild/PsyCross/LICENSE`). Merci à SoapyMan, Fireboyd78 et à tous leurs contributeurs.
- Une partie de `port/` (rendu, son, vidéo, système) reprend du code de [ctr360](https://github.com/dougieprishpreed/ctr360), sous **GPL-3.0** ([port/LICENSE](port/LICENSE)). Le `default.xex` est donc sous GPL-3.0 : toute diffusion doit être accompagnée de ses sources.
- [xSDK](https://github.com/xenosworks/xsdk) et [vulkan4xenon](https://github.com/xenosworks/vulkan4xenon) : licence MIT.

*Driver 2* et ses fichiers appartiennent à leurs ayants droit. Ce projet n'est lié ni à eux, ni à Sony, ni à Microsoft.
