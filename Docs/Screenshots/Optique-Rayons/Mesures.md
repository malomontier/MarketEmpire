# Optique des rayons · StoreV02

Photographies Standalone des passages `OptiqueAvant01` et `OptiqueApres02`, UE 5.8.4, RTX 3080, D3D12 SM6, sortie 1920 × 1080, TSR à 77,7778 %. Les deux planches reproduisent les pixels de ces vues à 1:1. L’essai utilise la même carte (SHA-256 `1955F52C71621527299F64208A52600390644DC3C68B18471F67F827B8F4DD8A`) et les mêmes caméra, éclairage, impressions et stocks. Quinze paquets de matériaux diffèrent entre les deux passages.

Le frigo contient 512 bouteilles, la gondole 80 packs. Pour les gros plans en gondole, 62 packs restent en place, dont une référence de chaque sorte au niveau photographié. Les témoins gardent les portes fermées et masquent uniquement les deux vitres, ou le film du pack source. Le survol par le personnage cible le réfrigérateur, case 9. Les mesures portent sur des images statiques, quatre secondes après chaque changement de vue.

## Caméras et recadrages

Positions monde en cm. Les coordonnées image sont exprimées en pixels depuis le coin supérieur gauche, dans l’ordre `x y largeur hauteur`.

| Vue | Caméra (X Y Z) | Cible (X Y Z) | Champ horizontal | Recadrage de la planche |
|---|---|---|---:|---|
| Frigo entier | −185 −274 117 | 242 −274 114 | 59° | Plein cadre pour le contrôle des six références |
| Frigo de face | 149,2 −261,8 122,9 | 237,2 −261,8 119,9 | 58° | 1032 297 390 423 |
| Frigo de trois quarts | 154,2 −303,8 127,9 | 237,2 −261,8 119,9 | 58° | 1525 280 390 423 |
| Pack source de trois quarts | 205,265 24,886 130,132 | 260,265 −7,114 121,133 | 46° | 603 210 636 470 |
| Pack minéral de trois quarts | 205,265 −85,114 130,132 | 260,265 −53,114 121,133 | 46° | 678 210 636 470 |

## Lecture des mesures

Le contraste est `(P90 − P10) / (P90 + P10)` de la luminance RGB linéarisée sRGB. Les pourcentages ci-dessous divisent le contraste derrière la vitre ou le film par celui du témoin masqué du même passage. L’écart RMS est calculé sur Y′ Rec. 709 dans l’image affichée, sur 255. Les rapports dépendent de l’éclairage, des reflets et du traitement d’image.

| Zone | Pixels mesurés | Contraste avant → après | RMS avant → après |
|---|---|---|---|
| Frigo de face, titre eau de source | 1050 507 89 35 | 74,1 % → 98,9 % | 91,82 → 3,15 |
| Frigo de face, titre eau minérale | 1690 504 97 36 | 88,7 % → 99,6 % | 87,05 → 2,64 |
| Frigo de trois quarts, titre eau minérale | 1584 481 183 45 | 80,3 % → 91,8 % | 34,63 → 18,21 |
| Pack source, bouchons et cols | 677 236 580 105 | 79,1 % → 96,4 % | 25,62 → 2,94 |
| Pack source, épaules cannelées | 721 361 471 124 | 77,3 % → 100,0 % | 10,73 → 0,72 |

Sur les deux titres du frigo de face, les lettres se déplacent de 15 pixels vers le haut derrière l’ancien vitrage. La meilleure correspondance après correction se trouve à zéro pixel. La luminance moyenne affichée sur « EAU DE SOURCE » passe de 130,9 % à 97,5 % du témoin. En oblique, le reflet reste perceptible sur le fond sombre.

| Référence du frigo entier | Pixels des étiquettes | Contraste final / témoin | Similarité des contours avec le témoin |
|---|---|---:|---:|
| Citron vert | 602 330 143 20 | 96,8 % | 0,996 |
| Cola | 786 330 137 19 | 99,0 % | 0,997 |
| Orange | 997 330 136 18 | 98,6 % | 0,994 |
| Eau de source | 1151 330 154 20 | 95,5 % | 0,997 |
| Thé pêche | 603 508 162 20 | 99,4 % | 0,991 |
| Eau minérale | 1155 507 152 20 | 99,0 % | 0,999 |

La similarité des contours est le produit scalaire normalisé des gradients centrés de Y′ à position fixe (1 pour des gradients proportionnels). Sur le titre du pack source (`650 560 395 102`), elle vaut 0,998 entre l’avant et l’après, et le contraste passe de 0,919 à 0,938. Pour le pack minéral (`923 557 319 87`), elle vaut 0,997 et le contraste passe de 0,945 à 0,955. En rayon sombre, le fond transparaît entre les nervures et l’eau se détache peu du PET. Le bandeau imprimé masque les manchons individuels sur une partie de leur hauteur.

**Abords de la benne.** Du témoin `avant1080` au passage `OptiqueFermee` du principal, le RMS temporel de Y′ sur 255 entre `Benne-FixeA` (+3 s) et `Benne-FixeB` (+4 s) diminue sur le sol gauche ombré (0,42209 → 0,36201), le sol gauche (0,61539 → 0,50317), le sol droit (0,75621 → 0,68416) et le fond de cuve (`780 273 330 60`, 0,41104 → 0,35507).
Le flanc de cuve (`1312 293 78 40`) passe de 0,34988 à 0,35915. Sur le mur gauche, l’ancienne zone claire contient désormais une ombre près du mobilier. Sa luminance moyenne baisse de 170,84 à 127,45 et son RMS augmente de 0,73297 à 1,81398. Ces valeurs décrivent une paire d’images par passage. [Coordonnées des six zones extérieures](../StoreV02-RTX3080/zones.json)
