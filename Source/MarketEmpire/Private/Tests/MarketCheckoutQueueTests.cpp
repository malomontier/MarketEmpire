#if WITH_DEV_AUTOMATION_TESTS
#include "CheckoutCounter.h"
#include "MarketCheckoutCounter.h"
#include "MarketCustomer.h"
#include "MarketGameMode.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketCheckoutQueueContract,"MarketEmpire.Customers.CheckoutQueueContract",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FMarketCheckoutQueueContract::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Transient shop"),World)) return false;
    auto& WorldContext=GEngine->CreateNewWorldContext(EWorldType::Game);
    WorldContext.SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* GameInstance=NewObject<UGameInstance>(GEngine);
    WorldContext.OwningGameInstance=GameInstance;
    World->SetGameInstance(GameInstance);
    World->GetWorldSettings()->DefaultGameMode=AMarketGameMode::StaticClass();
    if(!TestTrue(TEXT("Authoritative shop installed"),World->SetGameMode(FURL()))) return false;
    World->InitializeActorsForPlay(FURL());
    auto* Mode=World->GetAuthGameMode<AMarketGameMode>();
    if(!Mode) return false;
    const FString Folder=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TestCheckoutQueue-")+FGuid::NewGuid().ToString());
    Mode->AutomationSavePath=FPaths::Combine(Folder,TEXT("state.json"));
    ON_SCOPE_EXIT { IFileManager::Get().DeleteDirectory(*Folder,false,true); };
    auto* Till=Mode->Fixture(EMarketStation::Checkout,{100.,250.,0.});
    auto* OtherTill=Mode->SpawnFurniture(Market::Furniture::Checkout,{-400.,250.,0.});
    if(!Till || !OtherTill) return false;
    auto* Counter=Till->CheckoutCounter();
    auto* Other=OtherTill->CheckoutCounter();
    if(!TestNotNull(TEXT("Native counter"),Counter) || !TestNotNull(TEXT("Second counter"),Other)) return false;
    Till->SetActorRotation(FRotator(0.,90.,0.));
    Counter->QueueSlots={{-81.,-36.,0.}};
    const auto Shopper=[&](uint64 Id,int32 Y)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Customer=World->SpawnActor<AMarketCustomer>(FVector(-100.,Y,0.),FRotator::ZeroRotator,Params);
        if(Customer)
        {
            Customer->Id=Id;
            Customer->Stage=EMarketCustomerStage::QueueWaiting;
            Customer->WaitRemaining=60.f;
        }
        return Customer;
    };
    auto* First=Shopper(701,0);
    auto* Next=Shopper(702,90);
    auto* Separate=Shopper(703,180);
    if(!First || !Next || !Separate) return false;
    const auto Admit=[&](AMarketFixture* Register,AMarketCustomer* Customer)
    {
        Mode->Customers.Add(Customer);
        Mode->Reservations.FindOrAdd(Customer->Id).Till=Register;
        return Mode->CheckoutLanes.FindOrAdd(Register).Queue.Reserve(Customer->Id,10);
    };
    if(!Admit(Till,First) || !Admit(Till,Next) || !Admit(OtherTill,Separate)) return false;
    TestTrue(TEXT("FIFO rank is scoped to the counter"),Counter->GetQueueCount()==2 && Other->GetQueueCount()==1 &&
        Counter->GetCustomerQueueIndex(First)==0 && Counter->GetCustomerQueueIndex(Next)==1 &&
        Other->GetCustomerQueueIndex(Next)==INDEX_NONE && Other->GetCustomerQueueIndex(Separate)==0);
    TestTrue(TEXT("Movement and Blueprint positions use the same local slot and fallback"),
        Mode->QueuePointFor(First->Id).Equals(Till->GetActorTransform().TransformPosition({-81.,-36.,0.}),.01) &&
        Counter->GetQueueSlotWorldLocation(0).Equals(Mode->QueuePointFor(First->Id)) &&
        Mode->QueuePointFor(Next->Id).Equals(Till->GetActorTransform().TransformPosition({-72.,-135.,0.}),.01));
    const FVector FormerSlot=Counter->GetQueueSlotWorldLocation(1);
    const FVector OtherSlot=Other->GetQueueSlotWorldLocation(0);
    Mode->UpdateCustomers(.01f);
    if(!TestTrue(TEXT("Customers are still walking towards their assigned slots before the head leaves"),
        Next->Stage==EMarketCustomerStage::QueueTransit && Next->IsHeadingTo(FormerSlot) &&
        Separate->IsHeadingTo(OtherSlot))) return false;
    const FVector EnRoutePosition=Next->GetActorLocation();
    auto& Session=Mode->CheckoutLanes.FindChecked(Till).Session;
    Session.CustomerId=First->Id; Session.State=ECheckoutState::Scanning;
    const auto Cash=Mode->Economy().Get().Cash;
    const auto Sold=Mode->Economy().Get().Sold;
    Other->LeaveQueue(First);
    Counter->LeaveQueue(nullptr);
    Counter->LeaveQueue(First);
    Counter->LeaveQueue(First);
    TestTrue(TEXT("Abandon releases the head, session and basket exactly once without sale"),
        Counter->GetQueueCount()==1 && Counter->GetCustomerQueueIndex(Next)==0 && Other->GetQueueCount()==1 &&
        !Mode->Reservations.Contains(First->Id) && Session.State==ECheckoutState::Idle &&
        First->Stage==EMarketCustomerStage::Leaving && Mode->Economy().Get().Cash==Cash && Mode->Economy().Get().Sold==Sold);
    Mode->UpdateCustomers(.01f);
    TestTrue(TEXT("The next update redirects the moving customer to the head and preserves the other lane"),
        Next->Stage==EMarketCustomerStage::QueueTransit && Next->GetActorLocation().Equals(EnRoutePosition) &&
        !Next->IsHeadingTo(FormerSlot) && Next->IsHeadingTo(Counter->GetQueueSlotWorldLocation(0)) &&
        Other->GetQueueCount()==1 && Other->GetCustomerQueueIndex(Separate)==0 && Separate->IsHeadingTo(OtherSlot));
    Next->Destroy();
    Mode->UpdateCustomers(.01f);
    TestTrue(TEXT("Destroyed customer purged without touching the other till"),
        Counter->GetQueueCount()==0 && Other->GetQueueCount()==1 && !Mode->Reservations.Contains(702));

    auto* Standalone=World->SpawnActor<ACheckoutCounter>(FVector(400.,0.,0.),FRotator(0.,90.,0.));
    auto* Second=World->SpawnActor<ACheckoutCounter>(FVector(-400.,0.,0.),FRotator::ZeroRotator);
    auto* Alice=Shopper(711,270);
    auto* Bruno=Shopper(712,360);
    if(!Standalone || !Second || !Alice || !Bruno) return false;
    FCheckoutProductData Product;
    Product.ProductID=300; Product.FrozenPriceCents=237;
    TArray<FCheckoutProductData> Ticket{Product,Product};
    TestTrue(TEXT("Autonomous admission is unique across counters and keeps a FIFO"),
        Standalone->JoinQueue(Alice,Ticket,true) && !Second->JoinQueue(Alice,Ticket,true) &&
        Standalone->JoinQueue(Bruno,Ticket,false) && Standalone->GetCustomerQueueIndex(Bruno)==1);
    Ticket[0].FrozenPriceCents=9999;
    int32 Total=0;
    TestTrue(TEXT("Ticket keeps its captured total"),Standalone->GetNextCustomer(Total)==Alice && Total==474);
    Alice->SetActorLocation(Standalone->GetQueueSlotWorldLocation(0));
    TestTrue(TEXT("Only the head can pay; incorrect totals keep the session open"),
        !Standalone->BeginCheckout(Bruno) && Standalone->BeginCheckout(Alice) &&
        !Standalone->ValidateCheckout(Bruno,474) && !Standalone->ValidateCheckout(Alice,9999));
    TestTrue(TEXT("Autonomous settlement cannot credit the store or replay the payment"),
        Standalone->ValidateCheckout(Alice,474) && !Standalone->ValidateCheckout(Alice,474) &&
        Standalone->GetCustomerQueueIndex(Bruno)==0 && Mode->Economy().Get().Cash==Cash && Mode->Economy().Get().Sold==Sold);
    Standalone->LeaveQueue(Bruno);
    TestTrue(TEXT("Released autonomous customer can join another counter"),Second->JoinQueue(Bruno,Ticket,false));
    Bruno->SetActorLocation(Second->GetQueueSlotWorldLocation(0));
    TestTrue(TEXT("Autonomous cash settlement counts change but never credits the shop"),
        Second->BeginCheckout(Bruno) && Second->ValidateCheckout(Bruno,10236) && Mode->Economy().Get().Cash==Cash);
    if(!Second->JoinQueue(Bruno,Ticket,true)) return false;
    Bruno->Destroy();
    return TestTrue(TEXT("Destroyed autonomous customer releases its queue entry immediately"),
        !Standalone->GetQueueCount() && !Second->GetQueueCount());
}
#endif
