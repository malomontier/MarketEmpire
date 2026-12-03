#include "MarketFixture.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

void AMarketFixture::BuildCheckoutDisplay()
{
    struct FCheckoutPart
    {
        const TCHAR* Name;
        FVector Location;
        double Yaw;
    };
    const FCheckoutPart Parts[] = {
        {TEXT("SM_Caisse_Comptoir_Base"), {0, 0, 0}, 0.},
        {TEXT("SM_Caisse_Scanner"), {-3, 7, 88}, 0.},
        {TEXT("SM_Caisse_Moniteur"), {14, 22, 88}, -15.},
        {TEXT("SM_Caisse_Tiroir"), {20, 8, 72.5}, 0.},
        {TEXT("SM_Caisse_TPE"), {-24, 22, 88}, 0.},
        {TEXT("SM_Sac_Courses_Papier"), {0, 65, 88}, 0.}
    };
    for (const FCheckoutPart& Part : Parts)
    {
        if (!ensure(Pieces.IsValidIndex(UsedPieces))) return;
        const FString Path = FString::Printf(TEXT("/Game/MarketEmpire/Checkout/%s.%s"), Part.Name, Part.Name);
        auto* Component = Pieces[UsedPieces++].Get();
        Component->EmptyOverrideMaterials();
        Component->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Path));
        Component->SetRelativeTransform(FTransform(FRotator(0., Part.Yaw, 0.), Part.Location));
        Component->SetVisibility(true);
    }
}
