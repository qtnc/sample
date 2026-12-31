# Plan : convertir tout ou partie d'une playlist

Étude faite par lecture du code (commit `dce6bd2`). Rien n'a été compilé ni exécuté, et aucun fichier source n'a été modifié. Les points marqués « à confirmer » demandent un essai réel.

**État au 30 décembre 2026 :** la proposition A est réalisée (étapes 1 à 3, menu, textes, correctif AAC), avec une première boîte `ConvertDlg` limitée au format et au dossier. Le bug de libération des modules (3.1) est confirmé et corrigé. Pour la proposition B, la liste à cocher et son filtre rapide sont réalisés (31 décembre 2026) : la liste est partagée avec la fenêtre de playlist (`PlaylistListView`), et seuls les éléments à la fois affichés et cochés sont convertis. Le choix quand un fichier existe déjà et l'accès depuis le menu contextuel de la fenêtre de playlist sont réalisés aussi : la proposition B est complète.

## 1. Verdict

**C'est faisable, avec une difficulté modérée et sans refonte.** Presque toutes les briques existent :

- le décodage de n'importe quel élément de playlist ;
- les encodeurs et leurs boîtes de paramètres ;
- le thread de travail et la fenêtre de progression annulable ;
- un traitement par lot de toute la playlist : « Indexer tout ».

Ordre de grandeur : 250 à 350 lignes nouvelles, surtout une boîte de dialogue, et 60 à 100 lignes modifiées. Les encodeurs, les loaders, les plugins BASS et les formats de playlist ne changent pas.

Le travail n'est pas dans la conversion elle-même. Il est dans ce qu'un enregistrement isolé pouvait ignorer : noms de sortie, fichiers existants, erreurs, annulation globale, libération des ressources.

## 2. Ce qu'on réutilise

- **Conversion d'un fichier** : `App::saveEncode` (`src/app/App.cpp:665`). Elle charge, encode et affiche la progression. À découper en deux.
- **Chargement** : `App::loadFileOrURL(fichier, false, true)`. Il gère déjà MIDI, modules, archives, etc.
- **Encodeurs** : `Encoder::encoders`, `startEncoderFile`, `transformSource`. Aucun changement.
- **Choix du format** : `CastStreamDlg` (`src/app/CastStreamDlg.cpp:26-29` et `82-98`) contient déjà la liste des formats et le bouton « Options du format... ». Même code à reprendre.
- **Paramètres choisis une seule fois** : ils sont mémorisés dans l'objet encodeur, donc valables d'office pour tous les fichiers.
- **Traitement par lot** : `PlaylistWindow::OnIndexAll` (`src/app/PlaylistWindow.cpp:170`) est le modèle à suivre.
- **Liste à cocher** : `wxListView` avec `EnableCheckBoxes()`, déjà utilisée dans les préférences (`src/app/PreferencesDlg.cpp:237`).
- **Dépliage des dossiers, archives et playlists** : `Playlist::load`.

## 3. Pourquoi une simple boucle sur `saveEncode` ne suffit pas

Le worker traite ses tâches une par une. Appeler `saveEncode` pour chaque élément marcherait donc à peu près, mais avec ces défauts.

### 3.1 Libération des modules : le point le plus important

`bassopenmpt` charge en priorité les modules avec `BASS_MusicLoad` (`src/bassopenmpt/bassopenmpt.c:119`). Or `saveEncode` ne libère qu'avec `BASS_StreamFree`, prévu pour les flux et non pour les musiques. « Indexer tout » et « Propriétés » appellent bien `BASS_StreamFree` puis `BASS_MusicFree`.

L'encodeur, lui, est arrêté uniquement par `BASS_ENCODE_AUTOFREE`, c'est-à-dire quand la source est libérée. Conséquence probable, à confirmer : après l'export d'un module, la source reste en mémoire et le fichier de sortie reste ouvert, peut-être incomplet, jusqu'à la fermeture du programme. Sur 200 modules, cela ferait 200 fichiers ouverts. Le format WAV est sans doute épargné, car il passe par un mixeur.

**Correction** : appeler explicitement `BASS_Encode_Stop`, puis `BASS_ChannelFree`, qui accepte les deux types et est déjà déclaré dans `src/common/bass.h:1073`. Le Ctrl+S actuel en profite aussi.

### 3.2 Progression et annulation

- Il y aurait une fenêtre par fichier, et « Annuler » n'arrêterait que le fichier en cours.
- `progressCancelled` est remis à `false` de façon différée (`src/app/MainWindow.cpp:261`). Après une annulation, la conversion suivante peut donc se croire annulée dès le départ.
- `saveEncode` appelle `closeProgress` depuis le worker, alors que l'interface doit être manipulée par le thread principal. Avec un fichier très court, `progressDialog` peut même être encore nul, d'où un plantage possible.

**Correction** : une seule fenêtre pour tout le lot, fermée via `RunEDT` comme dans `OnIndexAll`, et une remise à zéro immédiate du drapeau.

### 3.3 Erreurs silencieuses

Un fichier illisible provoque un simple `return`. Un échec de `startEncoderFile` n'est pas testé du tout. Pour un lot, il faut continuer avec le suivant et afficher un bilan à la fin.

### 3.4 Playlist modifiable pendant la conversion

`saveEncode` garde une référence vers l'élément de playlist (`&item`). La fenêtre de playlist pouvant rester utilisable, vider la liste rendrait cette référence invalide. Il faut travailler sur une **copie** des éléments.

### 3.5 Éléments qui ne sont pas des fichiers audio

- **Dossiers, archives et playlists ajoutés** : ils ne sont dépliés qu'au moment de leur lecture (`App::playAt`, `src/app/App.cpp:610`). Un dossier ajouté mais jamais lu est un seul élément, impossible à convertir tel quel. Il faut le déplier avec une `Playlist` temporaire. Celle-ci est nécessaire, car `M3UFormat::load` écrit à partir de l'indice 0 et abîmerait une liste non vide.
- **Radios web** : leur durée est inconnue ou infinie, donc le lot ne se terminerait jamais. À ignorer et à signaler dans le bilan.

### 3.6 Noms des fichiers de sortie

- Deux sources peuvent donner le même nom : `intro.mid` et `intro.mod`, ou deux `track01` de dossiers différents.
- Convertir un MP3 en MP3 dans le même dossier écraserait la source pendant sa lecture.
- L'encodage des noms est mixte : les fichiers ouverts par la boîte de dialogue passent par `UFN`, le contenu des dossiers et archives est en UTF-8. `UI()` (`src/common/wxWidgets.hpp:40`) sait lire les deux.

**Solution** : encoder vers un nom temporaire simple dans le dossier de destination, puis renommer avec wxWidgets, qui gère Unicode. Un fichier annulé ou raté ne laisse ainsi rien derrière lui et n'écrase rien. L'ouverture des *sources* accentuées reste à tester, elle dépend du code existant.

## 4. Propositions

### Proposition A : minimale

Une commande « Convertir la playlist » : format, dossier, puis conversion de toute la liste.

- Avantage : le moins de code.
- Limite : pas de conversion partielle, ce que tu demandes pourtant.

### Proposition B : boîte de conversion avec liste à cocher (recommandée)

Une boîte « Convertir la liste de lecture » contient, dans l'ordre de tabulation :

1. la liste des éléments, tous cochés au départ, avec la case basculée par Espace ;
2. les boutons « Tout cocher » et « Tout décocher » ;
3. le format et le bouton « Options du format... » ;
4. le dossier de destination et le bouton « Parcourir... » ;
5. si le fichier existe déjà : renommer (par défaut), ignorer ou remplacer ;
6. OK et Annuler.

Depuis la fenêtre de playlist, si un filtre rapide est actif, seuls les éléments affichés sont proposés. Filtrer sur `.mid` puis convertir suffit alors pour ne traiter que les MIDI.

- Avantages : couvre « tout ou partie », ne touche pas au comportement de la fenêtre de playlist, réutilise une liste à cocher déjà présente dans l'application.
- Limite : une boîte de dialogue à écrire.

### Proposition C : sélection multiple dans la fenêtre de playlist

On sélectionne avec Maj et Ctrl, puis on convertit la sélection.

- Avantage : geste habituel sous Windows.
- Limites : la liste est en `wxLC_SINGLE_SEL`, et environ sept fonctions supposent une seule sélection. Surtout, Maj+Haut/Bas et Ctrl+Haut/Bas **déplacent** actuellement les morceaux, alors que ce sont les touches standard de la sélection multiple. Il faudrait changer des raccourcis connus des utilisateurs.

**Je recommande B.** C est la seule variante qui demande de vrais changements dans l'existant, pour un gain faible.

## 5. Étapes de réalisation (proposition B)

### Étape 1 : fiabiliser et découper `saveEncode`

Fichiers : `App.cpp`, `App.hpp`, `MainWindow.cpp`.

- Extraire une fonction sans interface, exécutée dans le worker :

```cpp
enum class EncodeResult { Ok, Cancelled, LoadError, EncodeError, UnknownLength };

EncodeResult encodeFile (PlaylistItem& item, const std::string& file, Encoder& encoder,
    const std::function<bool(double)>& onProgress); // retourne false pour annuler
```

- Tester le chargement, `transformSource` et `startEncoderFile`.
- Lire la durée sur la source **avant** `transformSource`. Pour le WAV, la durée est aujourd'hui demandée au mixeur, qui ne la connaît probablement pas : la progression resterait à 0 % (à confirmer). Comme le mixeur peut changer la fréquence et le nombre de canaux, comparer des secondes et non des octets.
- Pour le lot, refuser les durées inconnues. Le Ctrl+S garde son comportement actuel.
- Arrêter l'encodeur, puis libérer avec `BASS_ChannelFree`, dans tous les cas de sortie.
- Réécrire `saveEncode` par-dessus `encodeFile`, avec une copie de l'élément.
- Corriger l'ouverture et la fermeture de la progression (point 3.2).

Cette étape est utile même sans la suite et peut faire l'objet d'un commit séparé.

### Étape 2 : moteur de lot

Fichiers : `App.cpp`, `App.hpp`.

```cpp
struct ConvertOptions {
    std::shared_ptr<Encoder> encoder;
    wxString outputDir;
    int existingPolicy; // renommer, ignorer, remplacer
};

void convertItems (std::vector<PlaylistItem> items, const ConvertOptions& options);
```

Pour chaque élément :

1. vérifier l'annulation ;
2. si l'élément n'est pas lisible directement, tenter de le déplier et ajouter son contenu au lot, avec une profondeur limitée ;
3. calculer le nom de sortie ;
4. encoder vers le nom temporaire ;
5. renommer en cas de succès, supprimer le temporaire sinon ;
6. noter le résultat et passer au suivant.

Autres points :

- Une seule progression pour le lot, avec un texte du type « Fichier 12 sur 80 : intro.mid ». Le titre n'est mis à jour que si le pourcentage change, pour éviter les annonces répétées des lecteurs d'écran.
- Un drapeau « conversion en cours » refuse un second lot. Sinon, rouvrir les options du format modifierait l'encodeur en pleine conversion.
- Initialiser `Playlist::formats` et `Loader::loaders` dans le thread principal avant de lancer le lot, car leur création à la demande n'est pas protégée entre threads.
- À la fin, un bilan : nombre de réussites, d'ignorés et d'échecs, avec la liste des fichiers concernés.

### Étape 3 : noms de sortie

- Nom de la source sans extension, plus l'extension de l'encodeur. Le nom de fichier est plus fiable que le titre, souvent fantaisiste ou vide dans les modules et les MIDI.
- Pour `archive://...?...`, prendre le nom de l'entrée, sans son chemin.
- Remplacer les caractères interdits par Windows.
- Collision à l'intérieur du lot : toujours numéroter, `intro (2).mp3`, même avec « remplacer ».
- Ne jamais remplacer un fichier source du lot.

### Étape 4 : boîte de dialogue

Nouveaux fichiers : `src/app/ConvertDlg.cpp` et `src/app/ConvertDlg.hpp`. Le makefile les prend automatiquement.

- Reprendre la partie format de `CastStreamDlg`.
- Mémoriser le dernier dossier et le dernier format dans la configuration.
- Refuser OK si rien n'est coché ou si le dossier n'est pas accessible en écriture.

### Étape 5 : accès depuis l'interface

- Menu Fichier, après « Enregistrer sous... » : « Convertir la liste de lecture... ». Raccourci proposé : Ctrl+Maj+E, libre d'après le code et `shortcuts.md`.
- Même commande dans le menu contextuel de la fenêtre de playlist. Attention : les actions y sont liées par leur position, il faut donc l'insérer au même rang dans le menu et dans le tableau `actions`.
- Ajouter `IDM_CONVERTPLAYLIST` dans `constants.h`, les textes en français, anglais et serbe, et compléter `shortcuts.md`.

### Étape 6 : essais

- MIDI avec SoundFont, puis avec instrument VST.
- Modules lus par BASS (mod, xm, it, s3m) et modules lus seulement par OpenMPT.
- Tous les formats de sortie, et en particulier : le fichier est-il complet et déverrouillé **sans fermer 6player** ?
- Fichier de moins d'une seconde, fichier corrompu, fichier texte, URL de radio.
- Dossier ajouté et jamais lu, archive zip.
- Noms accentués, non latins et en double ; MP3 vers MP3 dans le même dossier.
- Annulation au milieu, puis nouvelle conversion immédiate.
- Conversion pendant la lecture, playlist vidée pendant la conversion.
- Lot de plus de 100 fichiers, en surveillant la mémoire.
- Parcours complet au clavier et avec un lecteur d'écran.

## 6. Limites à connaître

- **Réglages d'écoute** : tempo, hauteur, égaliseur, effets et ReplayGain ne sont pas appliqués, comme avec Ctrl+S aujourd'hui.
- **Sous-morceaux** : un fichier NSF, GBS ou HVL peut en contenir plusieurs. Seul celui par défaut est converti, comme aujourd'hui.
- **Fin des MIDI** : la conversion s'arrête à la durée annoncée par BASS. La résonance finale peut être coupée, à vérifier à l'écoute.
- **Tags** : les encodeurs n'en écrivent aucun actuellement.
- **Instrument VST** : une instance supplémentaire est créée pendant la conversion. Certains instruments supportent mal d'être utilisés deux fois en même temps.
- **Un fichier à la fois** : c'est ce que tu demandes, et cela évite les problèmes de concurrence des plugins. « Indexer tout » attendra la fin du lot.

## 7. Extensions possibles, hors première version

- Recopier titre et artiste dans les fichiers produits. `SaveTags` existe déjà, son fonctionnement sur chaque format de sortie reste à vérifier.
- Un fichier par sous-morceau.
- Écrire dans le dossier de chaque source, ou recréer l'arborescence.
- Modèle de nom, par exemple « numéro - titre ».

## 8. Bug voisin à corriger au passage

`src/encoder/EncoderAAC.cpp:37` annonce 3 modes à la liste alors que le tableau `sModes` n'en contient que 2. C'est une lecture hors limites à l'ouverture des options AAC. Il suffit de remplacer 3 par 2.

## 9. Décisions à prendre

1. Proposition A, B ou C ? Je recommande B.
2. Dossier de destination unique pour commencer ? Je recommande oui.
3. Fichier déjà existant : « renommer » par défaut ? Je recommande oui, car rien n'est perdu.
4. Tags et sous-morceaux : plus tard, ou dès la première version ? Je recommande plus tard.
