# Sebastian — manuel

Sebastian transforme le FM-1 en polysynthé hybride binaural. Chaque voix est jouée par deux moteurs, un par
oreille, légèrement désaccordés, filtrés et modulés différemment : le son est stéréo à la source, sans effet.

![La page PERFORM](img/screen.png "La page PERFORM")

## L'écran

- **En haut**, l'afficheur vert : le numéro du son (F01 à F10 pour l'usine, U01 à U16 pour les tiens), son nom,
  une étoile quand tu l'as modifié, et le nombre de voix qui jouent.
- **Les onglets** : PERF, OSC, FILT, ENV, LFO, VOICE, FX. L'onglet actif est souligné en rouge.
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
| PRESET | le son : F01 à F10, puis U01 à U16 |
| SAVE | enregistrer : PRESET choisit l'emplacement U01 à U16, SAVE à nouveau écrit ; un bouton de page annule |
| PLAY | HOLD : les notes restent jusqu'au prochain appui |
| OCT− / OCT+ | l'octave du clavier (de −2 à +2) |
| REC tenu une seconde | Bluetooth MIDI en marche ou arrêté |
| MASTER | le volume |

Le clavier est sensible à la vélocité ; appuyer plus fort sur une touche tenue ajoute du vibrato.

## Les pages

| Page | Lignes |
| --- | --- |
| PERF | PERFORM (cutoff, résonance, enveloppe du filtre, désaccord Super) ; SPACE (désaccord binaural, dérive, chorus, mix du délai) ; SHAPE (attaque et relâchement du VCA, vitesse et profondeur du LFO 1 vers le filtre) |
| OSC | DDS 1 ; SUPER / RING ; DDS 2 ; DDS 2 MOD (largeur d'impulsion, sync, niveau, modulation croisée) ; PITCH ENV |
| FILT | HPF / LADDER ; TRACKING (suivi de clavier, saturation, vélocité) |
| ENV | ENV 1 - VCF ; ENV 2 - VCA ; VELOCITY |
| LFO | LFO 1 ; LFO 1 MORE (délai, fondu, PW, synchro clavier) ; LFO 2 ; LFO 2 MORE |
| VOICE | BINAURAL (marche, désaccord, décalage de filtre, phase du LFO entre les oreilles) ; VOICING (mode, désaccord d'unisson, glide, dérive) ; CONTROL (amplitude du pitch bend) |
| FX | DRIVE / CHORUS (avec le volume du son) ; DELAY (temps jusqu'à 600 ms, réinjection, tonalité, ping-pong) |

![La page OSC, ligne SUPER / RING](img/screen-osc.png "OSC") ![La page VOICE](img/screen-voice.png "VOICE")

## Voix et processeur

Binaural actif : 6 voix, chacune sur deux moteurs. Binaural coupé : 12 voix mono, réparties dans l'espace en
unisson. Les deux cœurs du FM-1 se partagent les voix. Si la charge dépasse 90 % du budget audio, Sebastian
retire une voix (la plus ancienne) plutôt que de craquer, et la rend quand la charge redescend.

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
