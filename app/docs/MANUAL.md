# Sebastian — manuel

Sebastian transforme le FM-1 en polysynthé hybride binaural. Chaque voix est jouée par deux moteurs, un par
oreille, légèrement désaccordés, filtrés et modulés différemment : le son est stéréo à la source, sans effet.

![La page PERFORM](img/screen.png "La page PERFORM")

## Au démarrage

Un trait ambre s'ouvre, le nom monte, l'éditeur s'inscrit puis le numéro de ton unité ; Sebastian est prêt en moins
de trois secondes. N'importe quelle touche, bouton ou encodeur passe directement au panneau.

## L'écran

- **En haut** : le numéro du son (F01 à F20 pour l'usine, U01 à U64 pour les tiens), son nom, une étoile quand tu
  l'as modifié, le nombre de voix qui jouent, et le tempo quand l'arpégiateur ou le séquenceur tourne.
- **Les onglets** : PERF, OSC, FILT, ENV, LFO, VOICE, FX, ARP. L'onglet actif est souligné.
- **La ligne active** : son titre, sa position (« 2/5 ») et ses quatre réglages, tenus par K1 à K4.
- **En dessous**, les autres lignes de la page, en petit, avec leurs valeurs.
- **En bas** : l'octave du clavier, le mode de voix (POLY, MONO, UNI) et BIN si le binaural est actif, et la charge
  du processeur.

## Les commandes

| Commande | Rôle |
| --- | --- |
| HOME, SEL, EDIT, ENV, LFO, GLO, FX | les pages PERF, OSC, FILT, ENV, LFO, VOICE, FX ; le bouton de la page affichée passe à sa ligne suivante |
| K1 à K4 | les quatre réglages de la ligne ; tourner vite va plus loin |
| SELECT | la ligne de la page |
| ALGORITHM | la forme d'onde du DDS 1, depuis n'importe quelle page |
| PRESET | le son : F01 à F20, puis U01 à U64 |
| SAVE | enregistrer : PRESET choisit l'emplacement U01 à U64, SAVE à nouveau écrit ; un bouton de page annule |
| ARP | l'arpégiateur en marche ou arrêté, et sa page |
| SEQ | la page du séquenceur ; à nouveau sur cette page : l'enregistrement pas à pas |
| PLAY | le séquenceur joue ou s'arrête ; tenu une seconde : HOLD (les notes, ou l'arpège, restent) |
| OCT− / OCT+ | l'octave du clavier (de −2 à +2) |
| REC | sur une ligne CHORD : apprendre ton accord ; tenu une seconde : Bluetooth MIDI en marche ou arrêté |
| MASTER | le volume |

Le clavier est sensible à la vélocité ; appuyer plus fort sur une touche tenue ajoute du vibrato.

## Les pages

| Page | Lignes |
| --- | --- |
| PERF | PERFORM (cutoff, résonance, enveloppe du filtre, désaccord Super) ; SPACE (désaccord binaural, dérive, chorus, mix du délai) ; SHAPE (attaque et relâchement du VCA, vitesse et profondeur du LFO 1 vers le filtre) ; CHORD (accord, strum, binaural) |
| OSC | DDS 1 ; SUPER / RING ; DDS 2 ; DDS 2 MOD (largeur d'impulsion, sync, niveau, modulation croisée) ; PITCH ENV |
| FILT | HPF / LADDER ; TRACKING (suivi de clavier, saturation, vélocité) |
| ENV | ENV 1 - VCF ; ENV 2 - VCA ; VELOCITY |
| LFO | LFO 1 ; LFO 1 MORE (délai, fondu, PW, synchro clavier) ; LFO 2 ; LFO 2 MORE |
| VOICE | BINAURAL (marche, désaccord, décalage de filtre, phase du LFO entre les oreilles) ; VOICING (mode, désaccord d'unisson, glide, dérive) ; SYSTEM (amplitude du pitch bend, thème DARK / LIGHT, processeur 360 / 396 MHz) |
| FX | DRIVE / CHORUS (avec le volume du son) ; DELAY (temps jusqu'à 600 ms, réinjection, tonalité, ping-pong) |
| ARP | ARPEGGIATOR (marche, mode, division, octaves) ; GATE / CLOCK (durée des notes, tempo, synchro) ; SEQUENCER (longueur, division, durée, swing) ; CHORD |

![La ligne CHORD de RBATTY](img/screen-osc.png "CHORD") ![Le séquenceur](img/screen-voice.png "SEQ")

## Les sons d'usine

| | | |
| --- | --- | --- |
| F01 RBATTY | pad lent, accord VANGEL 2 arpégé (UP-DN, croches) | F11 BINAURAL PAD |
| F02 RACHAEL | pad lumineux et doux, accord ADD9 | F12 SUPER LEAD |
| F03 GAFF | lead qui dérive, vibrato opposé dans chaque oreille | F13 LADDER BASS |
| F04 PRIS | lead sombre, vibrato tardif, glide | F14 VOWEL KEYS |
| F05 TYRELL | basse lead arpégée, mineur sur deux octaves | F15 SYNC SCREAM |
| F06 KOWALSKI | basse courte arpégée, fondamentale et octave | F16 GLASS BELLS |
| F07 CHEW | effet glacé et cristallin, accord SUS2 | F17 X-MOD METAL |
| F08 BRADBURY | ton preset, accord VANGELIS | F18 ORGAN BARS |
| F09 BRASS 80 | cuivre en accord SUS4 | F19 DRIFT SEQ |
| F10 RAINFALL | verre en quintes et octaves | F20 INIT |

## Accords

Chaque son a son accord (ligne CHORD de PERF ou d'ARP) : une touche le joue, transposé. Voicings OCT, 5TH, OCT+5,
SUS2, SUS4, MAJ, MIN, MAJ7, MIN7, MIN9, ADD9, VANGELIS, un voicing ouvert sur deux octaves (fondamentale, quinte,
neuvième, dixième, douzième), et VANGEL 2, plus doux (fondamentale, quinte, octave, dixième, treizième : une sixte
majeure ouverte) ; STRUM décale les notes de 0 à 100 ms. Ton propre accord : REC sur la ligne CHORD, joue
l'accord (jusqu'à six notes), relâche ; il est gardé à partir de sa note la plus grave, sous le nom USER. SAVE le
garde avec le son. L'arpégiateur arpège l'accord ; un pas d'une seule note du séquenceur le joue.

Le binaural reste actif (BINAURAL sur la même ligne, à couper toi-même) : 6 voix, donc un accord de cinq notes à la
fois ; le relâchement du précédent cède sa place. Sans binaural, 12 voix : les accords se chevauchent.

## Arpégiateur

ARP l'allume ; joue un accord. Un son peut avoir son propre arpège (RBATTY, TYRELL, KOWALSKI) : il le rappelle quand tu le
choisis, et SAVE garde l'arpège en cours avec ton son. Modes UP, DOWN, UP-DN, RANDOM et ORDER (l'ordre où tu as joué), divisions de 1/4 à
1/32 (triolets compris), sur une à quatre octaves. Avec HOLD (PLAY tenu), l'arpège continue touches relâchées ; un
nouvel accord le remplace.

## Séquenceur

16 pas, une note ou un accord de quatre notes par pas. SEQ ouvre sa page ; SEQ à nouveau enregistre : joue une note
ou un accord, relâche, c'est le pas suivant ; PLAY ajoute un silence ; SEQ termine. PLAY lance et arrête la lecture ;
pendant qu'elle joue, une touche transpose la séquence. Le pas courant s'allume sur les touches blanches. La séquence,
le tempo et les réglages de l'arpégiateur sont enregistrés avec SAVE.

## Horloge

TEMPO de 40 à 240 BPM. SYNC AUTO suit l'horloge MIDI dès qu'elle arrive (Ableton Live, un KeyStep), avec ses
messages Start et Stop, et revient au tempo interne quand elle s'arrête ; INT l'ignore ; MIDI ne suit qu'elle.

## Thème et processeur

VOICE, ligne SYSTEM : THEME DARK (noir, typographie blanche, accent ambre) ou LIGHT (la façade du plugin). CPU
360 MHz ou 396 MHz, appliqué au prochain démarrage : 396 MHz donne environ 10 % de marge en plus, mais dépasse la
fréquence garantie par le fabricant de la puce ; si le FM-1 ne démarre pas correctement, il repart de lui-même à
360 MHz.

## Voix et processeur

Binaural actif : 6 voix, chacune sur deux moteurs. Binaural coupé : 12 voix mono. Les deux cœurs du FM-1 se
partagent les voix. Une voix reprise alors qu'elle sonne encore s'éteint en 2 ms avant sa nouvelle note : pas de
clic au changement d'accord. Si un bloc audio arrive en retard (un craquement), Sebastian retire une voix aussitôt
et la rend quand tout est calme depuis 8 secondes ; le pied de page affiche alors « X » et le nombre de blocs
en retard depuis le démarrage, en ambre pendant trois secondes.

## Sauvegarde

SAVE enregistre le son en cours dans un des 16 emplacements utilisateur, et Sebastian redémarre ensuite sur ce son.
Rien n'est écrit en mémoire flash sans que tu appuies sur SAVE : une écriture pendant le jeu pourrait interrompre le
son un instant.

## MIDI

Entrées USB, TRS et Bluetooth, sur tous les canaux : notes, pitch bend, molette de modulation (CC 1, vibrato),
sustain (CC 64), All Sound Off (CC 120) et All Notes Off (CC 123). Le clavier du FM-1 sort en USB et Bluetooth.

## Revenir au firmware d'origine

L'installateur web propose de remettre le firmware V15 de M-VAVE. Garde aussi une copie du fichier officiel
(`FM-1.fwsc`, sur m-vave.com/download).
