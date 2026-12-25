#pragma once
#include "CoreMinimal.h"

// Local to each authority-controlled bot. Only a positive sight check supplies a
// position. Between observations, aim has no access to the opponent's transform.
struct FArenaBotAim
{
    void Start(int32 Seed,int32 Slot,int32 Life=0)
    {
        Random.Initialize(int32(uint32(Seed)^0x54cab021u^(uint32(Slot)*0x9e3779b9u)^(uint32(Life)*0x85ebca6bu)));
        Lose();
    }

    void Lose()
    {
        Subject.Reset();
        Aligned=false;
        Age=SampleAge=0;
        SeenTwice=false;
        Velocity=FVector::ZeroVector;
    }

    bool Tracking(uint32 Id) const { return Subject.IsSet() && Subject.GetValue()==Id; }

    void Observe(uint32 Id,FVector Position,FRotator Facing,bool Hard,bool Beam)
    {
        if(!Tracking(Id) || SampleAge>.25f){
            Lose();
            Subject=Id;
            View=Facing.GetNormalized();
            Warmup=Random.FRandRange(Hard?.22f:.34f,Hard?.30f:.47f)+(Beam?.14f:0.f);
            Remaining=Hard?3:2;
            Spread();
        }else if(SampleAge>.001f){
            // Estimate travel from two visible samples, never from live input.
            const FVector Delta=Position-Last;
            const FVector Sample=Delta.GetClampedToMaxSize(1050.*SampleAge)/SampleAge;
            Velocity=FMath::Lerp(Velocity,Sample,Hard?.79:.61);
            SeenTwice=true;
        }
        Last=Position;
        SampleAge=0;
    }

    FRotator Track(float Dt,FVector Eye,bool Hard,bool Beam,double Lead=0.,bool Scoped=false)
    {
        Age+=Dt;
        SampleAge+=Dt;
        Aligned=false;
        if(!Subject.IsSet() || Age<(Hard?.075f:.12f) || SampleAge>.25f) return View;

        const double Range=FVector::Distance(Eye,Last);
        // A moving target can reverse before the next observation. Most of the
        // uncertainty is lateral. Its sign persists until the next shot.
        const double Horizon=FMath::Clamp(SampleAge-(Hard?.027:.055),-.06,.11)+Lead;
        const FVector Offset=Last+Velocity*Horizon-Eye;
        const FVector Right=FVector::CrossProduct(FVector::UpVector,Offset).GetSafeNormal();
        const double Width=(18.+Range*(Scoped?.002:.037))*(Hard?.71:1.)*(Beam?1.22:1.)*
            (1.+.32*FMath::Clamp(1.-Age/1.15,0.,1.));
        // Crossing the sightline is harder to follow than running straight
        // at the bot. Only use velocity estimated from visible samples.
        const double Crossing=FMath::Clamp(FMath::Abs(Velocity|Right)/650.,0.,1.5);
        const double Drift=Across*(1.+Crossing*(Hard?.36:.72));
        const FVector To=Offset+Width*(Drift*Right+High*FVector::UpVector);
        const FRotator Wanted=To.Rotation();
        const double Limit=(Hard?400.:270.)*Dt;
        auto Turn=[Limit](double Current,double Goal){
            return FRotator::NormalizeAxis(Current+FMath::Clamp(FRotator::NormalizeAxis(Goal-Current),-Limit,Limit));
        };
        View=FRotator(Turn(View.Pitch,Wanted.Pitch),Turn(View.Yaw,Wanted.Yaw),0.);
        Aligned=(View.Vector()|To.GetSafeNormal())>(Scoped?.999995:.993);
        return View;
    }

    float PosePitch() const {return Subject.IsSet()?float(View.Pitch):0.f;}

    bool Ready() const {return Aligned && SeenTwice && Age>=Warmup && SampleAge<=.25f;}

    // This is a lower bound on the next attempt. Inventory and weapon cooldown
    // checks remain authoritative. Beam shots always have a full recovery.
    float Fired(bool Hard,bool Beam)
    {
        Spread();
        if(Beam) return Hard?Random.FRandRange(.80f,.98f):Random.FRandRange(1.04f,1.31f);
        if(--Remaining>0) return 0.f;
        Remaining=Random.RandRange(Hard?3:2,Hard?4:3);
        return Hard?Random.FRandRange(.56f,.69f):Random.FRandRange(.75f,.96f);
    }

private:
    void Spread(){Across=Random.FRandRange(-1.f,1.f); High=Random.FRandRange(-.57f,.57f);}
    FRandomStream Random;
    TOptional<uint32> Subject;
    FVector Last=FVector::ZeroVector,Velocity=FVector::ZeroVector;
    FRotator View=FRotator::ZeroRotator;
    float Across=0,High=0,Age=0,SampleAge=0,Warmup=0;
    int32 Remaining=0;
    bool SeenTwice=false,Aligned=false;
};
