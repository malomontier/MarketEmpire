#pragma once
#if WITH_EDITOR
#include "Framework/Application/SlateApplication.h"
#include "Layout/Children.h"
#include "Layout/WidgetPath.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SWindow.h"

namespace MarketPlayQA
{
inline TSharedPtr<SWidget> Tagged(const TSharedPtr<SWidget>& Root,FName Tag)
{
    if(!Root || !Root->GetVisibility().IsVisible()) return {};
    if(Root->GetTag()==Tag) return Root;
    auto* Children=Root->GetChildren();
    for(int I=0;Children && I<Children->Num();++I)
        if(auto Found=Tagged(Children->GetChildAt(I),Tag)) return Found;
    return {};
}
inline void Screenshot(const FString& File)
{
    FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(),File+TEXT(".png")),true,false,false,FIntRect(),true);
}
inline void Key(const FKey& K)
{
    auto& Slate=FSlateApplication::Get();
    const FKeyEvent E(K,FModifierKeysState(),0u,false,0,0);
    Slate.ProcessKeyDownEvent(E);
    Slate.ProcessKeyUpEvent(E);
}
inline bool ClickWidget(const TSharedPtr<SWidget>& Button)
{
    if(!Button || !Button->IsEnabled()) return false;
    auto& Slate=FSlateApplication::Get();
    FWidgetPath Target;
    if(!Slate.GeneratePathToWidgetUnchecked(Button.ToSharedRef(),Target)) return false;
    const auto& Geometry=Button->GetCachedGeometry();
    const FVector2D At=Geometry.LocalToAbsolute(Geometry.GetLocalSize()*.5f);
    FWidgetPath Hit=Slate.LocateWindowUnderMouse(At,{Target.GetWindow()});
    if(!Hit.IsValid() || !Hit.ContainsWidget(Button.Get()))
    {
        for(const auto& Ancestor:Target.Widgets.GetInternalArray())
            if(Ancestor.Widget->GetType()==FName(TEXT("SScrollBox")))
                StaticCastSharedRef<SScrollBox>(Ancestor.Widget)->ScrollDescendantIntoView(Button,false,EDescendantScrollDestination::Center);
        return false;
    }
    const FModifierKeysState Modifiers;
    const TSet<FKey> Held{EKeys::LeftMouseButton}, Released;
    Slate.RoutePointerMoveEvent(Hit,FPointerEvent(0,At,At,Released,EKeys::Invalid,0,Modifiers),false);
    Slate.RoutePointerDownEvent(Hit,FPointerEvent(0,At,At,Held,EKeys::LeftMouseButton,0,Modifiers));
    Slate.RoutePointerUpEvent(Hit,FPointerEvent(0,At,At,Released,EKeys::LeftMouseButton,0,Modifiers));
    return true;
}

}
#endif
