# Réassort, emplacements et prix

## Parcours joueur
1. Commander un carton au terminal et le ramasser sur la palette.
2. Viser l'emplacement voulu, et pas seulement le niveau. E ouvre le carton puis transfère les articles de ce carton vers cet emplacement jusqu'à épuisement, interruption ou blocage. Rien ne déborde automatiquement sur l'emplacement voisin. Le cola demande un réfrigérateur ouvert (F).
3. Au premier article, l'étiquette frontale apparaît. À zéro article, l'étiquette et l'affectation restent. Pour rendre l'emplacement vierge, le viser et appuyer sur Suppr. Le jeu refuse la suppression s'il reste du stock, y compris un article en attente de paiement.
4. Viser un emplacement étiqueté et utiliser ↑ / ↓ pour modifier son prix par pas de 10 centimes. Le prix est commun à toutes les étiquettes du produit et sert aussi à la caisse. Le prix de marché est indicatif, varie selon l'activité des commandes et n'écrase pas le choix du joueur. Le prix manuel ne peut pas descendre sous le coût unitaire d'approvisionnement du catalogue actuel.

## Données et sauvegarde
- Types de stockage : sec, réfrigéré, surgelé. Le magasin actuel présente un rayon sec et un frigo. Le type surgelé est distinct dans les données, mais aucun SKU ni meuble surgelé n'a été ajouté à la carte.
- Formats logiques de cartons : Tiny, Small, Medium, Large. Les quatre références vendues utilisent le carton Medium à 12 unités existant (capacité déterminée par les paramètres locaux). Les autres capacités sont définies, sans ajouter de produits ni de nouveaux modèles de cartons.
- Chaque meuble actuel a quatre niveaux de quatre emplacements. Le calcul du volume exploite les dimensions de l'article à son échelle de présentation, son orientation et un espacement par axe. Le plafond de stock global du magasin est conservé.
- Le format 5 conserve l'affectation et les quantités de chaque emplacement, les prix en centimes ainsi que le total des ventes historiquement encaissées. Les formats 1 à 4 gardent leurs quantités et leur prix d'origine ; les états anciens répartissent les unités sur les emplacements du même niveau et seules les cellules effectivement occupées sont affectées.
- Les articles dans un panier non payé restent réservés au niveau comptable. La caisse ne convertit en vente que les unités payées ; en cas d'abandon, le stock visuel est rendu au rayon, sans recette.

### Contrôles en jeu
- Clic gauche bref sur le volume : place une unité ; maintien : répète toutes les 0,15 s après ouverture. E conserve le remplissage automatique de confort. C actionne les rabats, G lâche le carton, F ouvre ou ferme le frigo.
- Clic droit sur le volume : retire une unité vers le carton vide ou compatible. L’étiquette reste présente à zéro ; Suppr sur l’étiquette libère le slot vide.
- Clic gauche ou E sur l’étiquette : fenêtre de saisie du prix en euros, coût unitaire et prix de marché, marge colorée. Le prix du produit est global.
- Réserve, employés réassortisseurs et mise en carton du mobilier : non implémentés. Le carton au sol utilise le lancer guidé existant, non un rigidbody Chaos.
