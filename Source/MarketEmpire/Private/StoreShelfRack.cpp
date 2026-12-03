#include "StoreShelfRack.h"

#include "Algo/BinarySearch.h"
#include "MarketCartonVisuals.h"
#include "MarketProductData.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"

bool FCheckoutProductData::TryFreezePrice(int64 PriceCents, FCheckoutProductData& Out) const
{
    if (!ProductMesh || PriceCents <= 0 || PriceCents > MAX_int32) return false;
    Out = *this;
    Out.FrozenPriceCents = static_cast<int32>(PriceCents);
    return true;
}

bool FCheckoutProductData::TryCaptureCatalog(Market::Product SKU, int64 PriceCents, FCheckoutProductData& Out)
{
    if (!Market::ValidProduct(SKU)) return false;
    const auto Definition = Market::Definition(SKU);
    FCheckoutProductData Product;
    Product.ProductID = static_cast<int32>(SKU);
    Product.DisplayName = FText::FromString(Definition.Name);
    Product.ProductMesh = MarketCartonVisuals::Asset(Definition.Mesh);
    return Product.TryFreezePrice(PriceCents, Out);
}

AStoreShelfRack::AStoreShelfRack()
{
    PrimaryActorTick.bCanEverTick = false;
    RackBaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RackBaseMesh"));
    SetRootComponent(RackBaseMesh);
    ProductISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ProductISM"));
    ProductISM->SetupAttachment(RackBaseMesh);
    ProductISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ProductISM->SetGenerateOverlapEvents(false);
    ProductISM->SetCanEverAffectNavigation(false);
    CustomerStandPoint = CreateDefaultSubobject<USceneComponent>(TEXT("CustomerStandPoint"));
    CustomerStandPoint->SetupAttachment(RackBaseMesh);
    CustomerStandPoint->SetRelativeLocation(FVector(75., 0., 0.));
}

void AStoreShelfRack::PopulateShelfGrid(const TArray<float>& ShelfHeightsZ, FVector2D MinXY, FVector2D MaxXY,
                                      FVector2D ItemSpacingXY, int32 MaxItemsToSpawn)
{
    if (!Reservations.IsEmpty()) return;
    ProductISM->ClearInstances();
    StockIndices.Reset();
    StockedProduct = AssignedProduct;
    ProductISM->SetStaticMesh(StockedProduct.ProductMesh);
    if (!StockedProduct.ProductMesh || ProductISM->GetStaticMesh() != StockedProduct.ProductMesh ||
        MaxItemsToSpawn <= 0 || ShelfHeightsZ.IsEmpty() ||
        MinXY.ContainsNaN() || MaxXY.ContainsNaN() || ItemSpacingXY.ContainsNaN() ||
        MinXY.X > MaxXY.X || MinXY.Y > MaxXY.Y || ItemSpacingXY.X <= 0. || ItemSpacingXY.Y <= 0. ||
        ShelfHeightsZ.ContainsByPredicate([](float Height) { return !FMath::IsFinite(Height); })) return;

    auto AxisCount = [MaxItemsToSpawn](double Min, double Max, double Spacing)
    {
        return 1 + static_cast<int32>(FMath::Min((Max - Min) / Spacing, double(MaxItemsToSpawn - 1)));
    };
    const int32 Depths = AxisCount(MinXY.X, MaxXY.X, ItemSpacingXY.X);
    const int32 Columns = AxisCount(MinXY.Y, MaxXY.Y, ItemSpacingXY.Y);
    TArray<FTransform> Instances;
    for (const float Height : ShelfHeightsZ)
    {
        for (int32 Depth = 0; Depth < Depths && Instances.Num() < MaxItemsToSpawn; ++Depth)
        {
            for (int32 Column = 0; Column < Columns && Instances.Num() < MaxItemsToSpawn; ++Column)
            {
                const FVector Position(MinXY.X + Depth * ItemSpacingXY.X, MinXY.Y + Column * ItemSpacingXY.Y, Height);
                Instances.Emplace(Position);
            }
        }
        if (Instances.Num() == MaxItemsToSpawn) break;
    }
    ProductISM->AddInstances(Instances, false, false, false);
    StockIndices.SetNumUninitialized(GetAvailableStock());
    for (int32 I = 0; I < StockIndices.Num(); ++I) StockIndices[I] = I;
}

int32 AStoreShelfRack::GetAvailableStock() const
{
    return ProductISM->GetInstanceCount();
}

bool AStoreShelfRack::TryTakeOneProduct(FCheckoutProductData& OutFrozenProduct)
{
    FGuid Ticket;
    return TryReserveOneProduct(OutFrozenProduct, Ticket) && CommitReservedProduct(Ticket);
}

bool AStoreShelfRack::TryReserveOneProduct(FCheckoutProductData& OutFrozenProduct, FGuid& OutTicket)
{
    const int32 Last = GetAvailableStock() - 1;
    FCheckoutProductData Unit;
    FStoreShelfReservation Reservation;
    if (Last < 0 || Last != StockIndices.Num() - 1 || !StockedProduct.TryFreezePrice(CurrentPlayerPriceCents, Unit) ||
        !ProductISM->GetInstanceTransform(Last, Reservation.LocalPose) || !ProductISM->RemoveInstance(Last)) return false;
    Reservation.GridIndex = StockIndices.Pop(EAllowShrinking::No);
    OutTicket = FGuid::NewGuid();
    Reservations.Add(OutTicket, Reservation);
    OutFrozenProduct = MoveTemp(Unit);
    return true;
}

bool AStoreShelfRack::ReturnReservedProduct(FGuid Ticket)
{
    const auto* Reserved = Reservations.Find(Ticket);
    if (!Reserved || GetAvailableStock() != StockIndices.Num() || ProductISM->GetStaticMesh() != StockedProduct.ProductMesh) return false;
    const int32 InsertAt = Algo::LowerBound(StockIndices, Reserved->GridIndex);
    TArray<FTransform> Tail;
    Tail.Reserve(StockIndices.Num() - InsertAt + 1);
    Tail.Add(Reserved->LocalPose);
    for (int32 I = InsertAt; I < StockIndices.Num(); ++I)
    {
        if (!ProductISM->GetInstanceTransform(I, Tail.AddDefaulted_GetRef())) return false;
    }
    const int32 Added = ProductISM->AddInstance(Tail.Pop(EAllowShrinking::No));
    if (Added == INDEX_NONE) return false;
    if (!Tail.IsEmpty() && !ProductISM->BatchUpdateInstancesTransforms(InsertAt, Tail, false, true, true))
    {
        ProductISM->RemoveInstance(Added);
        return false;
    }
    StockIndices.Insert(Reserved->GridIndex, InsertAt);
    Reservations.Remove(Ticket);
    return true;
}

bool AStoreShelfRack::CommitReservedProduct(FGuid Ticket)
{
    return Reservations.Remove(Ticket) == 1;
}

FVector AStoreShelfRack::GetCustomerStandLocation() const
{
    return CustomerStandPoint->GetComponentLocation();
}
