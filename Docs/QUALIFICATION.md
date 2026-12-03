# Qualification de Market Empire

## Prototype v0.0.1 — 30 novembre 2026

| Contrôle | État |
|---|---|
| Tests portables du noyau économique C++17 | PASS — 100 047 assertions, 100 000 transitions déterministes ; GCC avec ASan/UBSan, -Wall -Wextra -Werror -pedantic |
| Syntaxe Python du script éditeur | PASS via py_compile (pas d'exécution Unreal) |
| Descriptor JSON, intégrité archive, références de cartes | vérification statique |
| Build UE 5.8 UBT/UHT / MSVC | NON EXÉCUTÉ — moteur absent |
| Génération .umap/.uasset | NON EXÉCUTÉ — script livré |
| Automation Framework UE | NON EXÉCUTÉ — test livré |
| PIE et Standalone, visuel, collisions, commandes | NON EXÉCUTÉ |
| Persistance réelle et récupération après crash | NON EXÉCUTÉ |
| Performances RTX 3080, DLSS | NON EXÉCUTÉ, DLSS non installé |
| Git LFS et commit | NON EXÉCUTÉ — script livré, Git LFS absent ici |

## Recette à suivre dans Unreal après bootstrap
1. En Standalone depuis Boot, vérifier que le menu apparaît. N démarre une session explicite, puis tester déplacement et collisions sol/murs.
2. Approcher ORDER, viser la station à distance et E : -12 EUR, livraison 12. Répéter : aucun débit supplémentaire.
3. Retirer carton à DELIVERY : 12 transportées. Répéter : refus. Remplir SHELF : 12 visibles et 0 transportées. Vérifier message et visuel.
4. Attendre client ; CHECKOUT : +1,80 EUR et -1 article. Répéter trop vite : refus sans argent. Servir 12 clients : 39,60 EUR, 0 restant. Acheter UPGRADE : 14,60 EUR, capacité 24. Répéter : aucun débit. Commander un deuxième carton et vérifier stock.
5. Quitter et reprendre : solde, stock, upgrade et compteurs identiques. Corrompre une COPIE de la sauvegarde de test après sauvegarde de l'original : reprise refusée, pas de réécriture automatique. Restaurer l'original. Ne jamais toucher une sauvegarde réelle.
6. Revoir Output Log et captures, vérifier les entrées AZERTY/QWERTY, l'affichage aux résolutions 1080p/1440p, les délais de client et la navigation menu. Archiver dans Docs/Screenshots. Exécuter Run-UnrealTests.ps1 et conserver index.json/logs.
7. Mesurer profil GPU sur le poste, suivre RENDERING.md. Une capture ne suffit pas à valider les performances.

Verdict : sources de prototype et logique portable qualifiée ; **NO-GO pour appeler ce lot jouable vérifié dans Unreal ou livrer un build commercial.**

## Lot v0.0.2 — vérifications du 30 novembre 2026

| Contrôle | Résultat dans l'environnement de génération |
|---|---|
| Noyau économique C++ portable | PASS — 100 047 assertions, 100 000 transitions |
| Queue FIFO + ledger C++ portable | PASS — 905 565 assertions, 100 000 transitions mixtes |
| Sanitizers | ASan/UBSan activés, GCC, C++17, `-Wall -Wextra -Werror -pedantic` |
| Trajets fixes / obstacles | PASS — 59 800 tests de distance, rayon de sécurité 30 cm contre la géométrie statique et les stations ; ne prouve pas l'évitement dynamique dans UE |
| Fichiers art | 5 GLB valides structurellement et lisibles par trimesh (3 426 triangles), 8 PNG décodables, 7 WAV PCM mono 44,1 kHz |
| Python | `py_compile` PASS, API Unreal non exécutée |
| UBT/UHT, import Unreal, native maps, PIE, menu souris, porte, audio, rendu | NON EXÉCUTÉS ici |
| Ray tracing et performances GPU / DLSS | NON EXÉCUTÉS ; DLSS non installé |
| Higgsfield/Meshy | 0 génération ; sources originales procédurales provisoires |

### Recette historique du lot v0.0.2 sur le poste Windows
1. Installer le lot via Apply-Update ; vérifier la sauvegarde, aucune écriture des anciennes cartes et la compilation avec le MSVC déjà fonctionnel. Inspecter le JSON de bootstrap (5 modèles, matériaux, 7 sons attendus) et les logs d'import. Ouvrir `StoreV02` hors Play : architecture et stations doivent être visibles.
2. Play : quitter le magasin par la porte automatique et revenir. Observer un client sans stock entrer, inspecter le rayon et ressortir ; les ventes ne changent pas. Fermer avec O et vérifier qu'aucun nouveau client ne naît. Rouvrir.
3. Nouvelle partie : solde 30 €, commander (-12 €), retirer le carton, observer le carton transporté, remplir 12 unités. Observer les clients prendre leur panier, diminuer le stock libre, se ranger derrière la caisse. Encaisser uniquement le client en tête ; E rapide ne double pas la vente. Laisser un client impatient partir ; aucune vente, réserve libérée. Contrôler F1.
4. Servir 12 clients : solde 39,60 €, agrandir (25 €), solde 14,60 €, capacité 24. Vérifier sauvegarde/reprise, notamment une reprise avec réservations présentes (les unités impayées sont restituées au rayon). Ne pas altérer de sauvegarde réelle pour les essais de corruption.
5. M vers menu, confirmer nouvelle partie (sur sauvegarde de test uniquement), cliquer Continuer, F10 en Standalone. Vérifier affichage français et absence d'erreur console. Exécuter `Run-UnrealTests.ps1` : les tests `MarketEmpire.Economy.FullCycle` et `MarketEmpire.Customers.Queue` doivent passer. Captures réelles et profil GPU à conserver.

Verdict : sources et tests portables validés ; **NO-GO pour une version jouable certifiée ou une release commerciale tant que le done gate Unreal n'a pas été exécuté.**


## Vérification locale du lot client, français et sauvegarde (30 novembre 2026)

- Unreal 5.8.4 / UBT Win64 Development Editor : compilation et liaison réussies.
- `Saved/AutomationReports/20261130T224150487Z/index.json` : `CustomerCycle`, `FullCycle`, `SaveRecovery`, 3/3 réussis. Parcours client testé dans un monde Unreal jetable ; récupération testée avec fichier principal corrompu puis absent, sans écraser une copie de secours valide.
- Éditeur rouvert et démarrage de `StorePrototype` en PIE confirmé dans son nouveau journal, sans l’erreur CommonUI précédente au démarrage observé. Parcours complet à la souris, rendu inspecté et Standalone non vérifiés sur ce lot.


Correctif premier carton : UBT réussi et 3/3 tests Unreal (`Saved/AutomationReports/20261130T225157779Z/index.json`). Le test vérifie le refus de l’agrandissement prématuré, le remboursement unique d’une partie héritée bloquée et la réussite du premier achat après reprise.

## Intégration v0.0.2 sur Malo

Unreal 5.8 : build réussi sur copie ; 5/5 modèles, 27 matériaux, 7/7 sons ; 257 acteurs générés dans chacun des nouveaux niveaux. Trois tests Unreal réussis : file clients, économie (dont premier carton), récupération de sauvegarde. Recette interactive complète en attente.

## Correctif du voile blanc
Capture PIE 1280 × 720 examinée : carrelage, bois, rayons et couleurs de mobilier à nouveau visibles. Vérifiés : six matériaux raccordés à leur texture de couleur, contraste du carrelage, exposition, luminaires, absence du repli de matériau Nanite dans le journal du dernier démarrage. Capture : `Docs/Screenshots/StoreV02-eclairage-corrige.png`. Ce contrôle ne qualifie ni l'extérieur, ni la performance GPU, ni le photoréalisme final.

## Recette du rayon et des paniers, 1er décembre 2026

- Build MarketEmpireEditor Win64 Development réussi avec Unreal 5.8.4 / MSVC 14.50.35740. Tests MarketEmpire : 7 sur 7 après la dernière compilation.
- Parcours Reassort QA sur sauvegardes distinctes : PIE mixte 3 articles ; Standalone final mixte 2 articles. Un carton par produit, admission/animation du carton posé, 11 unités récupérées après la première pose, 24 unités (12 + 12), paiement unique et stocks cohérents.
- Captures Standalone 1600 × 900 : Docs/Screenshots/Reassort. Étiquettes 1,80 EUR lisibles, deux produits en rangées sur trois profondeurs et visibles dans le panier.
- Sauvegarde PIE originale et sa copie de secours comparées par SHA-256 avant / après : inchangées. Aucun changement de carte, de lumière globale ou de sauvegarde originale pendant la recette.
- Pas de mesure de performance représentative à 48 unités ou sur magasin complet ; pas de commit (ce dossier n'a pas de dépôt Git).

## 1er décembre 2026 : meubles séparés, portes et cartons
Build réussi. Sept tests d'automatisation réussis. Vérifications en PIE et Standalone sur des parties séparées : le carton étiqueté 11 unités se pousse puis se ramasse sans modifier son stock ; le cola est refusé au rayon sec et dans le frigo fermé ; F ouvre les battants ; les céréales et le cola restent sur les tablettes visées ; les clients prélèvent et paient les bons paniers. Capture du frigo fermé et de l'étiquette au sol dans Docs/Screenshots/Frigo-Cartons. Sauvegardes d'origine vérifiées inchangées. Pas de thermodynamique ni de modification de l'extérieur dans ce lot.


## 1er décembre 2026 : carton logistique

UBT réussi, 7 tests Unreal réussis, parcours de réassort complet réussi en Standalone et PIE. Déplacement par marche et affichage des 11 unités confirmés, même quantité au ramassage. Captures Standalone examinées. Aucune mesure de performance ni validation photoréaliste du magasin. Sauvegardes initiales inchangées.


## 1er décembre 2026 : travée pilote

Build et 7 tests Unreal réussis. Parcours de réassort sur sauvegardes temporaires réussi dans le jeu autonome et dans l'éditeur : porte fermée refusée, ouverture, 12 colas et 12 paquets de céréales en rayon, panier mixte encaissé. Captures Avant.png et Apres.png examinées, même angle et 1600 × 900. Le quadrillage observé dans les deux essais intermédiaires ne figure pas sur la prise retenue. Sauvegardes et carte d'origine inchangées. Ce lot ne qualifie ni le coût GPU ni le photoréalisme du magasin complet.


## 1er décembre 2026 : réassort par emplacement

UBT réussi et 8 tests Unreal réussis, dont le verrou à zéro, les étiquettes liées au même prix et les reprises de sauvegarde. Recette réelle en PIE et Standalone sur parties distinctes : carton réceptionné et posé, réassort ciblé, cola refusé au rayon sec et derrière des portes fermées, flèche Haut sur le prix du cola, panier mixte encaissé au nouveau prix. Capture examinée dans Docs/Screenshots/Reassort-Emplacements. Empreintes de la sauvegarde et de sa copie de secours inchangées.


## 1er décembre 2026 : nouveaux sodas

Compilation UBT réussie et 8 tests automatisés réussis. Parcours Orange en jeu autonome et Citron vert dans l'éditeur sur parties temporaires : commande via R/E, carton distinct, refus du rayon sec, placement dans le frigo ouvert, étiquette et prix propres, panier encaissé au prix attendu. Les deux sauvegardes originales ont conservé leurs empreintes jusqu'au lancement manuel.

### Réassort, saisie de prix et sauvegarde v7 (1ᵉʳ décembre)
UBT réussi et 8 tests Unreal réussis. Parcours avec clics et saisie par le champ de prix : eau de source en Standalone (SKU 4) et thé pêche en PIE (SKU 5), ventes mixtes comprises. Eau minérale (SKU 6) : commande, pose, retrait, repose et fenêtre de prix réussis ; le contrôle de vente mixte a échoué. Le prix saisi (1,90 €) était supérieur au plafond d’achat de ce scénario, qui applique 112 % au prix marché de 1,69 €. Ce cas n’est pas compté comme une recette complète réussie.
Captures : Screenshots/Reassort-Grille-Prix. La partie utilisateur a été rouverte après vérification des empreintes et copie de sécurité des deux fichiers de sauvegarde.

### Eau de source en lot (1er décembre 2026)
Unreal 5.8.4 : imports des deux maillages vérifiés (4 et 6 sections), compilation finale réussie, 8 tests Unreal réussis. En Standalone, le pack coûte 2,40 € à la commande, le frigo ouvert le refuse, le rayonnage sec affiche le vrai modèle et le client paie 3,60 € pour un seul produit. La sauvegarde de test et la migration du schéma 7 ont été vérifiées. Capture : Screenshots/EauSource-Pack/EauSource-Pack-Rayonnage.png. La partie d’origine a été rouverte à partir de la sauvegarde préservée; les essais ont utilisé des sauvegardes séparées.

Échelle Unreal mesurée à 1:1 : emballage 19,43 × 12,99 × 22,97 cm; bouteille 6,4 × 6,4 × 20,5 cm; carton logistique 44,83 × 33,58 × 37,55 cm. Première position déplacée vers l’allée pour le pack seul. UBT et 8 tests réussis, commande, pose et vente en jeu réussies. Capture : Screenshots/EauSource-Pack/EauSource-Pack-Premier-Rang.png.

### Archives 3D utilisateur
Sept modèles importés et vérifiés au niveau natif. Compilation réussie et 8 tests automatisés réussis, dont lecture du schéma 8. En jeu autonome : pack minéral froid refusé, pose en rayon sec en premier rang et vente distincte. En mode éditeur : nouveau carton fermé, animation des quatre rabats, lancer, reprise, soda orange en frigo et encaissement mixte validés. Captures relues : Screenshots/Archives-3D. Aucune sauvegarde de la scène de capture.

### Finition des boissons : preuve de contrôle
Compilation UBT réussie, 8 tests Unreal réussis. En jeu autonome, la commande, le refus du frigo, le rangement sec et la vente du pack minéral ont été rejoués. La capture native du magasin a été examinée : les teintes restent distinctes mais la fidélité aux planches de présentation n’est pas validée. Pas de preuve de performance GPU pour ce lot.

### Cartons, benne et packs : contrôle du 1er décembre
Compilation UBT réussie et 10 tests Unreal réussis, dont recyclage (stock intact), limite de six, FIFO et sauvegarde des commandes mixtes. Parcours joués sur sauvegardes de test : trois achats et trois cartons physiques pour le pack source dans l’éditeur, et pack minéral en jeu autonome ; refus de jeter le plein, retrait d’un seul carton, pose en rayon sec, recyclage du vide et encaissement. Captures relues dans Screenshots/Cartons-Palette-Packs. Pas de validation photoréaliste ni de mesure GPU pour ce lot.

### Plafond de rayonnage et plusieurs cartons au sol
UBT réussi, 11 tests Unreal réussis. Une copie isolée de la sauvegarde à 48 articles et un carton posé a reçu un deuxième carton selon le coût normal. Au clavier en jeu autonome : pose du 49e article sur une tablette compatible, puis jet du second carton. Au redémarrage, 49 articles et deux cartons recréés. Le fichier de test conserve séparément 8 colas et 11 céréales. La sauvegarde joueur n’a pas été modifiée par les tests.

### Terminal achats et licences
Terminal ouvert via l’interaction en PIE et en jeu autonome ; retour FPS vérifié par Échap et la croix, contrôle caméra et curseur. Panier de deux sur partie neuve, et dix cartons mixtes avec trois précédents sur une partie synthétique : 13 instances physiques à l’extérieur, un seul débit au solde exact malgré la double validation, puis retrait de la tête FIFO. 12 tests Unreal réussis, dont rejet de 11 cartons et d’un solde inférieur d’un centime, absence de débit pour palette pleine et achat de licence. Achat de licence exercé au niveau du registre ; cycle client suivant et emballage Shipping non rejoués pour ce lot.

### Repli du pipeline RTX
UBT Win64 Development : reussi. 12 tests Unreal reussis. Sur RTX 3080, DX12/SM6 et ray tracing actif : StoreV02 jouable en PIE de test ; session autonome repartie de la configuration du projet, 2 cartons et un seul debit, reprise d'un carton dehors. Aucun message de repli PSO dans les deux journaux de test. Capture du terminal verifiee pendant la compilation initiale ; la stabilite des temps de trame et un parcours a chaud etendu ne sont pas qualifies. Session principale non redemarree.

### Retrait du mobilier inutilise
UBT reussi, 12 tests sur 12. Verification native : 19 acteurs retires par niveau, quatre stations originales utiles conservees, frigo de jeu cree comme avant. Sur une partie neuve autonome, le terminal ouvre, deux cartons sont commandes avec un seul debit et un carton est recupere dehors. Capture du terminal verifiee pendant la chauffe des shaders. Partie joueur relancee en PIE sur StoreV02 ; empreintes des sauvegardes identiques au checkpoint avant relance. DX12 RTX actif.


## 2 décembre 2026 · StoreV02, profil Ultra et dépôt de cartons

**UE 5.8.4, Win64 Development Editor, RTX 3080 10 Go, i7-12700K, DX12/SM6.** Le commandlet a enregistré douze textures Sharpen4 et le volume de StoreV02 dans le projet principal. Une seconde exécution a relu douze textures et signalé zéro modification. Compilation UBT réussie. Sur l’instantané du lot, les 13 tests Automation ont réussi sans avertissement dans leurs résultats. Le contrôle de la benne couvre la rotation, les bornes, le refus d’une visée hors cuve et la réception lors d’une image longue.

En PIE avec le pack de source puis en Standalone avec le pack minéral, la benne refuse le carton plein. Le joueur pose un pack sur la tablette existante, ferme le carton vide et le recycle. Un client achète le pack. Chaque partie isolée finit avec une commande, une vente à 3,60 €, 31,20 € en caisse et zéro unité en rayon. Après redémarrage depuis Boot, la commande Continuer du menu ouvre StoreV02. La sauvegarde de contrôle y retrouve la même vente et le même solde.

Les valeurs relues en PIE comprennent les onze propriétés du volume, le mode Hit Lighting pour les reflets (2), les groupes de qualité effectifs, le TSR à 100 % et son historique à 200 %. La vue autonome montre la plaque de tri et le prix du rayon lisibles. Du bruit subsiste sur le sol et les surfaces près de la benne après le changement de point de vue. Les vingt messages `LogAutomationTest: Error: Condition failed` apparaissent au démarrage de l’éditeur avant les tests, également dans le journal antérieur du 2 décembre. Le journal Standalone de ce parcours ne contient pas d’entrée de niveau Error. [Pack en rayon](Screenshots/Ultra-Depot/Pack-En-Rayon.png) · [Benne](Screenshots/Ultra-Depot/Benne-Exterieure.png)

| Mesure Standalone en 1920 × 1080 natif | Parcours avec achat, jet et vente | Dernières 60 s après la vente |
|---|---:|---:|
| Images / durée | 5 500 / 133,28 s | 2 225 / 60,01 s |
| Images/s moyennes | 41,27 | 37,08 |
| 1 % low | 13,93 images/s | 14,86 images/s |
| Trame médiane / p99 | 23,65 / 43,53 ms | 25,74 / 47,25 ms |
| GPU médian | 19,10 ms | 16,00 ms |
| Game Thread / Render Thread médians | 2,56 / 23,49 ms | 2,56 / 25,43 ms |
| Pic mémoire vidéo locale UE | 3 166 Mio | 3 166 Mio |

Le CSV UE mesure les images rendues. Le 1 % low vaut 1 000 divisé par la durée moyenne, en ms, du centième des trames les plus lentes, arrondi à la trame supérieure. Une autre recette Unreal utilisait le même GPU pendant une partie de la mesure. Le budget 1080p60 reste à qualifier en magasin chargé sur machine dédiée. Le profil de diffusion commerciale et le DLSS restent à qualifier.

Dans le dossier principal, après intégration du travail parallèle sur les cartons et la réserve, une nouvelle compilation UBT a réussi. Les 17 tests du projet ont réussi sans avertissement dans le rapport. Le refus du carton plein, le recyclage du vide et la vente du pack ont été rejoués en PIE puis en Standalone sur cette compilation. L’éditeur principal a rouvert StoreV02 avec le ray tracing actif. Les empreintes SHA-256 de la sauvegarde joueur et de sa copie de secours correspondent aux valeurs prises avant intervention.

### 2 décembre 2026 — Mise en rayon et logistique

| Vérification | Résultat observé |
|---|---|
| UBT sur UE 5.8.4 | MarketEmpire et MarketEmpireEditor, Win64 Development, compilés avec succès |
| Automation Framework | 18 tests réussis, 0 échec, 0 avertissement dans les résultats des tests |
| Noyau portable MSVC C++17 | 100 079 vérifications du registre et 1 148 142 vérifications de la file et du registre, dont 200 000 transitions déterministes au total |
| Parcours terminal → réserve → employé en PIE et en Standalone | Un carton commandé, 1 unité posée par le joueur, 11 rangées par l’employé, 12 en rayon, carton vide recyclé à la benne |
| Mobilier et prix | Emballage par C, déplacement par T, déballage et saisie de 1,95 € via le champ Slate, validation par Entrée |
| Reprise en Standalone | Depuis MainMenuV02, « Continuer » restaure le rayon autour de (331, 225) cm, ses 12 unités, le solde de 17,80 € et l’étiquette à 1,95 € |
| Interaction joueur et vente | Lancer Chaos, poussée au sol, reprise, refus du cola sur meuble sec et portes fermées, retrait au clic droit, achat mixte de deux articles en caisse |
| Sauvegardes | Migration d’une partie de schéma 12, tests des formats antérieurs, transfert d’un carton partiel en cours de tournée, rejet de quantités ou poses corrompues et restauration depuis la copie de secours |
| Compatibilité thermique | Un congélateur natif facultatif est enregistré et testé dans un monde de test. Le catalogue joué en magasin couvre le sec et le réfrigéré |
| Ressources | Réutilisation des maillages et matériaux du projet. Aucun nouvel import de contenu tiers pour ce lot |

Les captures Standalone ont été examinées. La fenêtre de prix montre la saisie de 1,95 € et la marge de 0,95 €. La réglette affiche 1,95 € après redémarrage. La réserve et l’employé utilisent les visuels de prototype. [Réserve](Screenshots/Logistique/Logistique-Reserve.png) · [Employé](Screenshots/Logistique/Logistique-Reassort.png) · [Mobilier emballé](Screenshots/Logistique/Logistique-Mobilier-Emballe.png) · [Fenêtre de prix](Screenshots/Logistique/Logistique-Prix.png) · [Reprise du rayon](Screenshots/Logistique/Logistique-Reprise-Magasin.png)

**Performance.** Sur RTX 3080 et i7-12700K, le parcours Standalone DX12 en 1 920 × 1 080 a enregistré 265 trames rendues en 29,26 s, soit 9,06 images/s de moyenne. Le 1 % low atteint 0,54 image/s, calculé sur les trois trames les plus lentes. Les médianes sont de 3,05 ms sur le Game Thread, 91,60 ms sur le Render Thread et 86,22 ms sur le GPU. La mémoire physique du processus atteint 3 252 Mio et la mémoire vidéo locale rapportée par Unreal 3 106 Mio. Les captures d’écran et un autre éditeur Unreal ouvert sur le poste font partie des conditions de mesure. Le budget 1080p60 reste ouvert. [Trames du profil Unreal](Profils/Logistique-1080p.csv)

Le PIE a affiché un dépassement du budget de mémoire vidéo de 225 Mio sur une capture. Les tests fonctionnels ont abouti. La performance en magasin chargé, l’écoute des effets sonores et le build Shipping restent à qualifier.

## StoreV02 chargé sur RTX 3080

Deux parcours de 72 s avec les mêmes lumières donnent **100,22 FPS en moyenne et 65,57 FPS au 1 % low** en sortie 1080p à 77,7778 %. Le premier passage atteint 66,12 FPS au 1 % low, le second 65,08. Au total, 6 trames sur 14 433 dépassent 16,67 ms, soit 99,96 % dans le budget. La trame la plus longue dure 25,69 ms. En 1440p natif, le même éclairage donne 52,30 FPS de moyenne et 34,85 FPS au 1 % low.

### Parcours et résultats

Le 2 décembre 2026, StoreV02 a été mesuré en Standalone sous Windows, DX12/SM6, sur Core i7-12700K, RTX 3080 10 Go et pilote 621.24. Les passages de production ont lieu sur le projet principal avec une seule session Unreal active. Le magasin contient 512 bouteilles, 80 packs de six et deux clients. Après 48 s de chauffe, le CSV couvre 72 s, avec trois boucles de quatre vues de six secondes. Les neuf captures sont prises après la fermeture du CSV. Résolution dynamique, VSync, limite de FPS et génération d’images sont désactivées. Le 1 % low vaut 1 000 divisé par la durée moyenne, en ms, des trames les plus lentes, en arrondissant leur nombre au supérieur. L’agrégat réunit les trames des deux CSV avant de recalculer tous les indicateurs. [Parcours](../Source/MarketEmpire/Private/Tests/MarketRenderBenchmark.cpp) · [Calcul des indicateurs](../Scripts/AnalyzeRenderCsv.py)

| Parcours | Trames | FPS moyens / médians | 1 % low | P99 trame (ms) | > 16,67 ms | Dans le budget |
|---|---:|---:|---:|---:|---:|---:|
| Témoin 1080p natif | 3 343 | 46,43 / 44,26 | 19,19 | 49,46 | 1 748 | 47,71 % |
| Tri seul, 1080p natif | 5 848 | 81,22 / 79,40 | 54,46 | 17,65 | 200 | 96,58 % |
| Tri seul, TSR 83,33 % | 6 810 | 94,57 / 93,29 | 62,94 | 15,29 | 4 | 99,94 % |
| Abords, 83,33 % A | 6 690 | 92,91 / 92,80 | 54,61 | 15,16 | 21 | 99,69 % |
| Abords, 83,33 % B | 6 844 | 95,05 / 94,09 | 63,10 | 14,94 | 7 | 99,90 % |
| Abords, 83,33 % A+B | 13 534 | 93,98 / 93,50 | 58,58 | 15,04 | 28 | 99,79 % |
| Abords, 77,78 % A | 7 231 | 100,42 / 99,69 | 66,12 | 14,45 | 2 | 99,97 % |
| Abords, 77,78 % B | 7 202 | 100,02 / 99,34 | 65,08 | 14,41 | 4 | 99,94 % |
| Abords, 77,78 % A+B | 14 433 | 100,22 / 99,53 | 65,57 | 14,45 | 6 | 99,96 % |
| Témoin 1440p natif | 2 076 | 28,83 / 30,53 | 11,96 | 79,18 | 1 762 | 15,13 % |
| Tri seul, 1440p natif | 3 762 | 52,25 / 50,39 | 35,67 | 26,45 | 2 589 | 31,18 % |
| Abords, 1440p natif | 3 766 | 52,30 / 50,79 | 34,85 | 26,96 | 2 577 | 31,57 % |

Le témoin utilise quatre rebonds de réflexion et quatre de réfraction. Le réglage intermédiaire à deux rebonds de chaque a précédé le réglage de production à un de chaque. Le profil intermédiaire « Tri seul » applique le chemin classique aux deux lampes du point de tri. Le profil « Abords » l’étend à trois sources extérieures. Cinq éclairages rectangulaires extérieurs sont traités hors MegaLights. Les deux sources du point de tri et celle du porche projettent leurs ombres en VSM. Les deux sources de remplissage côté rue éclairent les abords sans projeter d’ombre. Une sortie 1 920 × 1 080 utilise une image interne d’environ 1 600 × 900 à 83,33 % et d’environ 1 493 × 840 à 77,78 %. Les essais « natif » conservent 100 % de la résolution de sortie.

[Témoin 1080p natif](Profils/StoreV02-Charge-Avant-1080p.csv) · [Tri seul, 1080p natif](Profils/StoreV02-Charge-RTX3080-1080p-Natif.csv) · [Tri seul, TSR 83,33 %](Profils/StoreV02-Charge-RTX3080-1080p.csv) · [Abords, 83,33 % A](Profils/StoreV02-Abords-1080p-A.csv) · [Abords, 83,33 % B](Profils/StoreV02-Abords-1080p-B.csv) · [Abords, 77,78 % A](Profils/StoreV02-Abords-Marge-1080p-A.csv) · [Abords, 77,78 % B](Profils/StoreV02-Abords-Marge-1080p-B.csv) · [Témoin 1440p natif](Profils/StoreV02-Charge-Avant-1440p.csv) · [Tri seul, 1440p natif](Profils/StoreV02-Charge-RTX3080-1440p-Natif.csv) · [Abords, 1440p natif](Profils/StoreV02-Abords-1440p-Natif.csv)

| Vue, FPS moyens / 1 % low | Témoin 1080p natif | Tri seul 83,33 % | 83,33 % A+B | 77,78 % A+B | Témoin 1440p natif | 1440p natif |
|---|---:|---:|---:|---:|---:|---:|
| Magasin | 25,22 / 17,60 | 73,66 / 60,65 | 74,12 / 45,16 | 77,94 / 61,50 | 15,30 / 11,22 | 42,97 / 32,81 |
| Bouteilles | 33,88 / 22,15 | 92,01 / 72,65 | 92,51 / 73,89 | 97,91 / 77,88 | 19,70 / 12,47 | 51,14 / 40,76 |
| Packs | 38,85 / 24,43 | 90,03 / 69,85 | 90,66 / 70,26 | 96,91 / 74,71 | 23,72 / 17,13 | 47,65 / 35,59 |
| Benne | 87,90 / 46,43 | 122,61 / 90,37 | 118,64 / 80,50 | 128,13 / 91,85 | 56,68 / 25,00 | 67,49 / 47,49 |

### GPU, CPU et mémoire

| Parcours | GPU moyen (ms) | Jeu médian / max. (ms) | Rendu / RHI médians (ms) | Pic RAM / VRAM (Mio) |
|---|---:|---:|---:|---:|
| Témoin 1080p natif | 21,06 | 2,19 / 24,50 | 22,70 / 3,31 | 3 368 / 3 101 |
| Tri seul, TSR 83,33 % | 10,11 | 1,78 / 23,95 | 10,71 / 2,77 | 3 208 / 3 024 |
| Abords, 83,33 % A | 10,08 | 1,89 / 25,43 | 10,78 / 2,87 | 3 203 / 3 023 |
| Abords, 83,33 % B | 9,98 | 1,77 / 23,07 | 10,63 / 2,75 | 3 235 / 3 029 |
| Abords, 83,33 % A+B | 10,03 | 1,83 / 25,43 | 10,70 / 2,81 | 3 235 / 3 029 |
| Abords, 77,78 % A | 9,42 | 1,80 / 25,70 | 10,04 / 2,71 | 3 201 / 2 847 |
| Abords, 77,78 % B | 9,46 | 1,78 / 23,57 | 10,07 / 2,73 | 3 216 / 2 847 |
| Abords, 77,78 % A+B | 9,44 | 1,79 / 25,70 | 10,05 / 2,72 | 3 216 / 2 847 |
| Témoin 1440p natif | 34,16 | 2,38 / 23,94 | 33,08 / 3,50 | 3 388 / 3 800 |
| Tri seul, 1440p natif | 18,65 | 2,11 / 27,49 | 19,86 / 3,23 | 3 205 / 3 821 |
| Abords, 1440p natif | 18,47 | 2,12 / 30,55 | 19,71 / 3,19 | 3 207 / 3 822 |

Sur le premier passage des abords à 83,33 %, la trame la plus lente dure 59,44 ms. Les compteurs de cette ligne indiquent 3,70 ms sur le fil de jeu et 13,53 ms sur le GPU. Le maximum du fil de jeu sur le parcours atteint 25,43 ms, pour une médiane de 1,89 ms. Les enregistrements décrivent la pointe sans établir sa cause. Sur les deux passages retenus, les temps GPU moyens sont de 9,42 et 9,46 ms. Le budget de mémoire vidéo locale indiqué par le pilote est de 9 283 Mio.

| Passe GPU, ms moyens | Témoin 1440p | Tri seul, 1440p | Abords, 1440p |
|---|---:|---:|---:|
| LumenReflections | 18,502 | 3,035 | 2,907 |
| MegaLights | 6,258 | 4,844 | 4,560 |
| TemporalSuperResolution | 2,517 | 2,504 | 2,424 |
| ShadowDepths | 1,060 | 1,136 | 1,165 |
| Translucency | 1,304 | 1,458 | 1,407 |
| FrontLayerTranslucencyGBuffer | 0,135 | 0,553 | 0,530 |
| LumenScreenProbeGather | 0,215 | 0,209 | 0,207 |
| RayTracingScene | 0,233 | 0,253 | 0,258 |

La moyenne GPU diminue de 15,69 ms entre le témoin et le profil aux abords en 1440p natif. Le temps de la passe LumenReflections baisse de 15,59 ms. Les variations cumulent les effets des réglages de ray tracing, du cache, des couches optiques, de la géométrie et de l’éclairage. Les compteurs de passe peuvent se recouvrir.

### Matières, imprimés et abords de la benne

Le rayon trie ses composants instanciés selon les priorités liquide −1, PET 0, film +1 et poignée +2. Le PET reste présent dans la scène de ray tracing. Liquide, film et poignée restent visibles au rendu primaire. Le cola, le thé pêche et le soda orange utilisent un liquide opaque teinté en rayon. Les modèles de référence conservent les couples IOR / rugosité de 1,57 / 0,05 pour le PET, 1,33 / 0,02 pour les liquides, 1,51 / 0,08 pour le film et 1,52 / 0,03 pour le vitrage. Le compteur de stock porte sur les instances primaires. [Contrats et limites du tri](../ArtDirection/sheets/archives-boissons-mobilier.md)

Les comparaisons portent sur des recadrages à l’échelle 1:1. Les colonnes « Profil A » et « Profil B » correspondent aux deux passages retenus à 77,7778 %. Le RMS temporel mesure la variation de luminance sur 8 bits entre +3 s et +4 s après l’arrêt. Le RMS spatial compare chaque pixel à la moyenne de ses quatre voisins directs. Sur les dalles, ce résidu inclut la texture du sol.

| Zone | Témoin 1080p, temporel / spatial | Profil A, temporel / spatial | Profil B, temporel | Témoin puis abords en 1440p, temporel |
|---|---:|---:|---:|---:|
| Sol gauche | 0,615 / 1,169 | 0,471 / 1,262 | 0,493 | 0,645 → 0,509 |
| Sol droit | 0,756 / 1,394 | 0,735 / 1,302 | 0,731 | 0,803 → 0,763 |
| Sol gauche à l’ombre | 0,422 / 0,756 | 0,335 / 0,627 | 0,331 | 0,475 → 0,348 |
| Mur clair | 0,733 / 0,677 | 0,709 / 0,642 | 0,728 | 0,729 → 0,777 |
| Soubassement | 0,520 / 0,615 | 0,485 / 0,489 | 0,476 | 0,535 → 0,447 |
| Panneau de porte | 0,689 / 0,862 | 0,633 / 0,940 | 0,618 | 0,728 → 0,645 |
| Flanc de cuve | 0,350 / 1,227 | 0,353 / 0,775 | 0,364 | 0,357 → 0,352 |
| Fond de cuve | 0,411 / 0,504 | 0,345 / 0,366 | 0,352 | 0,426 → 0,359 |
| Couvercle | 0,468 / 0,383 | 0,400 / 0,320 | 0,405 | 0,458 → 0,404 |
| Imprimé « EAU » | 0,855 / 16,884 | 0,910 / 14,818 | 0,817 | 0,646 → 0,822 |

À 83,33 %, les deux répétitions réduisent le RMS temporel extérieur par rapport aux deux lampes du tri sur les six zones. Sur le sol ombré il passe de 0,530 à 0,349 et 0,342, et sur la porte de 0,750 à 0,611 et 0,595. En 1440p natif, la porte est plus stable tandis que le mur clair varie davantage. Le résidu spatial du flanc de cuve passe de 1,087 à 1,137, celui du fond de 0,503 à 0,323.

Sur le lettrage « EAU », le gradient RMS normalisé à pose stabilisée vaut 0,618 pour le témoin 1080p, 0,603 sur le premier passage retenu et 0,602 sur le second. En 1440p natif, il évolue de 0,522 à 0,522. Le grand texte reste lisible et le microtexte est plus difficile à suivre en déplacement. La poignée du pack d’eau de source reste bleue. Le film a un voile clair et des reflets mouchetés sur les bouchons. Sur la zone film/bouteilles, la luminance moyenne passe de 137,43 à 159,55 en 1080p. Une seule image par passage permet d’examiner ce film.

[Imprimé](Screenshots/StoreV02-RTX3080/Imprime-Avant-Apres-1080p.png) · [Étiquette en mouvement](Screenshots/StoreV02-RTX3080/Etiquette-Mouvement-Final-1080p.png) · [Film](Screenshots/StoreV02-RTX3080/Film-Avant-Apres-1080p.png) · [Cuve](Screenshots/StoreV02-RTX3080/Ombre-cuve-Avant-Apres-1080p.png) · [Extérieur](Screenshots/StoreV02-RTX3080/Exterieur-Benne-Avant-Apres-1080p.png) · [Vue du magasin](Screenshots/StoreV02-RTX3080/Ensemble-Final-1080p.png) · [Coordonnées des recadrages](Screenshots/StoreV02-RTX3080/zones.json)

Chaque mesure utilise son propre dossier de sauvegarde. La recette de jeu comprend la compilation UBT, 25 tests réussis sans avertissement dans les tests, le PIE, le Standalone et la vérification des 16 maillages à LOD. Le bouton Continuer du menu natif a repris le schéma 13 avec 12 unités de céréales, un solde de 17,80 € et le prix de 1,95 €. La vérification des fichiers confirme que les sauvegardes joueur sont intactes. La validation générale du projet reste ouverte sur le déplacement d’un rayon plein et le matériau d’aperçu mobilier manquant dans le chantier parallèle. Les droits commerciaux des archives restent à documenter avant diffusion. [Preuves de recette](Profils/StoreV02-RTX3080-Recette.json) · [Registre des licences](../Content/MarketEmpire/ThirdParty/LICENSES.md)

### Terminal, licences et mobilier en magasin

Recette du 2 décembre 2026 dans StoreV02, sous Unreal Engine 5.8.4 pour Windows. Les scénarios utilisent des dossiers de partie dédiés. Les journaux du dernier achat, de la vente, du réassort, de la revente et de la reprise ont été contrôlés entre le début et la fin de chaque parcours. Aucun avertissement ou erreur de gameplay n’y subsiste.

| Parcours | Résultat observé |
|---|---|
| Compilation et contrats | Les cibles Win64 Development éditeur et jeu ont compilé sous UBT. Automation Framework a réussi les 26 tests du projet sans avertissement dans le rapport, dont les migrations, le repli sur la copie de secours, les prix acceptés par unité et la livraison mixte. Les suites portables MSVC comptent 1 248 221 vérifications. |
| Catalogue en PIE | Viser le bureau puis l’écran, ouvrir le terminal, filtrer, rechercher au clavier, ouvrir le bureau et revenir au marché. Le panier atteint son plafond de dix cartons, bloque une dépense excessive et valide ensuite un carton à 12,20 €. Le joueur retrouve le contrôle FPS avec 17,80 €. |
| Licence en Standalone | Un magasin de niveau 2 acquiert la licence Boissons pour 15 €. Le catalogue propose immédiatement les références débloquées. Un pack d’eau à 2,40 €, une étagère à 25 € et 0,40 € de livraison laissent 4,20 € sur les 47 € de départ. |
| Mobilier en PIE et en Standalone | Acheter une étagère et douze céréales, récupérer le colis, refuser un chevauchement, annuler, tourner de 15° et poser. Le rayon refuse le rangement avec un article puis avec son étiquette en rupture. Après retrait de l’étiquette, le meuble est remis en carton et revendu 12,50 €. Les douze céréales sont conservées et le solde final vaut 14,50 €. |
| Rayon garni en PIE et en Standalone | Un employé prend onze unités en réserve et les ajoute à celle déjà posée. Déplacer le rayon conserve les douze unités et leur étiquette. La nouvelle réglette affiche 1,95 €. |
| Vente et fermeture en PIE et en Standalone | Un client règle les 1,80 € acceptés pour sa céréale. La fermeture attend son départ. Le JSON relu contient 19,60 € en caisse et onze unités dans le carton. |
| Reprise depuis MainMenuV02 | « Continuer » restitue la pose de l'étagère achetée, son unique instance de céréales, son étiquette, onze unités en main et 2 € en caisse. La réglette affiche 1,80 €. |

Le catalogue montre les trois produits de départ et les articles sous licence en filaire. Le panier distingue les deux types de colis et présente les frais avant validation. [Catalogue](Screenshots/Terminal-Mobilier/TerminalUX-Catalogue.png) · [Panier mixte](Screenshots/Terminal-Mobilier/TerminalUX-Panier-Mixte.png) · [Licence disponible](Screenshots/Terminal-Mobilier/TerminalUX-Licence-Achetable.png)

Le graphe du matériau de prévisualisation compense l’exposition du magasin. La silhouette apparaît cyan sur un sol libre et rouge lors d’un chevauchement. L’invite FPS est assez basse pour laisser le prix de la réglette lisible. Le client et l’employé ont contourné le nouvel obstacle en Standalone sur le NavMesh Recast. Après le dégagement, ils ont rejoint la destination exacte. Le parcours couvre la bordure du trottoir et un point de flânerie devenu inaccessible.

**Profil du parcours mobilier.** En Standalone DX12, sur RTX 3080 et i7-12700K, le parcours en sortie 1 920 × 1 080 utilise TSR à 77,78 %. Le profil à chaud sans capture d’écran compte 2 427 trames en 17,79 s, soit 136,40 FPS rendus de moyenne et 75,14 FPS au 1 % low. Les médianes sont de 2,11 ms sur le Game Thread, 7,21 ms sur le Render Thread et 6,58 ms sur le GPU. Les maxima sont de 3 181 Mio pour le processus et 2 848 Mio de mémoire vidéo locale. Le calcul du 1 % low utilise le temps moyen des 25 trames les plus lentes. La recette de navigation sans rendu a utilisé le CPU pendant une partie de la mesure. [Trames du parcours mobilier](Profils/Mobilier-1080p.csv)

[Colis livré](Screenshots/Terminal-Mobilier/FurnitureUX-Colis.png) · [Placement valide](Screenshots/Terminal-Mobilier/FurnitureUX-Fantome.png) · [Chevauchement refusé](Screenshots/Terminal-Mobilier/FurnitureUX-Chevauchement.png) · [Rayon après reprise](Screenshots/Terminal-Mobilier/FurnitureUX-Reprise.png)

Le premier passage, avec écritures des captures de preuve, atteignait 117,68 FPS de moyenne et 9,38 FPS au 1 % low. Ces mesures concernent le parcours d’achat, pose et revente. Le [profil de référence en magasin chargé](#storev02-chargé-sur-rtx-3080) a été mesuré séparément. La session interactive de l’éditeur a aussi joué dans sa propre sauvegarde pendant le lot. Les scénarios automatisés ont utilisé exclusivement leurs répertoires isolés.

## Impressions des packs d’eau

Le témoin montrait du texte élargi sur les films bleu et vert et, sur la face du pack minéral, trois noms de bouteilles lisibles sous le titre. La longueur de l’enveloppe est de 59,21 cm pour 20,57 cm de haut. À mi-hauteur, deux intervalles UV de même largeur pouvaient couvrir de 0,32 à 0,68 cm de film. Les textures couleur corrigées mesurent 4 096 × 1 024, avec mipmaps Sharpen4. Les masques linéaires mesurent 2 048 × 1 024. Le bandeau d’encre couvre les lignes 370 à 720 incluses, passées de 235 à 255 d’opacité. Les 673 autres rangées gardent la transparence et les plis de l’archive. Sur les deux faces étroites du pack minéral, le cartouche clair dépasse désormais les derniers chiffres du code-barres d’au moins 1 mm, avec un contraste encre/fond de 18,47:1 dans le dessin. [Génération](../Scripts/BuildPackFilmPrints.py) · [Contrôle des proportions sur les quatre faces](../Scripts/CheckPackFilmPrints.py)

| Contrôle | Dessin à plat | Avant | Après |
|---|---:|---:|---:|
| Rapport largeur/hauteur du E du titre bleu, projection frontale | 0,864 | 1,695 | 0,863 |
| Rapport largeur/hauteur du E du titre vert, projection frontale | 0,690 | 1,088 | 0,680 |
| Titre bleu sur la capture de StoreV02, pixels | — | 606 × 38 | 459 × 37 |
| Titre vert sur la capture de StoreV02, pixels | — | 455 × 34 | 379 × 34 |

Deux passages photo en Standalone sur une copie de StoreV02 utilisent la même gondole, les maillages instanciés de production et cinq poses identiques. La comparaison de face se lit à l’échelle 1:1, en sortie 1 920 × 1 080 avec TSR à 77,78 %. Le titre et la contenance sont lisibles sur chaque pack, les codes-barres se trouvent sur les petites faces et les noms des bouteilles ont disparu derrière l’encre. Des reflets pâles et étirés restent visibles dans les épaules des bouteilles, au-dessus du bandeau. [Bandeaux avant et après](Screenshots/Impressions-Packs/Packs-Face-Avant-Apres.png) · [Deux packs de trois quarts](Screenshots/Impressions-Packs/Packs-TroisQuarts-Apres.png)

La réouverture de l’éditeur sur le projet principal confirme les dimensions, le MD5 des quatre fichiers importés, les mipmaps couleur, les masques linéaires et les affectations aux deux packs complets et aux deux films instanciés. La compilation UBT a réussi. Les 26 tests Automation passent sans avertissement. Le lanceur strict a relevé les 20 messages connus des tests internes de l’éditeur au démarrage du PIE. Le journal de jeu du PIE et celui du Standalone sont propres après initialisation. En PIE et en Standalone, le réassort, la vente du pack et le recyclage du carton vide ont été vérifiés. [Réimport et vérification](../Scripts/Run-PackFilmPrints.ps1)

Le magasin chargé compte 512 bouteilles, 80 packs et deux clients. Chaque passage en Standalone dure 72 s après 48 s de chauffe, en sortie 1080p avec TSR à 77,78 % et un seul processus Unreal sur la RTX 3080.

| Version de l’impression | FPS moyens | 1 % low | Trames au-delà de 16,67 ms |
|---|---:|---:|---:|
| Bandeaux recalés et opaques | 96,58 | 64,59 | 2 / 6954 |
| Version définitive, cartouche minéral agrandi | 92,65 | 59,95 | 25 / 6671 |

La reprise du second passage définitif a été écartée, car une session interactive a ouvert le projet pendant la mesure. Sur le passage définitif complet, 24 des 25 dépassements ont eu lieu dans la vue générale du magasin et un dans la vue des packs. [Trames des deux passages complets](Profils/StoreV02-Impressions-Packs-1080p.csv)

## Visibilité des boissons en rayon

Les treize vues à caméra fixe ont été prises en Standalone sur une copie de la carte StoreV02 du projet principal. Chaque paire conserve la même caméra, la même lumière et les mêmes produits. Le frigo reste fermé. Seuls les deux vitrages sont masqués pour la référence, les cadres et les poignées restant à leur place. Pour le pack d’eau de source, une seconde référence masque le film extérieur et conserve les six bouteilles et la poignée. Les photos utilisent une sortie de 1 920 × 1 080, TSR à 77,78 % et la RTX 3080 10 Go.

| Contrôle en rayon | Avant | Après |
|---|---:|---:|
| Contraste du titre eau de source de face, en % de la référence sans vitre | 74,1 % | 98,9 % |
| Contraste du titre minéral de trois quarts, en % de la référence sans vitre | 80,3 % | 91,8 % |
| Écart de luminance RMS avec et sans film sur les cols, niveaux sur 255 | 25,62 | 2,94 |
| Écart RMS sur les cannelures des épaules, niveaux sur 255 | 10,73 | 0,72 |

Le titre eau de source observé à travers la porte était décalé de 15 pixels en hauteur par rapport à la référence sans verre. Le décalage mesuré après correction est nul. Le contraste local des titres sur les packs passe de 0,919 à 0,938 pour l’eau de source et de 0,945 à 0,955 pour la minérale. Les textures et leurs mipmaps Sharpen4 sont conservées. Sur la vue du frigo entier, les six références conservent de 95,5 à 99,4 % du contraste des étiquettes témoins. Un reflet discret reste visible de trois quarts sur le fond sombre du frigo. [Vitrage de face et de trois quarts](Screenshots/Optique-Rayons/Frigo-Vitrage-Avant-Apres.png) · [Cols, épaules et imprimés des deux packs](Screenshots/Optique-Rayons/Packs-Film-Avant-Apres.png) · [Caméras, zones de mesure et valeurs par produit](Screenshots/Optique-Rayons/Mesures.md)

Le projet principal a été compilé avec UBT. À la réouverture sous DX12 SM6, la compilation native du verre et de son instance indique 339 instructions vertex et 1 879 pixel pour chacun. Les quatre textures des imprimés des packs ont été vérifiées par empreinte. Les 26 tests Automation passent sans avertissement. En PIE puis en Standalone, la recette au cola a vérifié le refus porte fermée, l’ouverture des portes, le réassort de douze bouteilles et la vente d’un panier mixte. En Standalone avec l’eau minérale, le réassort, le retrait, le prix et la prise en rayon par le client passent également. Le test du panier mixte échoue sur ce passage, car les deux premiers tickets contiennent uniquement des céréales. [Graphe du vitrage](../Scripts/FridgeOptics.py) · [Contrôles des produits](../Scripts/ArchiveOptics.py)

Chaque passage du profilage dure 72 s après 48 s de chauffe sur le projet principal, avec un seul processus Unreal, 512 bouteilles, 80 packs et deux clients. La caméra traverse le magasin, longe le frigo fermé, examine les packs puis la zone de tri. Les FPS correspondent aux images rendues sans interpolation.

| RTX 3080, sortie 1080p | FPS moyens | 1 % low | P99 trame (ms) | Trames > 16,67 ms |
|---|---:|---:|---:|---:|
| Avant | 99,99 | 62,68 | 14,67 | 11 / 7199 |
| Après | 107,97 | 68,44 | 13,25 | 7 / 7775 |

[Mesures par trame](Profils/StoreV02-Optique-Portes-Fermees.csv) · [Lanceur du parcours](../Scripts/Run-StoreRenderBench.ps1)

Sur le parcours corrigé, les temps moyens GPU, fil de jeu et fil de rendu valent respectivement 8,61 ms, 1,98 ms, 9,26 ms. La mémoire vidéo locale atteint 2,78 Gio. La mesure du 1 % low utilise le temps moyen du centième des trames les plus lentes.

Sur les séquences du frigo fermé et des packs, les moyennes sont de 98,69 et 113,42 FPS, avec des 1 % lows de 74,68 et 77,94 FPS. Aucune des 1 776 trames du frigo ne dépasse 16,67 ms. Une des 2 043 trames des packs dépasse ce budget.

### Parcours des clients et affluence

Le 3 décembre 2026, `Market.QA.CustomerFlow` a exercé la même séquence en PIE et en Standalone DX12, dans deux sauvegardes isolées de StoreV02. La recette commande un carton, dépose une seule boîte de céréales et suit deux clients jusqu’à leur sortie. Elle lit le nombre d’instances du maillage `SM_ME_Cereales`, le panier du client, le ticket, la file, le registre du magasin et la présence du sac.

| Visite | Prix à la prise | Prix affiché ensuite | Résultat observé |
|---|---:|---:|---|
| Première | 1,35 € | 1,49 € | Attente expirée. Une unité réapparaît en rayon, la file se libère, le solde reste identique et la réputation baisse de cinq points. |
| Seconde | 1,49 € | 2,25 € | Une unité vendue, un ticket de 1,49 €, deux points de réputation et un sac visible à la sortie. Une deuxième tentative de règlement est refusée. |

Les deux cibles UBT Win64 Development ont compilé avec UE 5.8.4. Les 34 tests Automation ont réussi sans avertissement dans le rapport. Ils couvrent également la reprise de sauvegarde, deux prix pour une même référence, les rangs de deux caisses indépendantes, les réservations des racks Blueprint et les limites de l’affluence. Les deux exécutables de test MSVC ont validé 1 551 732 vérifications sur le registre et les files.

Le démarrage de l’éditeur émet les vingt messages moteur `Condition failed` déjà consignés le 2 décembre, avant les tests. Le rapport Automation du lot ne comporte aucun échec ni avertissement. Le sac réutilise le modèle fourni avec la caisse. Ses droits de diffusion commerciale restent à documenter. [Registre du projet](../Content/MarketEmpire/ThirdParty/LICENSES.md#caisse-enregistreuse)

En début de partie, le test relève un plafond de 14 clients et un intervalle de 9 secondes à 8 h. Il ramène ensuite le plafond à un client et impose deux arrivées successives pour observer chaque transaction. Le profil suivant couvre la seconde visite, après échauffement pendant la première. Il ne qualifie pas une foule de 14 clients.

| Sortie 1920 × 1080, RTX 3080 et Core i7-12700K | Mesure |
|---|---:|
| Images rendues | 2 174 |
| Moyenne / 1 % low | 125,82 / 67,42 FPS |
| Trames au-delà de 16,67 ms | 6 |
| GPU / fil de jeu / fil de rendu, moyenne | 7,06 / 2,79 / 7,93 ms |
| Mémoire physique du processus, pic | 3 211 Mio |
| Mémoire vidéo locale utilisée, pic | 2 847 Mio |

Le calcul du 1 % low utilise le temps moyen du centième des trames les plus lentes. Le relevé par seconde des processus confirme une seule session Unreal avec rendu pendant la capture CSV. Une autre recette utilisait NullRHI. [Mesures par trame](Profils/Clients-1080p.csv) · [Client au rayon](Screenshots/Clients/Prise-Rayon.png) · [Sac après paiement](Screenshots/Clients/Sortie-Sac.png)

## Mobilier noir mat et chêne clair

La qualification du 3 décembre 2026 porte sur StoreV02 dans UE 5.8.4. Les captures en Standalone proviennent du projet principal sous D3D12 sur RTX 3080. Pour les six vues du montage, la caméra est placée dans le magasin et l’interface et les clients mobiles sont masqués le temps de photographier les meubles. La vue de paiement est une capture du jeu avec son interface. [Les quatre meubles et les deux côtés de la caisse](Screenshots/NoirBois/Magasin-1080p.png) · [Comptoir côté client à 1080p](Screenshots/NoirBois/Comptoir-Client.png) · [Paiement en caisse à 1080p](Screenshots/NoirBois/Caisse-Paiement.png)

Avant PIE, le monde éditeur du projet principal contient 267 acteurs. Les stations déjà placées montrent les deux modules de gondole, la palette et la caisse équipée. Au démarrage, StoreV02 ajoute le frigo à côté du rayon et place l’étal à fruits après restauration de la sauvegarde.

Le projet principal et la version isolée du lot ont compilé avec UBT. Les 34 tests Automation du projet principal et les 27 tests de la copie exacte du commit passent sans avertissement dans leurs résultats. Sur la copie, les deux premiers essais se sont interrompus pendant le test du panier client. Une reconstruction complète des 51 actions du module a précédé le passage final réussi en session unique. Ils couvrent notamment les emplacements du rayon, les quatre vantaux et le dégagement de l’étal lors du chargement d’un ancien aménagement.

| Contrôle | Résultat observé |
|---|---|
| Import, matière et UV | 4 meubles, 2 vantaux et 9 éléments de caisse. Les 15 FBX totalisent 2 874 triangles au LOD0. L’albédo chêne est partagé, les deux enseignes sont mates et les imprimés de paiement utilisent les UV vérifiés des maillages. |
| Réimport FBX | Sur une copie indépendante, le gestionnaire natif FReimportManager a relu les 15 FBX avec les paramètres enregistrés. Géométrie, pivots, UV et affectations de matériaux sont identiques avant, après et à la réouverture. |
| Portes et protection du comptoir | Chaque vantail a une section de deux triangles avec le vitrage mince du frigo. La protection de caisse conserve le slot M_Glass_Guard et utilise cette même instance. La capture finale montre le comptoir à travers la protection, avec l’inscription CAISSE 01 sur la façade. |
| Vente avec le poste interactif du projet partagé | En PIE, une saisie carte erronée a été refusée puis le TPE a accepté 1,80 €. En Standalone, le client a remis 5,00 € pour 1,80 € d’achat et reçu 3,20 €. Chacune des séances a enregistré une seule vente. La reprise depuis le menu retrouve une vente, un ticket et 19,60 € en caisse. |

Les deux importeurs suivent les sources locales du projet. Les étals s’importent avant la caisse qui utilise leurs matériaux partagés. Pour réimporter un mesh à l’identique depuis l’éditeur, sa source FBX est enregistrée en chemin relatif. Les 39 entrées des ZIP sont préservées, les FBX et l’atlas de touches sont leurs dérivés de production. [Import des étals](../Scripts/ImportNoirBoisEtals.py) · [Import artistique et contrôle de la caisse](../Scripts/ImportCheckoutNoirBois.py) · [Réglages PBR](../ArtDirection/sheets/archives-boissons-mobilier.md#finition-noirbois-installée-dans-storev02)

Les supports de prix de 32 × 7,5 cm gardent une marge autour des deux lignes de texte. La zone cliquable suit la carte et la taille de l’inscription s’ajuste au libellé et au montant. Le gros plan du passage final montre « EAU DE SOURCE 50 cl » et 1,80 EUR en entier, avec les bouteilles visibles derrière les portes fermées. [Carte de prix du frigo](Screenshots/NoirBois/Frigo-Etiquette.png)

Le parcours de performance utilise une seule session Unreal sur le principal, une sortie 1 920 × 1 080, TSR à 77,78 % et les portes fermées. Après 48 s de chauffe, les mesures couvrent 72 s avec 512 bouteilles, 80 packs et deux clients, passage devant la benne compris. Les temps proviennent du CSVProfiler natif avec la VSync et la limite d’images désactivées.

| FPS moyens | 1 % low | P99 trame | Trames > 16,67 ms | Temps GPU moyen |
|---:|---:|---:|---:|---:|
| 103,31 | 62,54 | 14,88 ms | 8 / 7 439 | 8,79 ms |

[Mesures par trame](Profils/StoreV02-NoirBois-1080p.csv) · [Rayons chargés](Screenshots/NoirBois/Rayons-Charges.png)

## Extérieur après la pluie — 2 décembre 2026

UBT réussi ; 12/12 tests automatisés réussis. En PIE DX12 sur RTX 3080 avec ray tracing actif : 9 jalons atteints (rue, porte, intérieur, retour, palette et benne), 19/19 sondes sur le nouveau sol, 353 images mesurées pendant la marche (médiane 20,69 ms, p99 48,12 ms). Cette mesure PIE ne valide ni 60 FPS en jeu autonome ni le DLSS. Captures originales dans [Captures du parcours](Screenshots/ApresPluie). Le geste de jeter un carton dans la benne et la variante avec le frigo chargé n'ont pas été rejoués dans cette recette de marche.

## Consolidation du projet Windows — 3 décembre 2026

Les tests ont utilisé le projet principal avec UE 5.8.4 et MSVC 14.50. La première compilation adaptative a réussi. Le regroupement des unités de compilation sur un dépôt propre a ensuite révélé une collision entre des couleurs de la caisse et du terminal. Après correction, les cibles Editor et Game Win64 Development ont compilé avec `-DisableAdaptiveUnity`.

| Vérification | Résultat |
|---|---|
| Économie et file, tests portables MSVC | 100 079 contrôles du registre et 1 451 653 contrôles de la file et de l’économie. Chaque suite couvre 100 000 transitions déterministes. |
| Ressources source | 40 300 contrôles d’itinéraires, 5 GLB, 8 PNG et 12 WAV. Le bootstrap relit le manifeste audio. La régénération des cartes du prototype est une opération distincte. |
| Caisse et reprise | Carte en PIE et espèces en Standalone. Pour 1,80 € d’achat, 5,00 € présentés et 3,20 € de monnaie. Reprise depuis le menu avec une vente, un ticket, 19,60 € en caisse et 11 unités. [Capture en jeu](Screenshots/Caisse/Qualification-Win64.png) |
| Performance du parcours de caisse | Standalone, RTX 3080, DX12, 1080p natif. Sur 6 870 trames en 68,48 s, moyenne de 100,32 FPS rendus et 1 % low de 73,07 FPS. Médianes de 2,19 ms sur le thread du jeu, 9,87 ms sur celui du rendu et 9,34 ms pour le GPU. Mesure antérieure aux corrections de compilation et de localisation. [Mesures](Profils/Caisse-Consolidation-1080p.json) |
| Outil d’inspection de l’éditeur | Ouverture de StoreV02 sans Play et lecture de 261 acteurs via le pont local. Empreintes de la carte et des deux fichiers de partie identiques à la fermeture de cette session. |

La recette Automation fixe la culture anglaise pour le processus de test. Au démarrage, trois autotests internes d’Unreal comparent leurs résultats à des littéraux anglais. Sur le poste en français, ils produisent 20 diagnostics `Condition failed` dans le journal éditeur. Les parcours joués utilisent le français. Les journaux du poste consignent aussi le repli du périphérique audio WASAPI.

Une session PIE distincte des recettes a enregistré une partie pendant le nettoyage. Son état le plus récent et sa copie de secours ont été conservés dans le profil canonique.
