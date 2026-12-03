# Changelog

## 0.0.1 — 2026-11-30 — sources
- Configuration UE 5.8 C++, ray tracing, Lumen, VSM, MegaLights, TSR.
- Bootstrap Windows pour générer 3 cartes et un Data Asset dans l'éditeur.
- Prototype FPS à 5 stations, 1 SKU, caisse abstraite, amélioration, HUD et sauvegarde JSON.
- Contrats de conservation des stocks et des centimes, tests portables et test UE écrit.
- Documentation projet, règles d'agent, procédures de qualification, Git LFS.
- Limites : aucun build UE, rendu, PIE, capture, plugin DLSS, commit ni release exécutés dans cet environnement.

## 0.0.2 — 2026-11-30 — sources
- Nouveau niveau `StoreV02` et menu `MainMenuV02` natifs générés par l'éditeur, sans remplacer les anciens niveaux. Rue, façade, portes automatiques, carrelage, zones de travail, éclairages et mobilier assemblé.
- Cinq GLB originaux (3 426 triangles au total), huit PNG, sept WAV. Import Unreal automatisé avec rapport et primitives de secours si GLB manquant.
- Clients animés procéduralement, itinéraire entrée / rayon / file / caisse / sortie, réservation FIFO, impatience, fermeture du magasin et protection contre les doubles ventes.
- Français pour le menu, les stations, les instructions, les notifications et les emballages ; carton transporté visible, monnaie animée, guide et diagnostic F1.
- Barème et format JSON v1 préservés. Réservations et ouverture transitoires. Updateur avec empreintes, sauvegarde, détection des modifications et rollback de copie.
- MSVC 14.44.35207 forcé par défaut dans le bootstrap Windows, réglage qui a fonctionné sur le poste utilisateur.
- Tests locaux : 100 047 assertions économie + 905 565 assertions queue/économie, ASan/UBSan ; 59 800 contrôles géométriques de distances, validation structurelle de tous les fichiers GLB/PNG/WAV. Compilation UE et tests PIE non exécutés ici.


## Prototype — 30 novembre 2026

- Premier client visible : entrée, rayon, article porté, attente à la caisse et sortie après encaissement. Personnage et trajectoire provisoires, un seul client à la fois.
- Textes joueur en français et viewport CommonUI configuré.
- Reprise depuis une copie de secours validée si le fichier principal est inutilisable ; F5 réessaie sans nouvelle transaction.


Correctif premier carton : l’agrandissement est refusé lorsqu’il ne laisse ni argent ni stock vendable suffisant pour une prochaine commande. Une ancienne partie bloquée avant la première commande récupère le coût de son agrandissement à la reprise.

- Intégration locale de la v0.0.2 : conservation des protections de sauvegarde, de CommonUI et du correctif du premier carton. Corrections de compatibilité C++ et du bootstrap des ressources sous UE 5.8.

## 0.0.2 - Réassort et rayon épicerie

- Carton d'expédition original en cinq pièces, visible à la livraison puis porté, avec ouverture des quatre rabats et animation de placement.
- Croquant d'avoine L'Atelier du Matin et Market Empire Cola 50 cl, importés dans Unreal et placés selon le stock réel.
- Rayon épicerie à quatre niveaux, acier peint, rails, fond perforé, cartes imprimées et douze textures PBR de rayon.
- Cartons mono-produit ; lancer au sol (G), reprendre (E) et changer le produit au bureau (R). Les articles sont exposés sur trois rangées de profondeur, capacité 24 puis 48. Étiquettes de prix et paniers clients de 1 à 3 produits.
- Schéma de sauvegarde 2 avec lecture de la v1 et coût du carton/prix unitaire inchangés. Aucun filtre de rendu global ajouté.

## Client : prise animée
Le client se place face au bon produit, tend le bras, retire chaque article du rayon puis le place dans son panier. Il part à la caisse après le dernier article. Prix et sauvegardes inchangés.

## Réassort ciblé
Meuble ouvert dédié aux boissons fraîches, rayon sec réservé aux céréales, pose sur la tablette visée et reprise de cette disposition entre les sessions. Les sauvegardes 1 et 2 restent lisibles ; les stocks antérieurs sont distribués par catégorie et désormais écrits en version 3.

## Portes vitrées et cartons lisibles
- Portes animées avec cadres métalliques et poignées, éclairage froid intérieur, raccourci F et état ouvert/fermé pris en compte par le réassort.
- Nom du produit et unités restantes visibles sur le carton livré, porté ou posé. Le carton au sol peut être poussé sans modifier le stock ; sa position actuelle est retenue à la prochaine sauvegarde.


## 1er décembre 2026 : carton logistique

Étiquette logistique sur trois faces : nom du produit, compteur actualisé, lot, consigne et motif de code-barres décoratif. Le carton au sol accélère progressivement selon son remplissage et freine après le contact.


## 1er décembre 2026 : travée pilote

Travée pilote : vitrage à une seule surface avec transparence dépendante de l'angle, joints de porte, chants aluminium, détails de rayonnage et deux rampes lumineuses intégrées au réfrigérateur.


## 1er décembre 2026 : réassort par emplacement

Réassort par emplacement, grille dimensionnée selon le modèle, étiquette conservée à zéro et prix par produit. Sauvegarde 4, reprise des formats 1 à 3.


## 1er décembre 2026 : sodas 50 cl

Deux variantes visuelles 50 cl (Orange et Citron/Citron vert), distinctes du cola. Les nouvelles bouteilles ne sont pas encore des SKU jouables.


## 1er décembre 2026 : catalogue élargi

Orange 50 cl et Citron/Citron vert 50 cl sont disponibles au terminal. Cartons, frigo, panier, étiquettes, prix et caisse distinguent les quatre références. Sauvegarde 5, lecture des versions 1 à 4.

### Réassort et prix
- Pose de l’arrière vers l’avant et de gauche à droite, avec surbrillance, clic unitaire et répétition par maintien.
- Retrait au clic droit avec un carton réutilisable ; étiquette conservée à zéro et supprimable uniquement sur visée.
- Saisie de prix au centime, marge et référence marché ; les clients peuvent refuser un article trop cher. Sauvegardes de schéma 7.

### Eau de source 50 cl et pack ambiant
- Nouveau modèle et nouvelle étiquette pour la bouteille individuelle, identifiant existant inchangé.
- Ajout d’un pack de six bouteilles au rayon sec, avec son prix, sa commande, sa case, sa prise par un client et sa vente distinctes.

- Le pack d’eau avance en première rangée au lieu d’apparaître au fond du meuble; dimensions réelles et règles de vente conservées.

### Archives 3D utilisateur
- Remplacement des modèles du cola, de l’orange, du citron vert, du thé pêche, de l’eau minérale et du carton fermé.
- Ajout du pack d’eau minérale 6 × 50 cl, en rayon sec. L’eau de source individuelle, son pack et les céréales conservent leurs modèles.

### Finition des boissons sur StoreV02
Reflets Lumen du magasin et finition des étiquettes, bouchons, carton, films et cadre du frigo. Les matériaux PET et liquide de la version précédente restent actifs : les nouveaux masters expérimentaux ont échoué au contrôle couleur. Aucun changement de SKU, d’échelle ou de format de sauvegarde.

### Cartons, benne et palette
Un carton vide fermé se jette avec G sans être remplacé par une autre livraison. Benne « Cartons uniquement » sur le trottoir, utilisable avec E ou G. Commandes répétables au bureau avec E, jusqu’à six colis, retrait un par un dans l’ordre d’arrivée. Les deux packs restent des unités de vente en rayon sec ; leur film sépare visuellement l’impression opaque et l’enveloppe transparente.

### Capacité réelle des rayons et cartons posés
Dans le magasin, plus de plafond global de 24/48 articles : seul l’emplacement visé et sa capacité s’appliquent. Au sol, jusqu’à 16 cartons posés distincts ; chacun garde sa position, sa référence et sa quantité. Aucun changement de règle pour les cartons vides recyclés ou les produits incompatibles.

### Terminal de commande et licences
E ou clic à l’écran ouvre la vue du bureau, Échap ou la croix retourne au FPS. Catalogue, filtres, panier de 10 cartons, livraison à tarif configurable et 16 places sur palette extérieure. L’écran Licences indique l’état et le prix et actualise le catalogue après achat.


### Rendu RTX
MarketEmpire attend le pipeline de matériaux ray tracing demandé au lieu de basculer temporairement sur le pipeline précédent dans l'éditeur. Le ray tracing matériel reste actif.


### Mobilier inutilisé
Retrait des deux rayons muraux « FUTUR RAYON » et du bureau d’agrandissement inactif. Le terminal de commandes et de licences reste en place.


### 2 décembre 2026 · StoreV02, profil Ultra et recyclage

- Application du profil Lumen matériel et TSR natif au magasin. Douze textures imprimées utilisent Sharpen4.
- Le lancer guidé contrôle la visée et les huit coins du carton dans le repère local de la benne. Les étals existants assurent le réassort.

### 2 décembre 2026 — Réserve, rayons et étiquettes

Le joueur peut ranger un carton entier sur l’une des quatre piles de réserve. Un employé prend un carton de la bonne référence, se rend au rayon puis recharge l’emplacement. Un carton vide lâché au sol reste récupérable et réutilisable. La physique Chaos prend en charge les cartons lâchés.

Une étiquette en rupture conserve son prix et passe en rouge. Avec les mains libres, C emballe ou déballe un meuble et T le déplace avec son contenu. La sauvegarde enregistre aussi les cartons de réserve et celui confié à l’employé. [Commandes et fonctionnement](REASSORT-EMPLACEMENTS.md)

## 2 décembre 2026 — Terminal et aménagement

- Le terminal s’ouvre en visant la dalle du bureau. Il réunit le catalogue, les licences et un panier de dix colis avec des frais calculés à l’unité.
- Cinq modèles de mobilier peuvent être livrés, déballés et revendus. La prévisualisation indique les emplacements autorisés. La molette ou R tourne le meuble par pas de 15°, Maj porte le pas à 45° et Alt désactive l’aimantation.
- T déplace un meuble garni. Le clic gauche valide, le clic droit ou Échap annule. C range un meuble vide et sans étiquette. G pose le carton et X le revend.
- Les clients et l’employé utilisent les rayons achetés et recalculent leurs trajets quand le mobilier change. Les parties antérieures restent lisibles.

## 2 décembre 2026 · StoreV02 chargé sur RTX 3080

Sur deux parcours en sortie 1080p, le magasin chargé atteint 100,22 FPS en moyenne et 65,57 FPS au 1 % low. Le profil témoin atteignait 46,43 et 19,19 FPS. Les LOD préservent les triangles des imprimés. Le point de tri et le porche projettent leurs ombres en VSM. Les deux remplissages côté rue éclairent les abords sans ombres projetées. [Résultats et captures](QUALIFICATION.md#storev02-chargé-sur-rtx-3080)

### Correctif des étiquettes des packs d’eau

Les titres, logos et codes-barres des deux packs suivent les dimensions physiques du film. Le bandeau imprimé masque désormais les étiquettes des bouteilles placées derrière. Les modèles tenus en main et ceux du rayon utilisent les mêmes impressions.

### Rendus de l’étal et du frigo

Trois captures en 2560 × 1440 montrent les deux meubles de StoreV02, les packs d’eau sur la gondole et les bouteilles derrière les portes vitrées. [Vue d’ensemble](Screenshots/Etal-et-Frigo/Ensemble.png)

## 2 décembre 2026 — caisse enregistreuse

Le comptoir du magasin et les caisses achetées acceptent le scan unitaire, le règlement par carte avec saisie du montant et le paiement en espèces avec dix compartiments de monnaie. E ou le clic gauche ouvre le poste et Échap rend la main au personnage. Le terminal de gestion affiche l’XP, la réputation et le recrutement des caissiers.

La recette automatisée de vente passe par les commandes du joueur. Elle scanne un article, quitte puis reprend le poste, tente un paiement incorrect, le corrige et vérifie le crédit, le stock et le ticket sauvegardé.

### Boissons en rayon et portes du frigo

Les parois transparentes des bouteilles et des packs conservent leurs contours sans étirer l’image derrière elles. Le vitrage antireflet des portes laisse lire les étiquettes de face et de trois quarts. [Mesures et captures](QUALIFICATION.md#visibilité-des-boissons-en-rayon)

## 3 décembre 2026 — parcours des clients

Chaque unité garde le prix affiché à l’instant où le client la soulève. Le client rejoint la file la plus courte, avance quand le rang devant lui se libère et repart avec un sac après paiement. Si toutes les caisses sont pleines ou que sa patience expire, les articles redeviennent disponibles en rayon. Le HUD affiche la réputation du magasin et l’invite de la caisse indique le temps de patience restant.

Les arrivées suivent l’horloge du terminal. Les rayons instanciés, les files, les événements de sortie et les plages d’affluence sont également accessibles en Blueprint.

### Mobilier noir mat et chêne clair dans StoreV02

La gondole, le frigo, l’étal de six cagettes, la palette de livraison et la caisse utilisent les nouvelles archives. Les références en rayon, les prix et les accessoires de paiement sont raccordés aux meubles du magasin. [Recette en magasin](QUALIFICATION.md#mobilier-noir-mat-et-chêne-clair)

## Extérieur après la pluie — 2 décembre 2026

StoreV02 : terrain extérieur continu de 12 × 14 m, bordure abaissée, marquage et caniveaux intégrés, asphalte humide à flaques localisées, éclairage chaud au seuil et quelques feuilles animées.

## Projet Windows consolidé — 3 décembre 2026

Les scripts de recette travaillent dans `Saved/QA/` et libèrent leur cache `Intermediate` après succès. La caisse et les clients du magasin sont versionnés ensemble sur `main`. Les couleurs du poste de caisse sont isolées pour que la compilation Unity fonctionne aussi sur un dépôt propre. Le raccourci de diagnostic F1 est réservé aux builds de développement et de débogage.

La benne se réimporte depuis les sources du dépôt. Le validateur et le bootstrap audio vérifient les douze sons attendus. Les cinq notes de production sur l’extérieur après la pluie ont rejoint les documents correspondants dans `Docs/`.
