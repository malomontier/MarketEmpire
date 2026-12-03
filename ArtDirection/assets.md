# Registre de production — v0.0.2

| Asset | Statut | Source/droits |
|---|---|---|
| Architecture, rayonnages, caisse, mobilier, portes | Code et plan de construction natif | Primitives UE sous conditions Epic, assemblage original |
| SM_Bouteille | GLB source, 1 680 triangles | Génération procédurale originale, étiquette fictive Eau |
| SM_Brique | GLB source, 30 triangles | Génération procédurale originale, étiquette fictive Lait |
| SM_Conserve | GLB source, 984 triangles | Génération procédurale originale, étiquette fictive Tomates |
| SM_Panier | GLB source, 684 triangles | Géométrie originale à lattes et poignées |
| SM_CartonLivraison | GLB source, 48 triangles | Géométrie originale, rubans et étiquette |
| 8 PNG | Sources générées | 3 étiquettes intégrées aux GLB + 5 textures de surfaces, procédurales |
| 7 WAV | Sources générées | Synthèse numérique originale : 3 bips caisse, validation, carton, porte, ventilation |
| Clients | Code, mannequins articulés provisoires | Primitives UE, marche procédurale, pas de rig humain de production |
| UI | Code Canvas, français | Interface originale provisoire, pas de widget UMG final |
| Logo, key art, personnages photoréalistes, audio premium | À produire | DA à valider et droits commerciaux à documenter |

Les sources se trouvent dans `ArtDirection/source3d/` et `ArtDirection/sourceaudio/`. Leur import UE est à vérifier dans le rapport de bootstrap ; aucun `.uasset` fictif. Aucun modèle Higgsfield/Meshy, asset Fab ou autre ressource externe téléchargée n'est fourni.


## Vignettes du terminal de commande et aperçu du mobilier

Les neuf références du catalogue sont rendues depuis leurs maillages Unreal avec les matériaux du projet. Chaque référence dispose d'une vue éclairée détourée et d'une vue filaire pour la licence verrouillée. Les dix-huit images sont réunies dans la texture UI \`T_TerminalCatalogue\` de 1 536 × 768 pixels. Les deux packs reprennent les impressions définitives à 4 096 × 1 024. Les scripts [de prise de vue](../Scripts/BuildTerminalStudio.py) et [d’assemblage](../Scripts/AssembleTerminalAtlas.py) reproduisent l’atlas.

Le matériau natif `M_FurniturePlacement` applique la teinte de validité et la transparence aux instances du meuble prévisualisé. Son graphe émissif accepte les paramètres `Color` et `Opacity`. [Générateur du matériau](../Scripts/BuildFurnitureGhostMaterial.py)

## Lot Reassort (1 decembre 2026)

- Carton Market Empire : corps et quatre rabats aux pivots locaux, avec kraft, ruban et etiquette fictive d'origine. Les fichiers FBX, les trois maps et les pivots sont conserves dans ArtDirection/SourceAssets/Reassort.
- Cereales L'Atelier du Matin, Croquant d'avoine : boite originale et etiquette creme/bleu nuit, avec retrait du nom Floconfidentiel de l'imprime. Maps 2K, normal DX, roughness et couleur.
- Market Empire Cola 50 cl : modele refait d'apres la reference utilisateur, pas de marque tierce ; PET, liquide, bouchon et etiquette ont quatre slots dedies. Texture d'impression 2048 x 1024 et roughness en lineaire. L'etiquette referencee n'inclut pas « Pause sauvegardee ».
- Rayon : motifs PBR internes, quatre materiaux et douze textures 1K generes par Scripts/BuildReassortShelf.py. Aucun achat ni asset Fab.
- Les sept maillages sont importes par Scripts/ImportReassortAssets.py. Profil GPU et LOD du cola par rayon charge a qualifier.


## 1er décembre 2026 : travée pilote

M_PilotVitrage, M_PilotJoint, M_PilotEmail, M_PilotAlu, M_PilotInterieur : matériaux originaux créés par BuildPilotFinish.py avec les nœuds natifs Unreal. Pas d'asset tiers ajouté.


## 1er décembre 2026 : sodas 50 cl

SM_ME_Orange et SM_ME_CitronVert : variantes dérivées du modèle de cola existant, avec bouchon, liquide et film distincts, et un matériau PET dédié. Étiquettes 2048 × 1024 originales générées avec Scripts/BuildSodaLabels.ps1, d'après les deux références fournies. Les références ne sont pas intégrées dans les textures.


## 1er décembre 2026 : eaux et thé

SM_ME_EauSource, SM_ME_ThePeche et SM_ME_EauMinerale : variantes 50 cl (maillage PET de la famille, matériaux et étiquettes propres). Sources 2K sous ArtDirection/SourceAssets/Reassort/EauxThe, créées par Scripts/BuildWaterTeaLabels.ps1 et importées par Scripts/ImportWaterTea.py. Les photos de référence ne sont pas utilisées comme textures.

## Eau de source 50 cl et pack 6 × 50 cl

Les deux archives fournies par Malaury sont utilisées comme sources pour l’intégration locale. `SM_ME_EauSourceV2` remplace visuellement la bouteille individuelle en jeu; l’ancien asset est conservé. `SM_ME_EauSourcePack6` conserve les six bouteilles, le film et la poignée. Les sources OBJ, MTL et PNG sont sous `ArtDirection/SourceAssets/Reassort/EauSourcePack/`. Aucun script de l’archive n’a été exécuté. LOD, coût du film et budget GPU en grande quantité non qualifiés; droits de diffusion commerciale non vérifiés.

## Archives 3D utilisateur, décembre 2026

Sodas cola, orange, citron vert, thé pêche et eau minérale : cinq modèles OBJ et étiquettes d’archive, importés à 20,5 × 6,4 cm. Pack d’eau minérale : 19,43 × 12,99 × 22,97 cm avec film et poignée. Carton fermé : coque, ruban et étiquette de l’archive, normalisés au gabarit d’animation existant; les rabats et le corps animé antérieurs sont conservés à l’ouverture faute de modèle articulé fourni. Les anciens assets ne sont pas supprimés. Les scripts joints n’ont pas été exécutés. Sources : ArtDirection/SourceAssets/Reassort/Livraison20261201. Aucun droit de publication n’a été vérifié.

### Finition optique initiale des emballages · 1er décembre 2026

La première passe a retouché les étiquettes, les bouchons et les films des six bouteilles et des deux packs. Les essais de cette journée ont conservé en jeu les PET et liquides précédents après lecture des captures. Les planches de présentation servaient de référence visuelle.

### Benne à cartons utilisateur
Source : `ArtDirection/SourceAssets/Reassort/BenneCartons`, OBJ/MTL/PNG fournis par l’utilisateur. Import natif reproductible via `Scripts/ImportCartonRecycler.py`. Les doubles sommets au sein de certaines faces ont été dédupliqués à l’import pour garder les cinq sections. Encombrement natif hors-tout, couvercle ouvert et roues compris : 101,78 × 149,00 × 226,16 cm. Pas de licence de distribution commerciale attestée par l’archive.

## Contrôle des archives du 2 décembre 2026

Six lots de livraison et dix maillages natifs vérifiés. Les sources OBJ, MTL et PNG du projet correspondent aux fichiers des ZIP. La livraison NoirBois des quatre meubles est enregistrée ci-dessous. [Inventaire, matériaux PBR et coordonnées locales](sheets/archives-boissons-mobilier.md)

Les nouveaux masters `M_ME_Optique_Surface` et `M_ME_Optique_Film` ont dix instances pour le PET, les liquides, les poignées et les films imprimés. L’instance `MI_ME_Optique_VitreFrigo`, dérivée de `M_PilotVitrage`, équipe les deux portes du meuble existant. Les vingt maillages dérivés pour le rayon portent les suffixes `_CorpsRayon`, `_LiquideRayon`, `_FilmRayon` et `_PoigneeRayon`. Chaque section source apparaît une seule fois dans ces couches. Trois matériaux `M_ME_LiquideRayon_*` apportent la variante opaque locale au rayon. Les dérivés reprennent la provenance et le statut des droits des sources utilisateur. [Fiche des boissons et du mobilier](sheets/archives-boissons-mobilier.md)

Les étapes successives du 2 décembre ont utilisé les mêmes maillages et les mêmes impressions. La fiche conserve les IOR de livraison et les réglages de transparence employés en magasin. Les parents de matériaux et leurs instances ont été produits dans le projet. [Réglages en jeu](sheets/archives-boissons-mobilier.md#réglages-des-matériaux-en-jeu--2-décembre-2026)

### Impressions des deux packs d’eau

Les visuels bleu et vert proviennent des deux archives utilisateur. Leurs dérivés de production sont dans [ImpressionsPacks](SourceAssets/Reassort/ImpressionsPacks). Le générateur utilise la longueur réelle du film entre deux sommets de l’OBJ pour répartir les inscriptions. Le registre de provenance et de droits des archives s’applique à ces quatre textures. [Générateur des impressions](../Scripts/BuildPackFilmPrints.py)

### Mobilier noir mat et chêne clair

Les deux archives fournies pour StoreV02 contiennent treize modèles et partagent le même albédo chêne de 1 024 × 1 024 pixels. Les sources OBJ, MTL, PNG et les scripts de conversion sont conservés à l’identique. Quinze FBX réimportables comprennent les deux vantaux séparés du frigo. Les portes utilisent le vitrage antireflet déjà qualifié en rayon. [Sources des meubles](SourceAssets/NoirBois/Etals) · [Sources de la caisse](SourceAssets/NoirBois/Caisse) · [Registre des droits](../Content/MarketEmpire/ThirdParty/LICENSES.md)
