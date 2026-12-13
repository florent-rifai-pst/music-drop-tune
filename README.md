# Drop Tune — VST3 de « drop tuning » (Windows, Cubase 12)

Descend (ou monte) la hauteur d'un signal entrant de -12 à +12 demi-tons, **de façon polyphonique** (accords OK), avec une faible latence — dans l'esprit d'une pédale Digitech Drop.

## Paramètres (+ accordeur : voir plus bas)
| Paramètre | Rôle |
|---|---|
| Tonalité (demi-tons) | -12 … +12, défaut -2 (Drop D). L'interface affiche l'accordage résultant (E A D G B E décalé). |
| Fin (cents) | ±50 cents |
| Mix | 100 % = signal décalé seul (comme la pédale). En dessous : mélange avec le signal d'origine, aligné en temps. |
| Grain | Court 25 ms (plus réactif), Moyen 40 ms, Long 60 ms (plus lisse sur les accords) |
| Bypass | Bypass de l'hôte, compensé en latence |

La latence (≈ 16–25 ms selon réglage) est annoncée à Cubase, qui la compense automatiquement (PDC) en lecture/mixage. **En jeu en direct, utilise « Constrain Delay Compensation » ou, mieux, joue avec un petit buffer et vérifie la latence totale** : 16–25 ms ajoutés au buffer de l'interface audio sont perceptibles pour certains.

## Compiler (Windows)

### Option A — sans rien installer : GitHub Actions
1. Crée un dépôt GitHub (privé OK) et pousse ce dossier.
2. Onglet **Actions → Build Drop Tune (Windows VST3) → Run workflow**.
3. Télécharge l'artefact `DropTune-Windows-VST3` : dossier `Drop Tune.vst3` (+ un exécutable autonome pour tester avec ta carte son).

### Option B — en local
Prérequis : Visual Studio 2022 (charge de travail « Développement Desktop en C++ »), CMake ≥ 3.22, Git.
```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```
Le plugin est généré dans `build\DropTune_artefacts\Release\VST3\Drop Tune.vst3`.

## Installer
Copie le dossier `Drop Tune.vst3` dans `C:\Program Files\Common Files\VST3\`, puis dans Cubase : *Studio → Gestion des plug-ins VST → Rafraîchir*. Il apparaît dans la catégorie Pitch Shift / Fx.

## Fonctionnement technique
`Source/DropShifter.h` (sans dépendance JUCE) : ligne à retard à lecture variable (la hauteur est exactement `2^(demi-tons/12)`, sans détection de fréquence, donc polyphonique) + deux grains en recouvrement, recollés par corrélation sur l'historique pour rester en phase. `test/dsp_test.cpp` mesure la justesse hors JUCE.

## Licences
JUCE 8 (récupéré automatiquement) est sous licence AGPLv3 ou commerciale. Pour un usage personnel c'est sans souci ; pour **distribuer** le plugin, il faut respecter l'AGPL (publier les sources) ou prendre une licence JUCE.

## Accordeur
Bouton **Accordeur** : affiche la note, l'écart en cents et la fréquence du signal **d'entrée** (guitare avant décalage), avec une barre -50/+50 cents (vert à ±5 cents). **La sortie est coupée tant que l'accordeur est actif** (comme sur une pédale). Diapason A4 réglable (415–466 Hz). Détection monophonique (algorithme YIN) : joue les cordes une par une. Test hors JUCE : `test/tuner_test.cpp`.
