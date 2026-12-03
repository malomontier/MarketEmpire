# Outils

* Unreal Engine 5.8 stable et outils UBT/UAT, Automation Framework, Python Editor Scripting, Unreal Insights, Modeling Mode.
* Visual Studio compatible UE, C++ desktop/game et Windows SDK.
* Git / Git LFS : requis avant commit avec fichiers Unreal ; aucune dépendance Git distante.
* NVIDIA DLSS officiel, non installé : https://developer.nvidia.com/rtx/dlss ; téléchargement et licence à vérifier côté utilisateur.
* Meshy : modèles, textures, rig et animations ; non connecté ici, aucun modèle généré.
* FFmpeg : normalisation, montage et boucle audio lorsqu'un fichier licencié est disponible.
* Aucune dépendance Unity, aucun Asset Store, aucun service en ligne du jeu.

Les générateurs de GLB, de PNG et de WAV utilisent Python, NumPy et Pillow. Le contrôle structurel peut utiliser trimesh. L’éditeur utilise le pipeline d’import natif Unreal. UBT sélectionne la chaîne MSVC compatible installée sur le poste.
