# Rendu — RTX, DLSS et performances

## État
UE 5.8 stable ciblé ; 5.9 Preview n'est pas le moteur choisi. Configuration DX12/SM6 et support de ray tracing matériel dans DefaultEngine.ini. Vérifier dans Project Settings > Rendering : Lumen GI, Lumen reflections, Support Hardware Ray Tracing, Use Hardware Ray Tracing when available, Virtual Shadow Maps, MegaLights et Nanite. Ne pas supposer que toutes les lumières ou tous les meshes sont ray-tracés : vérifier les modes de visualisation Lumen et GPU.

- Lumen HWRT : éclairage indirect et réflexions, hit lighting à profiler ; reflections surfaces vitrées et métalliques réalistes.
- MegaLights : ombres douces d'éclairage direct pour les luminaires de grandes surfaces ; tester bruit, coût TLAS et recouvrement des lumières.
- VSM : ombres pour les chemins non couverts par MegaLights ; ne pas additionner inutilement des méthodes concurrentes.
- Nanite : étagères/décor opaques selon besoins ; petits emballages répétés en ISM, surveiller RT instances et fallback meshes.
- Path Tracer : captures promo/cinématiques uniquement, non objectif 60 FPS.
- Le point de comparaison Ultra du 2 décembre utilise TSR à 100 % de la résolution de sortie avec un historique à 200 %.

## NVIDIA
Au 30 novembre 2026 la page publique développeur propose UE 5.8 avec DLSS 4.5, pas le plugin de rendu neuronal 3D de DLSS 5. NVIDIA indique ce dernier pour RTX 50 ; RTX 3080 supporte SR, RR, DLAA. Ne pas livrer de promesse DLSS 5, de FG ou MFG sur RTX 3080.

Intégration future : récupérer le plugin correspondant sur la page officielle, lire licence et guide versionné, placer les modules conformément au guide NVIDIA ; activer uniquement après validation de la présence et compatibilité des plugins. Ajouter un réglage utilisateur via API officielles de la version installée, détection GPU, fallback TSR, repli si initialisation échoue. Ray Reconstruction doit être évalué dans le pipeline UE supporté par le plugin, pas supposé compatible avec toute combinaison Lumen. Tester chaque mode et garder DLL/plugins hors Git public sauf droit explicite. Aucun téléchargement automatique, aucun SDK fourni, aucune fonction DLSS active dans cette archive.

## Protocole de profilage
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

## Profil Ultra historique de StoreV02 à quatre rebonds · 2 décembre 2026

| Paramètre | Valeur |
|---|---|
| Sortie et filtrage | TSR natif, historique 200 %, netteté 0,6, anisotropie 16× |
| Objectif et film | Flou de mouvement, profondeur de champ, aberration chromatique et grain filmique désactivés |
| Lumen GI | Final Gather 4, éclairage de la scène 2, détail 2, accumulation temporelle jusqu’à 32 images |
| Reflets Lumen | Hit Lighting sur les reflets, première couche translucide autorisée, qualité 4, 4 rebonds de réflexion, 4 de réfraction, traces écran des reflets coupées |
| Impressions des archives | Douze textures couleur en Sharpen4. Les deux masques d’opacité restent en espace linéaire. Les mipmaps limitent le scintillement des imprimés éloignés. |

En UE 5.8.4, le mode Hit Lighting pour les reflets correspond à `r.Lumen.HardwareRayTracing.LightingMode=2`. Ce profil de comparaison autorisait le Hit Lighting et les reflets de première couche au niveau High du jeu. La réfraction traversant des translucides dans les reflets utilise le support projet dédié. Le nombre de rebonds limite le parcours des rayons. Le grain filmique nul concerne le post-traitement. Le bruit résiduel et la rémanence dépendent de la scène et du mouvement.

Le script d’application lit les paramètres de volume versionnés et règle les textures couleur disponibles. [Application au magasin](../Scripts/ApplyStoreUltra.py) · [Paramètres du volume](../Scripts/StoreRenderProfile.py) · [Référence Lumen d’Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-global-illumination-and-reflections-in-unreal-engine?application_version=5.8)

## Référence historique des boissons et du vitrage à IOR · 2 décembre 2026

Le premier profil des six bouteilles de 50 cl, des deux packs et des portes du frigo utilisait les indices de réfraction fournis avec les archives. Le tableau consigne les valeurs relues dans les matériaux et instances de cette passe. Chaque produit utilisait sa propre impression.

| Surface | IOR | Rugosité | Opacité |
|---|---:|---:|---|
| PET | 1,57 | 0,05 | 0,16 |
| Liquide | 1,33 | 0,02 | Eaux 0,14 · citron vert 0,18 · thé pêche 0,55 · orange 0,60 · cola 0,84 |
| Film thermorétractable | 1,51 | 0,08 | Canal rouge du masque propre à chaque pack, échantillonné en linéaire |
| Poignée | 1,00 | 0,20 | 0,80 |
| Vitre double face du frigo | 1,52 | 0,03 | 0,14 |

L’instance `MI_ME_Optique_VitreFrigo` hérite de `M_PilotVitrage`. Le meuble affecte la même instance aux deux vantaux. Sur une installation antérieure où l’instance manque, le meuble utilise le parent disponible. [Assemblage des portes et du rayon](../Source/MarketEmpire/Private/MarketFixture.cpp)

En rayon, un lot d’instances par SKU porte le corps PET, l’étiquette et le bouchon. Les liquides, films et poignées utilisent des composants instanciés distincts. Ils partagent la pose du produit et suivent, dans l’ordre de dessin, les priorités −1 pour le liquide, 0 pour le corps, +1 pour le film et +2 pour la poignée. Une instance de corps représente une unité de vente. La bouteille prise en main et le produit dans le panier du client utilisent le maillage complet. [Topologie, provenance et réglages par slot](../ArtDirection/sheets/archives-boissons-mobilier.md)

| Commande de comparaison | Valeur 0 | Valeur 1 |
|---|---|---|
| `me.Optics.OpaqueShelfLiquids` | Liquides translucides | Liquide opaque teinté sous le PET pour le cola, le thé pêche et le soda orange en rayon |
| `me.Optics.ShelfSecondaryRayTracing` | Liquide interne, film et poignée visibles à l’écran, exclus des intersections du ray tracing matériel | Ces couches contribuent aux requêtes matérielles |

Les deux commandes s’appliquent aux meubles déjà remplis. Le corps PET et ses parties opaques restent visibles au ray tracing dans les deux réglages. L’exclusion des couches peut modifier les ombres, les reflets hors écran et les images du Path Tracer. Le bénéfice GPU dépend de la densité et de la vue.

### Contrôles de la première passe à IOR

Les couleurs sRGB sont converties avec les canaux R, G et B nommés. Une vérification indépendante applique la fonction de transfert sRGB aux valeurs de la fiche et les compare aux couleurs linéaires relues dans les assets. L’examen de la poignée orange sur les premières captures a révélé une permutation des canaux rouge et bleu dans le script d’origine. La poignée du pack d’eau de source a été relue à `#1F85E0`, la poignée minérale à `#176B3D` et le vitrage à `#E0F2FF`. Les deux masques d’opacité sont en 2 048 × 1 024. Sur chaque masque, 57,81 % des texels ont une opacité inférieure ou égale à 0,20 et 34,28 % une opacité supérieure ou égale à 0,80. Ces proportions portent sur la texture entière. [Paramètres des matériaux et lecture native](../Scripts/ArchiveOptics.py)

Quatre commandlets UE 5.8.4 ont terminé avec zéro erreur et zéro avertissement. Ils ont corrigé les teintes, régénéré les chemins sources des vingt sous-maillages puis relu les matériaux et les chemins dans deux processus neufs. La réparation des chemins vers `Intermediate/ShelfOptics` a préservé les nombres de triangles par LOD, les seuils de taille à l’écran et les sections. Le contrôle `MarketEmpire.Reassort.OptiqueRayon` couvre les deux vantaux, les huit produits, les poses, les priorités, le comptage et les deux commandes de comparaison. [Dérivation et contrôle des LOD](../Scripts/ShelfOptics.py) · [Test Automation](../Source/MarketEmpire/Private/Tests/MarketShelfTests.cpp)

## Transparence des boissons et des portes froides · 2 décembre 2026

Les parois de PET et les volumes liquides superposés déplaçaient plusieurs fois la même image de fond. Le phénomène était visible sur les épaules, les bouchons et les étiquettes. Le parent `M_ME_Optique_Surface` utilise désormais `Surface ForwardShading` avec les normales du maillage et `Refraction Method = None`. Les reflets de première couche et les réflexions écran sont désactivés dans ce matériau. L’éclairage direct dessine les formes et l’opacité augmente vers les angles rasants selon une courbe de Fresnel d’exposant 3. Les objets en main et dans le panier utilisent ces mêmes instances. [Paramètres par produit](../ArtDirection/sheets/archives-boissons-mobilier.md)

Le parent `M_ME_Optique_Film` suit les mêmes règles locales de réfraction et de reflets. Son opacité vaut `Mask.R ^ 2.8`. Le masque est lu en linéaire sur le canal UV0. Une valeur de 1 conserve l’opacité complète du bandeau et du cartouche du code-barres. Les valeurs 23 à 41 sur 255 des parties transparentes donnent une opacité de 0,0012 à 0,0060. La rugosité de 0,29 et le spéculaire de 0,32 élargissent les reflets directs du film. [Graphe et vérification](../Scripts/ArchiveOptics.py) · [Contrôle des textures et de leurs branchements](../Scripts/PackFilmPrints.py)

Les deux vantaux du frigo et ceux du congélateur utilisent `MI_ME_Optique_VitreFrigo`. Le parent double face emploie le modèle `Thin Translucent` en Surface ForwardShading, avec une transmission RVB linéaire de (0,985 / 0,993 / 0,990). L’entrée Opacity vaut 0, la rugosité 0,035 et le spéculaire 0,25, soit une réflectance diélectrique à incidence normale de 2 %. Le vitrage autorise les reflets de première couche et utilise `Refraction Method = None`. Les prises de face et de trois quarts montrent les étiquettes à travers la porte fermée. Les cadres et les poignées rendent ses limites visibles. Sur les deux packs, les épaules et les bouchons se distinguent au-dessus du bandeau imprimé. [Matériau et contrôle des portes](../Scripts/FridgeOptics.py)

Le profil du magasin conserve Lumen HWRT, les traces écran pour les autres matériaux éligibles, MegaLights, VSM et TSR à 77,7778 %. Ces choix de transparence portent sur les matériaux des produits et des portes. Les seuils de LOD et l’instanciation des articles restent ceux du profil de jeu.

## Profil de jeu RTX 3080 pour StoreV02 · 2 décembre 2026

Le profil du projet cible une sortie 1 920 × 1 080 à 60 images rendues par seconde. TSR reconstruit cette sortie à partir d’environ 1 493 × 840 (77,7778 % par axe). L’historique TSR est à 200 %, l’anisotropie à 16× et les douze textures imprimées conservent leurs mipmaps Sharpen4. La limite de jeu reste à 60 FPS. Le banc de mesure la lève pour mesurer la marge du profil.

| Réglage | Valeur en jeu |
|---|---|
| Reflets | Lumen HWRT, Hit Lighting mode 2, traces écran puis relais matériel, ombres dures aux impacts des rayons. Première couche translucide active, un rebond de réflexion et un de réfraction dans le volume. Seuil de rugosité des reflets tracés 0,18. |
| Éclairage direct du magasin | MegaLights à la résolution de rendu, deux échantillons par pixel et jusqu’à seize images d’historique. Cinq éclairages rectangulaires extérieurs sont traités hors MegaLights. Les deux sources du point de tri et celle du porche projettent leurs ombres en VSM. Les deux sources de remplissage côté rue éclairent les abords sans projeter d’ombre. |
| Cache de surface Lumen | Plafond de seize captures de cartes par trame et facteur de budget texels de 256. Ces réglages étalent le rafraîchissement lors des changements d’allée. |
| Produits en rayon | Instances du PET et des sections opaques présentes dans la scène de ray tracing. Liquide, film et poignée affichés au premier plan, exclus des intersections secondaires. Liquide opaque teinté pour le cola, le thé pêche et le soda orange en rayon. |
| Géométrie | LOD0 proche et deux niveaux supplémentaires sur les seize corps et liquides instanciés. Les huit sections d’étiquette gardent les mêmes triangles et coordonnées UV. Les films et poignées conservent leur géométrie. |

Le seuil des LOD correspond à une taille d’écran de 0,10 puis 0,04. Le pack d’eau de source passe de 54 280 triangles en gros plan à 38 488 puis 22 696, film et poignée compris. Le pack minéral passe de 33 812 à 26 288 puis 16 256. [Vérification ou construction des LOD](../Scripts/Run-ShelfLods.ps1)

La commande suivante rejoue le parcours de 72 secondes sur un magasin rempli. Un dossier de sauvegarde neuf isole chaque essai. La commande exige un nom de passage neuf et contrôle chaque seconde que le processus Unreal reste seul. Pour reproduire le diagnostic natif en 1440p, utiliser `-Height 1440 -ConsoleCommands @('r.ScreenPercentage 100')`. [Lanceur du parcours](../Scripts/Run-StoreRenderBench.ps1) · [Résultats et captures](QUALIFICATION.md#storev02-chargé-sur-rtx-3080)

```powershell
.\Scripts\Run-StoreRenderBench.ps1 -ReportDirectory .\Saved\Profils -RunName magasin1080 -Height 1080
```
