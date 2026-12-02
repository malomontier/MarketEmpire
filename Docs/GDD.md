# GDD — Market Empire (titre de travail)

## Pitch
Ouvrir son propre commerce de quartier, remplir ses premiers rayons, séduire les clients et transformer le magasin en hypermarché unique. Simulateur FPS solo, rendu réaliste, gestion accessible en début de partie et profonde à terme. Joueur cible : amateur de simulation, construction et optimisation.

## Identité différenciante (proposition à valider)
Le magasin raconte l'histoire d'un quartier : les habitants ont des besoins distincts et changent leurs habitudes lorsque le commerce évolue. L'enseigne acquiert sa personnalité par les assortiments, les aménagements, les services, les prix et les relations clients. Ne pas copier l'interface, le bâtiment, les marques ou les modèles d'un concurrent. Progression par améliorations de capacité et nouveaux métiers plutôt que par inflation de tâches répétitives.

## Boucle
Analyser la demande → commander → réceptionner → mettre en rayon → accueillir et encaisser → mesurer marge et satisfaction → réinvestir. Les décisions ont des conséquences visibles : rayons pleins/vides, clients, files, organisation logistique et aspect architectural.

## Périmètre 0.0.1 (greybox)
Une seule marchandise, cinq stations, livraison immédiate, client abstrait (un client prêt à servir toutes les 2,5 s si stock disponible), monnaie et stock dans HUD natif, une extension, sauvegarde locale. Pas de PNJ animé, de caisse à scanner, de vrais emballages, d'économie journalière ni de personnel. Contrôles clavier/souris. Ce lot est une preuve de boucle à qualifier, pas une tranche verticale visuelle.

| Valeur | Cents / unités |
|---|---:|
| Capital initial | 3000 |
| Coût du carton | 1200 |
| Quantité par carton | 12 |
| Prix unitaire | 180 |
| Capacité initiale | 12 |
| Capacité étendue | 24 |
| Coût extension | 2500 |

## Paliers de la campagne (hypothèses)
1. Épicerie, premiers 10-20 produits, caisse manuelle, marges et fidélité.
2. Supérette, froid, réserve, premier employé, choix fournisseur.
3. Supermarché, plan libre et assortiment frais, plusieurs caisses, promotions et péremption.
4. Grande surface, livraisons palettes, planning équipe, flux clients, rayons spécialisés.
5. Hypermarché, chaîne logistique, automatisation configurable, optimisation économique avancée.

Chaque palier doit avoir une décision intéressante, un changement visuel et une simplification des tâches acquises. Durée et prix final à valider après playtests. Pas de service payant intégré.

## Base v0.1 (cible)
Menu 3D, boutique réaliste et éclairée, 12 SKU originaux, livraison de cartons, mise en rayon précise, client animé et comportement d'achat simple, caisse avec scan, une journée complète, trois améliorations, HUD et UI UMG, sons variés, paramètres volume/rendu/contrôles, JSON versionné avec restauration, menu debug, capture et profils GPU. D'abord le parcours complet, ensuite l'extension du catalogue et du monde.

## Périmètre 0.0.2 — première boutique visible
Le magasin est une épicerie de 140 m² (14 × 10 m) et une portion de rue, avec entrée coulissante. Les clients sont visibles dès le début, même en cas de rupture de stock. Ils consultent le rayon, réservent un article s'il reste du stock libre et une place dans la file, puis attendent la validation du joueur à la caisse. Les clients sans article ou trop impatients repartent. Le joueur peut fermer le commerce aux nouvelles entrées. Le stock disponible diminue lors de la réservation, le stock comptable et l'argent ne changent qu'au paiement. Les réservations ne sont pas sauvegardées et sont relâchées lors d'une reprise. Les trois apparences d'article sont encore un seul assortiment économique, pas un catalogue de SKU distincts. Le barème 0.0.1 et le format de sauvegarde sont maintenus.
