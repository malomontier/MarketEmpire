# Market Empire

Simulateur de supermarché solo sur PC, développé sous Unreal Engine 5.8. Le projet Windows s’ouvre depuis `C:\UnrealProjects\MarketEmpire\MarketEmpire.uproject`. Les cartes de jeu et leurs assets natifs sont versionnés avec Git LFS.

## Ouvrir le projet

Depuis la racine du dépôt, ces commandes PowerShell compilent le module C++ puis ouvrent le magasin dans l’éditeur. Elles utilisent le moteur et la chaîne MSVC installés sur le poste.

```powershell
$engine = Join-Path $env:ProgramFiles 'Epic Games\UE_5.8'
$project = (Resolve-Path '.\MarketEmpire.uproject').Path
& "$engine\Engine\Build\BatchFiles\Build.bat" MarketEmpireEditor Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE -eq 0) {
    & "$engine\Engine\Binaries\Win64\UnrealEditor.exe" $project '/Game/MarketEmpire/Maps/StoreV02'
}
```

Le jeu démarre sur `Boot` et ouvre le menu. Depuis `StoreV02`, Play entre directement dans le magasin. Les cartes de production sont déjà présentes. Le script historique `Scripts/Initialize-Windows.ps1` sert à régénérer le prototype v0.0.2.

## Organisation

| Dossier | Contenu |
|---|---|
| `Source/`, `Config/` | Code du jeu, cibles de compilation et paramètres Unreal. |
| `Content/` | Cartes, ressources natives et scripts de l’éditeur. |
| `ArtDirection/` | Direction artistique, fichiers source réimportables et registre des assets. |
| `Scripts/`, `Tests/` | Importeurs, outils de recette et tests portables. Les tests Automation Unreal se trouvent dans le module du jeu. |
| `Docs/`, `Marketing/` | Suivi de production, preuves de qualification et supports de présentation. |
| `Saved/` | Sauvegardes locales, copies de secours, journaux et sorties de recette. |
| `Binaries/`, `Intermediate/`, `DerivedDataCache/` | Fichiers locaux produits par la compilation et l’éditeur. |

Les parties locales utilisent `Saved/MarketEmpirePrototype.json` et sa copie `.bak`. Le mode PIE utilise `MarketEmpirePrototype.PIE.json`. Les lanceurs de recette isolent chaque passage dans `Saved/QA/`. Les captures et mesures retenues pour la production sont conservées dans `Docs/Screenshots/` et `Docs/Profils/`.

## Jouer et vérifier

Se déplacer avec ZQSD ou WASD, viser avec la souris et interagir avec E ou le clic gauche. Le terminal permet de commander, les cartons alimentent les rayons et la caisse encaisse les articles des clients. O ouvre ou ferme le magasin. [Commandes de réassort](Docs/REASSORT-EMPLACEMENTS.md)

Après compilation, les commandes suivantes exécutent les tests du jeu, une vente par carte en PIE, puis une vente en espèces en Standalone. Les rapports Automation se trouvent sous `Saved/AutomationReports/`.

```powershell
.\Scripts\Run-UnrealTests.ps1
.\Scripts\Run-CheckoutPlay.ps1 -Mode PIE -Payment Card
.\Scripts\Run-CheckoutPlay.ps1 -Mode Standalone -Payment Cash
```

Les résultats datés, les mesures sur RTX 3080 et le statut des droits de diffusion figurent dans les documents de production. [Qualification](Docs/QUALIFICATION.md) · [Backlog](Docs/BACKLOG.md) · [Décisions](Docs/DECISIONS.md) · [Journal](Docs/JOURNAL.md) · [Changelog](Docs/CHANGELOG.md) · [Provenance et droits](Content/MarketEmpire/ThirdParty/LICENSES.md)
