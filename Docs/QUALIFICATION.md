# Qualification v0.0.1 — état au 30 novembre 2026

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

### Recette v0.0.2 sur le poste Windows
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
