#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "MarketGameMode.h"
#include "MarketCustomer.h"
#include "MarketTuning.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketCheckoutSessionContracts,"MarketEmpire.Checkout.Session",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMarketCheckoutSessionContracts::RunTest(const FString&)
{
    for(auto Method:{ECheckoutPayment::Card,ECheckoutPayment::Cash})
    {
        FCheckoutSession S;
        S.State=ECheckoutState::Scanning;
        S.Items={{Market::Product::Cereals,135},{Market::Product::Cola,168}};
        if(!TestTrue(TEXT("Only valid, unique units can be scanned"),!S.Scan(2,Method) && !S.AcceptPayment() &&
            S.Scan(1,Method) && !S.Scan(1,Method) && S.TotalCents==168 && S.Scan(0,Method) &&
            S.TotalCents==303 && S.State==ECheckoutState::PaymentSelection && S.ScannedLines[0]==1 &&
            !S.Scan(0,Method) && S.AcceptPayment() && !S.AcceptPayment())) return false;
        if(Method==ECheckoutPayment::Card)
        {
            if(!TestTrue(TEXT("Card has no till drawer"),S.State==ECheckoutState::CardProcessing && !S.ChangeCash(1,false))) return false;
            continue;
        }
        if(!TestTrue(TEXT("Customer presents next suitable bill"),S.TenderedCents==500 && S.RequiredChangeCents==197)) return false;
        for(auto Value:FCheckoutSession::Denominations)
            if(!TestTrue(TEXT("Each compartment tracks its own units"),S.ChangeCash(Value,false) &&
                S.ComposedChangeCents==Value && S.ChangeCash(Value,true) && !S.ChangeCash(Value,true))) return false;
        if(!TestTrue(TEXT("Cannot remove another denomination of the same value or add a non-existent denomination"),
            S.ChangeCash(100,false) && !S.ChangeCash(50,true) && !S.ChangeCash(20,false) && S.ComposedChangeCents==100)) return false;
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketCashierOperations,"MarketEmpire.Checkout.CashierAndRecovery",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMarketCashierOperations::RunTest(const FString&)
{
    const FString Id=FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString Folder=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("TestCashier-")+Id);
    const FString File=FPaths::Combine(Folder,TEXT("state.json"));
    auto* W=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("StoreV02")),CreatePackage(*(TEXT("/Temp/Cashier_")+Id+TEXT("/StoreV02"))));
    if(!W) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(W);
    ON_SCOPE_EXIT
    {
        W->DestroyWorld(false);
        GEngine->DestroyWorldContext(W);
        IFileManager::Get().DeleteDirectory(*Folder,false,true);
    };
    auto* M=W->SpawnActor<AMarketGameMode>();
    auto* Customer=W->SpawnActor<AMarketCustomer>();
    if(!M || !Customer) return false;
    M->Tuning=GetMutableDefault<UMarketTuning>();
    M->AutomationSavePath=File;
    auto* Till=M->Fixture(EMarketStation::Checkout,FVector(-360,310,0));
    auto* Shelf=M->Fixture(EMarketStation::Shelf,FVector(250,-30,0));
    if(!Till || !Shelf) return false;
    auto& L=M->Ledger;
    if(!TestTrue(TEXT("A new store cannot hire a cashier"),!M->HireCashier() && M->CashierCount()==0)) return false;
    for(int32 Batch=0;Batch<2;++Batch)
    {
        if(!TestTrue(TEXT("Supply shelf"),L.Order()==Market::Result::Ok && L.Pickup()==Market::Result::Ok &&
            L.Restock()==Market::Result::Ok && L.RecycleEmptyCarton())) return false;
        if(Batch==0) for(int32 I=0;I<12;++I) if(L.Sell()!=Market::Result::Ok) return false;
    }
    for(int32 I=0;I<12;++I) M->PhysicalStock.Items[I]={0,1};
    auto& InitialLane=M->CheckoutLanes.FindOrAdd(Till);
    for(uint64 IdInQueue=1;IdInQueue<=5;++IdInQueue)
        if(!InitialLane.Queue.Reserve(IdInQueue,L.Get().Shelf)) return false;
    if(!TestTrue(TEXT("Full counter refuses a sixth basket"),!M->ShortestQueue() && !InitialLane.Queue.Reserve(6,L.Get().Shelf))) return false;
    for(uint64 IdInQueue=1;IdInQueue<=5;++IdInQueue) InitialLane.Queue.Remove(IdInQueue);
    auto* Waiting=W->SpawnActor<AMarketCustomer>();
    if(!Waiting) return false;
    Waiting->Initialize(18,150,0);
    Waiting->Stage=EMarketCustomerStage::QueueTransit;
    Waiting->WaitRemaining=.01f;
    M->Customers.Add(Waiting);
    auto& Unpaid=M->Reservations.Add(Waiting->Id);
    Unpaid.Till=Till;
    Unpaid.List.Add(Market::Product::Cereals);
    Unpaid.Lines.Add({Market::Product::Cereals,180});
    Unpaid.Lifted.Add(0,1);
    Unpaid.Contents[0]=1;
    if(!InitialLane.Queue.Reserve(Waiting->Id,L.Get().Shelf)) return false;
    const auto BeforeAbandon=L.Get();
    M->UpdateCustomers(.05f);
    TestTrue(TEXT("Timed-out customer starts leaving"),Waiting->Stage==EMarketCustomerStage::Leaving);
    TestEqual(TEXT("Timed-out customer leaves the FIFO"),M->QueueCount(),0);
    TestEqual(TEXT("Abandoned unit returns to the display"),M->DisplayedStock(Market::Product::Cereals),12);
    TestTrue(FString::Printf(TEXT("An unserved customer lowers reputation from %lld (actual %lld)"),
        BeforeAbandon.Reputation,L.Get().Reputation),L.Get().Reputation<BeforeAbandon.Reputation);
    TestEqual(TEXT("An abandoned basket does not credit cash"),L.Get().Cash,BeforeAbandon.Cash);
    TestEqual(TEXT("An abandoned basket does not consume stock"),L.Get().Sold,BeforeAbandon.Sold);
    if(HasAnyErrors()) return false;
    if(!TestTrue(TEXT("Recruit one employee on the available counter"),M->HireCashier() && M->IsCashierAssigned(*Till) &&
        M->CashierCount()==1 && !M->HireCashier() && !M->CanHandleFurniture(*Till))) return false;
    Customer->Initialize(48,150,0);
    M->Customers.Add(Customer);
    auto& Basket=M->Reservations.Add(Customer->Id);
    Basket.List.Add(Market::Product::Cereals);
    Basket.Lines.Add({Market::Product::Cereals,180});
    Basket.Lifted.Add(0,1);
    Basket.AcceptedTotal=180; Basket.Contents[0]=1; Basket.Till=Till;
    auto& Lane=M->CheckoutLanes.FindOrAdd(Till);
    if(!Lane.Queue.Reserve(Customer->Id,L.Get().Shelf)) return false;
    Customer->SetActorLocation(M->QueuePointFor(Customer->Id));
    Customer->Stage=EMarketCustomerStage::QueueWaiting;
    Customer->WaitRemaining=20;
    const auto Before=L.Get().Cash;
    M->UpdateCustomers(.01f);
    M->UpdateCustomers(.4f);
    M->UpdateCustomers(.5f);
    if(!TestTrue(TEXT("AI waits between items and never credits on scan"),Lane.Session.State==ECheckoutState::Scanning &&
        !Lane.Session.TotalCents && L.Get().Cash==Before)) return false;
    bool InjectedOverpayment=false;
    for(int32 I=0;I<240 && L.Get().Cash==Before;++I)
    {
        M->UpdateCustomers(.1f);
        if(Lane.Session.State==ECheckoutState::CashChange && !InjectedOverpayment)
        {
            InjectedOverpayment=M->ChangeCheckoutCash(*Till,5000,false);
            if(!TestTrue(TEXT("Prepare excessive change before the employee takes over"),InjectedOverpayment)) return false;
        }
    }
    if(!TestTrue(TEXT("AI handles selected payment and debits one physical unit"),L.Get().Cash==Before+180 &&
        L.Get().CheckoutReceipts==13 && L.Get().Sold==13 && M->PhysicalStock.Items[0].Count==0 && !M->QueueCount())) return false;
    if(!TestTrue(TEXT("Make backup of current cashier and receipts"),M->SaveSessionAt(File))) return false;
    FString Json;
    TSharedPtr<FJsonObject> Root;
    if(!FFileHelper::LoadFileToString(Json,*File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Root)) return false;
    const auto Write=[&]()
    {
        FString Out;
        return FJsonSerializer::Serialize(Root.ToSharedRef(),TJsonWriterFactory<>::Create(&Out)) && FFileHelper::SaveStringToFile(Out,*File);
    };
    Root->SetNumberField(TEXT("checkoutReceipts"),14);
    bool Recovered=false;
    if(!TestTrue(TEXT("Impossible receipt count triggers exact backup recovery"),Write() && M->LoadSessionAt(File,Recovered) &&
        Recovered && L.Get().CheckoutReceipts==13 && M->IsCashierAssigned(*Till) && L.Get().Cash==Before+180)) return false;
    Root->SetNumberField(TEXT("checkoutReceipts"),13);
    Root->SetArrayField(TEXT("cashierPosts"),{MakeShared<FJsonValueNumber>(0),MakeShared<FJsonValueNumber>(0)});
    if(!TestTrue(TEXT("Duplicate cashier posts cannot be loaded"),Write() && !M->ReadSessionFile(File,L))) return false;
    Root->SetNumberField(TEXT("schema"),15);
    for(const TCHAR* Key:{TEXT("checkoutReceipts"),TEXT("reputation"),TEXT("cashierPosts")}) Root->RemoveField(Key);
    return TestTrue(TEXT("A schema 15 store keeps sales, units and cash; newly tracked fields get opening defaults"),
        Write() && M->LoadSessionAt(File,Recovered) && !Recovered && L.Get().CheckoutReceipts==0 &&
        L.Get().Reputation==Market::State{}.Reputation && !M->IsCashierAssigned(*Till) && L.Get().Cash==Before+180 && L.Get().Shelf==11);
}
#endif
