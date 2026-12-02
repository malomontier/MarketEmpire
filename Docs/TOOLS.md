# Outils

- Unreal Engine 5.8 stable et outils UBT/UAT, Automation Framework, Python Editor Scripting, Unreal Insights, Modeling Mode.
- Visual Studio compatible UE, C++ desktop/game et Windows SDK.
- Git / Git LFS : requis avant commit avec fichiers Unreal ; aucune dépendance Git distante.
- NVIDIA DLSS officiel, non installé : https://developer.nvidia.com/rtx/dlss ; téléchargement et licence à vérifier côté utilisateur.
- Higgsfield : image, vidéo, voix lorsque connecté et droits vérifiés. Non connecté dans cette génération ; pas de key art, moodboard, audio ou voix générés.
- Meshy : modèles, textures, rig et animations ; non connecté ici, aucun modèle généré.
- FFmpeg : normalisation, montage et boucle audio lorsqu'un fichier licencié est disponible.
- Aucune dépendance Unity, aucun Asset Store, aucun service en ligne du jeu.

Lot v0.0.2 : Python/NumPy/Pillow pour les sources GLB et PNG, synthèse WAV par NumPy, trimesh pour contrôle structurel. Les bibliothèques sont utilisées pour la génération hors moteur, pas des dépendances du jeu ou du bootstrap Unreal. L'éditeur importe les GLB via le pipeline d'import natif et génère les matériaux, cartes et composants. MSVC 14.44.35207 / VS2022 forcé dans le script Windows, modifiable via paramètres.
