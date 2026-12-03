#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "StoreCustomerSpawner.h"
#include "StoreCustomerCharacter.h"
#include "MarketLedger.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketCustomerFlowPolicy,"MarketEmpire.Customers.Arrivals",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FMarketCustomerFlowPolicy::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Monde de test"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT {World->DestroyWorld(false); GEngine->DestroyWorldContext(World);};
    World->InitializeActorsForPlay(FURL());
    auto* Spawner=World->SpawnActor<AStoreCustomerSpawner>();
    if(!TestNotNull(TEXT("Entrée de magasin"),Spawner)) return false;
    TestEqual(TEXT("Cadence normale"),Spawner->SpawnIntervalForHour(11),9.f);
    TestEqual(TEXT("Déjeuner"),Spawner->SpawnIntervalForHour(12),3.75f);
    TestEqual(TEXT("Fin du déjeuner"),Spawner->SpawnIntervalForHour(14),9.f);
    TestEqual(TEXT("Soir"),Spawner->SpawnIntervalForHour(18),3.75f);
    Spawner->EveningHours=FIntPoint(22,2);
    TestTrue(TEXT("Affluence traversant minuit"),Spawner->IsRushAtHour(0) && !Spawner->IsRushAtHour(2));
    Spawner->bFollowStoreClock=false;
    Spawner->bIsRushHour=true;
    TestEqual(TEXT("Affluence imposée en Blueprint"),Spawner->SpawnIntervalForHour(8),3.75f);
    Spawner->MaxConcurrentCustomers=1;
    auto* First=Spawner->SpawnCustomerNow();
    if(!TestNotNull(TEXT("Première admission"),First)) return false;
    First->SetActorLocation(FVector(300,0,0));
    TestNull(TEXT("Le plafond vaut aussi pour les admissions manuelles"),Spawner->SpawnCustomerNow());
    First->ConcludeVisit(false,TEXT("Caisse pleine"),-4);
    First->ConcludeVisit(false,TEXT("Caisse pleine"),-4);
    TestEqual(TEXT("Un seul malus par visite"),Spawner->StoreReputation,46);
    First->NotifyLeftStore();
    First->Destroy();
    TestNotNull(TEXT("La sortie libère une admission"),Spawner->SpawnCustomerNow());
    Market::Ledger Ledger;
    Ledger.AdjustReputation(-500);
    TestEqual(TEXT("Plancher de réputation"),int32(Ledger.Get().Reputation),0);
    Ledger.AdjustReputation(500);
    TestEqual(TEXT("Plafond de réputation"),int32(Ledger.Get().Reputation),100);
    return true;
}
#endif
