#pragma once

#include "MarketFixture.h"

namespace MarketOakDisplays
{
UStaticMesh* Mesh(const TCHAR* Name);
void PlaceProduceStand(UWorld& World);

// Keep the 66 cm stocking depth of the existing saved grid. The source widths and levels are in centimetres.
inline double DepthScale(bool bFridge) { return bFridge ? 66. / 52. : 66. / 40.; }
inline double OffsetX(bool bFridge) { return -38. + (bFridge ? 25. : 21.) * DepthScale(bFridge); }
inline double HalfModule(bool bFridge) { return bFridge ? 55.8 : 60.6; }
inline FVector InteractionExtent(bool bFridge) { return {41.,2.*HalfModule(bFridge),bFridge?102.5:111.5}; }
inline double ModuleY(bool bFridge, int32 Module) { return (Module ? 1. : -1.) * HalfModule(bFridge); }
inline double Facing(EMarketStation Kind, int32 Lane)
{
    const bool bFridge = Kind == EMarketStation::Chiller;
    if (!bFridge && Kind != EMarketStation::Shelf)
    {
        constexpr double Legacy[] = {-23.,23.,-69.,69.};
        return Legacy[Lane];
    }
    const double Half = HalfModule(bFridge);
    const double Offset = bFridge ? 24.5 : 28.;
    return (Lane % 2 ? 1. : -1.) * (Lane < 2 ? Half - Offset : Half + Offset);
}
inline double Level(EMarketStation Kind, int32 Row)
{
    if (Kind == EMarketStation::Shelf) return 44. + 36. * Row;
    if (Kind == EMarketStation::Chiller) return 32. + 36. * Row;
    return 21.65 + 44. * Row;
}
inline FVector PricePosition(EMarketStation Kind, int32 Row, int32 Lane)
{
    if (Kind != EMarketStation::Shelf && Kind != EMarketStation::Chiller)
        return {-40.83, Facing(Kind, Lane), Level(Kind, Row) - 4.25};
    const bool bFridge = Kind == EMarketStation::Chiller;
    const double Front = OffsetX(bFridge) - (bFridge ? 26. : 22.6) * DepthScale(bFridge);
    return {Front - .48, Facing(Kind, Lane), Level(Kind, Row) - (bFridge ? 1.3 : 1.6)};
}
}
