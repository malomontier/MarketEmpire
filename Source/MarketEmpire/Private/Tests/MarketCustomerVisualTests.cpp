#include "MarketProductData.h"
#include "MarketCustomer.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMarketCustomerBasket, "MarketEmpire.Customers.Basket", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMarketCustomerBasket::RunTest(const FString& Parameters)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Transient customer test world"),World)) return false;
    auto* Customer=World->SpawnActor<AMarketCustomer>(FVector::ZeroVector,FRotator::ZeroRotator);
    if(!TestNotNull(TEXT("Customer"),Customer))
    {
        World->DestroyWorld(false);
        return false;
    }
    Customer->Initialize(1,175.f,3);
    TArray<UStaticMeshComponent*> Components;
    Customer->GetComponents(Components);
    UStaticMeshComponent* Basket=nullptr;
    UStaticMeshComponent* Item=nullptr;
    UStaticMeshComponent* Second=nullptr;
    UStaticMeshComponent* Third=nullptr;
    for(auto* Component:Components)
    {
        if(Component->GetFName()==TEXT("Basket")) Basket=Component;
        if(Component->GetFName()==TEXT("BasketItem")) Item=Component;
        if(Component->GetFName()==TEXT("BasketItem2")) Second=Component;
        if(Component->GetFName()==TEXT("BasketItem3")) Third=Component;
    }
    if(TestNotNull(TEXT("Basket mesh component"),Basket) && TestNotNull(TEXT("Basket item component"),Item)
        && TestNotNull(TEXT("Second basket slot"),Second) && TestNotNull(TEXT("Third basket slot"),Third))
    {
        TestTrue(TEXT("Basket is mounted to the right hand grip"),Basket->GetAttachParent() &&
            Basket->GetAttachParent()->GetFName()==TEXT("BasketGrip") &&
            Basket->GetAttachParent()->GetAttachParent() &&
            Basket->GetAttachParent()->GetAttachParent()->GetFName()==TEXT("RightArm"));
        TestTrue(TEXT("Product shares the same unscaled grip as its basket"),Item->GetAttachParent()==Basket->GetAttachParent());
        TestFalse(TEXT("New arrival's basket starts empty"),Item->IsVisible());
        const UStaticMesh* BasketMesh=Basket->GetStaticMesh();
        if(TestNotNull(TEXT("Native basket mesh"),BasketMesh))
        {
            const auto Bowl=BasketMesh->GetBounds();
            const auto BasketCenter=Basket->GetRelativeTransform().TransformPosition(Bowl.Origin);
            const auto TrayFloor=BasketCenter.Z-Bowl.BoxExtent.Z*Basket->GetRelativeScale3D().Z;
            for(const bool bCola:{false,true})
            {
                Customer->SetBasketFilled(true,bCola);
                TestTrue(TEXT("Reserved article becomes visible"),Item->IsVisible());
                const UStaticMesh* Product=Item->GetStaticMesh();
                if(TestNotNull(TEXT("Actual reserved article asset"),Product))
                {
                    TestTrue(TEXT("Basket mesh corresponds to reserved article"),Product->GetFName()==FName(bCola?Market::Definition(Market::Product::Cola).Mesh:TEXT("SM_ME_Cereales")));
                    const auto ProductBounds=Product->GetBounds();
                    const auto ProductCenter=Item->GetRelativeTransform().TransformPosition(ProductBounds.Origin);
                    const auto ProductBase=ProductCenter.Z-ProductBounds.BoxExtent.Z*Item->GetRelativeScale3D().Z;
                    TestTrue(TEXT("Product is centered inside the basket footprint"),FMath::IsNearlyEqual(ProductCenter.X,BasketCenter.X,.05) &&
                        FMath::IsNearlyEqual(ProductCenter.Y,BasketCenter.Y,.05));
                    TestTrue(TEXT("Product is seated 1.6 cm above the outer basket floor"),FMath::IsNearlyEqual(ProductBase-TrayFloor,1.6,.05));
                }
            }
        }
        Customer->SetBasketProducts(2,1);
        TestTrue(TEXT("All three products in a mixed basket visible"),Item->IsVisible() && Second->IsVisible() && Third->IsVisible());
        const auto CheckModel=[&](UStaticMeshComponent* Slot,const TCHAR* Expected)
        {
            const UStaticMesh* Product=Slot->GetStaticMesh();
            return Product && Product->GetFName()==FName(Expected) && Slot->GetAttachParent()==Basket->GetAttachParent();
        };
        TestTrue(TEXT("Mixed basket keeps exact SKU counts"),CheckModel(Item,TEXT("SM_ME_Cereales")) &&
            CheckModel(Second,TEXT("SM_ME_Cereales")) && CheckModel(Third,Market::Definition(Market::Product::Cola).Mesh));
        if(const UStaticMesh* TrayMesh=Basket->GetStaticMesh())
        {
            const auto TrayBounds=TrayMesh->GetBounds();
            const auto Tray=TrayBounds.GetBox().TransformBy(Basket->GetRelativeTransform());
            FBox Boxes[3]={FBox(ForceInit),FBox(ForceInit),FBox(ForceInit)};
            UStaticMeshComponent* Slots[]={Item,Second,Third};
            for(int32 I=0;I<3;++I)
            {
                if(const UStaticMesh* Product=Slots[I]->GetStaticMesh())
                {
                    Boxes[I]=Product->GetBounds().GetBox().TransformBy(Slots[I]->GetRelativeTransform());
                    TestTrue(TEXT("Visible product fits horizontally below the basket rim"),Boxes[I].Min.X>=Tray.Min.X+.4 &&
                        Boxes[I].Min.Y>=Tray.Min.Y+.4 && Boxes[I].Max.X<=Tray.Max.X-.4 && Boxes[I].Max.Y<=Tray.Max.Y-.4 &&
                        Boxes[I].Min.Z>Tray.Min.Z && Boxes[I].Max.Z<Tray.Max.Z);
                }
            }
            TestTrue(TEXT("Mixed basket slots do not overlap"),!Boxes[0].Intersect(Boxes[1]) &&
                !Boxes[0].Intersect(Boxes[2]) && !Boxes[1].Intersect(Boxes[2]));
        }
        Customer->SetBasketFilled(false);
        TestFalse(TEXT("Payment or reservation release empties the presentation"),Item->IsVisible() || Second->IsVisible() || Third->IsVisible());
    }
    Customer->PrepareBasketPickup({Market::Product::Cereals,Market::Product::Cola});
    UStaticMeshComponent* Transit=nullptr;
    for(auto* Component:Components) if(Component->GetFName()==TEXT("ShoppingArticle")) Transit=Component;
    if(TestNotNull(TEXT("Separate product in hand"),Transit)&&Item&&Second)
    {
        bool bLifted=false;
        TestTrue(TEXT("Begin at actual shelf position"),Customer->StartShelfPickup(FVector(65,0,85),FRotator(0,90,0)));
        TestTrue(TEXT("Reach starts with no duplicate"),!Customer->AdvanceShelfPickup(.15f,bLifted)&&!bLifted&&!Transit->IsVisible()&&!Item->IsVisible());
        TestTrue(TEXT("One lifted cereal in transit"),!Customer->AdvanceShelfPickup(.25f,bLifted)&&bLifted&&Transit->IsVisible()&&!Item->IsVisible());
        TestTrue(TEXT("Commit presentation into basket exactly once"),Customer->AdvanceShelfPickup(.75f,bLifted)&&!bLifted&&!Transit->IsVisible()&&Item->IsVisible()&&!Second->IsVisible());
        TestTrue(TEXT("Second product remains separate and in order"),Customer->StartShelfPickup(FVector(65,45,85),FRotator(0,90,0))&&
            Customer->AdvanceShelfPickup(1.2f,bLifted)&&bLifted&&Customer->PickedItems()==2&&Item->IsVisible()&&Second->IsVisible());
    }
    World->DestroyWorld(false);
    return true;
}
#endif
