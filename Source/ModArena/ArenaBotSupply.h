#pragma once
#include "CoreMinimal.h"

// This short-lived steering target is separate from the patrol/flag path.
// Recheck availability every frame, but budget route probes per decision.
struct FArenaBotSupply
{
    uint8 Slot=0;
    float Retry=0,Scan=0,Stalled=0,Age=0;
    double Best=0;

    void Stop(float Delay=0)
    {
        *this=FArenaBotSupply();
        Retry=Delay;
    }

    bool CanSeek(float Dt,uint16 Available)
    {
        if(Slot && !(Available&(1<<Slot))){
            Stop(.55f);
            return false;
        }
        Scan-=Dt;
        Retry=FMath::Max(0.f,Retry-Dt);
        return Retry==0;
    }

    bool Advance(uint8 Pick,double Distance,float Dt)
    {
        if(!Pick){
            if(Slot) Stop(.4f);
            return false;
        }
        if(Pick!=Slot){
            Slot=Pick;
            Age=Stalled=0;
            Best=Distance;
        }
        if(Distance+24.<Best){ Best=Distance; Stalled=0; }
        if((Stalled+=Dt)>.45f || (Age+=Dt)>3.f){
            Stop(3.f);
            return false;
        }
        return true;
    }

    static bool MayLeaveRoute(bool Carrier,bool Return,bool Guard,bool Dropped)
    {
        return !Carrier && !Return && !Guard && !Dropped;
    }
};
