#if WITH_DEV_AUTOMATION_TESTS
#include "CheckoutCounter.h"
#include "StoreCustomerAIController.h"
#include "StoreCustomerCharacter.h"
#include "StoreShelfRack.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoreCustomerShopping,"MarketEmpire.Customers.AuthoredTrip",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FStoreCustomerShopping::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Test world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    World->InitializeActorsForPlay(FURL());
    auto* Shelf=World->SpawnActor<AStoreShelfRack>();
    auto* Till=World->SpawnActor<ACheckoutCounter>(FVector(400.,0.,0.),FRotator::ZeroRotator);
    if(!Shelf || !Till) return false;
    Shelf->AssignedProduct.ProductID=215;
    Shelf->AssignedProduct.DisplayName=FText::FromString(TEXT("Poires"));
    Shelf->AssignedProduct.ProductMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Shelf->PopulateShelfGrid({84.f},{0.,0.},{0.,0.},{15.,15.},1);
    if(!TestEqual(TEXT("One physical unit"),Shelf->GetAvailableStock(),1)) return false;

    const FVector Exit(750.,0.,0.);
    for(bool bPay:{false,true})
    {
        auto* Customer=World->SpawnActor<AStoreCustomerCharacter>(Shelf->GetCustomerStandLocation(),FRotator::ZeroRotator);
        if(!Customer) return false;
        Customer->CardPaymentProbability=bPay?1.f:0.f;
        Customer->MaxQueuePatienceSeconds=1.f;
        Customer->InitializeShoppingTrip({Shelf},{Till},Exit,1,1);
        auto* AI=Cast<AStoreCustomerAIController>(Customer->GetController());
        if(!TestTrue(TEXT("Trip is possessed and honors the configured tender"),AI && Customer->WantsCardPayment()==bPay)) return false;
        Shelf->CurrentPlayerPriceCents=110;
        AI->Tick(.01f);
        AI->Tick(.15f);
        if(!TestTrue(TEXT("The reach precedes both removal and price capture"),
            Customer->AIState==ECustomerAIState::PickingProduct && Customer->BasketItems.IsEmpty() && Shelf->GetAvailableStock()==1)) return false;
        Shelf->CurrentPlayerPriceCents=125;
        AI->Tick(.2f);
        if(!TestTrue(TEXT("Lifting freezes the real authored SKU at the current price"),
            Customer->BasketItems.Num()==1 && Customer->BasketItems[0].ProductID==215 &&
            Customer->BasketItems[0].FrozenPriceCents==125 && Shelf->GetAvailableStock()==0)) return false;
        Shelf->CurrentPlayerPriceCents=205;
        AI->Tick(.8f);
        Customer->SetActorLocation(Till->GetQueueSlotWorldLocation(0));
        AI->Tick(.1f);
        int32 Total=0;
        if(!TestTrue(TEXT("Queue receives the immutable ticket"),
            Till->GetNextCustomer(Total)==Customer && Total==125 && Customer->AIState==ECustomerAIState::WaitingInQueue)) return false;
        if(bPay)
        {
            if(!TestTrue(TEXT("Active checkout stops the patience clock"),Till->BeginCheckout(Customer))) return false;
            const float Wait=Customer->CurrentQueueWaitSeconds;
            AI->Tick(2.f);
            if(!TestTrue(TEXT("Only exact settlement commits the unit and permits departure"),
                Customer->AIState==ECustomerAIState::AtCheckoutActive && Customer->CurrentQueueWaitSeconds==Wait &&
                !Till->ValidateCheckout(Customer,205) && Till->ValidateCheckout(Customer,125) &&
                Customer->BasketItems.Num()==1 && Shelf->GetAvailableStock()==0)) return false;
        }
        else
        {
            AI->Tick(1.f);
            if(!TestTrue(TEXT("Expiry releases the queue and restores the shelf"),
                Customer->BasketItems.IsEmpty() && Shelf->GetAvailableStock()==1)) return false;
        }
        if(!TestTrue(TEXT("Departure is final and the checkout is available"),Customer->AIState==ECustomerAIState::LeavingStore &&
            !Till->GetQueueCount() && !Till->ValidateCheckout(Customer,125))) return false;
        Customer->Destroy();
    }
    return true;
}
#endif
