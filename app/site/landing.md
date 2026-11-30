# SEBASTIAN

**Bradbury Apartments Instruments** — un polysynthé hybride binaural pour le M-VAVE FM-1.

Six voix stéréo (douze moteurs), chacune jouée par deux moteurs légèrement différents à gauche et à droite.
DDS 1 à tables d'onde sans repliement, avec une pile Super de sept oscillateurs ; DDS 2 PolyBLEP avec sync,
modulation croisée et en anneau ; filtre passe-haut et ladder 24 dB saturé ; deux enveloppes, deux LFO, dérive
analogique, Poly / Mono / Unisson ; drive, chorus I / II et délai stéréo ; arpégiateur, séquenceur 16 pas, accords par son et horloge MIDI.
Le même moteur que le plugin Sebastian.

![Sebastian sur l'écran du FM-1 : la page PERFORM, CUTOFF, RESO, ENV AMT et S.DETUNE](manual/img/screen.png "Sebastian sur le FM-1")

Version {{VERSION}}. Tu l'installes à tes risques ; l'installateur sait remettre le firmware d'origine de M-VAVE.

- [L'essayer dans le navigateur](emu/), avec le son : c'est le même code que sur le FM-1.
- [Installer](install/) depuis Chrome ou Edge, le FM-1 branché en USB.
- Le [Manuel](manual/) : les pages, les commandes, les presets, le MIDI ; l'[aide-mémoire](cheat/) d'une page (en anglais, à imprimer).
- [Télécharger {{PKG}}](firmware/{{PKG}}) pour l'installateur en ligne de commande :
  `python3 base/tools/fm1_install.py {{PKG}}`.
- Le [Code source](https://github.com/Choom-engineering/JFM-SEBASTIAN), construit sur fm1-base et felucca-bsp
  (MPL-2.0), issus de Felucca de Leo Kuroshita, Hügelton Instruments.

M-VAVE et FM-1 sont des marques de leurs propriétaires. Sebastian n'est pas affilié à M-VAVE.
