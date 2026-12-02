#pragma once
#include "Dom/JsonObject.h"
#include "MarketLedger.h"

namespace MarketReserveSave
{
inline void Write(FJsonObject& Object,const Market::State& State)
{
    TArray<TSharedPtr<FJsonValue>> Rows;
    for(const auto& Stack:State.Reserve.Bays)
    {
        auto Row=MakeShared<FJsonObject>();
        Row->SetNumberField(TEXT("product"),int32(Stack.SKU));
        Row->SetNumberField(TEXT("boxCategory"),int32(Stack.Box));
        TArray<TSharedPtr<FJsonValue>> Units;
        for(int I=0;I<Stack.Size;++I) Units.Add(MakeShared<FJsonValueNumber>(double(Stack.Boxes[I])));
        Row->SetArrayField(TEXT("boxes"),Units);
        Rows.Add(MakeShared<FJsonValueObject>(Row));
    }
    Object.SetArrayField(TEXT("reserveBays"),Rows);
    Object.SetNumberField(TEXT("employeeBay"),State.Reserve.EmployeeBay);
    Object.SetNumberField(TEXT("employeeUnits"),double(State.Reserve.EmployeeUnits));
}
inline bool Read(const FJsonObject& Object,Market::State& State)
{
    auto Integer=[](const FJsonObject& Row,const TCHAR* Key,int Minimum,int Maximum,int& Out)
    {
        const auto Value=Row.TryGetField(Key);
        if(!Value || Value->Type!=EJson::Number) return false;
        const double N=Value->AsNumber();
        if(!FMath::IsFinite(N) || N<Minimum || N>Maximum || N!=FMath::FloorToDouble(N)) return false;
        Out=int(N);
        return true;
    };
    const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
    Market::ReserveStock Reserve;
    int WorkerUnits;
    const auto InstalledRacks=Market::ReceivedFurniture(State,Market::Furniture::ReserveRack);
    if(InstalledRacks<0 || !Object.TryGetArrayField(TEXT("reserveBays"),Rows) || !Rows ||
        Rows->Num()!=(1+InstalledRacks)*Market::ReserveBays ||
        !Integer(Object,TEXT("employeeBay"),-1,Rows->Num()-1,Reserve.EmployeeBay) ||
        !Integer(Object,TEXT("employeeUnits"),0,24,WorkerUnits)) return false;
    Reserve.Bays.resize(Rows->Num());
    Reserve.EmployeeUnits=WorkerUnits;
    for(int Bay=0;Bay<Rows->Num();++Bay)
    {
        const TSharedPtr<FJsonObject>* Row=nullptr;
        const TArray<TSharedPtr<FJsonValue>>* Boxes=nullptr;
        int SKU, Category;
        if(!(*Rows)[Bay] || !(*Rows)[Bay]->TryGetObject(Row) || !Row || !Row->IsValid() ||
            !Integer(**Row,TEXT("product"),0,int(Market::ProductCount)-1,SKU) ||
            !Integer(**Row,TEXT("boxCategory"),int(Market::BoxCategory::Tiny),int(Market::BoxCategory::Large),Category) ||
            !(*Row)->TryGetArrayField(TEXT("boxes"),Boxes) || Boxes->Num()>Market::MaxRackStack) return false;
        auto& Stack=Reserve.Bays[Bay];
        Stack.SKU=static_cast<Market::Product>(SKU);
        Stack.Box=static_cast<Market::BoxCategory>(Category);
        for(const auto& Value:*Boxes)
        {
            if(!Value || Value->Type!=EJson::Number) return false;
            const double N=Value->AsNumber();
            if(!FMath::IsFinite(N) || N<=0 || N>24 || N!=FMath::FloorToDouble(N)) return false;
            Stack.Boxes[Stack.Size++]=int(N);
        }
    }
    State.Reserve=MoveTemp(Reserve);
    return true;
}
}
