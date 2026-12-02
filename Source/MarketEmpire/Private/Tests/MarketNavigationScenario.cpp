#if WITH_EDITOR
#include "MarketCustomer.h"
#include "MarketFixture.h"
#include "MarketGameMode.h"
#include "MarketNavigation.h"
#include "MarketReserveWorker.h"
#include "Components/BoxComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "NavigationData.h"
#include "NavigationSystem.h"

namespace
{
struct FStoreNavigationRun
{
    TWeakObjectPtr<UWorld> World;
    TWeakObjectPtr<AMarketCustomer> Customer,Employee;
    TWeakObjectPtr<AMarketFixture> Shelf;
    FVector Start=FVector::ZeroVector,Goal=FVector::ZeroVector;
    double Deadline=0., ChangedAt=0.;
    int32 Phase=0;
    bool bCustomerTurned=false, bEmployeeTurned=false;

    bool Finish(bool Success,const TCHAR* Detail)
    {
        if(Success)
        {
            UE_LOG(LogTemp,Display,TEXT("MARKET_NAV_PASS %s"),Detail);
        }
        else
        {
            TArray<FVector> Planned;
            const auto* E=Employee.Get();
            auto* C=Customer.Get();
            auto* W=World.Get();
            auto* Nav=W?FNavigationSystem::GetCurrent<UNavigationSystemV1>(W):nullptr;
            auto* NavData=Nav?Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate):nullptr;
            const auto Projection=[Nav](const FVector& Point)
            {
                FNavLocation Result;
                return Nav && Nav->ProjectPointToNavigation(Point,Result,FVector(65.,65.,120.))?
                    Result.Location.ToCompactString():FString(TEXT("absente"));
            };
            const bool Found=C && MarketNavigation::Route(*C,Goal,Planned);
            FHitResult Obstacle;
            FVector Next=Goal;
            if(C && W && Found && !Planned.IsEmpty())
            {
                const FVector Here=C->GetActorLocation();
                Next=Planned[0];
                const FVector Step=Here+(Next-Here).GetClampedToMaxSize(3.);
                FCollisionQueryParams Query(SCENE_QUERY_STAT(MarketNavigationFailure),false,C);
                W->SweepSingleByChannel(Obstacle,Here+FVector(0,0,84.),Step+FVector(0,0,84.),FQuat::Identity,
                    ECC_Pawn,FCollisionShape::MakeCapsule(24.,73.),Query);
            }
            UE_LOG(LogTemp,Display,TEXT("MARKET_NAV_SEGMENT points=%d suivant=%s obstacle=%s impact=%s normale=%s"),
                Planned.Num(),*Next.ToCompactString(),Obstacle.GetActor()?*Obstacle.GetActor()->GetActorNameOrLabel():TEXT("aucun"),
                *Obstacle.ImpactPoint.ToCompactString(),*Obstacle.ImpactNormal.ToCompactString());
            UE_LOG(LogTemp,Error,TEXT("MARKET_NAV_FAIL phase=%d %s client=%s employé=%s départ=%s cible=%s nav=%s données=%s projetéDépart=%s projetéCible=%s balayageDirectLibre=%d trajet=%d"),
                Phase,Detail,C?*C->GetActorLocation().ToCompactString():TEXT("absent"),E?*E->GetActorLocation().ToCompactString():TEXT("absent"),
                *Start.ToCompactString(),*Goal.ToCompactString(),*GetNameSafe(Nav),*GetNameSafe(NavData),*Projection(Start),*Projection(Goal),
                int32(C && MarketNavigation::ClearStep(*C,Start,Goal)),int32(Found));
        }
        if(auto* C=Customer.Get()) C->Destroy();
        if(auto* E=Employee.Get()) E->Destroy();
        if(auto* F=Shelf.Get()) F->Destroy();
        return false;
    }

    bool Tick(float)
    {
        auto* W=World.Get();
        auto* C=Customer.Get();
        auto* E=Employee.Get();
        auto* F=Shelf.Get();
        if(!W || !C || !E || !F || W->GetTimeSeconds()>Deadline) return Finish(false,TEXT("Délai ou acteur indisponible"));
        const double Now=W->GetTimeSeconds();
        auto SetShelf=[&](const FVector& At)
        {
            F->SetActorLocationAndRotation(At,FRotator(0,90,0),false,nullptr,ETeleportType::TeleportPhysics);
            MarketNavigation::LayoutChanged(*F);
            ChangedAt=Now;
        };
        if(!Phase)
        {
            TArray<FVector> Planned;
            for(double X:{-1040.,-1100.,-960.})
            {
                Start=FVector(X,-215.,0.); Goal=FVector(X,215.,0.);
                C->SetActorLocation(Start);
                if(!MarketNavigation::ClearStep(*C,Start,Goal) || !MarketNavigation::Route(*C,Goal,Planned)) continue;
                E->SetActorLocation(Start);
                C->SetPath({Goal}); E->SetPath({Goal});
                Phase=1;
                return true;
            }
            return true;
        }
        if(Phase==1 && C->GetActorLocation().Y>Start.Y+22.)
        {
            SetShelf((Start+Goal)*.5);
            Phase=2;
        }
        if(Phase>=2 && Phase<=4)
        {
            const auto* Hull=FindObjectFast<UBoxComponent>(F,TEXT("Interaction"));
            if(!Hull) return Finish(false,TEXT("Collision meuble absente"));
            const FVector Size=Hull->GetScaledBoxExtent();
            for(auto* Walker:{C,E})
            {
                const FVector Local=Hull->GetComponentTransform().InverseTransformPositionNoScale(Walker->GetActorLocation());
                if(FMath::Abs(Local.X)<Size.X && FMath::Abs(Local.Y)<Size.Y)
                    return Finish(false,TEXT("Un piéton traverse le meuble"));
            }
            bCustomerTurned|=FMath::Abs(C->GetActorLocation().X-Start.X)>45.;
            bEmployeeTurned|=FMath::Abs(E->GetActorLocation().X-Start.X)>45.;
        }
        if(Phase==2 && C->ReachedDestination() && E->ReachedDestination())
        {
            if(!bCustomerTurned || !bEmployeeTurned) return Finish(false,TEXT("Contournement non observé"));
            C->SetActorLocation(Start); E->SetActorLocation(Start);
            SetShelf(Goal); C->SetPath({Goal}); E->SetPath({Goal});
            Phase=3;
        }
        if(Phase==3 && Now-ChangedAt>1.5)
        {
            if(C->ReachedDestination() || E->ReachedDestination()) return Finish(false,TEXT("Destination obstruée déclarée atteinte"));
            TArray<FVector> Browse;
            if(!MarketNavigation::RouteNearby(*C,Goal,150.,Browse) || Browse.IsEmpty() ||
                Browse.Last().Equals(Goal,2.) || FVector::DistSquared2D(Browse.Last(),Goal)>FMath::Square(151.))
                return Finish(false,TEXT("Aucun point d’observation accessible près du meuble"));
            C->SetPath({Goal},150.);
            Phase=4;
        }
        if(Phase==4 && C->ReachedDestination())
        {
            if(E->ReachedDestination() || C->GetActorLocation().Equals(Goal,2.) ||
                FVector::DistSquared2D(C->GetActorLocation(),Goal)>FMath::Square(151.))
                return Finish(false,TEXT("La flânerie et le retrait exigent des précisions différentes"));
            SetShelf(FVector(-1040.,0.,600.));
            C->SetPath({Goal});
            Phase=5;
        }
        if(Phase==5 && C->ReachedDestination() && E->ReachedDestination())
            return Finish(C->GetActorLocation().Equals(Goal,2.) && E->GetActorLocation().Equals(Goal,2.),
                TEXT("Client et employé, contournement, blocage et reprise"));
        return true;
    }
};

TWeakPtr<FStoreNavigationRun> ActiveNavigationTest;
void StartNavigationTest(const TArray<FString>&,UWorld* W)
{
    FString Suffix;
    const auto* Mode=W?W->GetAuthGameMode<AMarketGameMode>():nullptr;
    if(!Mode || !Mode->IsStore() || !W->IsGameWorld() || ActiveNavigationTest.IsValid() ||
        !FParse::Param(FCommandLine::Get(),TEXT("MarketReassortQA")) ||
        !FParse::Value(FCommandLine::Get(),TEXT("saveddirsuffix="),Suffix) || !Suffix.StartsWith(TEXT("ReassortQA")) ||
        !FPaths::ProjectSavedDir().Contains(TEXT("Saved_ReassortQA")))
    {
        UE_LOG(LogTemp,Error,TEXT("MARKET_NAV_FAIL monde de test isolé requis"));
        return;
    }
    auto Run=MakeShared<FStoreNavigationRun>();
    Run->World=W;
    Run->Deadline=W->GetTimeSeconds()+50.;
    Run->Customer=W->SpawnActor<AMarketCustomer>();
    Run->Employee=W->SpawnActor<AMarketReserveWorker>();
    Run->Shelf=W->SpawnActor<AMarketFixture>(FVector(-1040.,0.,600.),FRotator::ZeroRotator);
    if(!Run->Shelf.IsValid() || !Run->Customer.IsValid() || !Run->Employee.IsValid())
    {
        Run->Finish(false,TEXT("Échec de création de la scène de test"));
        return;
    }
    Run->Shelf->ConfigureStation(int32(EMarketStation::Shelf));
    ActiveNavigationTest=Run;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Run](float Dt){ return Run->Tick(Dt); }),.05f);
}
FAutoConsoleCommandWithWorldAndArgs NavigationTestCommand(TEXT("Market.QA.Navigation"),
    TEXT("Contrôle des trajets dynamiques dans un magasin de test isolé."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StartNavigationTest));
}
#endif
