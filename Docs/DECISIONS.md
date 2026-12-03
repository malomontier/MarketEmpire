# Décisions

| ID | Choix | État |
|---|---|---|
| D001 | Unreal Engine 5.8, C++/Blueprints ; aucun Unity | retenu |
| D002 | Simulation supermarché FPS, photoréalisme | retenu |
| D003 | Market Empire | nom de travail ; recherche de disponibilité nécessaire |
| D004 | Ray tracing matériel, Lumen, VSM, MegaLights ; Nanite pour assets adaptés | configuré, GPU non testé |
| D005 | TSR au départ ; DLSS 4.5 optionnel ; DLSS 5 objectif, pas de dépendance inexistante | retenu |
| D006 | Windows en priorité ; macOS secondaire, rendu et compilation à qualifier | retenu |
| D007 | Centimes entiers, conservation des stocks, Data Asset de réglage, instances pour produits | retenu |
| D008 | Prototype entièrement hors ligne ; JSON v1, sauvegarde PIE distincte | implémentation source à qualifier |
| D009 | Création des binaires Unreal par éditeur, pas de faux .uasset/.umap | retenu |
| D010 | UI Canvas et clients cubes strictement provisoires, remplacés après qualification | retenu |
| D011 | Aucun asset tiers ni DLSS distribué ; droit commercial à vérifier avant import | retenu |
| D012 | Français comme langue du jeu ; marque Market Empire conservée, enseigne fictive Marché 01 | source v0.0.2 |
| D013 | Deux nouvelles cartes `StoreV02`/`MainMenuV02`, anciennes cartes conservées | source, génération à vérifier |
| D014 | Clients par itinéraire fixe, file FIFO de 3, réservation comptable et mannequins procéduraux provisoires | source, tests portables réussis ; NavMesh/rig à venir |
| D015 | Sources GLB/PNG/WAV originales procédurales, fallback explicite ; pas de service créatif non connecté | source, import à qualifier |
| D016 | Bootstrap par défaut Visual Studio 2022/MSVC 14.44.35207, options de surcharge | configuration issue du poste utilisateur |


## Tranche client et sauvegarde

- Une seule personne à la fois et trajet fixe pour le prototype ; pas de système de file multi-clients ni de navigation dynamique revendiqués. L’article porté est réservé visuellement ; le stock et le paiement ne sont validés qu’à l’encaissement.
- Le fichier principal valide prime ; à défaut, la copie précédente valide est chargée sans réécriture automatique. F5 permet de réessayer la sauvegarde ; lorsqu’une écriture échoue, les nouvelles transactions sont suspendues jusqu’à réussite.


Le remboursement de reprise est limité au cas d’un agrandissement avant toute commande avec un solde inférieur au prix d’un carton. Le fichier est conservé jusqu’à la prochaine sauvegarde normale.

- La version locale conserve le JSON v1 et les fichiers de partie. Le compilateur est détecté automatiquement par défaut sur Malo ; les arguments explicites restent disponibles.

## Réassort et rayon épicerie

- Céréales et cola ont des stocks distincts. Chaque carton a un seul produit. Le barème de prix reste commun. Les sauvegardes v1, sans information de produit, conservent leurs quantités et leur solde ; leur stock est repris sous céréales.
- Une interaction ouvre le carton puis transfère les articles un par un. La validation se fait à la pose ; quitter le rayon ou l'annulation ne retire aucune unité non posée.
- Le rayon assemble quatre niveaux avec ses propres matériaux PBR et utilise des instances. Le PET reste translucide standard, sans Nanite. Pas de changement d'exposition ou de filtre global.

## Client : prise au rayon
La réservation protège le panier sans masquer ses articles au moment de la décision. Le rayon les retire visuellement à la prise, un par un ; les quantités comptables et le solde changent uniquement à l'encaissement. La pose en panier n'écrit pas de sauvegarde.

## Rangement par tablette
Le rayon sec accepte les céréales, le meuble réfrigéré le cola. E engage la tablette visée : les articles se rangent dans ses trois rangées ; le réassort ne bascule pas sur une autre tablette si elle est pleine ou si le joueur détourne la vue. La capacité globale et les prix ne changent pas.

## Portes et cartons
Le meuble froid a deux battants vitrés. Le joueur les bascule avec F ; les clients les ouvrent pour leur prélèvement. Un réassort ne démarre pas derrière des portes fermées. Les cartons présentent le SKU et le compte exact ; le carton posé bloque le joueur et se déplace seulement si on le pousse sur un sol libre.


## 1er décembre 2026 : carton logistique

La poussée reste contrôlée avec balayage et vérification du support. Le poids est suggéré par une accélération qui dépend du nombre d'unités, sans simuler les articles en vrac. Le motif de code-barres est décoratif.


## 1er décembre 2026 : travée pilote

La finition est réservée au couple frigo et rayon sec existant. Les formats de sauvegarde, emplacements des articles, collisions d'interaction et éclairage général du magasin ne changent pas.


## 1er décembre 2026 : réassort par emplacement

Les prix restent en centimes entiers. Réattribuer exige un retrait explicite de l'étiquette sur un emplacement vide. Les deux produits actuels conservent leurs cartons de 12 unités et le plafond global reste en vigueur.


## 1er décembre 2026 : catalogue élargi

Les deux nouvelles boissons sont réfrigérées et gardent le carton Medium de 12 unités, à 12 EUR. Leur prix initial est 1,80 EUR, modifiable indépendamment.

### Réassort par emplacement
E garde le remplissage automatique de confort hors étiquette ; le clic relâché ne programme pas de second article. Le carton à zéro reste physiquement présent et réutilisable. Un carton vide est remplacé par le prochain ramassage ; le prototype conserve une seule position de carton au sol. Un client accepte au plus 112 % du marché (seuil initial de jeu, à tester).

### Pack d’eau
- Le pack 6 × 50 cl est vendu entier, sans chaîne du froid. Une livraison contient un pack, coût de départ 2,40 €, vente par défaut 3,60 €. Ces prix sont indépendants de ceux de la bouteille individuelle, qui reste au frigo.
- Un client prenant un pack n’ajoute pas d’autres unités dans son panier de prototype, pour éviter de les superposer.
- Le schéma 8 ajoute le huitième produit et conserve la lecture des sauvegardes 1 à 7; aucun identifiant produit existant n’a changé.

- Le pack d’eau commence côté allée, les autres articles gardent leur placement de l’arrière vers l’avant. Le gabarit du carton de livraison reste inchangé.

- L’eau minérale en pack est un SKU séparé et ambiant. Une commande livre un pack; 2,40 € à la commande et 3,60 € par défaut en rayon. Les packs passent en premier rang.
- Les archives ne contiennent qu’un carton fermé; à l’ouverture le corps et les quatre rabats articulés existants gardent la continuité d’animation. Le gabarit et les collisions historiques ne sont pas modifiés.
- Schéma de sauvegarde 9: le pack minéral est ajouté en fin de catalogue, sans renuméroter les anciens produits.

### Reflets et réfraction des emballages
Conserver Lumen sur StoreV02, activer les reflets de la première couche translucide et mettre la qualité des reflets à 2 dans le volume existant. Garder les six RectLights de 160 × 42 cm et le SkyLight dynamique. Ne pas empiler une réfraction d’écran sur le PET, le liquide et le film : les captures de contrôle montrent que cette méthode remplace la couleur du liquide par des pixels du décor. Pas de priorité de tri par matériau sur un seul composant de maillage.

### Conservation du stock et livraison
Recycler ne retire que le carton vide, jamais son contenu, les autres cartons, le stock ou l’argent. Le carton vide est consommé après fermeture, et le geste de jet est visuel, sans objet permanent ajouté à la sauvegarde. La palette accepte six cartons monoproduits, configurés au bureau via R puis E. La tête FIFO garde son étiquette et les autres restent sur la palette. Le JSON v10 sérialise la file après la tête et lit les fichiers v1–9 sans file supplémentaire.

### Inventaire compatible et limites physiques
Le registre garde ses plafonds historiques pour lire les anciennes sauvegardes. La sauvegarde v11 accepte le stock physique au-delà du plafond agrégé, valide chaque emplacement, et conserve les cartons supplémentaires au sol avec leurs positions. Les sommes, produits et prix continuent à être validés. Un agrandissement ancien reste acquis ; l’achat d’un nouveau est suspendu tant qu’il ne débloque pas de meuble réel.

### Terminal : économie et sauvegarde v12
Plafond de 10 par commande et 16 présents sur la palette. Un panier trop gros pour les places restantes ou le solde ne débite rien. La réception conserve le FIFO des cartons précédents. Départ : céréales, cola et orange ; licence Produits II au niveau 2, 15,00 €, coûts de départ et niveau par 12 ventes considérés provisoires. Anciennes sauvegardes : accès à tout le catalogue maintenu, sans frais ni débit de licence rétroactif. Les nouveaux produits sont commandables immédiatement ; les clients les demandent à l’ouverture suivante. Frais provisoires : 0,20 € par carton, réglables dans MarketTuning. Les sessions de test utilisent des sauvegardes isolées.


### Pipeline de matériaux ray tracing
Pour le profil de travail MarketEmpire, préférer le pipeline correct au repli transitoire (`r.RayTracing.NonBlockingPipelineCreation=0`). Ce choix est réversible et ne vaut pas validation du budget de trame.


### Mobilier du fond
Les deux rayons d’attente et le poste d’agrandissement ne font plus partie de la scène. Les anciennes données d’agrandissement restent lisibles ; le retrait d’un acteur ne modifie pas les sauvegardes ni l’accès aux licences.


### Mobilier et optique · 2 décembre 2026

Le réassort conserve les meubles joués de StoreV02 et leurs capacités. Les quatre gabarits de mobilier communiqués restent dans la fiche artistique. Les priorités de transparence portent sur le composant de maillage dans UE 5.8.4. Les essais antérieurs de réfraction écran sur le PET et le liquide effaçaient la couleur des boissons. Le profil Ultra conserve les affectations validées et garde les mipmaps pour les imprimés. [Fiche des archives](../ArtDirection/sheets/archives-boissons-mobilier.md)

### 2 décembre 2026 — Propriété des unités et manutention

Le registre conserve un propriétaire pour chaque unité, y compris entre la réserve et le rayon. Un employé déclenche une tournée sous 75 % de remplissage visible. Les articles déjà pris par les clients gardent leur place comptable jusqu’au règlement ou à l’abandon du panier. Le gabarit d’un carton récupéré limite son contenu, même après réaffectation à une autre référence.

Le schéma 13 conserve la pose du mobilier à côté des emplacements existants. Emballer le meuble réutilise ces mêmes données et suspend son accès. Le remplissage de tous les produits commence au fond du slot, y compris pour les packs de six. La tarification reste en centimes et le barème existant est conservé.

### 2 décembre 2026 — Achat, placement et revente du mobilier

Une étagère coûte 25 €, un réfrigérateur 60 €, un congélateur 90 €, une caisse 100 € et un rack de réserve 40 €. La revente rembourse la moitié du prix neuf. Les frais de livraison restent acquis au transporteur. Chaque meuble occupe une place dans la même commande de dix colis que les marchandises.

Le déplacement conserve les articles, les prix et les cartons de réserve. Le rangement exige de vider le meuble et de retirer les étiquettes, y compris celles en rupture. Les anciens meubles emballés avec leur stock peuvent être redéployés. Leur contenu doit être retiré avant revente.

Le schéma 15 enregistre les achats, les reventes, les colis en attente et les meubles reçus avec leur pose et leur inventaire. Chaque rack reçu possède quatre baies distinctes. Les caisses partagent la file de priorité du magasin. Le prix accepté au moment de la prise est conservé pour chaque unité jusqu’au règlement.

### Profil du magasin chargé · 2 décembre 2026

Le profil retenu conserve le Hit Lighting, les reflets de première couche et un rebond de réflexion et de réfraction. En rayon, le PET participe aux rayons secondaires et les trois liquides foncés emploient une variante opaque. La sortie 1080p utilise TSR à 77,7778 %. Cinq éclairages rectangulaires extérieurs sont traités hors MegaLights. Les deux sources du point de tri et celle du porche projettent leurs ombres en VSM. Les deux sources de remplissage côté rue éclairent les abords sans projeter d’ombre. Le traitement de ces éclairages réduit la variation temporelle sur les sols, le mur et la porte autour de la benne à 83,33 %. L’arbitrage sur la résolution interne tient compte du 1 % low sur deux parcours. [Résultats et captures](QUALIFICATION.md#storev02-chargé-sur-rtx-3080)

### Proportions des impressions de film

Le recalage de l’encre se fait dans les textures couleur à partir des distances mesurées sur les OBJ. Cette méthode préserve le dessin d’origine sur les deux grandes faces et les codes-barres sur les côtés. Les zones de plastique clair et les masques linéaires gardent leurs plis. Les deux importeurs et les quatre maillages concernés utilisent les dérivés de production. [Source du recalage](../Scripts/BuildPackFilmPrints.py)

Pour les rendus du 2 décembre, l’étal présenté est la gondole d’épicerie en service dans StoreV02. Le frigo est photographié portes fermées pour montrer les bouteilles à travers le vitrage. [Vue d’ensemble](Screenshots/Etal-et-Frigo/Ensemble.png)

## Caisse manuelle et caissiers, 2 décembre 2026

Le prix de chaque unité est figé au retrait du rayon. Le scan construit le ticket en centimes. La validation du montant carte ou du rendu exact déclenche ensemble la vente, le retrait des unités et l’XP. Échap libère le poste. Le prochain opérateur y retrouve le ticket en cours tant que le client attend.

Chaque poste accueille un client au tapis et quatre clients derrière lui. Le recrutement s’ouvre au niveau 2 après cinq tickets validés. Un ticket rapporte un point d’XP. Le caissier scanne un article toutes les 1,4 seconde.

Le schéma de sauvegarde 16 enregistre les tickets conclus, la réputation et les affectations aux postes. Une sauvegarde antérieure reprend avec ses ventes et ses stocks historiques, zéro ticket compté, aucune embauche et la réputation initiale de 50. Une transaction interrompue par un rechargement libère ses réservations et remet les unités en rayon.

### Flux client et prix en main

La main qui soulève un article déclenche ensemble son retrait visuel et la capture de son prix en centimes. Une même référence peut ainsi figurer sur deux lignes à des prix différents. Le paiement valide les unités et le montant du ticket en une seule opération. Un abandon restitue les unités à leurs emplacements.

Le magasin accueille jusqu’à 14 clients. Les arrivées sont espacées de 9 secondes en moyenne, avec une variation de 20 %. Entre 12 h et 14 h et entre 17 h et 19 h, la fréquence est multipliée par 2,4. Ces créneaux suivent l’horloge du terminal et sont réglables sur le spawner. Le client choisit la file admissible la plus courte et préfère un poste tenu à longueur égale.

Une vente ajoute deux points de réputation. Un produit introuvable ou trop cher en retire deux, une caisse pleine quatre et une attente expirée cinq. La réputation reste comprise entre 0 et 100. Les 45 secondes de patience sont réglables sur le client et le décompte se suspend pendant le service.

### Traitement local du verre et des films fins

Le verre du frigo emploie la transmission d’une feuille mince avec un reflet angulaire discret. Le PET, les liquides et le film conservent les normales du maillage et l’éclairage direct. L’encre du masque reste opaque et la couverture du plastique clair est réduite. Ces réglages préservent les reflets des surfaces opaques du magasin et les détails imprimés. [Réglages appliqués](RENDERING.md)

### Mobilier NoirBois et grille de stock

Les stations de vente conservent leurs identifiants, leurs seize emplacements et deux modules à la largeur d’origine. La profondeur du module suit la grille chargée depuis la sauvegarde. L’étal et la palette restent à l’échelle de l’archive. Le chêne, le noir mat et le vitrage des frigos sont partagés entre les objets concernés. [Cotes et matériaux](../ArtDirection/sheets/archives-boissons-mobilier.md#finition-noirbois-installée-dans-storev02)

## Extérieur après la pluie — 2 décembre 2026

Extérieur StoreV02 : un maillage porteur avec collision réelle remplace le sol et les bandes superposés. Textures originales 2K, pas de dépendance tierce. Feuilles mobiles par déplacement de sommets en matériau. Aucun changement de profil DLSS ou de logique de jeu.

## Projet Windows consolidé — 3 décembre 2026

Le projet courant, ses sources réimportables et ses tests se trouvent dans le même dépôt. Les parcours qui modifient une partie créent chacun un profil sous `Saved/QA/`. La vente et sa reprise utilisent le même profil. Les preuves retenues sont versionnées sous `Docs/`. La configuration propre au poste et les caches Unreal restent locaux.

L’historique Git et les archives de récupération permettent de retrouver les anciennes variantes. Le programme qui appliquait un ZIP v0.0.1 → v0.0.2 et son manifeste figé restent consultables à la révision `66bd005`.
