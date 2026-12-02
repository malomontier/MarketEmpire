#pragma once
#include "MarketLedger.h"

class UStaticMeshComponent;
class UTextRenderComponent;

namespace MarketFurnitureLabel
{
void Print(UTextRenderComponent& Label,const UStaticMeshComponent& Carton,Market::Furniture Kind);
}
