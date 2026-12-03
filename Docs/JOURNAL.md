# Journal

## 2026-11-30
- Création des sources du prototype UE 5.8. Choix de Market Empire comme nom provisoire.
- Générations Higgsfield : 0 ; Meshy : 0. Aucun accès aux services ou installation confirmée.
- Validation locale du noyau portable : 100 047 assertions réussies, dont 100 000 transitions déterministes, ASan/UBSan.
- Vérification syntaxe Python de CreateLevels.py. API d'éditeur, Enhanced Input, MegaLights et disponibilité plugin DLSS consultées.
- Blocage réel : UE, MSVC et Git LFS indisponibles ici. Aucun binaire Unreal créé, aucun build/PIE ni test de rendu. Fourniture d'une procédure de qualification Windows avec preuves attendues.

## 2026-11-30 — lot v0.0.2
- L'utilisateur a confirmé que la compilation précédente fonctionne avec MSVC 14.44.35207 forcé. Il demande la 3D native, une entrée avec clients et le français.
- Inspection du ZIP exact v0.0.1 : pièce construite au runtime, quatre murs sans ouverture et client cube stationnaire. Remplacement par deux nouvelles cartes générées et conservées, 236 éléments de géométrie par carte, portes automatiques, cinq stations assemblées, éclairages et file de caisse.
- Générations Higgsfield : 0 ; Meshy : 0. Générations procédurales locales : 5 GLB, 8 PNG, 7 WAV. Aucune ressource externe téléchargée. Aucun visage réel, marque réelle, police binaire redistribuée ni asset payant.
- Contrôles : 100 047 assertions économie, 905 565 assertions file/économie (200 000 transitions déterministes cumulées), sanitizers ASan/UBSan ; 59 800 mesures de dégagement sur les trajets ; GLB vérifiés et ouverts avec trimesh, PNG et WAV vérifiés ; scripts Python syntaxiquement vérifiés.
- Pas de moteur Unreal, MSVC ou GPU RTX dans l'environnement de génération. Aucune compilation UBT/UHT, import UE, Play In Editor, capture UE, mesure FPS ou commit local de l'utilisateur effectué. Le lot n'est pas une release qualifiée.


## 30 novembre 2026 — première boucle client, interface et sauvegarde

Sauvegarde locale du projet et des sauvegardes joueur avant modification. Compilation Win64 Editor réussie, trois tests Automation Framework verts, éditeur relancé et PIE confirmé par le journal. Aucun asset binaire modifié, aucun commit ni push. Standalone et contrôle visuel manuel restent à faire.


Correctif premier carton : sauvegardes joueur copiées avant intervention, compilation et trois tests validés. Aucune modification directe des fichiers de partie.

Intégration v0.0.2 : 61 empreintes du manifeste vérifiées ; paquet fusionné sur copie puis cartes et ressources importées par Unreal. Protection locale des sauvegardes conservée.

## 1er décembre 2026 - Réassort, étiquettes et paniers

- Deux références réelles ; prix unitaire inchangé de 1,80 EUR. Cartons séparés et commandes R/E. Une boîte peut rester au sol sans perte de quantité ni changement de SKU ; la reprise du fichier de jeu est compatible avec les parties v1.
- Contrôles joués sur sauvegardes distinctes : carton de 12, 1 posé, jet par G, 11 repris par E, 12 céréales + 12 colas au rayon, encaissement d'un seul panier mixte. Exécution Standalone : 2 articles, +3,60 EUR ; Play In Editor : 3 articles, +5,40 EUR. Sept tests d'automatisation initiaux réussis.
- Profil GPU et performance sur magasin étendu non qualifiés ; aucun commentaire de sortie commerciale. Pas de push, et pas de Git dans le projet de travail.

## 1er décembre 2026 : prise au rayon animée
Un client réserve puis prélève les produits séparément, sans masquer le panier complet avant la prise. Le test structurel vérifie l'absence de doublon au départ, le produit en transit, puis la pose de deux références dans le panier. Build réussi, 7 tests Unreal réussis, prélèvement visible et paiement mixte réels en PIE et en Standalone. Les captures Standalone sont dans Docs/Screenshots/Prise-Client. Sauvegardes d'origine contrôlées par SHA-256, inchangées. Le mannequin reste un prototype ; pas de benchmark GPU ni de nouvel asset externe.

## 1er décembre 2026 : meubles séparés, portes et cartons
Build réussi. Sept tests d'automatisation réussis. Vérifications en PIE et Standalone sur des parties séparées : le carton étiqueté 11 unités se pousse puis se ramasse sans modifier son stock ; le cola est refusé au rayon sec et dans le frigo fermé ; F ouvre les battants ; les céréales et le cola restent sur les tablettes visées ; les clients prélèvent et paient les bons paniers. Capture du frigo fermé et de l'étiquette au sol dans Docs/Screenshots/Frigo-Cartons. Sauvegardes d'origine vérifiées inchangées. Pas de thermodynamique ni de modification de l'extérieur dans ce lot.


## 1er décembre 2026 : carton logistique

Habillage logistique et poussée pondérée intégrés directement dans le projet unique. Captures examinées dans Docs/Screenshots/Carton-Logistique. Format de sauvegarde et carte inchangés.


## 1er décembre 2026 : travée pilote

Première comparaison en jeu : le vitrage teinté masquait la lecture des bouteilles. Le vitrage mince l'améliore ; les grands panneaux conservent le matériau texturé du rayon pour éviter le quadrillage repéré sur les premiers rendus.


## 1er décembre 2026 : réassort par emplacement

Contrat et commandes du réassort par emplacement : Docs/REASSORT-EMPLACEMENTS.md.


## 1er décembre 2026 : sodas 50 cl

Les deux modèles ont été importés, les quatre sections ont été vérifiées, et les faces avant/arrière ont été capturées dans l'éditeur sur la carte de magasin sans la sauvegarder. Captures dans Docs/Screenshots/Sodas-50cl.


## 1er décembre 2026 : catalogue élargi

Le catalogue passe à quatre références sans toucher aux cartes ni aux fichiers de partie avant la première action du joueur. Les produits sont sélectionnés avec R en visant le terminal.

### Lot réassort 3.3–6
Code du placement, retrait, prix et filtre marché intégré ; sauvegarde v7 pour les cartons vides. Compilation UBT réussie. La réserve, les employés et le déplacement de mobilier restent à développer.

### Import Eau de source et pack de six
Géométries importées sur Unreal 5.8.4. Bouteille : 20,5 × 6,4 cm, 4 sections. Pack : 22,965 cm de haut, 6 sections. Les scripts joints ne sont pas exécutés. Sauvegardes utilisateur copiées et vérifiées avant reprise. La compilation et les huit tests automatisés passent; recette en jeu consignée séparément.

### Pack d’eau : correction de présentation
Le pack n’était pas redimensionné; sa première position était éloignée du bord du meuble. En premier rang, il est plus lisible sans changer son modèle ni sa capacité de stockage.

### Mise à jour des trois archives 3D
Sept maillages importés dans Unreal 5.8.4 via ImportArchivesLivraison.py. Les sources OBJ, MTL et PNG sont archivées; aucun script externe exécuté. La sauvegarde utilisateur a été copiée et comparée avant la reprise. La compilation finale a réussi.

### 1er décembre 2026 : comparaison visuelle des boissons
Quatre planches relues. La passe IOR brute, puis la passe IOR atténuée sur le PET seulement, ont été rejetées après examen des captures natives : les liquides disparaissaient en grande partie. La variante finale conserve les matériaux PET et liquides précédents, sans reflets miroir de première couche sur les sections imbriquées. Les nouveaux masters PET/liquide restent expérimentaux et ne sont pas assignés au jeu. Les anciens fichiers binaires touchés et la sauvegarde joueur sont préservés avant modification.

### 1er décembre 2026 : recyclage et commandes cumulées
Archive benne utilisateur conservée en source, conversion OBJ normalisée sans exécution du script livré, cinq sections PBR. Implantation sur le trottoir de StoreV02 sur un côté de la façade, hors de l’axe de l’entrée. Les nouveaux masques de films restent non-sRGB ; zone transparente à 3,5 %, bande imprimée à 99,5 %.

### Diagnostic du plafond de rayonnage
La sauvegarde montrait 48 unités en rayon et 24 emplacements non assignés. L’ancien plafond agrégé renvoyait « Stockage indisponible » avant que la place réelle soit utilisée. Le HUD affiche maintenant le nombre d’articles au lieu d’un faux maximum.

### Terminal du magasin
Interface française inspirée de la référence utilisateur : en-tête bleu et or, catalogue au centre, panier visible à droite. Conditionnement, prix et type de rayon proviennent des règles du jeu. Vignettes issues des textures des emballages existants. Écran natif Slate raccordé au viewport existant et non modélisé en texture diegétique ; rapprochement caméra de 0,30 s.


### Avertissement de ray tracing
Le log sur RTX 3080 et le code du moteur ont confirmé un repli transitoire de PSO et non une absence de DXR. Réglage reproduit en session de jeu de test sur le projet existant ; aucune écriture de sauvegarde joueur.


### Nettoyage du magasin
Retrait ciblé de 19 acteurs générés dans chacun des deux niveaux natifs (magasin et fond de menu), avec contrôle par libellé, type et position. Le générateur et son plan de secours ont été alignés. Relance sur Malo avec le réglage de ray tracing matériel chargé.


### 2 décembre 2026 · Rayon existant, benne et profil Ultra

Les six ZIP disponibles correspondent aux dix maillages natifs. Les étals existants sont retenus pour le jeu. Les douze impressions des archives utilisent Sharpen4 et la benne détecte le carton dans la zone locale Z = 30 à 120 cm. Sur l’instantané du lot, compilation réussie, 13 tests réussis, deux ventes jouées et contrôle de reprise depuis le menu. Les captures autonomes montrent du bruit résiduel au changement de vue. Les parties de recette utilisent des dossiers de sauvegarde dédiés. [Mesures et captures](QUALIFICATION.md#2-décembre-2026--storev02-profil-ultra-et-dépôt-de-cartons)

Le projet principal a compilé après les changements concurrents de la réserve et des cartons. Les 17 tests ont réussi. Le parcours de dépôt et de vente a réussi en PIE et en Standalone. StoreV02 a été rouvert. Les deux fichiers de partie du joueur ont conservé leurs empreintes.

### 2 décembre 2026 — Du carton au réassort automatique

La recette de référence a été rejouée sur une copie isolée avant intégration. Le premier essai du nouveau parcours a montré que la caméra passait brièvement sur une autre tablette après le déplacement automatique du joueur. La recette vérifie désormais la stabilité du rayon de visée avant le clic.

Sur StoreV02, la commande de douze céréales a laissé 17,80 € en caisse. Le joueur a placé une unité et rangé onze unités en réserve. L’employé les a transférées au rayon puis a recyclé le carton à la benne extérieure. Le meuble a été emballé, déplacé et déballé. La saisie au clavier de 1,95 € a mis à jour la réglette. Une relance par « Continuer » a restitué les douze unités, la pose, le prix et la caisse. Les essais ont utilisé des sauvegardes isolées.

La relecture des captures a conduit à masquer le HUD derrière la fenêtre de prix et à rendre son fond opaque. Cinq captures examinées sont archivées avec le lot. [Résultats de qualification](QUALIFICATION.md)

### 2 décembre 2026 — Du terminal au mobilier installé

La commande mixte relie le terminal au trottoir. Chaque meuble occupe une place de livraison et possède un inventaire distinct après installation. Un déplacement conserve les articles et leur réglette. La revente crédite le prix de reprise en centimes.

La revue de la caisse a révélé que changer une étiquette après la prise pouvait modifier le montant dû. Le panier client mémorise désormais la somme acceptée au rayon. Sous MSVC, le règlement de deux unités à 1,80 € et 1,75 € crédite 3,55 €, y compris après un changement de l'étiquette à 100 €.

Les suites portables ont passé 100 079 contrôles du registre et 1 148 142 contrôles de file et d’économie. Les cibles éditeur et jeu ont compilé avec Unreal Build Tool 5.8.4. Une compilation Unity depuis une copie propre a également vérifié que les couleurs du HUD et les fonctions Slate du terminal peuvent être compilées ensemble.

Le premier essai sur StoreV02 a atteint le réassort de douze unités puis a bloqué au déplacement. Le rayon de visée touchait bien la dalle. Chaos renvoyait ce contact comme un chevauchement lors de la requête sur son composant. Le contrôleur accepte désormais ce contact sur les sols autorisés. La prévisualisation possède aussi un matériau translucide dédié aux instances du meuble.

La fixture de reprise crée un package de magasin temporaire et un contexte de monde Unreal pour exercer le chargement des acteurs installés et leur remplacement depuis la copie de secours.

Dans le parcours FPS, un client a réglé 1,80 € pour l’unité exposée. Après la fermeture du commerce, la sauvegarde contient 19,60 € et onze céréales en main. La recette de navigation a fait déplacer un obstacle pendant la marche d’un client et d’un employé. Le balayage physique suit la hauteur de la bordure du trottoir. Le matériau du fantôme compense l’exposition. Les captures finales montrent la différence cyan/rouge et la réglette lisible sous le produit. Les deux piétons ont atteint le point libéré. [Qualification du terminal et du mobilier](QUALIFICATION.md#terminal-licences-et-mobilier-en-magasin)

### 2 décembre 2026 · StoreV02 chargé sur RTX 3080

Le profil à deux lampes du tri a donné 94,57 FPS en moyenne et 62,94 FPS au 1 % low en 1080p. L’éclairage classique a été étendu au porche et aux deux remplissages côté rue. À 83,33 %, les deux parcours donnent 93,98 / 58,58 FPS de moyenne / 1 % low. À 77,78 %, les deux passages donnent 100,22 / 65,57 FPS. Le diagnostic 1440p natif donne 52,30 / 34,85 FPS. [Résultats et captures](QUALIFICATION.md#storev02-chargé-sur-rtx-3080)

### Recette des deux films de pack

Les captures du magasin ont montré un titre trop large sur chaque pack et le nom des bouteilles visible au travers du film vert. La correction recale le dessin et porte l’opacité de l’encre à 255/255. La comparaison de face utilise la même caméra pour chaque paire. [Résultats et vues en rayon](QUALIFICATION.md#impressions-des-packs-deau)

### 2 décembre 2026 · Photographies de l’étal et du frigo

Capture dans StoreV02 en Standalone sous UE 5.8, sur RTX 3080, en 2560 × 1440. La scène de prise de vue compte 80 packs et 512 bouteilles. Les clients et le HUD sont masqués pour la prise de vue, et les frontons portent le nom des rayons. Les trois PNG ont été ouverts et examinés. [Les deux meubles](Screenshots/Etal-et-Frigo/Ensemble.png) · [Packs d’eau](Screenshots/Etal-et-Frigo/Etal-Packs.png) · [Bouteilles derrière les vitres](Screenshots/Etal-et-Frigo/Frigo-Boissons.png)

### Recette des reflets en magasin

Les comparaisons utilisent des poses identiques dans StoreV02 et des témoins où seule la vitre ou le film est masqué. Le parcours de performance peut désormais garder les portes fermées avec le paramètre `-ClosedFridge`. [Mesures et captures](QUALIFICATION.md#visibilité-des-boissons-en-rayon)

### Parcours des clients et affluence

Le 3 décembre, le parcours PIE de StoreV02 a suivi deux clients et un seul paquet de céréales. Le premier a quitté la file après expiration de sa patience. Le paquet est redevenu visible sans vente. Le second a pris le paquet à 1,49 €, puis l’étiquette est passée à 2,25 €. Le ticket a crédité 1,49 € et le client est sorti avec son sac. La recette vérifie le dernier client jusqu’à la libération de sa place au spawner. [Résultats et capture](QUALIFICATION.md#parcours-des-clients-et-affluence)

## Recette de caisse du 3 décembre 2026

Sur StoreV02, la recette du joueur commande un carton, dépose une céréale à 1,80 € en rayon, attend que le client la prenne, scanne l’article et quitte puis reprend le poste. En PIE, le TPE refuse un montant erroné et accepte le montant corrigé au clavier. En Standalone, le client présente 5 €. Le tiroir refuse un rendu de 50 €, permet de retirer le billet au clic droit et valide 3,20 €. Chaque essai conclut une seule vente. La reprise depuis le menu conserve un ticket, 19,60 € en caisse et les onze unités restantes du carton. [Tapis](Screenshots/Caisse/Caisse-Tapis.png) · [Carte présentée](Screenshots/Caisse/Caisse-Paiement-Presente.png) · [Clavier du TPE](Screenshots/Caisse/Caisse-TPE.png) · [Rendu de monnaie](Screenshots/Caisse/Caisse-Tiroir.png)

Les cibles Win64 Editor et Game ont compilé avec Unreal Build Tool 5.8.4. Les 28 tests MarketEmpire de la copie de qualification ont réussi, sans avertissement dans le rapport Automation. Les suites portables ont passé 100 079 contrôles du registre et 1 451 653 contrôles de file et d’économie. Ces essais couvrent notamment les prix figés au rayon, les refus de paiement, le recrutement et le travail autonome, la saturation des files, l’abandon et la reprise de sauvegardes. Le journal de démarrage PIE conserve les vingt messages moteur « Condition failed » déjà présents dans la recette de référence. Les droits commerciaux des modèles et textures remis restent à confirmer. [Registre des ressources](../Content/MarketEmpire/ThirdParty/LICENSES.md)

La relecture du tiroir ouvert a conduit à remonter les quatre montants au-dessus du pied du moniteur. Le scénario se relance avec `Scripts/Run-CheckoutPlay.ps1 -Mode PIE -Payment Card` ou `Scripts/Run-CheckoutPlay.ps1 -Mode Standalone -Payment Cash`. Le second parcours relance le jeu et reprend la partie depuis le menu principal.

La recette Standalone sur le comptoir noir et chêne du projet principal a également passé la vente et la reprise avec ces mêmes valeurs. [Billet présenté](Screenshots/Caisse/Caisse-Especes.png) · [Moniteur et tiroir](Screenshots/Caisse/Caisse-Tiroir.png)

Sur la RTX 3080 10 Go, la sortie 1 920 × 1 080 avec TSR à 77,7778 % a donné 110,13 images rendues par seconde en moyenne et 56,87 au 1 % low. Après une minute de chauffe, le CSV couvre 7 539 trames en 68,46 s, du début du service jusqu’au règlement. Dix-neuf trames dépassent 16,67 ms, avec un maximum de 136,59 ms. Le fil jeu prend 3,03 ms en moyenne, le fil rendu 9,07 ms et le GPU 7,37 ms. Le pic de mémoire GPU locale est de 2 860 Mio. La cible de 60 images par seconde sur le 1 % low reste ouverte. Ce passage utilise la finition d’origine et la limite de FPS levée. Un diagnostic court en résolution interne native, sur 11,49 s, donne 54,15 FPS de moyenne et 36,14 au 1 % low. [Profil de jeu](Profils/Caisse-1080p.csv) · [Diagnostic natif](Profils/Caisse-1080p-Natif.csv)

### Intégration des archives NoirBois

Les deux lots ont été rapprochés des stations réellement chargées dans StoreV02. La recette couvre les pivots de portes, les prix et les produits, la caisse côté client et opérateur, ainsi que l’ouverture d’une partie de contrôle depuis le menu. [Recette en magasin](QUALIFICATION.md#mobilier-noir-mat-et-chêne-clair)

## Extérieur après la pluie — 2 décembre 2026

Référence et comparaison examinées à angle équivalent dans Unreal. Après correction du ciel et du cadrage, le personnage a parcouru 23,05 m (9 jalons) sans téléportation depuis le départ du parcours, et les 19 sondes extérieures ont frappé le nouveau sol. Sauvegarde joueur et copie de secours inchangées.

## Consolidation du projet Windows — 3 décembre 2026

La racine contenait 239 dossiers `Saved_*` de recettes précédentes. Leurs fichiers et neuf entrées temporaires de travail ont été relus depuis une archive, avec comparaison SHA-256 des 2 290 fichiers. Les six répertoires visibles dans le profil Windows, les projets de QA et les variantes de travail ont fait l’objet d’une seconde archive vérifiée. Les deux archives de récupération sont dans `Documents/MarketEmpire-Sauvegardes/` sur le poste de production.

La branche locale `codex/caisse-scan-encaissement` conserve le lot de caisse. Les variantes des deux prototypes sont accessibles par `refs/archive/nettoyage-20261203/StoreCandidate` et `refs/archive/nettoyage-20261203/StoreTest`. Git signale un seul répertoire de travail. Le commit `d1ad036` conserve le contenu de la caisse et du parcours clients présents sur le projet principal avant le nettoyage.
