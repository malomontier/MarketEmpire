#pragma once
#include "MarketFixture.h"

namespace MarketFurnitureKind
{
inline EMarketStation Station(Market::Furniture Type)
{
    switch(Type)
    {
        case Market::Furniture::Shelf: return EMarketStation::Shelf;
        case Market::Furniture::Fridge: return EMarketStation::Chiller;
        case Market::Furniture::Freezer: return EMarketStation::Freezer;
        case Market::Furniture::Checkout: return EMarketStation::Checkout;
        case Market::Furniture::ReserveRack: return EMarketStation::ReserveRack;
    }
    return EMarketStation::Order;
}
inline TOptional<Market::Furniture> For(EMarketStation StationType)
{
    for(auto Type:Market::FurnitureCatalog) if(Station(Type)==StationType) return Type;
    return {};
}
}
