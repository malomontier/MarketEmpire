# Extérieur après la pluie

Passe locale StoreV02 uniquement. Les trois PNG 2048 × 2048 et les trois OBJ sont générés par Scripts/Data/GenerateAfterRain.py, sans import tiers. Le sol est un maillage de 12 × 14 m à l'échelle Unreal en centimètres, avec chaussée, caniveau, bordure abaissée et trottoir. Les zones d'eau sont des variations localisées de rugosité et de normale, pas une surface indépendante dotée d'une physique d'eau. Les feuilles mobiles emploient un déplacement de sommets en matériau, pas Niagara. Les commandes et la sauvegarde joueur ne changent pas.

Scripts/ApplyAfterRain.py peut reconstruire la passe dans l'éditeur Unreal sur StoreV02. Le script n'accepte les anciennes primitives qu'après contrôle de leur identité et des collisions de remplacement. Fermer une session ouverte et prendre une sauvegarde de la carte avant de l'exécuter.
