# Boissons, mobilier et benne

Fiche du 2 décembre 2026 pour StoreV02. Les six ZIP retrouvés ont passé le contrôle CRC. Leurs 34 fichiers OBJ, MTL et PNG sont identiques octet pour octet aux copies conservées dans `ArtDirection/SourceAssets/Reassort`. Les scripts Blender figurent dans les ZIP. Les imports locaux utilisent les outils de l’éditeur Unreal.

## Inventaire vérifié

Dimensions en cm, dans l’ordre X × Y × Z des OBJ. Les topologies sont celles des fichiers sources, avant triangulation ou traitement à l’import. Les noms UE désignent les Static Meshes sous `/Game/MarketEmpire/Art/Reassort/`.

| ZIP local | Source dans Reassort | Maillage UE | Encombrement OBJ | Quads / sommets OBJ |
|---|---|---|---|---|
| MarketEmpire_EauDeSource_50cl_UE5 | EauSourcePack/Single | SM_ME_EauSourceV2 | 6,4 × 6,4 × 20,5 | 8 256 / 8 730 |
| MarketEmpire_Pack6_EauDeSource_50cl_UE5 | EauSourcePack/Pack | SM_ME_EauSourcePack6 | 12,99 × 19,43 × 22,965 | 27 696 / 29 672 |
| MarketEmpire_Sodas_UE5 | Livraison20261201/Sodas | SM_ME_ThePeche_Archive | 6,4 × 6,4 × 20,5 | 4 480 / 4 860 |
| Même ZIP | Livraison20261201/Sodas | SM_ME_Orange_Archive, SM_ME_CitronVert_Archive, SM_ME_Cola_Archive | 6,4 × 6,4 × 20,5 chacun | 3 200 / 3 564 chacun |
| MarketEmpire_Eau_Et_Pack_UE5 | Livraison20261201/Minerale | SM_ME_EauMinerale_Archive | 6,4 × 6,4 × 20,5 | 4 480 / 4 860 |
| Même ZIP | Livraison20261201/Minerale | SM_ME_EauMineralePack6 | 12,99 × 19,43 × 22,965 | 17 416 / 19 099 |
| MarketEmpire_Carton_Livraison_UE5 | Livraison20261201/Carton | SM_ME_CartonLivraison_Archive | 30,04 × 40,08 × 32,04 | 14 / 56 |
| MarketEmpire_Benne_Cartons_UE5 | BenneCartons | SM_Benne_Cartons | 101,78 × 149 × 226,16 avec couvercle ouvert | 1 402 / 2 076 |

Les trois lots numérotés 01, 02 et 03 du récapitulatif correspondent aux ZIP locaux Sodas, Eau_Et_Pack et Carton_Livraison. Tous trois contiennent `convert_all_to_fbx_blender.py`. Les imprimés des boissons et les masques de film sont en 2 048 × 1 024. La couleur kraft du carton est en **2 048 × 2 048**, son étiquette en 1 024 × 1 280 et la plaque de benne en 1 024 × 1 024.

Le journal d’import UE donne X × Y = 19,43 × 12,99 pour les deux packs et 40,08 × 30,04 pour le carton. Cette permutation compte pour orienter une grille. La base du film dépasse le zéro de l’OBJ d’environ 0,02 cm. Sur la benne, 720 faces sources contiennent un indice répété. L’import préserve les cinq sections en éliminant les doublons de chaque face.

Le ZIP `MarketEmpire_Etals_Vides_UE5.zip` n’a pas été fourni. Le choix du 2 décembre est d’utiliser les étals déjà en jeu. Les quatre gabarits décrits ci-dessous restent des références de conception.

| Maillage demandé | Encombrement annoncé en cm | Quads annoncés | Texture fournie attendue |
|---|---:|---:|---|
| SM_Gondole_Rayon_120cm | 45 × 120 × 223 | 163 | T_Enseigne_Rayon_BaseColor |
| SM_Frigo_Vitrine_Boissons | 62,5 × 110 × 205 | 139 | T_Enseigne_Frigo_BaseColor |
| SM_Etal_Bois_FruitsLegumes | 73 × 120 × 145 | 276 | T_Bois_Naturel_BaseColor |
| SM_Palette_Europe_Promo | 80 × 120 × 14,4 | 146 | T_Affiche_Promo_BaseColor |

## Matériaux cibles des boissons

Les couleurs hexadécimales désignent les teintes sRGB. Les valeurs d’opacité, de spéculaire, de métal et de rugosité sont scalaires. La cible de livraison utilise le mode Translucent avec Surface ForwardShading pour le PET, le liquide, le film et la poignée.

| Slot | Surface ou couleur cible | Rugosité | Autres paramètres demandés |
|---|---|---:|---|
| M_Bottle_PET | Corps PET, #F0F7FF | 0,05 | Spéculaire 0,85, opacité 0,16, IOR 1,57 |
| M_Water | Eau de source et eau du pack minéral, #E6F5FF | 0,02 | Spéculaire 0,90, opacité 0,14, IOR 1,33 |
| M_Liquid | Liquide de l’unité, variantes ci-dessous | 0,02 | IOR 1,33 |
| M_Label | Étiquette opaque, T_*_50cl_BaseColor | 0,20 | Métal 0, spéculaire 0,55 |
| M_Cap_Blue | Bouchon bleu opaque et bague, #0A62B8 | 0,35 | Métal 0 |
| M_Cap_Green | Bouchons opaques du pack minéral, #145933 | 0,35 | Métal 0 |
| M_Cap | Bouchon opaque de l’unité, variantes ci-dessous | 0,35 | Métal 0 |
| M_ShrinkWrap_Film | Imprimé du pack et masque d’opacité linéaire du même pack | 0,08 | IOR 1,51, sRGB désactivé sur le masque |
| M_CarryHandle | Poignée bleue #1F85E0 ou verte #176B3D | 0,20 | Opacité 0,80 |

| Unité | Teinte M_Liquid | Opacité cible | Teinte M_Cap |
|---|---|---:|---|
| Eau minérale | #E6F5FF | 0,14 | #145933 |
| Thé pêche | #8C3B0C | 0,55 | #F5B81C |
| Soda orange | #F57C00 | 0,60 | #F25C05 |
| Soda citron vert | #EBF7EE | 0,18 | #1C9E29 |
| Soda cola | #260903 | 0,84 | #D9171C |

Le relevé initial en éditeur du 2 décembre trouve quatre sections par unité et six par pack. Les bouchons ont une rugosité de 0,35 et les étiquettes de 0,22. Les anciens PET et liquides utilisaient les matériaux de chaque famille. Une évaluation visuelle précédente avait relevé une perte de couleur avec des réfractions superposées. Les poignées étaient opaques. L’ancien film séparait la zone claire à 0,035 de la bande imprimée à 0,995, avec une rugosité de 0,145 et un spéculaire de 0,43. Le vitrage du frigo utilisait un IOR de 1,01 et une rugosité de 0,075. [Décisions de rendu](../../Docs/DECISIONS.md) · [Passe film initiale](../../Scripts/ImportCartonRecycler.py)

La première passe native à IOR du 2 décembre a branché les indices de réfraction 1,57 sur le PET, 1,33 sur les liquides, 1,51 sur les films et 1,52 sur l’instance `MI_ME_Optique_VitreFrigo`, dérivée du matériau double face `M_PilotVitrage` des deux portes du frigo. Les rugosités correspondantes sont 0,05, 0,02, 0,08 et 0,03. Les deux films utilisent chacun leur imprimé et le canal rouge de leur masque d’opacité linéaire. Les poignées ont une opacité de 0,80. Les deux masters Surface ForwardShading, leurs dix instances et le vitrage ont passé la relecture en éditeur. Les impressions et les bouchons conservent leurs matériaux précédents. [Affectations et vérification](../../Scripts/ArchiveOptics.py)

La vérification sRGB indépendante a confirmé les couleurs des deux poignées et des cinq teintes de liquide, y compris les trois variantes opaques. L’origine de chaque maillage dérivé est à nouveau accessible depuis son asset d’éditeur. [Contrôles des couleurs, des masques et des chemins sources](../../Docs/RENDERING.md)

Le stock utilise un composant instancié par SKU pour le corps PET et ses parties opaques, avec un composant instancié supplémentaire pour le liquide. Les packs ajoutent deux composants pour le film et la poignée. Ces composants partagent la pose du produit et portent des priorités de tri de −1 pour le liquide, 0 pour le PET, +1 pour le film et +2 pour la poignée. Les vues en main et dans les paniers gardent les maillages de référence complets. La priorité s’applique alors à l’ensemble du composant. [Assemblage des rayons](../../Source/MarketEmpire/Private/MarketFixture.cpp)

La dérivation des vingt sous-maillages de rayon réutilise les indices OBJ des UV et normales de chaque face. Le contrôle natif a vérifié l’union des bornes, les affectations par slot et le total des triangles au LOD0. L’eau de source compte 16 180 triangles, chaque soda 6 120, le thé et l’eau minérale 8 680 chacun, le pack de source 54 280 et le pack minéral 33 812. La variante `me.Optics.OpaqueShelfLiquids=1` remplace le liquide interne du cola, du thé pêche et du soda orange en rayon par leur teinte opaque. La valeur 0 utilise le matériau translucide de la bouteille de référence. [Génération des couches et vérifications](../../Scripts/ShelfOptics.py)

Le réglage expérimental `me.Optics.ShelfSecondaryRayTracing` vaut 1 par défaut. À 0, les liquides, films et poignées des produits en rayon restent visibles dans la passe raster principale et sortent de la géométrie interrogée par les rayons matériels. Le PET, les étiquettes et les bouchons restent présents dans les deux passes. Cette visibilité influe aussi sur les ombres et réflexions ray tracées et sur le Path Tracing. La commande s’applique aussi aux meubles déjà remplis. [Implémentation et test de visibilité](../../Source/MarketEmpire/Private/Tests/MarketShelfTests.cpp)

### Réglages des matériaux en jeu · 2 décembre 2026

Les valeurs ci-dessous s’appliquent aux maillages de jeu. La rugosité et le spéculaire pilotent les reflets directs. L’opacité de face et l’opacité rasante sont reliées par un Fresnel d’exposant 3. Le PET, les liquides et la poignée utilisent leurs normales géométriques et transmettent l’image de fond sans déplacement écran.

| Surface | Teinte sRGB | Rugosité | Spéculaire | Opacité de face → rasante |
|---|---|---:|---:|---:|
| PET | #F0F7FF | 0,27 | 0,38 | 0,045 → 0,18 |
| Eau de source et eau minérale | #E6F5FF | 0,24 | 0,24 | 0,025 → 0,065 |
| Thé pêche | #8C3B0C | 0,30 | 0,25 | 0,53 → 0,65 |
| Soda orange | #F57C00 | 0,30 | 0,25 | 0,59 → 0,69 |
| Soda citron vert | #EBF7EE | 0,25 | 0,24 | 0,065 → 0,13 |
| Cola | #260903 | 0,30 | 0,25 | 0,80 → 0,88 |
| Poignées source / minérale | #1F85E0 / #176B3D | 0,25 | 0,38 | 0,80 |
| Film des deux packs | Imprimé de chaque SKU | 0,29 | 0,32 | Masque linéaire à la puissance 2,8 |

En rayon, la variante opaque du cola, du thé pêche et du soda orange utilise la même teinte, une rugosité de 0,30 et un spéculaire de 0,25. Les matériaux dédiés aux étiquettes et aux bouchons préservent leurs couleurs et leur relief. [Application des matériaux](../../Scripts/ArchiveOptics.py) · [Variante de rayon](../../Scripts/ShelfOptics.py)

Le vitrage en jeu utilise le modèle mince `Thin Translucent` sur les portes du réfrigérateur et du congélateur. La transmission linéaire RVB vaut (0,985 / 0,993 / 0,990), la rugosité 0,035 et le spéculaire 0,25. Les reflets de première couche sont autorisés et la réfraction écran est désactivée sur ce matériau double face. [Graphe du vitrage](../../Scripts/FridgeOptics.py)

## Matériaux cibles du carton et de la benne

| Slot | Rôle et couleur cible | Mode | Rugosité | Autres paramètres demandés |
|---|---|---|---:|---|
| M_Cardboard_Kraft | Kraft, T_Carton_Livraison_BaseColor | Opaque | 0,88 | Métal 0, spéculaire 0,25 |
| M_PackingTape | Ruban brun #8F6133 | Translucent, Surface ForwardShading | 0,22 | Opacité 0,88, IOR 1,49 |
| M_ShippingLabel | Étiquette, T_Carton_ShippingLabel_BaseColor | Opaque | 0,42 | Métal 0 |
| M_Benne_Body | Cuve PEHD #213042 | Opaque | 0,42 | Métal 0, spéculaire 0,45 |
| M_Benne_Lid | Couvercle #ECAE18 | Opaque | 0,38 | Métal 0, spéculaire 0,45 |
| M_Benne_Sign | Plaques, T_Benne_Cartons_BaseColor | Opaque | 0,28 | — |
| M_Metal_Galva | Tourillons et roulettes #B8BFC7 | Opaque | 0,28 | Métal 0,92 |
| M_Wheel_Rubber | Bandages #17191C | Opaque | 0,78 | Métal 0 |

La passe optique règle le kraft à 0,85 et l’étiquette logistique à 0,22. Le ruban importé est opaque, de rugosité 0,43. Le carton fermé d’archive utilise le gabarit d’animation du jeu et les quatre rabats historiques prennent le relais à l’ouverture. Sur la benne, l’import relie les cinq slots par nom. Le métal galvanisé utilise métal 0,90 et rugosité 0,30. La cuve et le couvercle utilisent le spéculaire par défaut du matériau. [Import carton](../../Scripts/ImportArchivesLivraison.py) · [Import benne](../../Scripts/ImportCartonRecycler.py)

## Première fiche des meubles à rails bleus

| Slot | Usage et couleur cible | Rugosité | Autres paramètres demandés |
|---|---|---:|---|
| M_Metal_Dark | Montants, pieds et cadres #29303B | 0,34 | Métal 0,85 |
| M_Metal_Light | Tablettes, fond de gondole, clayettes et poignées #C7CCD4 | 0,28 | Métal 0,88 |
| M_PriceRail_Blue | Rails porte-étiquettes #0F57AD | 0,32 | Métal 0 |
| M_Header_Sign | Fronton, T_Enseigne_Rayon_BaseColor | 0,28 | Opaque |
| M_Fridge_Body | Caisson du frigo #242B36 | 0,30 | Métal 0,65 |
| M_Fridge_Canopy | Bandeau, T_Enseigne_Frigo_BaseColor | 0,20 | Émission = texture × 1,5 |
| M_Glass_Door | Double vitrage #E0F2FF | 0,03 | Translucent, Surface ForwardShading, spéculaire 1, opacité 0,14, IOR 1,52 |
| M_Wood_Natural | Châssis et six bacs, T_Bois_Naturel_BaseColor | 0,78 | Métal 0 |
| M_Chalkboard | Ardoises #1F2429 | 0,65 | Métal 0 |
| M_Wood_Pallet | Planches et dés, T_Bois_Naturel_BaseColor × #C7A375 | 0,85 | Opaque |
| M_Promo_Sign | Panneau, T_Affiche_Promo_BaseColor | 0,30 | Opaque |

Toutes les surfaces du mobilier, sauf le vitrage, sont spécifiées en mode Opaque. La présence des slots, les UV et le sens des faces doivent être contrôlés sur les quatre maillages à leur réception.

## Plans de pose et de dépôt

Coordonnées de la fiche en cm locaux, Z orienté vers le haut et façade vers +X. Les distances ci-dessous utilisent les bornes extérieures des produits. La marge calculée est la marge totale avant tout espacement entre articles.

| Support | Surfaces de pose et zone utile | Vérification géométrique |
|---|---|---|
| Gondole | Z = 8, 44, 80, 116 et 152. X de −19 à +21, Y de −56 à +56 | 6 × 17 bouteilles occupent 38,4 × 108,8 sur 40 × 112. Pour 2 × 8 packs, orienter le côté 19,43 vers X et le côté 12,99 vers Y. L’emprise vaut 38,86 × 103,92. |
| Frigo | Z = 32, 68, 104 et 140. X de −27 à +25, Y de −49 à +49 | 8 × 15 bouteilles occupent 51,2 × 96 sur 52 × 98. |
| Étal bois | Z = 21,5, 67,5 et 113,5. Deux bacs par niveau. Fonds de 59 × 50 aux deux premiers niveaux, puis 41 × 50 | Un carton nominal de 30 × 40 tient dans chaque fond. La fiche ne précise ni les centres X/Y des six bacs ni le mode d’empilement nécessaire pour atteindre les douze unités annoncées. |
| Palette Europe | Z = 14,4. X de −40 à +40, Y de −60 à +60 | 6 × 6 packs occupent 77,94 × 116,58 quand le côté 12,99 suit X. 2 × 4 cartons nominaux de 40 × 30 occupent exactement 80 × 120. Les huit maillages d’archive à échelle 1 occupent 80,16 × 120,16, avant espacement. |
| Benne | Fond à Z = 22, rebord à 126. X de −43,5 à +43,5, Y de −61,5 à +61,5. Détection demandée de Z = 30 à 120 | Pour une Box Collision UE attachée au repère local de la benne, centre (0, 0, 75), demi-dimensions (43,5, 61,5, 45). Le modèle ouvert atteint Z = 226,16. |

Les meubles en service dans StoreV02 ont quatre plans de pose à Z = 21,65, 65,65, 109,65 et 153,65 cm dans leur repère local. Chaque niveau offre quatre emplacements dont la capacité dépend du gabarit du produit. Le jet d’un carton vide et fermé utilise une boîte de détection attachée à la benne ouverte. Le carton animé disparaît dès son entrée complète dans cette boîte. [Règles de réassort](../../Docs/REASSORT-EMPLACEMENTS.md) · [Calcul de la pose](../../Source/MarketEmpire/Private/MarketFixture.cpp) · [Volume de dépôt](../../Source/MarketEmpire/Private/MarketCartonDeposit.cpp)

## Finition NoirBois installée dans StoreV02

| Slot de l’archive | Albédo | Métal | Rugosité |
|---|---|---:|---:|
| M_Matte_Black | #1A1D22 | 0,15 | 0,58 |
| M_PriceRail_Black | #14161A | 0,05 | 0,62 |
| M_Oak_Wood | T_Chene_Clair_BaseColor, UV0 | 0,00 | 0,72 |
| M_Header_Sign et M_Fridge_Canopy | Imprimés épicerie et boissons fraîches | 0,05 | 0,48 |
| M_Lane_Sign | T_Caisse_Enseigne_BaseColor | 0,05 | 0,48 |
| M_Stainless_Steel | #C7CCD4 | 0,88 | 0,26 |

Les maillages de l’archive étals sont disponibles dans `/Game/MarketEmpire/Art/NoirBois` sous les noms SM_NB_Gondole, SM_NB_Frigo, SM_NB_EtalFruitsLegumes et SM_NB_PalettePromo. Les portes SM_NB_FrigoPorteYNeg et SM_NB_FrigoPorteYPos possèdent chacune leur pivot de charnière et leur propre section vitrée. Les objets de caisse utilisent les chemins `/Game/MarketEmpire/Checkout`. Chaque lot conserve ses sources de réimport sous FBX. [FBX des étals](../SourceAssets/NoirBois/Etals/FBX) · [FBX de la caisse](../SourceAssets/NoirBois/Caisse/FBX)

Les stations de vente existantes accueillent deux modules chacune. La largeur et la hauteur suivent l’archive et seule leur profondeur est adaptée à la grille de stock de 66 cm, par un facteur de 1,65 en gondole et 1,269 au frigo. Les centres des étiquettes de prix et des produits suivent les niveaux jouables. Le socle de la gondole à 8 cm reste libre. Les produits se posent à 44, 80, 116 et 152 cm. Dans le frigo, ils se posent à 32, 68, 104 et 140 cm. Les quatre vantaux s’ouvrent lors de l’accès au froid. La palette de livraison conserve son usage et l’étal accueille six cagettes vides. En cas d’ancienne sauvegarde, son placement prend en compte l’emprise et le dégagement des meubles restaurés. [Raccord des meubles](../../Source/MarketEmpire/Private/MarketOakDisplays.cpp)
