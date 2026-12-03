#pragma once
#if WITH_EDITOR
#include "Engine/World.h"
#include "MarketGameMode.h"
#include "MarketCustomer.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

struct FMarketTerminalFixture
{
    static bool AdvanceToLevelTwo(AMarketGameMode& Mode,bool bFundMixedOrder=false)
    {
        using namespace Market;
        if(Mode.Ledger.Get().Orders || Mode.Ledger.Get().Sold || Mode.Ledger.Get().ExpansionLicense) return false;
        Ledger Next=Mode.Ledger;
        BasketContents One{};
        One[Index(Product::Cereals)]=1;
        if(Next.OrderBatch(One,Mode.DeliveryFeePerCarton())!=Result::Ok || Next.Pickup()!=Result::Ok) return false;
        while(Next.Get().Carried) if(Next.RestockOne(true)!=Result::Ok) return false;
        BasketContents Sales{};
        Sales[Index(Product::Cereals)]=Next.ShelfCount(Product::Cereals);
        if(Next.SellBasket(Sales)!=Result::Ok || !Next.RecycleEmptyCarton() || Next.ShopLevel()!=2) return false;
        if(bFundMixedOrder)
        {
            if(Next.OrderBatch(One,Mode.DeliveryFeePerCarton())!=Result::Ok || Next.Pickup()!=Result::Ok) return false;
            while(Next.Get().Carried>1) if(Next.RestockOne(true)!=Result::Ok) return false;
            Sales[Index(Product::Cereals)]=Next.ShelfCount(Product::Cereals);
            if(Next.SellBasket(Sales)!=Result::Ok || !Next.StoreBox(3) || Next.ShopLevel()!=2) return false;
        }
        return Mode.Ledger.Restore(Next.Get(),true);
    }

    static bool SaveIsCurrent(AMarketGameMode& Mode)
    {
        Market::Ledger ReadBack(Mode.Economy().GetRules());
        if(!Mode.ReadSessionFile(Mode.SavePath(),ReadBack)) return false;
        const auto& A=Mode.Economy().Get();
        const auto& B=ReadBack.Get();
        return A.ExpansionLicense==B.ExpansionLicense && A.ExpansionLicensePaid==B.ExpansionLicensePaid &&
            A.GrossSales==B.GrossSales && A.Sold==B.Sold && A.Shelf==B.Shelf && A.Carried==B.Carried &&
            A.Cash==B.Cash && A.DeliveryFeesPaid==B.DeliveryFeesPaid && A.Orders==B.Orders &&
            A.Pending==B.Pending && A.PendingProduct==B.PendingProduct && A.PendingTail==B.PendingTail &&
            A.FurnitureOrders==B.FurnitureOrders && A.FurnitureSold==B.FurnitureSold && A.NativeFurnitureSold==B.NativeFurnitureSold &&
            A.FurnitureQueueCount==B.FurnitureQueueCount && A.FurnitureQueue==B.FurnitureQueue;
    }

    static AMarketFixture* OccupiedFurniture(AMarketGameMode& Mode,int32& Slot)
    {
        using namespace Market;
        const auto& Live=Mode.Economy();
        Ledger Saved(Live.GetRules());
        AMarketGameMode::FSlotStock SavedSlots;
        if(!Mode.ReadSessionFile(Mode.SavePath(),Saved,nullptr,nullptr,&SavedSlots) ||
            Live.ReceivedFurniture(Furniture::Shelf)!=1 || Live.PendingFurniture() || !Live.HasCartonInHands() ||
            Saved.Get().Cash!=200 || Live.Get().Cash!=Saved.Get().Cash || Saved.Get().Carried!=11 || Live.Get().Carried!=Saved.Get().Carried ||
            Saved.Get().CarriedProduct!=Product::Cereals || Live.Get().CarriedProduct!=Product::Cereals ||
            Live.ShelfCount(Product::Cereals)!=1 || Mode.DisplayedStock(Product::Cereals)!=1 ||
            SavedSlots.Purchased.Num()!=1 || SavedSlots.Purchased[0].Type!=Furniture::Shelf || SavedSlots.Purchased[0].Pose.bPacked ||
            SavedSlots.Items!=Mode.PhysicalStock.Items || Mode.Installed.Num()!=1) return nullptr;
        AMarketFixture* Fixture=Mode.Installed[0].Get();
        if(!IsValid(Fixture) || Fixture->Station()!=EMarketStation::Shelf || Fixture->IsFurniturePacked()) return nullptr;
        const auto& Pose=SavedSlots.Purchased[0].Pose;
        if(!Fixture->GetActorLocation().Equals(Pose.Location,.1) ||
            FMath::Abs(FMath::FindDeltaAngleDegrees(Fixture->GetActorRotation().Yaw,Pose.Yaw))>.1) return nullptr;
        for(int32 I=0;I<SlotsPerFixture;++I)
        {
            const auto Assigned=Mode.ProductAt(*Fixture,I);
            if(Assigned.IsSet() && *Assigned==Product::Cereals && SavedSlots.Items[StorageCount*SlotsPerFixture+I].Count==1)
            {
                Slot=I;
                return Fixture;
            }
        }
        return nullptr;
    }

    static bool CopyOccupiedSave(AMarketGameMode& Mode,const AMarketFixture& Expected,int32 ExpectedSlot)
    {
        int32 Slot=INDEX_NONE;
        if(OccupiedFurniture(Mode,Slot)!=&Expected || Slot!=ExpectedSlot) return false;
        const FString Source=Mode.SavePath();
        const FString Target=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("FurnitureUX-Occupied.json"));
        TArray<uint8> Original,Copy;
        if(!FFileHelper::LoadFileToArray(Original,*Source) || Original.IsEmpty() || IFileManager::Get().Copy(*Target,*Source)!=COPY_OK ||
            !FFileHelper::LoadFileToArray(Copy,*Target) || Original!=Copy) return false;
        UE_LOG(LogTemp,Display,TEXT("MARKET_FURNITURE_OCCUPIED_SAVE %s bytes=%d slot=%d"),*Target,Copy.Num(),Slot);
        return true;
    }

    static bool CheckExpansionDemand(AMarketGameMode& Mode,const FString& TempSave)
    {
        using namespace Market;
        constexpr Product SKU=Product::EauSourcePack6;
        if(!AdvanceToLevelTwo(Mode) || Mode.Ledger.BuyExpansion()!=Result::Ok) return false;
        BasketContents One{};
        One[Index(SKU)]=1;
        if(Mode.Ledger.OrderBatch(One,Mode.DeliveryFeePerCarton())!=Result::Ok || Mode.Ledger.Pickup()!=Result::Ok ||
            Mode.Ledger.RestockOne(true)!=Result::Ok || !Mode.PhysicalStock.Items[0].Place(SKU,AMarketFixture::SlotCapacity(SKU))) return false;
        Mode.Fixture(EMarketStation::Shelf,FVector(240,0,0));
        Mode.Fixture(EMarketStation::Checkout,FVector(-360,310,0));
        auto Browse=[&](uint64 Id)
        {
            auto* Shopper=Mode.GetWorld()->SpawnActor<AMarketCustomer>();
            if(!Shopper) return false;
            Shopper->Initialize(Id,150.f,0);
            Shopper->Stage=EMarketCustomerStage::Browsing;
            Shopper->BrowseRemaining=0;
            Mode.Customers.Add(Shopper);
            Mode.UpdateCustomers(.05f);
            const auto* Reservation=Mode.Reservations.Find(Id);
            return Reservation && Reservation->List.Num()==1 && Reservation->List[0]==SKU;
        };
        if(!Mode.SaveSessionAt(TempSave) || !Mode.StoreOpen() || Browse(1)) return false;
        Mode.ToggleStore();
        if(Mode.StoreOpen() || Mode.bExpansionDemand) return false;
        Mode.ToggleStore();
        if(!Mode.StoreOpen() || !Browse(2)) return false;
        Ledger Restored(Mode.Ledger.GetRules());
        FString Text;
        TSharedPtr<FJsonObject> Previous;
        if(!FFileHelper::LoadFileToString(Text,*TempSave) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Previous)) return false;
        Previous->SetNumberField(TEXT("schema"),13);
        for(const TCHAR* Key:{TEXT("furnitureOrders"),TEXT("furnitureDeliveryQueue"),TEXT("furnitureSold"),TEXT("nativeFurnitureSold"),
            TEXT("serviceFurniture"),TEXT("purchasedFurniture")}) Previous->RemoveField(Key);
        Text.Reset();
        return FJsonSerializer::Serialize(Previous.ToSharedRef(),TJsonWriterFactory<>::Create(&Text)) && FFileHelper::SaveStringToFile(Text,*TempSave) &&
            Mode.ReadSessionFile(TempSave,Restored) && !Restored.PendingFurniture() && Restored.Get().ExpansionLicensePaid &&
            Restored.Get().ExpansionLicense && Restored.Get().Cash==Mode.Ledger.Get().Cash &&
            Restored.ShelfCount(SKU)==1 && Restored.Get().Sold==12 && Restored.Get().DeliveryFeesPaid==2*Mode.DeliveryFeePerCarton();
    }
    static bool MixedSaveRoundTrip(AMarketGameMode& Mode,const FString& File)
    {
        using namespace Market;
        Rules Rich; Rich.InitialCash=50000;
        Mode.Ledger=Ledger(Rich);
        BasketContents Goods{}; Goods[Index(Product::Orange)]=2;
        FurnitureContents Fixtures{1,1,1};
        if(Mode.Ledger.OrderBatch(Goods,Fixtures,20)!=Result::Ok || !Mode.SaveSessionAt(File) || !Mode.SaveSessionAt(File)) return false;
        Mode.Ledger.Reset();
        bool Recovered=false;
        if(!Mode.LoadSessionAt(File,Recovered) || Recovered || Mode.Ledger.PendingParcels()!=5 ||
            Mode.Ledger.Get().Cash!=Rich.InitialCash-2500-6000-9000-2*Rich.PackCost-5*20 ||
            Mode.Ledger.Get().FurnitureOrders!=Fixtures) return false;
        FString Text;
        TSharedPtr<FJsonObject> Json;
        if(!FFileHelper::LoadFileToString(Text,*File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Json) ||
            Json->GetNumberField(TEXT("schema"))!=16 || Json->GetArrayField(TEXT("displayFurniture")).Num()!=3 ||
            Json->GetArrayField(TEXT("serviceFurniture")).Num()!=2 || !Json->GetArrayField(TEXT("purchasedFurniture")).IsEmpty()) return false;
        const auto Current=Json.ToSharedRef();
        FString Legacy;
        auto Three=Json->GetArrayField(TEXT("furnitureOrders"));
        Three.SetNum(3);
        Json->SetArrayField(TEXT("furnitureOrders"),Three);
        Json->SetNumberField(TEXT("schema"),14);
        Json->RemoveField(TEXT("furnitureSold"));
        Json->RemoveField(TEXT("nativeFurnitureSold"));
        Json->RemoveField(TEXT("serviceFurniture"));
        Json->RemoveField(TEXT("purchasedFurniture"));
        Ledger Migrated(Rich);
        if(!FJsonSerializer::Serialize(Current,TJsonWriterFactory<>::Create(&Legacy)) ||
            !FFileHelper::SaveStringToFile(Legacy,*File) || !Mode.ReadSessionFile(File,Migrated) ||
            Migrated.Get().FurnitureOrders!=Fixtures || Migrated.Get().NativeFurnitureSold!=FurnitureContents{} ||
            Migrated.PendingFurniture()!=3) return false;
        if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Json)) return false;
        auto Duplicates=Json->GetArrayField(TEXT("furnitureDeliveryQueue"));
        Duplicates.Add(MakeShared<FJsonValueNumber>(int(Furniture::Fridge)));
        Json->SetArrayField(TEXT("furnitureDeliveryQueue"),Duplicates);
        Text.Reset();
        return FJsonSerializer::Serialize(Json.ToSharedRef(),TJsonWriterFactory<>::Create(&Text)) && FFileHelper::SaveStringToFile(Text,*File) &&
            Mode.LoadSessionAt(File,Recovered) && Recovered && Mode.Ledger.PendingFurniture()==3 && Mode.Ledger.PendingCartons()==2 &&
            Mode.Ledger.Get().FurnitureQueue[0]==Furniture::Shelf && Mode.Ledger.Get().FurnitureQueue[1]==Furniture::Fridge &&
            Mode.Ledger.Get().FurnitureQueue[2]==Furniture::Freezer;
    }
};
#endif
