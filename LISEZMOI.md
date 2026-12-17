# Damascus Widener

Élargisseur stéréo, VST3/CLAP Windows et Linux, LV2 Linux, GPL 3. Algorithme : le **Width de Thumpsten**
(`../thumpsten_vst3/plugin/KickEngine.hpp`, `setupWidth`, `widen`), appliqué au milieu d'une entrée stéréo.
Demande de l'utilisateur du 2026-12-16 (« greffon autonome d'ajout de stéréo avec l'algo de Thumpsten »).
Nom choisi par l'utilisateur le même jour (d'abord Mica, provisoire ; Dichroic proposé ; acier damassé : couches
forgées ensemble, motifs ondulés comme la courbe de réponse) ; aucun greffon audio de ce nom trouvé (une recherche web).

## Principe

- m = (L + R) / 2, s = (L − R) / 2 ; a = passe-tout(passe-haut(m)) ; côté = s + g·a, g = WIDTH / 100 / √2
  (loi de Thumpsten, 0 à 0,707) ; e = INPUT WIDTH / 100 ; B = INPUT MONO BASS (passe-haut de Butterworth
  12 dB/octave, loi du Mono bass de Tinplate, 20 Hz-20 kHz, au plus 0,45 fs) **sur le côté de l'entrée seulement** :
  côté = B(e·s) + g·a ; L' = m + côté, R' = m − côté.
  **1.1.0** (demandes de l'utilisateur du 2026-12-17) : en 1.0.0, MONO BASS filtrait tout le côté et s'arrêtait à
  500 Hz, INPUT WIDTH n'existait pas. But : un grave
  large qui tient en club (subwoofers sur la somme mono) : retirer le grave stéréo de l'entrée, qui s'y perd, et
  rendre de la largeur par le côté ajouté, qui disparaît dans la somme mono sans rien lui retirer (ABOVE plus bas
  qu'INPUT MONO BASS). Écarté : ne pas filtrer le côté ajouté seulement si ABOVE < MONO BASS (saut au croisement).
  INPUT WIDTH à 0 = entrée mono exacte ; MONO BASS à 20 kHz laisse un peu de côté au-dessus (choix de
  l'utilisateur : pas de position « ALL »). **Ordre des paramètres changé** (aucun projet n'employait la 1.0.0,
  décision) : `input_width`, `input_mono_bass` (symbole renommé), `width`, `above`, `output`, `mono_check`, Bypass.
- **Somme mono inchangée** (L' + R' = L + R), quels que soient les réglages : rien ne s'annule en mono.
- Passe-haut : deux RBJ à ABOVE, Q 1/√2 (24 dB/octave) ; passe-tout : 12 RBJ, Q 2, de 238 Hz à 10,8 kHz
  (deux tours de phase par octave), comme Thumpsten. Le grave sous ABOVE reste tel qu'il arrive.
- Entrée mono (L = R) et réglages fixes : sortie identique au bit à `widen()` de Thumpsten à la même
  fréquence d'échantillonnage (options strictes ; à l'arrondi près sous `-ffast-math`, les options du greffon).
  Identité avec Thumpsten vraie aussi quel que soit INPUT MONO BASS (côté de l'entrée nul).
  WIDTH 0, INPUT WIDTH 100 % et INPUT MONO BASS coupé : la sortie est l'entrée, au bit ; INPUT WIDTH 0 et WIDTH 0 :
  L' = R' = (L + R)/2 au bit.
- Changements : gains des côtés (entrée et ajouté) et OUTPUT en rampe de 20 ms, MONO et Bypass en fondu de 10 ms, ABOVE et INPUT MONO
  BASS glissent en fréquence logarithmique (20 ms, coefficients tous les 16 échantillons, états gardés).
- Pas de latence. Le côté ajouté peut faire dépasser 0 dBFS sur un canal (rendu de la boucle à 0 dBFS :
  +3,2 dBFS à WIDTH 100 %) : OUTPUT est là pour ça.

## Réglages

| Paramètre | Plage | Défaut |
|---|---|---|
| `input_width` INPUT WIDTH | 0 (mono)-100 % | 100 % |
| `input_mono_bass` INPUT MONO BASS | 20 (coupé)-20 000 Hz (log) | coupé |
| `width` WIDTH | 0-100 % (0 = coupé) | 50 % |
| `above` ABOVE | 100-2000 Hz (log) | 300 Hz (bornes et défaut de Thumpsten) |
| `output` OUTPUT | −24 à +12 dB | 0 dB |
| `mono_check` MONO | écoute de la somme mono sur les deux canaux | coupé |
| `side_check` SIDE | écoute du côté (L − R)/2 sur les deux canaux (1.1.0) ; MONO et SIDE s'excluent dans l'interface, SIDE l'emporte si l'automation met les deux | coupé |
| Bypass | désignation de l'hôte | |
| Sorties | `meter_in`, `meter_l`, `meter_r` (crêtes, chute 1/e en 250 ms), `correlation` (−1..1, 300 ms, 0 sous −90 dB) | |

Préréglages d'usine (programmes DPF) : Default, Subtle (25 %, 500 Hz), Wide (100 %, 200 Hz), Highs only
(100 %, 1,5 kHz), Wide, mono bass (100 %, 300 Hz, 120 Hz), Mono bass only (0 %, 150 Hz), **Club bass** (50 %, 100 Hz, 150 Hz ; 1.1.0) ; tous à INPUT WIDTH
100 %. MID = MONO (milieu (L + R)/2) : pas de bouton MID (choix proposé : garder le nom MONO). **Pas réglés à l'oreille.**

## Interface

900 × 440, redimensionnable (rapport gardé), styles de Tinplate (boutons, panneaux, bulles) ; thèmes ETCHED
(sombre : lame damassée attaquée à l'acide, couleurs de revenu de l'acier, bronze et violet) | POLISHED (clair), préférence de l'utilisateur (`DamascusPrefs.hpp`,
`~/.config/damascus/damascus.conf`, `%APPDATA%\Damascus\damascus.conf`). À gauche, 1 INPUT (WIDTH, MONO BASS) au-dessus
de 2 WIDEN (WIDTH, ABOVE), **tous les boutons de la même taille** (demande de l'utilisateur, 1.1.0) → 3 RESPONSE
(pour une entrée mono : niveaux de gauche et de droite, côté en aplat, somme mono à 0 dB, ABOVE et INPUT MONO BASS en
pointillé (INPUT sans effet sur ces courbes) ; calculés à partir des filtres de `WidenCore.hpp` à la fréquence de l'hôte) → 4 OUTPUT (OUTPUT, MONO, SIDE,
vu-mètres IN, L, R, corrélation). Préréglages : flèches ou molette sur la boîte (« * » si modifié) ; un clic ouvre la
liste déroulante (FACTORY, USER, « Save current settings... », croix de suppression en deux clics) ; **préréglages de
l'utilisateur, A | B (état DPF `ab`), RANDOM** repris de Tinplate (1.1.0, décision de l'utilisateur du 2026-12-17 ;
RANDOM tire INPUT WIDTH, INPUT MONO BASS, WIDTH, ABOVE sur la course des boutons, OUTPUT gardé ; non essayés à la
souris). Démonstration de la liste : `-DDAMASCUS_UI_DEMO_MENU=<ligne survolée>`.
**3 RESPONSE | SCOPE** (1.1.0, accord de l'utilisateur) : onglets en haut à droite de la section, vue enregistrée
avec le projet (état DPF `view`, interface seule). SCOPE = vectorscope de la sortie (milieu en haut, côté en
travers, 40 ms, 30 images/s, gain automatique 0 à +24 dB, points effacés après 0,25 s sans audio). Données :
`plugin/ScopeBuffer.hpp` (anneau de 8192 trames en atomiques relâchés, 64 Ko par instance), rempli par `run()`
**seulement quand SCOPE est affiché** (`setActive` par l'interface ; demande de l'utilisateur : rien à la charge du
son sinon), lu par l'**accès direct de DPF** (`DISTRHO_PLUGIN_WANT_DIRECT_ACCESS`, `dynamic_cast` du pointeur du
greffon vers `ScopeSource`) ; d'où le **LV2 en un seul binaire** (`lv2` au lieu de `lv2_sep` : `damascus_widener.so`,
l'interface demande `instance-access` à l'hôte). Démonstration : `-DDAMASCUS_UI_DEMO_SCOPE=1` (bruit élargi). Boutons :
glisser (Maj = fin), molette, double-clic ou Ctrl+clic = défaut, clic droit = saisie (point ou virgule).
Captures : `doc/captures/etched.png` (Default), `doc/captures/polished.png` (Wide, mono bass).
**Fond en acier damassé** (demande de l'utilisateur, « très chouette ») : `plugin/DamascusPattern.hpp`, motif calculé
(strates repliées et tordues : deux sinus lents et un bruit fractal déformé, épaisseurs inégales, bande claire,
soudure sombre, grain ; graine fixe), mis en image à l'ouverture de la fenêtre, au changement de thème et quand la
fenêtre dépasse la finesse de l'image (1, 1,5 ou 2 pixels par unité) ; vu plein autour des panneaux, à travers
l'en-tête (opacité 0,72 | 0,70), faiblement dans les panneaux (0,10 | 0,16). Calcul (`-O3 -ffast-math`, un cœur) :
171 ms à 900 × 440, 244 ms à 1,5×, 431 ms à 2× (une mesure) : petit délai à l'ouverture et au changement de thème.
Aperçu hors greffon : `build/pattern_preview out.ppm [échelle [couleurs]]`.

## Fichiers

| Fichier | Rôle |
|---|---|
| `plugin/WidenCore.hpp` | le DSP sans DPF (greffon, tests, rendu) ; tout est décrit en tête |
| `plugin/DamascusParams.hpp` | paramètres, plages, préréglages d'usine |
| `plugin/DamascusPlugin.cpp` | greffon DPF (vu-mètres, programmes, Bypass) |
| `plugin/DamascusUI.cpp`, `plugin/DamascusPrefs.hpp` | interface NanoVG ; thème (préférences de Tinplate renommées) |
| `tests/test_dsp.cpp` | 148 contrôles : identité au bit avec Thumpsten (3 fréquences × 5 WIDTH × 4 ABOVE × INPUT MONO BASS coupé ou à 500 Hz), identité à WIDTH 0, Bypass, somme mono gardée avec des réglages qui bougent (≤ 2e-7), grave au centre (< −60 dB à 50 Hz), côté à 3 kHz = 0,707, INPUT MONO BASS (côté à 30 Hz < −20 dB, milieu au bit ; côté ajouté inchangé, ≤ 1e-6, test qui échoue sur la 1.0.0), INPUT WIDTH (0 : somme mono au bit ; 50 : côté moitié ; 0 et WIDTH 100 : somme mono élargie), vu-mètres et corrélation, MONO, SIDE (seul et avec MONO), stabilité de 22 à 192 kHz, glissement d'ABOVE |
| `plugin/DamascusPattern.hpp`, `tools/pattern_preview.cpp` | motif d'acier damassé du fond ; son aperçu en PPM |
| `plugin/ScopeBuffer.hpp` | dernières trames de la sortie pour SCOPE (anneau sans verrou, actif seulement si SCOPE est affiché) |
| `plugin/DamascusUserPresets.hpp` | préréglages de l'utilisateur : `presets/<nom>.preset` à côté de `damascus.conf` (celui de Tinplate renommé) |
| `tests/test_prefs.cpp` | thème (celui de Tinplate renommé) |
| `tests/test_user_presets.cpp` | préréglages de l'utilisateur (celui de Tinplate adapté ; lancé par `build.sh` dans un dossier personnel vide) |
| `tools/render.cpp` | `build/render [-i %] [-b Hz] [-w %] [-a Hz] [-o dB] [-m] in.wav out.wav` |
| `tools/ecoute.sh`, `tools/boucle.py` | rendus d'écoute `build/ecoute/` (boucle synthétique ; kick de Thumpsten, pluck et lead secs pris dans `../spectrolite_vst3/build/ecoute/` s'ils y sont) |
| `tools/validate_vst3.sh` | validateur VST3 (validateurs déjà construits dans `../noise_padifier_vst3/build/vst3val` : repris tels quels, leur cache CMake date de l'ancien chemin) |
| `tools/capture_ui.sh`, `tools/demo_build.sh` | capture de la version autonome sous Wine (900 × 440) ; version autonome de démonstration |
| `build.sh` | tests (stricts puis options de DPF), rendu, greffons Windows et Linux ; installateur si `installer/damascus.nsi` existe |
| `dpf/`, `patches/` | DPF copié de Tinplate (même révision `4238e1c`, même correctif VST3) |

## État (2026-12-17)

- **1.1.0 publiée (2026-12-17)**, commit `202a808`, étiquette `v1.1.0`, release `v1.1.0` déposée à la main par
  l'utilisateur (l'API de GitHub rendait une erreur 500 à la création, même pour un brouillon), release `v1.0.0`
  retirée, étiquette gardée ; aperçu social téléversé : INPUT MONO BASS sur le côté de l'entrée seulement
  et jusqu'à 20 kHz, INPUT WIDTH, cadres INPUT et WIDEN, boutons de même taille, ordre des paramètres, bouton
  SIDE, préréglage Club bass, préréglages de l'utilisateur, A | B, RANDOM, onglet SCOPE ; tests 148/148 (+ préréglages de
  l'utilisateur) stricts et `-ffast-math`, manuels FR/EN (6 pages : sections, schéma, formules, conseils « club » et
  « stéréo douteux »), README, captures refaites, numéro 1.1.0 partout. Installateur essayé sous Wine (préfixe neuf `build/wine_inst110` : VST3, CLAP, manuels identiques, 2
  raccourcis, `DisplayVersion` 1.1.0, désinstalleur qui retire tout) ; archives `build/release/1.1.0/`, notes
  `build/release/notes-1.1.0.md`. Restent : écoute, essai à la souris dans un vrai hôte (liste, A | B, SCOPE avec
  de l'audio), installateur sur un vrai Windows.
- Fait : DSP, tests 82/82 (stricts et `-ffast-math`), greffons VST3/CLAP Windows et Linux, LV2 Linux
  (construits sans avertissement), validateur VST3 47/47 Linux et Windows (assertion `outparamsptr` de DPF
  affichée, sans échec, comme les autres greffons), interface et captures, rendus d'écoute `build/ecoute/`
  (`<source>_0_source` … `_4_width100_mono` ; corrélation des fins de rendu affichée par `render`).
- **Version 1.0.0** (`getVersion`, `VERSION` de l'installateur, `\author` des manuels, README).
- **Logo** `doc/logo/` (SVG, PNG 512, 256, 64) par `../logos/faire_logos.py` (fonction `damascus`), en tête du
  `README.md`.
- **Manuels** `doc/manual.tex` (anglais), `doc/manuel.tex` (français), 5 pages, PDF suivis (`pdflatex` ×3,
  sans avertissement ; captures `doc/captures/`, schéma TikZ).
- **Installateur** `installer/damascus.nsi` (celui de Spectrolite : VST3 obligatoire, CLAP et manuels au choix,
  raccourcis, désinstalleur, clé `DamascusWidener`) → `bin/Damascus-Widener-1.0.0-setup.exe` ; essayé sous Wine
  (préfixe neuf `build/wine_inst100`) : `/S` installe VST3, CLAP, manuels identiques à `bin/` et `doc/`,
  2 raccourcis, `DisplayVersion` 1.0.0 ; `uninstall.exe /S` retire tout.
- `README.md` anglais, `THIRD_PARTY_LICENSES.txt` (celui de Spectrolite sans pffft), `.gitignore` (celui de
  Spectrolite, accord de l'utilisateur).
- **Dépôt git** (`master`) et **dépôt GitHub public `tterraz-vibe-audio/damascus_widener`** (`origin`) ;
  **release `v1.0.0`** (décisions de l'utilisateur du 2026-12-16 : public, manuels courts FR et EN).
  **Tout changement livré demande un nouveau numéro** ; seule la dernière release est gardée (règle des
  autres greffons).
- Release 1.0.0 publiée le 2026-12-16 (commit `43942e3`, étiquette annotée `v1.0.0`, fichiers dans
  `build/release/1.0.0/`, notes `build/release/notes-1.0.0.md`) ; topics ; ligne sur la page de l'organisation
  (`7e1c3d7`, inchangée à la 1.1.0) ; aperçu social `../logos/apercu_social/damascus_widener.png` téléversé.
- Non fait : écoute, essai dans un vrai hôte (souris, saisie, redimensionnement), préréglages à l'oreille,
  installateur sur un vrai Windows.

## Pour reprendre

- Construire : `taskset -c 0-6 ./build.sh` (manuels compilés avant : l'installateur les prend) ; écoute :
  `CPUS=0-6 tools/ecoute.sh` ; validateur : `tools/validate_vst3.sh ../noise_padifier_vst3/build/vst3val [windows]`.
- Captures : `tools/demo_build.sh <x> "-DDAMASCUS_UI_DEMO=<zone> -DDAMASCUS_UI_DEMO_THEME=<0|1> [-DDAMASCUS_UI_DEMO_PRESET=<n>]"`
  puis `tools/capture_ui.sh build/demo-<x>/bin/damascus_widener.exe OUT.png` (zones : −1 aucune, 0-3 boutons, 100 +
  indice de `kZones`). **Effacer `build-demo-<x>/` avant de changer les drapeaux** : `make` ne suit pas
  `CXXFLAGS`. Captures de la 1.0.0 : thème 0 sans préréglage, thème 1 préréglage 4.
- Release (procédure de Spectrolite) : numéro partout, manuels recompilés, `./build.sh` complet, validateur,
  installateur sous Wine (préfixe neuf), archives dans `build/release/<V>/` (installateur,
  `Damascus-Widener-<V>-windows.zip` (VST3, CLAP), `Damascus-Widener-<V>-linux-x86_64.tar.gz` (VST3, CLAP, LV2),
  chacun avec `COPYING`, `THIRD_PARTY_LICENSES.txt` et les deux manuels ; manuels seuls), notes
  `build/release/notes-<V>.md`, étiquette `v<V>`, `/usr/bin/gh release create`, ancienne release retirée
  (étiquette gardée). Si `gh release create` rend une erreur 500 (cas de la 1.1.0), donner la procédure à
  l'utilisateur, qui dépose la release à la main sur la page `releases/new`.
- Projets enregistrés avec la 1.0.0 : réglages mal relus (paramètres réordonnés et renommés à la 1.1.0, accepté :
  aucun projet ne l'employait). LV2 : un seul binaire depuis la 1.1.0 (`lv2`, plus `lv2_sep`), interface qui demande
  `instance-access` (accès direct du SCOPE).
- Question ouverte : bouton MONO renommé MID ? (proposé par l'utilisateur ; MID = MONO ici, nom gardé, sans
  réponse).
- Pistes proposées, sans décision : WIDTH au-delà de 100 % (g ≥ 1 : creux complets sur un canal), nombre et
  étendue des passe-tout réglables, INPUT WIDTH au-delà de 100 % (garde la somme mono ; corrélation négative
  possible), garde-fou de marge (OUTPUT compensé ou écrêteur doux), largeur réduite si la corrélation tombe
  (session du 2026-12-17).
