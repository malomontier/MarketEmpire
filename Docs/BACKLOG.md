# Backlog — priorité stricte

- [x] Lot 00 : choix UE, configuration de rendu et GDD initial.
- [x] Lot 01 source : `.uproject`, cibles C++, configuration et bootstrap de 3 niveaux, gitignore/LFS.
- [x] Lot 02 source : personnage FPS, Enhanced Input, stations interactives, économie testable, HUD prototype, persistance JSON et test natif écrit.
- [ ] **Lot 02Q — BLOQUANT :** exécuter Initialize-Windows, corriger toutes les erreurs UBT/UHT, créer et examiner les cartes, tester PIE/Standalone et Run-UnrealTests. Captures et rapport. Tester sauvegarde/chargement et cas de panne. Commit initial seulement après validation.
- [ ] Lot 03 : architecture métier en sous-système, catalogue Data Assets, stock de SKU, commandes, cartons physiques uniquement si manipulés, rayonnages instanciés, inventaire cohérent et testable.
- [ ] Lot 04 : commandes et délais de livraison, réception et réservation.
- [ ] Lot 05 : client réel StateTree/NavMesh, une liste d'achat, prise produit, file, sortie et conflits de réservation. Budget CPU.
- [x] Lot 06 — scan unitaire, carte, espèces et correction des erreurs. Échap permet de quitter puis reprendre le poste. [Recette de caisse](JOURNAL.md#recette-de-caisse-du-3-décembre-2026)
- [ ] Caisse en 1080p sur RTX 3080 — réduire les pointes de temps de trame pour atteindre 60 FPS au 1 % low. Dernier passage mesuré à 56,87 FPS.
- [ ] Lot 07 : journée, comptabilité, trois améliorations, équilibrage, tutoriel.
- [ ] Lot DA : trois directions photoréalistes, logo, moodboards ; STOP pour validation utilisateur avant production des assets.
- [ ] Lot 08 : mobilier modulaire, construction et extension, sauvegarde IDs stables.
- [ ] Lot 09 : employés et automatisation.
- [ ] Lot 10 : persistance versionnée complète, reprise atomique/backup testée, migration, paramètres utilisateur.
- [ ] Lot 11 : assets et audio licenciés, personnage animé, packaging original, décoration.
- [ ] Lot 12 : plugin NVIDIA officiel, intégration SR/RR/Reflex compatibles, fallback TSR, menu et profilage ray tracing sur RTX 3080, étude DLSS 5 lorsque SDK disponible.
- [ ] Lot 13 : UI UMG/CommonUI, options, pause, intro et audio.
- [ ] Lot 14 : tests de bout en bout, performances, packaging Windows, polish, audit licences. Mac seulement après preuve de compatibilité.
- [ ] Lot 15 : tag v0.1-base seulement après done gate ; suite commerciale par lots.

## Mise à jour v0.0.2
- [x] Sources : boutique native, façade, entrée coulissante, rayonnage, caisse, cinq modèles/texture de packaging, audio et interface en français.
- [x] Sources : clients visibles, file FIFO, passage au rayon et sortie, fermeture, transport du carton, guide de progression ; invariants portables testés.
- [ ] **Lot 02Q/05Q : BLOQUANT** — compilation UE 5.8, génération native et import, recette des portes et de la file, vérification visuelle et GPU. Ne pas qualifier le lot avant ces preuves.
- [ ] Lot 03 : 12 SKU réels, coûts et prix indépendants, choix de commande, inventaires et placement par produit.
- [ ] Lot 05 : NavMesh/StateTree, listes d'achat, vrais personnages riggés, animations et évitement.
- [x] Lot 06 — scan, ticket, carte et rendu de monnaie validés en jeu.
- [ ] Lot 07 : journée, comptabilité, fournisseurs, progression 3 paliers.
- [ ] Lot 11/13 : DA finale, rig et audio premium, options complètes UMG/CommonUI, accessibilité et finition.


- [x] Tranche de prototype : premier parcours client à trajet fixe, textes français, viewport CommonUI et reprise de sauvegarde (tests Unreal réussis). Le lot 05 complet, le parcours manuel et Standalone restent à qualifier.


- [x] Bloquer l’agrandissement qui rendrait la commande suivante impossible et récupérer les anciennes parties bloquées avant la première commande.

- [x] Intégrer la v0.0.2 et vérifier le build, les imports natifs et les tests automatisés sur Malo.

## Après le lot réassort

- [ ] Qualifier le coût GPU du PET et des matériaux sur un rayon dense, puis définir les LOD.
- [x] Raccorder les céréales et le cola à la commande, aux cartons, au rayon, au panier client, à la caisse et à la sauvegarde.
- [ ] Prévoir le véritable geste de la main sur le carton et le produit avec un rig FPS.

## Animation client
- [x] Montrer le trajet de chaque article entre rayon et panier, sans le faire apparaître en bloc.
- [ ] Remplacer les gestes procéduraux des mannequins par un rig et des animations de prise à plusieurs hauteurs.

## Rayon sec et froid
- [x] Séparer les meubles par produit et rendre le choix de tablette interactif.
- [ ] Modéliser, si le gameplay le demande, une vraie température ou la consommation du meuble réfrigéré. La réfrigération est pour l'instant une catégorie de rangement et un meuble visuel.


## 1er décembre 2026 : carton logistique

Pour le prochain passage artistique, juger un mètre de rayon complet à hauteur de joueur : carton, verre, produits, chants du mobilier, éclairage et ombres de contact. L'habillage du carton seul ne qualifie pas le photoréalisme du magasin.


## 1er décembre 2026 : travée pilote

Comparer la travée dans la vue joueur avant de généraliser la finition. Reste à qualifier : performance en mouvement, variété des emballages et finition de la salle hors travée.


## 1er décembre 2026 : réassort par emplacement

Aucun produit surgelé ni modèle de carton supplémentaire n'est installé dans le magasin actuel. À introduire avec leur catalogue et les meubles correspondants.

### Réassort, suite
- [ ] Réserve physique avec plusieurs cartons identifiés, rangement par gabarit et persistance.
- [ ] Employés : trouver un carton correspondant, cheminer, réassortir sous 75 %, jeter le vide à la benne.
- [ ] Mobilier déplaçable et mise en carton, contenu et étiquettes conservés lors de la repose et de la reprise.
- [ ] Tester des corps rigides Chaos pour le lancer. Le jeu utilise actuellement une trajectoire et des collisions calculées.

- [ ] Eau de source et pack : mesurer le coût des matériaux translucides lorsque beaucoup de packs sont visibles, et établir leurs LOD.

- [ ] Carton d’archive : transférer l’habillage kraft et ruban à un modèle ouvert découpé dans le même style sans perdre les quatre pivots.

### Fidélité des boissons aux planches
Les maillages fournis ne reproduisent pas tous les reliefs des planches : le thé et l’eau minérale contiennent chacun 8 960 triangles contre ~18 500 annoncés, le pack source 55 392 contre ~115 000. Prochain périmètre : reprendre les reliefs et les UV à partir des références, et étudier une réfraction réellement compatible avec les couches imbriquées. Garder les tailles, les formats et les identifiants SKU actuels.

### Logistique et packs
La benne fonctionne avec un lancer guidé, pas avec une simulation rigide du carton dans la cuve. Les cartons pleins posés restent limités à un au sol ; les livraisons s’accumulent séparément sur la palette. Le nouveau film des packs ne remplace ni la géométrie des bouteilles ni les UV fournis.

### Agrandissement tangible
Remplacer le bureau d’agrandissement historique par un achat qui installe un meuble réel. Le jeu ne doit pas facturer un agrandissement qui augmente seulement un compteur invisible.

### Finitions du terminal
Rendu sur surface du moniteur, images 3D de chaque produit plutôt que vignettes d’étiquettes, horloge persistée, extensions mobilier et finances. Confirmer les prix de licence et les frais de livraison avant équilibrage. Le niveau du premier lot est dérivé des ventes, le jour et l’heure de la durée de session.


- [ ] Mesurer les à-coups de première création de PSO ray tracing et comparer à chaud sur RTX 3080 avant de figer le profil de livraison.


Les anciens rayons décoratifs du fond et le poste d’agrandissement inactif sont retirés. Tout futur agrandissement jouable doit être attaché à du mobilier réel, pas à ce poste.


### Qualification du profil Ultra

- [x] Vérifier le 1 % low, les étiquettes en déplacement et le bruit autour de la benne dans le magasin chargé. [Résultats sur RTX 3080](QUALIFICATION.md#storev02-chargé-sur-rtx-3080)

### Mise en rayon et logistique du 2 décembre 2026

- [x] Transport et retrait de cartons réutilisables, gabarit conservé après changement de produit.
- [x] Réserve par piles, réassort sous 75 %, retour du surplus et recyclage du vide.
- [x] Déplacement et emballage du meuble, stock et étiquettes restaurés à la reprise.
- [ ] Qualifier un produit surgelé dans un parcours commercial lorsque sa référence et sa fiche artistique seront validées.

## Terminal et aménagement du magasin

- [x] Commander des marchandises et cinq modèles de mobilier dans un panier commun.
- [x] Conserver les emplacements de chaque meuble acheté et les baies de chaque rack dans la sauvegarde.
- [x] Prévisualiser, tourner, aligner, déplacer et revendre les meubles avec les contrôles FPS.
- [x] Qualifier sur StoreV02 le panier, les licences, la pose, le trajet des clients et la reprise d’une étagère occupée. [Recette et captures](QUALIFICATION.md#terminal-licences-et-mobilier-en-magasin)

### RTX 3080 · rayons chargés

- [x] Profiler le magasin, comparer les vues fixes et en déplacement et vérifier les ombres sur les abords de la benne. [Résultats et captures](QUALIFICATION.md#storev02-chargé-sur-rtx-3080)
- [ ] Atténuer le voile et les reflets mouchetés sur le film des packs, puis vérifier le microtexte en déplacement.
- [ ] Suivre les pointes du fil de jeu et répéter la mesure sur les autres configurations visées.

### Impressions des packs d’eau

- [x] Rétablir les proportions des deux titres et contrôler le rendu de face et de trois quarts sur la gondole de StoreV02. [Comparaison des deux impressions](Screenshots/Impressions-Packs/Packs-Face-Avant-Apres.png)

- [x] Livrer une vue de l’étal et du frigo entiers avec deux détails de leur assortiment. [Rendus du mobilier](Screenshots/Etal-et-Frigo/)

### Visibilité derrière les portes du frigo

- [x] Vérifier les étiquettes, les bouchons des deux packs et l’interaction avec les portes du meuble froid à 1080p sur RTX 3080. [Mesures et captures](QUALIFICATION.md#visibilité-des-boissons-en-rayon)

### Parcours des clients et affluence

- [x] Figer le prix de chaque unité à la prise, gérer les files par caisse et restituer le panier lors d’un abandon. [Recette des clients](QUALIFICATION.md#parcours-des-clients-et-affluence)
- [x] Piloter les arrivées par l’heure du magasin et rendre le plafond, la patience et les créneaux d’affluence réglables en Blueprint.

### Intégration du mobilier NoirBois

- [x] Intégrer les deux archives, vérifier le vitrage, les imprimés et les paiements carte et espèces dans StoreV02. [Recette en magasin](QUALIFICATION.md#mobilier-noir-mat-et-chêne-clair)

## Extérieur après la pluie — 2 décembre 2026

Extérieur après la pluie : premier tronçon StoreV02 jouable. Restent les abords hors parking, la vérification visuelle du rayon frais en mouvement et l'objectif 60 FPS après profilage en jeu autonome.

## Projet Windows consolidé — 3 décembre 2026

- [x] Réunir le projet et les recettes dans un seul dossier de travail. Archiver les variantes et vérifier la relecture des fichiers par empreinte.
- [ ] Obtenir les justificatifs de diffusion commerciale des ressources fournies en ZIP. [Registre des droits](../Content/MarketEmpire/ThirdParty/LICENSES.md)
