# Market Empire — Unreal Engine 5.8 — v0.0.2

Version source de développement du simulateur de supermarché, en français. **Moteur Unreal uniquement.** Le présent lot contient les sources 3D, textures, sons, code et script de création des niveaux natifs. Il n'est pas encore qualifié dans Unreal Engine et n'est pas un exécutable commercial.

## Mettre à jour le projet existant (recommandé)

1. Fermer Unreal Editor. Extraire cette archive dans un dossier **distinct**, par exemple `C:\UnrealProjects\MarketEmpire-v002`. Le ZIP contient un dossier `MarketEmpire`.
2. Dans PowerShell 5.1, lancer :

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File "C:\UnrealProjects\MarketEmpire-v002\MarketEmpire\Scripts\Apply-Update.ps1" -Target "C:\UnrealProjects\MarketEmpire" -OpenEditor
```

Le script vérifie les empreintes des fichiers, détecte les modifications locales, sauvegarde les fichiers remplacés et les sauvegardes JSON dans un dossier frère daté, copie uniquement les fichiers du lot, compile avec **MSVC 14.44.35207 / Visual Studio 2022** (configuration ayant fonctionné chez l'utilisateur), importe les ressources et crée `MainMenuV02` et `StoreV02`. Les anciennes cartes et les fichiers `.uasset` existants ne sont pas écrasés. Les modifications locales conflictuelles provoquent un arrêt avant toute copie ; `-AllowLocalChanges` autorise leur remplacement après sauvegarde, à utiliser seulement après inspection des chemins signalés.

Pour installer dans un dossier neuf, extraire le dossier `MarketEmpire`, puis lancer `Scripts\Initialize-Windows.ps1 -OpenEditor` depuis ce dossier. Le paramètre `-EngineRoot` permet un autre emplacement d'UE 5.8. Pour un autre compilateur pris en charge, utiliser `-CompilerFamily Auto -CompilerVersion ''` ou fournir sa version explicite. Le script ne modifie pas les paramètres globaux de Visual Studio ou de Windows.

## Jouer

Ouvrir `/Game/MarketEmpire/Maps/StoreV02` (ou `MainMenuV02` pour tester le menu). Le magasin est visible **avant Play**. Appuyer sur Play, commander un carton au bureau vert, le récupérer à la palette, remplir le rayon, puis attendre que les clients arrivent depuis la rue, prennent une réservation et atteignent la caisse. Encaisser et réinvestir. À l'ouverture le stock est vide dans une nouvelle partie : les clients entrent et ressortent sans achat jusqu'au réapprovisionnement.

| Contrôle | Fonction |
|---|---|
| ZQSD / WASD | Se déplacer |
| Souris | Regarder |
| E / clic gauche | Interagir avec une station visée |
| O | Ouvrir ou fermer le magasin (clients déjà présents terminent leur visite) |
| M / Échap | Revenir au menu (M recommandé en PIE, Échap peut arrêter PIE) |
| F1 | Diagnostic FPS, stock comptable et file |
| N / clic | Nouvelle partie au menu ; confirmation si sauvegarde présente |
| Entrée / clic | Reprendre |
| F10 / clic | Quitter au menu |

## Contenu v0.0.2

- Magasin natif éditable, 14 × 10 m, façade, rue, portes coulissantes avec détection de proximité, rayonnage, caisse, zone de réception, bureaux, carrelage, éclairages, ciel. Les zones de froid et rayons muraux ne sont pas encore des inventaires actifs.
- Cinq modèles GLB originaux (bouteille, brique, conserve, panier, carton), huit PNG, sept WAV de synthèse. Le script importe ces ressources et indique les résultats dans `Saved/MarketBootstrap.json`. Si un GLB ne s'importe pas, une primitive de secours est utilisée et le rapport l'indique.
- Clients visibles avec membres articulés et marche procédurale, variations de vêtements, panier, entrée / consultation / réservation / file FIFO / encaissement / sortie. Trois réservations maximum, jusqu'à cinq clients actifs par défaut. Les clients sans stock disponible ou sans place dans la file repartent. Les clients sont des mannequins procéduraux, pas des personnages riggés photoréalistes ; le trajet est fixe et collisionless entre clients, pas un NavMesh dynamique.
- Stock comptable inchangé : assortiment unique à prix unique ; les trois formes de produits ne sont pas encore trois SKU. Le stock libre affiché exclut les articles réservés ; les clients impayés libèrent leur réservation. Une vente n'est possible que pour le client en tête arrivé à la caisse.
- HUD en français, monnaie animée, guide, menu de reprise et sauvegarde JSON v1 compatible. Les options graphiques complètes, scan article par article et journées restent à développer.

## Contrôles de qualification

`Scripts\Initialize-Windows.ps1` doit terminer sans erreur, puis ouvrir le nouveau niveau. Consulter `Saved\MarketBootstrap.json` et `Saved\BootstrapEditor.log`. Attendu : 5 modèles, 27 matériaux, 5 textures de surface, 7 sons, deux cartes natives et Boot ; une importation partielle est explicitement signalée. Tester les contrôles, collisions, portes, arrivées, file, vente, timeout, retour menu, sauvegarde et performances. Fermer l'éditeur puis exécuter `Scripts\Run-UnrealTests.ps1`. Voir `Docs/QUALIFICATION.md`.

## Économie et sauvegarde

Barème précédent conservé : 30 € au départ, carton de 12 pour 12 €, vente 1,80 € par article, amélioration 25 € (12 → 24 places). Après 12 ventes : 39,60 € ; après amélioration : 14,60 €. Valeurs dans `DA_MarketTuning`. Sauvegarde v1 : `Saved/MarketEmpirePrototype.json` ou `.PIE.json`, sauvegarde des transactions et copie `.bak`. Les clients et l'état d'ouverture sont transitoires ; les réservations ne sont pas persistées, les marchandises non payées reviennent au rayon au rechargement. Les sauvegardes invalides sont préservées.

## Rendu

DX12, SM6, Lumen matériel, VSM, MegaLights, support Nanite et Path Tracing conservés. TSR reste actif par défaut. Le plugin NVIDIA n'est pas inclus ; DLSS 5 reste un objectif conditionnel à la disponibilité et au matériel compatible, pas une fonctionnalité livrée. Aucun FPS mesuré ici. Les textures et personnages procéduraux ne constituent pas encore un rendu photoréaliste final. Le jeu reste hors ligne et ne contient aucune intégration Steamworks.
