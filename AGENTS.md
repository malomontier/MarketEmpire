# Market Empire — règles de production

## Projet et objectif
Simulateur de supermarché PC FPS solo hors ligne, photoréalisme haut de gamme. Du petit commerce à l'hypermarché. Nom provisoire. Windows d'abord, macOS à qualifier sans les fonctions RTX indisponibles. UE 5.8 stable exclusivement, C++ pour logique et contrats, Blueprints pour assemblage et présentation. Aucune intégration Steamworks à ce stade.

## Rôles et autonomie
Codex/Claude : producteur, développeur, directeur technique, responsable de la qualité. Higgsfield : concept art, UI, images et audio quand disponible. Meshy : 3D après fiche validée, animations et rig. Ne pas inventer une connexion ou des crédits. Autonomie pour implémenter, tester, organiser, committer localement. Demander pour décision créative majeure, périmètre, dépense/création de compte, recours à Chrome, ou suppression de travail important. Pas de push, publication ou achat implicite.

## Boucle de travail obligatoire
Plan court, un lot vertical à la fois, implementation, compilation UBT, vérification console/Output Log, Automation Framework, PIE réel puis Standalone, capture effectivement examinée, commit local, compte rendu avec résultats et blocages. Ne jamais présenter un fichier source comme une preuve de compilation. Garder le jeu jouable et sauvegardes compatibles. Mettre à jour Docs/BACKLOG.md, CHANGELOG.md, DECISIONS.md, JOURNAL.md. Une fonctionnalité non testée reste explicitement non qualifiée. Pas de tag de release si le done gate n'est pas passé.

## Unreal
Utiliser les outils UE natifs (UBT, UAT, éditeur et Python Editor Scripting), pas de modification binaire manuelle des .uasset/.umap. Enhanced Input, Data Assets, CommonUI/UMG, Niagara, MetaSounds. C++ sans commentaires superflus, API explicites et modules à responsabilités nettes. Les règles économiques sont des centimes entiers et la logique est indépendante des vues. Pas de simulation de masse physique pour les produits en rayon : instances, pooling et proxy interactif. Les achats, inventaires et ventes doivent préserver la conservation des unités et de l'argent. Toute migration de sauvegarde nécessite tests de corruption, compatibilité et restauration. Pas de réseau dans le jeu. Aucun Asset Store ou import Fab non approuvé.

## Pipeline artistique
ArtDirection/bible.md est la source de vérité après validation utilisateur ; ancres de style et fiches multi-vues dans ArtDirection. Higgsfield pour key art, logo, fiches, textures et UI. Meshy pour les assets 3D avec PBR, budget de triangles mesuré, collisions, LOD/Nanite selon matériau, FBX. Vérifier visuellement les rendus et textures, importer par l'éditeur, tester à l'échelle 1 UE unit = 1 cm. Pas de marques réelles, pas de visages publics. Si une ressource externe est indispensable : proposer CC0/OFL avec source et licence exacte avant import. Enregistrer tous les droits dans Content/MarketEmpire/ThirdParty/LICENSES.md et ArtDirection/assets.md. Aucun modèle généré considéré automatiquement licencié pour usage commercial.

## Rendu et qualité
Lumen HWRT, VSM, MegaLights, PBR, Nanite selon les assets, lumière réaliste. Path Tracing pour captures lorsque possible, pas comme mode obligatoire. DLSS via plugin officiel compatible et détection du matériel ; TSR toujours disponible. DLSS 5 reste une cible non validée. Cible initiale 1080p 60 FPS réels sur RTX 3080, 10 Go VRAM. Tester une scène représentative, profiler CPU/GPU/mémoire, mesurer les 1% lows, TAA/TSR/DLSS, éviter ghosting sur emballages, étiquettes, personnages. Ne pas confondre FPS interpolés et FPS rendus.

## Audio
Groupes Music, SFX, Voice, Ambience via Sound Classes/Submixes. MetaSounds lorsque pertinent, variantes de sons récurrents. Licences explicites ; ffmpeg pour normalisation et boucles. Aucun audio de marque, radio commerciale ou musique empruntée.

## Debug
En développement seulement, outils F1 pour tester monnaie, progression, déplacement et capture. Ils ne sont pas encore implémentés. Pas de triche active en Shipping. Tests de bout en bout et captures dans Docs/Screenshots.

## Done gate
Compilation sans erreur, aucun log inattendu, tests économie/sauvegarde/interaction, ouverture du jeu, menu, premier cycle complet puis reprise, lecture de captures, profil GPU/CPU, contrôle licences. Le prototype 0.0.1 n'a pas passé le gate Unreal.

## État v0.0.2
Le magasin `StoreV02` est généré dans l'éditeur avec son entrée, sa géométrie native et ses cinq stations ; `MainMenuV02` est le nouveau menu. L'ancien niveau est conservé. Les ressources d'art procédurales sont livrées comme sources GLB/PNG/WAV, import et qualité à qualifier. Les clients sont provisoirement des mannequins articulés sur itinéraire fixe avec file FIFO. Priorité : compiler et exécuter la recette v0.0.2 avant d'élargir le périmètre. Ne pas modifier le barème ou le JSON v1 sans migration testée. Les chaînes de texte visibles sont en français. Les nouveaux assets natifs doivent être enregistrés dans le registre et versionnés via Git LFS après validation.
