#pragma once

#include "../ArenaLiveLayout.h"

namespace SaltShop
{
// Native viewport pixels for both Canvas and GetMousePosition. The two
// layouts keep all ten purchase targets visible without scrolling.
struct FLayout
{
    static constexpr int32 Count=10;
    static constexpr float CardW=200,CardH=88;
    const int32 Columns;
    const float Width,Scale,Origin,Top,Header;

    FLayout(int32 X,int32 Y,bool Settings,bool Alert,bool Buy=true)
        : Columns(Buy && X<1.08f*Y?3:5)
        , Width(Buy?Columns==3?616.f:1032.f:602.f)
        , Scale(Buy?FMath::Min(X/(Width+40.f),Y/680.f):FMath::Min(X/1440.f,Y/810.f))
        , Origin((X-Width*Scale)*.5f)
        , Top((Alert?ArenaLiveLayout::NoticeTop(Settings)+ArenaLiveLayout::NoticeHeight+8:
             Settings?ArenaLiveLayout::SettingsTop+ArenaLiveLayout::SettingsHeight+8:90.f)*FMath::Min(X/1440.f,Y/810.f))
        , Header(Columns==3?66.f:40.f)
    {}

    float Left(int32 Card) const {return (Columns==3 && Card==9?1:Card%Columns)*208.f;}
    float Line(int32 Card) const {return Header+6+(Card/Columns)*94.f;}
    float Below() const {return Line(Count-1)+CardH+6;}
    FVector2D Corner(int32 Card) const {return FVector2D(Origin+Left(Card)*Scale,Top+Line(Card)*Scale);}

    int32 Hit(FVector2D Point) const
    {
        if(Scale<=0 || Point.ContainsNaN()) return INDEX_NONE;
        for(int32 Card=0;Card<Count;++Card){
            const FVector2D Offset=Point-Corner(Card);
            if(Offset.X>=0 && Offset.X<CardW*Scale && Offset.Y>=0 && Offset.Y<CardH*Scale) return Card;
        }
        return INDEX_NONE;
    }
};
}
