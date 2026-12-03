#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace Market
{
class CustomerQueue
{
public:
    using Id = std::uint64_t;
    static constexpr std::size_t Max = 5;
    std::size_t Count() const { return Size; }
    Id Front() const { return At(0); }
    Id At(std::size_t IndexValue) const { return IndexValue<Size ? Items[IndexValue] : 0; }
    int Index(Id Value) const
    {
        for (std::size_t I=0; I<Size; ++I) if (Items[I]==Value) return static_cast<int>(I);
        return -1;
    }
    bool Reserve(Id Value, std::int64_t Stock)
    {
        if (!Value || Size>=Max || Stock<=static_cast<std::int64_t>(Size) || Index(Value)>=0) return false;
        Items[Size++]=Value;
        return true;
    }
    bool Complete(Id Value)
    {
        if (!Value || Front()!=Value) return false;
        return Remove(Value);
    }
    bool Remove(Id Value)
    {
        const int Position=Index(Value);
        if (Position<0) return false;
        for (std::size_t I=static_cast<std::size_t>(Position); I+1<Size; ++I) Items[I]=Items[I+1];
        Items[--Size]=0;
        return true;
    }
private:
    std::array<Id,Max> Items{};
    std::size_t Size=0;
};
}
