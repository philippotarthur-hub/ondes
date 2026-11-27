# Ondes — Strangelove

Instrument virtuel (VST3, Audio Unit, application autonome) d'après les ondes musicales à ruban des années 1930. Tout le son est synthétisé, sans échantillons.

- **Tiroir des timbres** : Onde, Creux, Gambe, Nasillard, Octaviant (8), Souffle, à mélanger comme sur l'instrument, plus un Feutre (filtre).
- **Touche d'intensité** jouée à la vélocité : un toucher fort donne une attaque nette, un toucher doux donne un crescendo de la main gauche.
- **Ruban** : instrument monophonique. En mode Ruban, les notes liées glissent ; avec la **pédale de sustain**, la touche reste enfoncée et chaque nouvelle note glisse depuis la précédente. Le vibrato vient tout seul après l'attaque, comme un doigt qui oscille ; la molette ajoute du vibrato (ou sert de touche d'intensité si Molette = Touche).
- **Ruban à l'écran** : la bague se joue à la souris (horizontal = hauteur, vertical = intensité).
- **Diffuseurs** : D1 Principal (haut-parleur), D2 Résonance (ressorts), D3 Métallique (gong), D4 Palme (douze cordes sympathiques), à mélanger.
- **Détournement** : accord de la Palme (chromatique, majeur, mineur, pentatonique, spectral, unisson) et racine, tenue des cordes, taille du gong.

Contrôle MIDI : vélocité = touche, CC64 = touche tenue, pitch bend = ruban fin (Courbure), CC1 = vibrato ou touche, CC11/CC2 = expression, aftertouch = vibrato en plus.

## Obtenir les installateurs

Chaque envoi sur `main` lance la compilation sur GitHub (onglet **Actions**). Les installateurs se téléchargent en bas de la page du run :

- `Ondes-macOS` → `.pkg` (Mac Intel et Apple Silicon)
- `Ondes-Windows` → `.exe` (Windows 64 bits)

Une Release GitHub `v0.1.0` est aussi créée avec les deux fichiers.

## Installation

**Mac** : le paquet n'est pas signé par un compte développeur Apple. Clic droit sur le `.pkg` → **Ouvrir**, ou Réglages Système → Confidentialité et sécurité → **Ouvrir quand même**.

**Windows** : si SmartScreen bloque, **Informations complémentaires** → **Exécuter quand même**.

## Écouter le moteur sans DAW

```bash
cd tools && g++ -O2 -std=c++17 -I../Source render.cpp -o render && mkdir -p out && ./render out/
```

Produit des phrases de démonstration en WAV (timbres, ruban, diffuseurs, détournements, clavier).

## Compiler soi-même

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Ondes_All
```

## Licence JUCE

JUCE est sous double licence (AGPLv3 ou commerciale). Pour vendre le plugin sans publier le code, il faut une licence JUCE adaptée : vérifier les conditions actuelles sur juce.com.
