#pragma once

#include "CoreMinimal.h"
#include "MarketLedger.h"

enum class ECheckoutState : uint8 { Idle, CustomerArriving, Scanning, PaymentSelection, CardProcessing, CashChange, Completed };
enum class ECheckoutPayment : uint8 { Card, Cash };

struct FCheckoutLine
{
    Market::Product SKU=Market::Product::Cereals;
    int32 PriceCents=0;
    bool bScanned=false;
};

struct FCheckoutSession
{
    static constexpr int32 Denominations[]={5000,2000,1000,500,100,50,25,10,5,1};
    uint64 CustomerId=0;
    ECheckoutState State=ECheckoutState::Idle;
    ECheckoutPayment PaymentMethod=ECheckoutPayment::Card;
    TArray<FCheckoutLine> Items;
    TArray<int32> ScannedLines;
    int32 TotalCents=0, TenderedCents=0, RequiredChangeCents=0, ComposedChangeCents=0;
    TArray<int32> ChangeCounts;

    bool Scan(int32 Index,ECheckoutPayment Method)
    {
        if(State!=ECheckoutState::Scanning || !Items.IsValidIndex(Index)) return false;
        auto& Line=Items[Index];
        if(Line.bScanned || Line.PriceCents<=0 || TotalCents>MAX_int32-Line.PriceCents) return false;
        Line.bScanned=true;
        ScannedLines.Add(Index);
        TotalCents+=Line.PriceCents;
        if(ScannedLines.Num()==Items.Num())
        {
            State=ECheckoutState::PaymentSelection;
            PaymentMethod=Method;
            if(Method==ECheckoutPayment::Cash)
            {
                int64 Tender=(int64(TotalCents)+4999)/5000*5000;
                for(int32 Value:Denominations)
                    if(Value>=100 && Value>=TotalCents) Tender=Value;
                TenderedCents=Tender<=MAX_int32?int32(Tender):TotalCents;
                RequiredChangeCents=TenderedCents-TotalCents;
            }
        }
        return true;
    }

    bool AcceptPayment()
    {
        if(State!=ECheckoutState::PaymentSelection) return false;
        State=PaymentMethod==ECheckoutPayment::Card?ECheckoutState::CardProcessing:ECheckoutState::CashChange;
        ChangeCounts.Init(0,UE_ARRAY_COUNT(Denominations));
        return true;
    }

    bool ChangeCash(int32 Value,bool bRemove)
    {
        if(State!=ECheckoutState::CashChange) return false;
        for(int32 I=0;I<UE_ARRAY_COUNT(Denominations);++I)
        {
            if(Denominations[I]!=Value) continue;
            if(bRemove && ChangeCounts[I]<=0) return false;
            if(!bRemove && ComposedChangeCents>MAX_int32-Value) return false;
            ChangeCounts[I]+=bRemove?-1:1;
            ComposedChangeCents+=bRemove?-Value:Value;
            return true;
        }
        return false;
    }
};
