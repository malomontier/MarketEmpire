# Mise en rayon, réserve et prix

## Du terminal à la caisse

Au terminal, valider le panier crée un carton fermé par colis commandé sur la palette de livraison. Les frais s’ajoutent au prix des marchandises. Sur la palette, le joueur retire les colis dans l’ordre de commande. Au sol, chaque carton a son propre volume de saisie.

| Geste en jeu | Commande |
|---|---|
| Prendre une livraison, un carton au sol ou un carton en réserve | Viser puis appuyer sur E ou cliquer à gauche |
| Ouvrir ou fermer les rabats | C avec un carton en main |
| Poser un article | Clic gauche bref sur le volume d’un emplacement. Le carton s’ouvre automatiquement |
| Remplir en continu | Maintenir le clic gauche. E lance ou interrompt aussi le remplissage de l’emplacement visé |
| Remettre le dernier article dans le carton | Clic droit avec un carton vide ou de même référence, disposant encore de place |
| Poser le carton au sol ou recycler un carton vide | G pour le lâcher. Viser l’intérieur de la benne pour le recycler |
| Ouvrir les portes du meuble froid | F |
| Fixer le prix de vente | E ou clic gauche sur l’étiquette, saisir un montant, puis Entrée ou Valider |
| Libérer un emplacement vide | Viser son étiquette et appuyer sur Suppr |
| Stocker ou reprendre un carton entier | E ou clic gauche sur la pile de réserve visée |
| Emballer ou déballer le meuble avec son contenu | C, mains libres, en visant le meuble |
| Déplacer le meuble ou son carton | T pour le sélectionner, viser le sol et appuyer de nouveau sur T. E annule la sélection |

## Rayons et prix

Les neuf références du catalogue conservent leurs identifiants. Le meuble sec et le réfrigérateur de StoreV02 ont chacun quatre niveaux de quatre emplacements. Le moteur prend également en charge le type surgelé pour un congélateur placé dans la carte. Le catalogue actuel comprend des références sèches et réfrigérées.

Les dimensions du produit à son échelle de présentation et le volume du slot déterminent les colonnes, la profondeur et le nombre de couches. Le remplissage progresse de gauche à droite sur une même rangée, du fond vers l’allée, puis en hauteur. Le transfert s’engage sur un seul emplacement. Changer de cible l’interrompt. Le stock, l’affectation et les instances visuelles sont mis à jour à l’arrivée de l’article.

Le premier article affecte la référence et active l’étiquette. À zéro unité visible, le prix reste affiché en rouge. L’affectation peut être effacée une fois tous les articles retirés ou payés. L’abandon d’un panier rend les articles au rayon.

Le prix se règle au centime, de 0,01 € à 10 000,00 €. Les flèches permettent un ajustement rapide de 0,10 €. La fenêtre indique le coût unitaire d’approvisionnement, le marché courant et la marge sur le montant saisi. Le tarif d’achat par référence est fixe dans ce catalogue. Les frais de livraison sont comptés séparément. Les clients tiennent compte du marché et la caisse utilise le prix de vente global.

## Réserve et mobilier

La réserve dispose de quatre piles. Une pile accepte une seule référence et un seul gabarit à la fois. Tiny, Small, Medium et Large permettent respectivement d’empiler quatre, trois, deux ou un carton. Un carton partiel conserve son nombre exact d’articles.

L’employé surveille les emplacements étiquetés. Sous 75 % de remplissage visible, il cherche un carton correspondant en réserve. Il remplit la place effectivement disponible, rend un surplus à sa pile ou porte le vide à la benne. Les unités transportées par l’employé restent comptabilisées pendant le trajet. Le magasin peut être fermé à la clientèle pendant cette opération.

Le mobilier conserve les produits, leur ordre et les étiquettes quand il change de place. Un meuble emballé garde son stock hors de portée. Le déplacement exige une surface libre dans le magasin. Une réservation client ou une intervention de l’employé peut différer la manipulation.

## Sauvegarde et recette

Le schéma 13 conserve les prix en centimes, les quantités par emplacement, le gabarit des cartons réutilisés, les piles de réserve, le carton en cours de réassort et la pose du mobilier modifié. Une partie de schéma 1 à 12 reprend avec une réserve initialement vide. Les anciens cartons vides anonymes utilisent le gabarit Medium. La vérification contrôle la conservation des unités de chaque référence et de la caisse avant de remplacer le fichier principal.

Depuis le projet principal, utiliser un dossier de passage neuf sous `Saved/QA/`. Le suffixe `ReassortQA` active la recette dans l’éditeur Win64 Development. Remplacer `<passage>` dans les exemples par un nom distinct pour chaque essai.

- **Automation**. Exécuter `Scripts/Run-UnrealTests.ps1`. Les tests du lot se trouvent sous `MarketEmpire.Reassort`, `MarketEmpire.Reserve`, `MarketEmpire.Storage` et `MarketEmpire.Economy`.
- **PIE**. Ouvrir StoreV02 avec `-MarketReassortQA -MarketTerminalQA -UserDir=Saved/QA/<passage> -saveddirsuffix=ReassortQA`, puis exécuter `py "C:/UnrealProjects/MarketEmpire/Scripts/RunLogisticsPIE.py"` dans la console.
- **Standalone**. Ouvrir StoreV02 avec `-game -MarketReassortQA -MarketTerminalQA -UserDir=Saved/QA/<passage> -saveddirsuffix=ReassortQA -ExecCmds=Market.QA.Logistique`. Les captures se trouvent sous `Saved/QA/<passage>/Saved_ReassortQA/`. Les options `-MarketLogisticsProfile -csvGpuStats -ForceRes -ResX=1920 -ResY=1080` activent la mesure sur le parcours.
- **Reprise**. Relancer sur MainMenuV02 avec le même `-UserDir` et le même suffixe que la vente Standalone. Remplacer la commande par `Market.QA.RepriseLogistique`. La recette appuie sur Entrée, rouvre le magasin et vérifie l’étiquette, le meuble, le stock et la caisse.
