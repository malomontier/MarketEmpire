# Rendu — RTX, DLSS et performances

## État
UE 5.8 stable ciblé ; 5.9 Preview n'est pas le moteur choisi. Configuration DX12/SM6 et support de ray tracing matériel dans DefaultEngine.ini. Vérifier dans Project Settings > Rendering : Lumen GI, Lumen reflections, Support Hardware Ray Tracing, Use Hardware Ray Tracing when available, Virtual Shadow Maps, MegaLights et Nanite. Ne pas supposer que toutes les lumières ou tous les meshes sont ray-tracés : vérifier les modes de visualisation Lumen et GPU.

- Lumen HWRT : éclairage indirect et réflexions, hit lighting à profiler ; reflections surfaces vitrées et métalliques réalistes.
- MegaLights : ombres douces d'éclairage direct pour les luminaires de grandes surfaces ; tester bruit, coût TLAS et recouvrement des lumières.
- VSM : ombres pour les chemins non couverts par MegaLights ; ne pas additionner inutilement des méthodes concurrentes.
- Nanite : étagères/décor opaques selon besoins ; petits emballages répétés en ISM, surveiller RT instances et fallback meshes.
- Path Tracer : captures promo/cinématiques uniquement, non objectif 60 FPS.
- TSR par défaut : qualité de résolution 75 % comme point de départ, à mesurer.

## NVIDIA
Au 30 novembre 2026 la page publique développeur propose UE 5.8 avec DLSS 4.5, pas le plugin de rendu neuronal 3D de DLSS 5. NVIDIA indique ce dernier pour RTX 50 ; RTX 3080 supporte SR, RR, DLAA. Ne pas livrer de promesse DLSS 5, de FG ou MFG sur RTX 3080.

Intégration future : récupérer le plugin correspondant sur la page officielle, lire licence et guide versionné, placer les modules conformément au guide NVIDIA ; activer uniquement après validation de la présence et compatibilité des plugins. Ajouter un réglage utilisateur via API officielles de la version installée, détection GPU, fallback TSR, repli si initialisation échoue. Ray Reconstruction doit être évalué dans le pipeline UE supporté par le plugin, pas supposé compatible avec toute combinaison Lumen. Tester chaque mode et garder DLL/plugins hors Git public sauf droit explicite. Aucun téléchargement automatique, aucun SDK fourni, aucune fonction DLSS active dans cette archive.

## Gate de profilage (non exécuté)
RTX 3080 10 Go, Windows, pilotes à relever. Mesurer 1080p et 1440p, même parcours représentatif et captures au repos/mouvement ; TSR natif/qualité, DLSS SR lorsque installé, Lumen hardware vs software, MegaLights oui/non. Au moins 60 s après chauffe par scénario ; FPS médian/1% low, GPU frame time, Game Thread, Render Thread, mémoire GPU. Cible 60 FPS réellement rendus (16,67 ms), ne pas gonfler via interpolation. Contrôler absence d'artefacts majeurs et de crash avant d'augmenter la densité. Mesure avec stat unit, stat gpu, profilegpu, Unreal Insights. Le matériel Mac n'est pas qualifié et n'utilise pas NVIDIA DLSS.

## Références officielles (consultées le 30/11/2026)
- NVIDIA développeurs, plugin Unreal : https://developer.nvidia.com/rtx/dlss
- NVIDIA matrice DLSS et matériel : https://www.nvidia.com/en-eu/geforce/technologies/dlss/
- Epic Lumen : https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-technical-details-in-unreal-engine?application_version=5.8
- Epic MegaLights : https://dev.epicgames.com/documentation/en-us/unreal-engine/megalights-in-unreal-engine?application_version=5.8
- Epic exigences de rendu : https://dev.epicgames.com/documentation/en-us/unreal-engine/hardware-and-software-specifications-for-unreal-engine?application_version=5.8

## Standard technique de production validé

| Domaine | Exigence |
|---|---|
| Modélisation | High poly de référence puis optimisation du modèle de jeu ; budgets et comportement à mesurer. |
| Textures | 2K à 4K selon la taille à l'écran et la réutilisation, sans agrandir artificiellement les sources. |
| Matériaux | PBR ; normal et roughness pour les surfaces détaillées, metallic et réfraction là où le matériau le justifie. |
| Géométrie | Nanite pour les géométries compatibles et utiles ; profiler les objets répétés et garder un chemin adapté aux autres. |
| Éclairage | Ray tracing matériel activé dans le profil cible, Lumen haute qualité et MegaLights pour les luminaires du magasin ; vérifier en jeu et mesurer le coût GPU. |
| Upscaling | DLSS 5 dès qu'une intégration UE et le GPU cible sont compatibles et testés ; pas de dépendance pour livrer, repli TSR. |
| Personnages | Réalistes, riggés, avec des animations naturelles et détaillées pour les actions du jeu. |

Le décor v0.0.2 et ses mannequins restent provisoires. Ce standard est un critère de production, pas une déclaration que les textures, le rendu ou les animations du prototype le satisfont.
 
## Réduction du grain dans StoreV02
Quatre prises PIE en résolution de sortie 2038 × 862. La comparaison avec MegaLights coupé montre que celui-ci contribue au grain des ombres. Le profil de travail garde MegaLights et Lumen, avec les rayons MegaLights sans sous-échantillonnage et une résolution de départ de 100 %. Les vues successives ne sont pas strictement identiques (clients et caméra), et le coût n'a pas été mesuré en parcours. Comparatifs : `Docs/Screenshots/StoreV02-grain-avant.png` et `Docs/Screenshots/StoreV02-grain-megalights-natif.png`.


### PSO ray tracing à la première apparition (1er décembre 2026)
Le ray tracing était déjà actif (DX12 / SM6, RTX 3080, Lumen HWRT). Le message « Le PSO du ray tracing n'est pas encore prêt » est émis par Unreal Editor quand le pipeline de matériaux demandé est compilé en arrière-plan et que le rendu emploie provisoirement le pipeline précédent. `[SystemSettings] r.RayTracing.NonBlockingPipelineCreation=0` demande à Unreal d'attendre le pipeline correct. Aucun filtre de messages, aucun changement de Lumen, de MegaLights ni du Path Tracer. Des à-coups restent possibles à la première compilation ; coût à mesurer à froid et à chaud. Pour revenir au comportement asynchrone d'UE, supprimer la ligne ou remettre `1`.
