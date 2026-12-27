#include "ArenaViewModel.h"
#include "Conversion/SurgeRing.h"
#include "ArenaActionPath.h"
#include "ArenaBarrelSmoke.h"
#include "ArenaCasings.h"
#include "Conversion/SaltBallistics.h"
#include "ArenaGripPose.h"
#include "ArenaMode.h"
#include "ArenaGear.h"
#include "ArenaViewFit.h"
#include "Engine/LocalPlayer.h"
#include "ArenaCatalog.h"
#include "ArenaCollector.h"
#include "Conversion/SaltRun.h"
#include "Conversion/SaltPresentation.h"
#include "Conversion/RelayGrenades.h"
#include "Conversion/RelayMode.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "ContentStreaming.h"
#include "Misc/App.h"
#include "Misc/ScopeExit.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "ProceduralMeshComponent.h"
#if WITH_EDITOR
#include "Rendering/SkeletalMeshRenderData.h"
#endif

// The view model and muzzle effects are cosmetic.
namespace ArenaView
{
using ArenaCatalog::EForm;
// A pose-specific extract of the character, with its original UVs. Don't
// infer the outfit from the weapon, playlist or the local viewer's profile.
static FString RosterName(const USkeletalMesh* Skin)
{
    if(!Skin) return {};
    FString Name=Skin->GetOutermost()->GetName();
    if(!Name.RemoveFromStart(TEXT("/Game/Rigs/Roster/SK_")) || Name.Contains(TEXT("/"))) return {};
    return Name;
}

static FString ArmPackage(const USkeletalMesh* Skin)
{
    const FString Name=RosterName(Skin);
    return Name.IsEmpty()?FString{}:FString(ArmRoot)+Name;
}

static FString GripPackage(const USkeletalMesh* Skin,bool Left)
{
    const FString Name=RosterName(Skin);
    return Name.IsEmpty()?FString{}:FString(TEXT("/Game/Rigs/Grip/Roster158/SK_"))+Name+(Left?TEXT("_L"):TEXT("_R"));
}

#if WITH_EDITOR
FString CharacterArmPath(const AActor* Subject)
{
    const auto* Runner=Cast<AArenaRunner>(Subject);
    return Runner && Runner->GetMesh()?ArmPackage(Runner->GetMesh()->GetSkeletalMeshAsset()):FString{};
}

bool MatchesCharacter(const UStaticMeshComponent* Arm)
{
    const auto* Runner=Arm?Cast<AArenaRunner>(Arm->GetOwner()):nullptr;
    return Runner && Arm->GetStaticMesh() && Arm->GetStaticMesh()->GetOutermost()->GetName()==CharacterArmPath(Runner) &&
        Arm->GetNumMaterials()==1 && Arm->GetMaterial(0) && Arm->GetMaterial(0)==Runner->GetMesh()->GetMaterial(0);
}

bool MatchesCharacterGrip(const UPoseableMeshComponent* Hand,bool Left)
{
    const auto* Runner=Hand?Cast<AArenaRunner>(Hand->GetOwner()):nullptr;
    const auto* Subject=Runner?Runner->GetMesh():nullptr;
    if(!Subject || !Hand->GetSkinnedAsset() || !Subject->GetMaterial(0)) return false;
    // A material override alone cannot prove that LOD0 has the hand surface.
    const auto* Data=Hand->GetSkeletalMeshRenderData();
    if(!Data || Data->LODRenderData.IsEmpty()) return false;
    const auto& Sections=Data->LODRenderData[0].RenderSections;
    if(Sections.Num()!=9) return false;
    for(int32 I=0;I<Sections.Num();++I)
        if(Sections[I].MaterialIndex!=I || !Sections[I].NumTriangles || Sections[I].bDisabled) return false;
    const FString Path=GripPackage(Subject->GetSkeletalMeshAsset(),Left);
    return !Path.IsEmpty() && Hand->GetSkinnedAsset()->GetPathName()==Path+TEXT(".")+FPackageName::GetShortName(Path) &&
        Hand->GetNumMaterials()==9 && Hand->GetMaterialIndex(TEXT("Outfit"))==7 && Hand->GetMaterialIndex(TEXT("Hand"))==8 &&
        Hand->GetMaterial(7)==Subject->GetMaterial(0) && Hand->GetMaterial(8)==Subject->GetMaterial(0);
}
#endif
enum ECoat { Rubber, Graphite, Titanium, Porcelain, Signal, Flux, Glass, Count };

// Owner feedback follows the confirmed result, independently of wrist motion.
static FLinearColor ShieldSectors(float Fraction)
{
    return {12.f*FMath::Clamp(Fraction,0.f,1.f),0.f,0.f,1.f};
}

// Follow the owner's primary trigger and its actual cadence. The scoped
// focus bonus is a separate HUD clock. Release even during cooldown clears it.
static FLinearColor KiteSectors(const Relay::FKiteCharge* Charge,double Now,float Delay,float Remaining)
{
    if(!Charge || !Charge->Active() || Delay<=0.f) return FLinearColor::Black;
    const double Windup=Now-Charge->Started;
    const double Elapsed=FMath::Min(Windup,double(Delay)-FMath::Max(0.f,Remaining));
    return {10.f*FMath::Clamp(float(Elapsed/Delay),0.f,1.f),0.f,0.f,1.f};
}

static FLinearColor ToolDisplay(bool Injector,Relay::EToolOutcome Outcome,float Pulse,bool Still)
{
    using E=Relay::EToolOutcome;
    if(Injector){
        // UV1 distinguishes the flat and active traces from the bezel lamps.
        // R and G select those traces. B locates the moving crest.
        if(Outcome<E::Heal || Outcome>E::Debuff || Pulse<=0.f) return FLinearColor::Red;
        const float Level=Outcome==E::Cure?1.65f:Outcome==E::Overheal?1.34f:1.f;
        const float Crest=Outcome==E::Debuff?Pulse:1.f-Pulse;
        return {0.f,Level,Still?.5f:Crest,1.f};
    }
    const FLinearColor Idle(.82f,.34f,.042f);
    FLinearColor Result=Idle;
    switch(Outcome){
    case E::Repair:   Result={.09f,2.4f,.85f}; break;
    case E::Resupply: Result={1.8f,1.72f,.72f}; break;
    case E::Progress: Result={1.88f,.65f,.04f}; break;
    case E::LevelUp:  Result={3.25f,2.35f,.45f}; break;
    case E::Barrier:  Result={.12f,.98f,2.48f}; break;
    default: break;
    }
    return FMath::Lerp(Idle,Result,Still && Pulse>0.f?1.f:Pulse);
}

static FLinearColor RailCell(FLinearColor Accent,float Chamber,float Support,bool Still)
{
    // A firing stroke briefly dims the cell while support fills it with mint.
    const FLinearColor Base=Accent*(Still?1.6f:1.6f-1.2f*FMath::Clamp(Chamber,0.f,1.f));
    const FLinearColor Aid(.34f,3.4f,1.54f);
    return FMath::Lerp(Base,Aid,Still && Support>0.f?1.f:Support);
}

struct FPalette
{
    FLinearColor Light,Enamel;
    int32 Petals,Facets;
    double Radius,Height;
};

FPalette Palette(EForm Form)
{
    switch(Form){
    case EForm::Duet: return {ArenaCatalog::Circuit[0].Tint,{.018f,.39f,.34f},2,8,2.1,2.45};
    case EForm::Loop: return {ArenaCatalog::Circuit[1].Tint,{.64f,.024f,.17f},5,9,2.1,2.45};
    case EForm::Vault: return {ArenaCatalog::Circuit[2].Tint,{.89f,.39f,.021f},6,6,2.1,2.45};
    case EForm::Chorus: return {ArenaCatalog::Circuit[3].Tint,{.86f,.099f,.018f},3,6,2.1,2.45};
    case EForm::Needle: return {ArenaCatalog::Circuit[4].Tint,{.31f,.068f,.64f},3,3,2.1,2.45};
    case EForm::Nexus: return {ArenaCatalog::Circuit[5].Tint,{.025f,.31f,.71f},4,8,2.1,2.45};
    case EForm::Bloom: return {ArenaCatalog::Circuit[6].Tint,{.14f,.53f,.047f},5,5,2.1,2.45};
    case EForm::Wisp: return {ArenaCatalog::Circuit[7].Tint,{.29f,.48f,.75f},7,7,2.1,2.45};
    case EForm::Crown: return {ArenaCatalog::Circuit[8].Tint,{.62f,.24f,.031f},9,12,2.1,2.45};
    case EForm::ImpactHammer: return {ArenaCatalog::Circuit[9].Tint,{.58f,.36f,.08f},4,8,2.1,2.45};
    case EForm::Minigun: return {ArenaCatalog::Circuit[10].Tint,{.46f,.28f,.09f},6,6,2.1,2.45};
    case EForm::Translocator: return {ArenaCatalog::Circuit[11].Tint,{.06f,.42f,.56f},3,6,2.1,2.45};
    case EForm::Flamethrower: return {{1.f,.36f,.08f},{.68f,.22f,.06f},4,6,2.1,2.45};
    case EForm::Incendiary: return {{1.f,.44f,.08f},{.72f,.26f,.06f},5,8,2.1,2.45};
    case EForm::Tranquilizer: return {{.18f,.92f,.52f},{.10f,.52f,.30f},3,6,2.1,2.45};
    case EForm::Wrench: return {{.92f,.68f,.22f},{.58f,.42f,.12f},4,6,2.1,2.45};
    case EForm::RailPistol: return {{.16f,.84f,1.f},{.08f,.44f,.58f},3,6,2.1,2.45};
    case EForm::Frost: return {{.10f,.84f,1.f},{.45f,.63f,.99f},6,6,2.12,2.78};
    case EForm::Courier:return {{.02f,.95f,.66f},{.22f,.39f,.47f},3,5,1.8,2.72};
    case EForm::Mender:return {{.16f,1.f,.66f},{.12f,.63f,.44f},4,6,2.1,2.45};
    case EForm::Anchor:return {{1.f,.54f,.09f},{.68f,.35f,.071f},6,8,2.1,2.45};
    case EForm::Kite:return {{.52f,.83f,1.f},{.53f,.65f,.76f},3,4,2.1,2.45};
    case EForm::Weaver:return {{.72f,.22f,1.f},{.33f,.068f,.64f},8,5,2.1,2.45};
    case EForm::Warden:return {{1,.68f,.12f},{.64f,.34f,.12f},4,8,2.98,3.12};
    case EForm::Beam:  return {{.045f,.72f,1.f},{.17f,.44f,.66f},2,5,1.52,3.65};
    case EForm::Sleeve:return {{.03f,.85f,1.f},{.14f,.16f,.18f},2,5,1.52,3.65};
    case EForm::Spark: return {{1.f,.27f,.025f},{1.f,.63f,.052f},8,5,2.48,2.38};
    case EForm::Wave:  return {{.015f,.56f,1.f},{.055f,.36f,.79f},4,12,2.83,1.95};
    case EForm::Skip: return {{.59f,.13f,1.f},{.32f,.048f,.75f},6,7,2.2,2.45};
    case EForm::Reach: return {{.40f,.88f,1.f},{.10f,.46f,.77f},2,3,2.2,2.45};
    case EForm::Fold: return {{1.f,.32f,.085f},{.71f,.18f,.054f},5,5,2.2,2.45};
    case EForm::Chime: return {{.10f,1.f,.62f},{.036f,.53f,.30f},3,6,2.2,2.45};
    case EForm::Knot: return {{1.f,.024f,.086f},{.63f,.017f,.049f},4,8,2.2,2.45};
    case EForm::Veil: return {{1.f,.78f,.095f},{.90f,.49f,.024f},5,8,2.2,2.45};
    case EForm::SaltPrism: return {{1.f,.07f,.45f},{.92f,.22f,.59f},3,3,2.55,3.12};
    case EForm::Surge: return {{.45f,1.f,.038f},{.32f,.085f,.88f},5,5,2.3,2.66};
    case EForm::Tide:  return {ArenaCatalog::Base[1].Tint,{.07f,.82f,.94f},2,8,2.66,2.08};
    case EForm::Nova:  return {ArenaCatalog::Base[2].Tint,{.96f,.12f,.023f},6,4,2.27,2.93};
    case EForm::Flux:  return {{.54f,1.f,.05f},{.21f,.59f,.022f},3,5,2.27,2.25};
    case EForm::Comet: return {{1.f,.06f,.29f},{.79f,.019f,.075f},2,10,2.49,2.29};
    case EForm::Vortex:return {{.52f,.11f,1.f},{.25f,.02f,.63f},5,7,2.17,2.27};
    case EForm::Arc:   return {{.02f,.90f,1.f},{.044f,.34f,.66f},4,3,1.68,2.65};
    case EForm::Prism: return {{.82f,.69f,1.f},{.32f,.21f,.76f},4,4,1.64,2.75};
    case EForm::Eclipse:return {{1.f,.76f,.08f},{.91f,.38f,.028f},9,12,2.42,2.34};
    case EForm::BFG10K: return {{.12f,1.f,.36f},{.08f,.54f,.18f},9,12,2.6,2.4};
    case EForm::M4A1S:  return {{.18f,.62f,1.f},{.08f,.24f,.44f},4,8,2.2,2.1};
    case EForm::Deagle: return {{.92f,.82f,.52f},{.48f,.44f,.38f},5,6,2.2,2.3};
    default:           return {ArenaCatalog::Base[0].Tint,{1.f,.255f,.043f},3,6,2.34,2.82};
    }
}

// Weapon-local muzzle positions, measured on the imported collector meshes.
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
FReviewMount Review;
#endif

FTransform FFraming::Apply(const FTransform& Animated,double Fit) const
{
    if(Offset.IsZero() && Tilt.IsZero() && Size==1.){
        // Legacy kits keep the same projected pose. During recoil pull the
        // sleeve clear of the near plane by scaling about the camera origin.
        const double Safe=FMath::Max(1.,50.95/Animated.GetLocation().X);
        return FTransform(Animated.GetRotation(),Animated.GetLocation()*Safe,Animated.GetScale3D()*Safe);
    }
    return FTransform(Animated.Rotator()+Tilt,Animated.GetLocation()+Offset*Fit,Animated.GetScale3D()*Size);
}

FTransform FFraming::RaisedScope(EForm Form,double Fit) const
{
    // Full-sized precision barrels extend beyond a 36 cm wall. Keep the
    // receiver at its original depth for glove clearance and retain the hip
    // size. Offset the optic vertically so its original screen ray is exact.
    const FVector Sight=Form==EForm::SaltPrism?FVector(6.82,0,7.02):FVector(6.42,0,6.68);
    const double Scale=FMath::Min(Fit*Size,Size);
    const double Drop=2.9*Fit*(54.+Sight.X*Scale)/(54.+Sight.X*Fit);
    return FTransform(FQuat::Identity,FVector(54,0,-Sight.Z*Scale-Drop),FVector(Scale));
}

FFraming Framing(EForm Form,double Aspect,bool bInjector)
{
    // Each of the three packs has its own forms. Fast switches, spectator
    // changes and mods reusing a pack all resolve through its displayed item.
    // Narrow displays tuck the butt in without touching the world's lens.
    const double Wide=FMath::Clamp((Aspect-4./3.)/(16./9.-4./3.),0.,1.);
    FFraming Out;
    if(bInjector && Form==EForm::Mender){
        Out.Lens=74.f;
        Out.Size=.96;
        Out.Tilt={-4.,-15.5,12.};
        Out.Offset={9.6-1.5*Wide,-2.4+6.04*Wide,-4.65+1.95*Wide};
        Out.Support={24.,-1.35,-4.53};
        return Out;
    }
    switch(Form){
    case EForm::Wave: case EForm::M4A1S: case EForm::Reach: case EForm::SaltPrism:
    case EForm::Chime: case EForm::Fold: case EForm::Skip:
        Out.Lens=73.f;
        Out.Offset={4.,.6+2.8*Wide,-.9};
        Out.Size=.95;
        Out.Tilt={.15,1.5,8.};
        Out.Support={29.,-2.6,-3.7};
        if(Form==EForm::Wave) Out.Support={34.5,-0.5,-1.2};
        if(Form==EForm::M4A1S){
            const double Tuck=1.-Wide;
            // Keep the primary glove in frame at the peak of a narrow rising turn.
            Out.Offset={4.,-2.61+5.91*Wide,-3.89+2.99*Wide};
            Out.Tilt={-4.+2.*Tuck,-8.5+2.*Tuck,10.+3.*Tuck};
            Out.Support={34.145,-.836,-3.02};
        }
        if(Form==EForm::SaltPrism || Form==EForm::Reach){
            Out.Depth=.311f;
            Out.Size=Form==EForm::Reach?.94:.86;
            Out.Offset.Z-=.2;
            Out.Tilt.Yaw+=1.5;
            if(Form==EForm::Reach){
                // Preserve the bore ray at both widths while bringing the heel inboard.
                const double Tuck=1.-.32*Wide;
                Out.Offset={4.,-2.396+5.648*Wide,-3.819+2.673*Wide};
                Out.Tilt={-4.8+2.*Tuck,-7.5+2.7*Tuck,7.+3.6*Tuck};
                Out.Support={29.012,-.79,-3.49};
            }
        }
        if(Form==EForm::Skip || Form==EForm::Chime || Form==EForm::Fold){
            if(Form==EForm::Fold){
                // Tuck the heel and firing wrist together around the bore.
                const double Tuck=1.-.30*Wide;
                Out.Offset={8.43,-2.971+5.833*Wide,-3.977+2.457*Wide};
                Out.Tilt={-4.8+4.5*Tuck,-15.3+5.5*Tuck,7.5+6.*Tuck};
                Out.Support={26.66,-1.23,-2.51};
            }
            if(Form==EForm::Skip){
                const double Tuck=1.-.35*Wide;
                Out.Offset={7.,-4.241+5.989*Wide,-3.44+2.382*Wide};
                Out.Tilt={-5.15+4.5*Tuck,-16.5+5.5*Tuck,5.+6.*Tuck};
                Out.Support={21.645,-.836,-3.42};
            }
            if(Form==EForm::Chime){
                Out.Offset={4.,-1.25+4.4*Wide,-.9+1.5*Wide};
                Out.Tilt={-5.15,-9.5,5.};
                Out.Support={26.663,-1.455,-2.883};
            }
        }
        break;
    case EForm::Knot:
        Out.Lens=74.f;
        Out.Size=.894;
        Out.Tilt={-2.,-20.5,31.};
        Out.Offset={0.,-2.2+2.2*Wide,.53+1.36*Wide};
        break;
    case EForm::Veil:
        Out.Lens=74.f;
        Out.Size=.965;
        Out.Tilt={1.5,-9.5,7.};
        Out.Offset={0.,-3.07+2.2*Wide,.38+1.36*Wide};
        break;
    case EForm::Deagle:
        Out.Lens=74.f;
        Out.Size=.965;
        Out.Tilt={-1.,-10.5,10.};
        Out.Offset={3.,-.8+1.3*Wide,-1.35+1.25*Wide};
        break;
    case EForm::Spark:
        Out.Lens=74.f;
        Out.Tilt={0.,-1.,5.};
        Out.Offset={3.,-.8+1.3*Wide,-.3};
        break;
    case EForm::Duet: case EForm::Loop: case EForm::Vault: case EForm::Chorus:
    case EForm::Needle: case EForm::Nexus: case EForm::Bloom: case EForm::Wisp: case EForm::Crown:
    case EForm::ImpactHammer: case EForm::Minigun: case EForm::Translocator:
        Out.Lens=74.f;
        Out.Tilt={-1.8,8.,4.};
        Out.Offset={4.5,.6+4.4*Wide,-.75+1.5*Wide};
        Out.Size=.96;
        if(Form==EForm::Translocator){
            // Swing the cuff inward about the disc's launch point. The
            // offsets preserve its screen ray at both aspect endpoints.
            const double Tuck=1.-.54*Wide;
            Out.Offset={3.,-4.471+4.589*Wide,-2.433+2.373*Wide};
            Out.Tilt={-2.+5.*Tuck,-14.5+6.*Tuck,-5.+7.*Tuck};
        }
        if(Form==EForm::Duet){
            // Pivot the wrist down and in, compensating at the muzzle. The
            // paired hand reflects this pose about the camera centerline.
            const double Tuck=1.-.30*Wide;
            Out.Offset={5.,-3.768+5.11*Wide,-2.467+2.027*Wide};
            Out.Tilt={-6.+4.25*Tuck,-11.5+5.6*Tuck,6.+7.*Tuck};
        }
        if(Form==EForm::Vault || Form==EForm::Nexus){
            Out.Size=.97+.03*Wide;
            Out.Depth=.315f;
        }
        // Dedicated 1P two-handed SK_Glove_L forend support for all UT99 rifles/heavy cannons (Duet/Translocator stay 1H).
        switch(Form){
        case EForm::Loop:         Out.Support={23.,-2.6,-4.2}; break;
        case EForm::Vault:
            // Palm center after a -36 degree turn around the post at X=17.
            Out.Support={17.8418,-1.5634,-10.65};
            // At 4:3 swing the stock inward about the muzzle and give the
            // firing wrist room to exit through the bottom during sprint.
            Out.Offset={6.8,-.8+7.85*Wide,-1.42+2.25*Wide};
            Out.Tilt={-3.4,-6.-4.9*Wide,13.};
            break;
        case EForm::Chorus:
            Out.Support={23.98,1.764,-12.28};
            // Tuck the rear shell inside 4:3 and compensate at the two
            // emitter faces. Preserve the 16:9 and ultrawide framing.
            Out.Offset={8.5-1.5*Wide,-1.75+7.05*Wide,-2.675+2.825*Wide};
            Out.Tilt={-.3-1.5*Wide,-11.5-3.*Wide,3.5-2.5*Wide};
            break;
        case EForm::Needle:       Out.Support={28.,-1.8,-3.2}; break;
        case EForm::Nexus:        Out.Support={25.,-2.0,-3.6}; break;
        case EForm::Bloom:        Out.Support={22.,-3.4,-4.8}; break;
        case EForm::Wisp:{
            // ViewFit plateaus near 14:9. Retain clearance through that
            // transition and return to the authored pose at 16:9.
            const double Tuck=(1.-Wide)*(1.+.42*Wide);
            Out.Support={26.84,.4,-12.41};
            Out.Offset={8.1,3.7+4.5*Wide-2.258*Tuck,-1.42+1.76*Wide-.926*Tuck};
            Out.Tilt={-3.4+1.2*Tuck,-12.5+3.6*Tuck,13.+4.5*Tuck};
            break;
        }
        case EForm::Crown:        Out.Support={24.,-3.4,-5.4}; break;
        case EForm::ImpactHammer:
            Out.Support={19.6,-.77,-10.15};
            // Keep the rear cuff inside the right edge through a falling turn.
            Out.Offset={6.8,-1.7+9.9*Wide*Wide,-3.15+1.8*Wide};
            Out.Tilt={-3.4,-18.,10.};
            break;
        case EForm::Minigun:
            Out.Support={36.106,1.773,-12.105};
            Out.Size=.98;
            // Let the right cuff leave through the bottom even in a falling
            // turn. Tuck it in earlier on narrow views while preserving both
            // contacts and the drum's existing centerline in local space.
            Out.Offset={4.,-2.9+8.4*Wide*Wide,-3.95+2.95*Wide};
            Out.Tilt={-7.25,-15.5,8.};
            break;
        default: break;
        }
        break;
    case EForm::Sleeve:
        // Aim the complete straight sleeve up from the lower right. Keep the
        // near cuff prominent and both charge displays above the ammo HUD.
        Out.Lens=53.f;
        Out.Depth=.30f;
        Out.Offset={24./ViewFit(Aspect,false),-5.8+5.65*Wide,-2.7+1.97*Wide};
        Out.Size=.87/ViewFit(Aspect,false);
        Out.Tilt={6.4,3.-10.*Wide,40.};
        break;
    case EForm::Prism:
        Out.Lens=76.f;
        Out.Offset={4.58247,.26666+4.25*Wide,-1.94590+1.5*Wide};
        Out.Size=.925;
        Out.Tilt={-4.,-5.5,5.5};
        Out.Support={24.7,-.84,-12.71};
        break;
    case EForm::Beam:
        // Leave room for the full-height rear slit and the stepped slide.
        // Lift the stock as the taller narrow-screen crop gives way to 16:9.
        Out.Lens=76.f;
        Out.Offset={8.65,0.,-1.10+1.35*FMath::Clamp((Aspect*9./16.-.88)/.12,0.,1.)};
        Out.Size=.80;
        Out.Tilt={-3.35,.25,9.};
        Out.Support={26.09214,2.57237,-13.359438};
        break;
    case EForm::Pulse: case EForm::Tide: case EForm::Nova: case EForm::Flux:
    case EForm::Comet: case EForm::Vortex: case EForm::Arc: case EForm::Eclipse: case EForm::BFG10K:
        Out.Lens=76.f;
        Out.Offset={4.75,-1.8,-.75};
        Out.Size=.98;
        Out.Tilt={-6.5,1.5,4.};
        if(Form==EForm::Tide || Form==EForm::Eclipse) Out.Tilt.Pitch-=2.;
        if(Form==EForm::Nova) Out.Tilt.Yaw+=1.5;
        // Dedicated 1P two-handed SK_Glove_L forend support for all Arena rifles/heavies (Flux gauntlet stays 1H).
        switch(Form){
        case EForm::Flux:{
            // Keep the wheel's contact point in place through the wrist turn.
            const double Tuck=1.-.48*Wide;
            Out.Tilt={-3.+8.5*Tuck,-14.5+6.*Tuck,11.+8.*Tuck};
            Out.Offset={4.75,2.393+3.525*Wide,-4.984+2.799*Wide};
            break;
        }
        case EForm::Pulse:
            Out.Support={25.94,-.063,-5.067};
            Out.Tilt={-2.,-9.5,9.};
            // The stock and firing wrist otherwise clip the right edge
            // in narrow sprint turns. Lift the low-profile thumb at wide aspects.
            Out.Offset={4.75,-.3+7.6*Wide,-3.2+.28*Wide};
            break;
        case EForm::Tide:    Out.Support={24.,-2.0,-2.6}; break;
        case EForm::Nova:    Out.Support={20.,-3.0,-5.4}; break;
        case EForm::Comet:
            Out.Support={24.7,-.84,-14.45};
            Out.Tilt={-4.,-5.5,5.5};
            Out.Offset={4.75,1.2+3.*Wide,-1.75+.5*Wide};
            break;
        case EForm::Vortex:
            Out.Support={21.32378,-1.031686,-10.52109};
            Out.Tilt={-3.4,-12.5,13.};
            // Keep the rear brace inside 4:3 at peak sprint. Preserve
            // the selected PT92 placement at 16:9 and above.
            Out.Offset={6.8,.25+7.95*Wide,-1.85+.5*Wide};
            break;
        case EForm::Arc:
            Out.Support={15.60,-.75,-11.55};
            Out.Tilt={-.8,-6.2,13.};
            Out.Offset={8.75,3.7+3.*Wide,-1.72+1.5*Wide};
            break;
        case EForm::Eclipse:{
            // Preserve the nozzle ray while bringing the rear cuff inboard.
            const double Tuck=1.-.47*Wide;
            Out.Support={12.,-2.5,-7.6};
            Out.Tilt={-1.+6.5*Tuck,-21.5+4.5*Tuck,-9.+8.*Tuck};
            Out.Offset={13.,.658+3.899*Wide,-6.696+3.145*Wide};
            Out.Size=.86;
            break;
        }
        case EForm::BFG10K:  Out.Support={23.,-3.4,-5.4}; break;
        default: break;
        }
        break;
    case EForm::Frost: case EForm::Surge:
    case EForm::Courier: case EForm::Warden: case EForm::Mender:
    case EForm::Anchor: case EForm::Kite: case EForm::Weaver:
    case EForm::Flamethrower: case EForm::Incendiary:
        switch(Form){
        case EForm::Frost:{
            const double Tuck=1.-Wide;
            Out.Lens=74.f;
            Out.Size=.925;
            Out.Offset={6.5+4.*Tuck,5.85-6.18*Tuck,-1.66-2.48*Tuck};
            Out.Tilt={1.5*Tuck,-11.5+4.*Tuck,7.+3.*Tuck};
            Out.Support={22.41,-1.112,-5.412};
            break;
        }
        case EForm::Surge:{
            // Keep the supporting wrist on the fixed pad, clear of the drum.
            const double Tuck=1.-Wide;
            Out.Lens=74.f;
            Out.Depth=.317f;
            Out.Size=.985;
            Out.Offset={6.8+3.*Tuck,8.2-5.4*Tuck,-.7-1.62*Tuck};
            Out.Tilt={-4.+1.65*Tuck,-9.5+3.85*Tuck,8.};
            Out.Support={28.41,-1.112,-8.996};
            break;
        }
        case EForm::Courier:{
            const double Tuck=1.-Wide;
            Out.Lens=74.f;
            Out.Size=.98;
            Out.Offset={4.25+3.5*Tuck,3.7-5.4*Tuck,-1.38-2.92*Tuck};
            Out.Tilt={-4.6+1.2*Tuck,-7.1+4.5*Tuck,8.+2.*Tuck};
            Out.Support={27.12,-1.112,-6.657};
            break;
        }
        case EForm::Warden:{
            // Fixed front pad. Clear the reticle with the broad outer ring
            // while keeping the shield and timing stripe above the HUD.
            const double Tuck=1.-Wide;
            Out.Depth=.317f;
            Out.Lens=74.f;
            Out.Size=1.-.03*Tuck;
            Out.Offset={6.8,8.2-5.4*Tuck,-.47-1.58*Tuck};
            Out.Tilt={-7.4+1.2*Tuck,-9.2+3.65*Tuck,13.};
            Out.Support={19.6,-.77,-10.65};
            break;
        }
        case EForm::Mender:{
            // Keep both feeding tabs above the glove. The Injector returns separately above.
            const double Tuck=1.-Wide;
            Out.Lens=74.f;
            Out.Size=.98;
            Out.Offset={5.+Tuck,1.-3.1*Tuck,-.55-4.25*Tuck};
            Out.Tilt={-6.1+2.*Tuck,-8.5+3.*Tuck,8.5+3.*Tuck};
            Out.Support={31.41,-1.112,-9.436};
            break;
        }
        case EForm::Anchor:{
            const double Tuck=1.-Wide;
            Out.Lens=74.f;
            Out.Size=.945;
            Out.Offset={6.+4.*Tuck,3.5-4.5*Tuck,-1.15-1.95*Tuck};
            Out.Tilt={1.5*Tuck,-15.5+7.*Tuck,7.+3.*Tuck};
            Out.Support={22.41,-1.112,-7.912};
            break;
        }
        case EForm::Kite:{
            const double Tuck=1.-Wide;
            Out.Lens=74.f;
            Out.Size=.945;
            Out.Offset={6.5+4.*Tuck,3.5-5.6*Tuck,-2.-2.1*Tuck};
            Out.Tilt={-1.5+1.5*Tuck,-14.5+6.*Tuck,7.+3.*Tuck};
            Out.Support={22.41,-1.112,-4.412};
            break;
        }
        case EForm::Weaver:{
            // Clear the upper carry frame and keep the fixed side grip
            // and violet sectors in view as the projection narrows.
            const double Tuck=1.-Wide;
            Out.Lens=74.f;
            Out.Depth=.317f;
            Out.Size=.92;
            Out.Offset={9.8,8.2-5.4*Tuck,-2.8-2.07*Tuck};
            Out.Tilt={-5.8+1.65*Tuck,-7.5+3.85*Tuck,13.};
            Out.Support={35.6,-15.77,-1.65};
            break;
        }
        case EForm::Incendiary:
        case EForm::Flamethrower:{
            const double Tuck=1.-Wide;
            Out.Lens=74.f;
            Out.Size=.914;
            Out.Offset={6.5+4.*Tuck,6.3-6.*Tuck,-2.01-2.3*Tuck};
            Out.Tilt={.4+1.5*Tuck,-11.3+4.*Tuck,7.+3.*Tuck};
            Out.Support=Form==EForm::Incendiary?FVector(24.41,-1.112,-8.705):FVector(22.41,-1.112,-6.912);
            break;
        }
        default: break;
        }
        break;
    case EForm::Wrench:
        Out.Lens=74.f;
        Out.Size=.92;
        Out.Tilt={4.25,-19.5,10.};
        // Keep the jaw high while the long grip swings beneath the lower edge.
        Out.Offset={5.6-6.5*Wide,-5.55+1.25*Wide,-2.8+2.5*Wide};
        break;
    case EForm::Tranquilizer:
    case EForm::RailPistol:{
        const double Tuck=1.-Wide;
        Out.Lens=74.f;
        Out.Size=1.08;
        Out.Offset={3.75+3.25*Tuck,.6-3.85*Tuck,-1.28-2.65*Tuck};
        Out.Tilt={2.75+2.*Tuck,-11.5+4.5*Tuck,9.+3.*Tuck};
        break;
    }
    default: break;
    }
    return Out;
}

FVector Muzzle(EForm Form)
{
    switch(Form){
    case EForm::Pulse: return {48.81,0,-1.86};
    case EForm::Arc: return {54.50,0,-1.41};
    case EForm::Flux: return {28.00,0,-3.84};
    case EForm::Eclipse: return {46.00,0,-0.14};
    case EForm::Nova: return {56.50,0,-1.04};
    case EForm::Comet: return {43.50,0,-1.61};
    case EForm::Spark: return {21.50,.24,3.55};
    case EForm::Wave: return {55.50,.08,3.625};
    case EForm::SaltPrism: return {68.50,0,-0.45};
    case EForm::Tide: return {48.00,0,1.92};
    case EForm::Vortex: return {41.76,0,-.81};
    case EForm::Courier: return {45.00,0,0.87};
    case EForm::Warden: return {56.50,0,-0.38};
    case EForm::Mender: return {43.00,0,1.15};
    case EForm::Anchor: return {32.63,0,0.11};
    case EForm::Kite: return {35.00,0,3.76};
    case EForm::Weaver: return {58.05,0,-0.59};
    case EForm::Skip: return {33.00,.72,1.645};
    case EForm::Reach: return {60.50,0,0.23};
    case EForm::Fold: return {41.50,.49,.66};
    case EForm::Chime: return {40.00,.24,1.63};
    case EForm::Knot: return {22.,0.,5.};
    case EForm::Veil: return {28.50,0,0.60};
    case EForm::Beam: return {65.12,0,-1.31};
    case EForm::Sleeve: return {46,0,0};
    case EForm::Frost: return {46.39,0,-1.18};
    case EForm::Surge: return {47.19,0,-1.18};
    case EForm::Duet: return {23.50,0,1.61};
    case EForm::Loop: return {44.50,0,-0.28};
    case EForm::Vault: return {40.50,0,-1.62};
    case EForm::Chorus: return {46.50,0,-2.22};
    case EForm::Needle: return {62.50,0,-1.02};
    case EForm::Nexus: return {50.50,0,-0.24};
    case EForm::Bloom: return {43.00,0,0.07};
    case EForm::Wisp: return {41.00,0,-0.59};
    case EForm::Crown: return {48.00,0,0.16};
    case EForm::ImpactHammer: return {42.00,0,0.00};
    case EForm::Minigun: return {62.00,0,-1.00};
    case EForm::Translocator: return {26.00,0,0.50};
    case EForm::Flamethrower: return {51.00,0,0.00};
    case EForm::Incendiary: return {46.00,0,0.20};
    case EForm::Tranquilizer: return {25.00,0,1.40};
    case EForm::Wrench: return {32.00,0,0.00};
    case EForm::RailPistol: return {27.00,0,1.20};
    case EForm::BFG10K: return {52.00,0,-0.40};
    case EForm::M4A1S: return {61.00,0,2.80};
    case EForm::Deagle: return {24.50,0,2.80};
    case EForm::Prism: return {62.35,0,-2.42};
    default: return FVector::ZeroVector;
    }
}

// For paired barrels Muzzle returns the midpoint, in weapon-local cm.
static FVector BarrelOffset(EForm Form)
{
    switch(Form){
    case EForm::Tide: return {0,2.26,0};
    case EForm::Fold: return {0,0,.91};
    default: return FVector::ZeroVector;
    }
}

struct FBatch
{
    TArray<FVector> V,N;
    TArray<int32> Tri;
    void Face(FVector A,FVector B,FVector C,FVector D)
    {
        const int32 I=V.Num();
        const FVector Normal=((B-A)^(D-A)).GetSafeNormal();
        V.Append({A,B,C,D});
        N.Append({Normal,Normal,Normal,Normal});
        Tri.Append({I,I+2,I+1,I,I+3,I+2});
    }
};

struct FShape
{
    FBatch Batch[Count];
    FTransform Frame=FTransform::Identity;

    // Sweep an eight-sided chamfered section through an arc, including end caps.
    // The axial profile runs from the near inner lip to the near outer lip.
    void Band(ECoat Coat,double X,double Depth,double Inner,double Outer,
              double Start=0,double Sweep=360,double Bevel=.065)
    {
        const double B=FMath::Min3(Bevel,Depth*.36,(Outer-Inner)*.36);
        const double Lo=X-Depth*.5, Hi=X+Depth*.5;
        const FVector2D Profile[]={{Lo,Inner+B},{Lo,Outer-B},{Lo+B,Outer},{Hi-B,Outer},
                                   {Hi,Outer-B},{Hi,Inner+B},{Hi-B,Inner},{Lo+B,Inner}};
        auto& Faces=Batch[Coat];
        const int32 Steps=FMath::Max(1,FMath::CeilToInt(Sweep/6.0));
        FVector Edges[2][8];
        for(int32 I=0;I<=Steps;++I){
            const double A=FMath::DegreesToRadians(Start+Sweep*I/Steps);
            const FVector Radial(0,FMath::Cos(A),FMath::Sin(A));
            auto& E=Edges[I%2];
            const auto& Prev=Edges[1-I%2];
            for(int32 J=0;J<8;++J)
                E[J]=Frame.TransformPosition(FVector(Profile[J].X,0,0)+Radial*Profile[J].Y);
            if(I>0) for(int32 J=0;J<8;++J){
                const int32 K=(J+1)%8;
                Faces.Face(Prev[J],E[J],E[K],Prev[K]);
            }
            if(Sweep<360 && (I==0 || I==Steps)){
                for(int32 J=1;J<7;J+=2){
                    if(I==0) Faces.Face(E[0],E[J],E[J+1],E[J+2]);
                    else Faces.Face(E[0],E[J+2],E[J+1],E[J]);
                }
            }
        }
    }

    void Submit(UProceduralMeshComponent* Part,UMaterialInstanceDynamic** Paint)
    {
        Part->ClearAllMeshSections();
        int32 Section=0;
        for(int32 I=0;I<Count;++I){
            auto& Data=Batch[I];
            if(Data.V.IsEmpty()) continue;
            Part->CreateMeshSection(Section,Data.V,Data.Tri,Data.N,{},{},{},false);
            Part->SetMaterial(Section++,Paint[I]);
        }
    }

    void Cradle(EForm Form)
    {
        // Stacked flexible cuff, hard enamel skirt, recessed signal stripe.
        Frame=FTransform(FQuat::FindBetweenNormals(FVector::ForwardVector,FVector::UpVector));
        Band(Rubber,-12,10,.05,3.85);
        for(int32 I=0;I<5;++I) Band(Graphite,-15+I*.78,.65,3.8,4.3,0,360,.17);
        Band(Titanium,-11.18,.42,3.7,4.31);
        Band(Graphite,-9.95,1.97,3.6,4.48,0,360,.23);
        Band(Signal,-10.31,.39,4.36,4.57);
        Band(Porcelain,-9.45,1.04,4.28,4.82,0,360,.18);
        Band(Titanium,-8.65,.43,3.62,4.38);
        Frame=FTransform::Identity;

        const double Start=Form==EForm::Beam?134.:Form==EForm::Spark?175.:153.;
        const double Span=540.-2*Start;
        Band(Rubber,0,4.7,5.68,8.25,Start,Span,.32);
        Band(Graphite,-.04,4.9,5.79,7.95,Start+2,Span-4,.19);
        Band(Titanium,-2.49,.21,5.9,6.38,Start+3,Span-6);
        Band(Flux,-2.55,.2,6.42,6.58,Start+5,Span-10);
        Band(Signal,.82,.81,8.13,8.41,Start+1,Span-2);
        Band(Titanium,1.92,.42,8.02,8.4,Start+1,Span-2);
        // Left and right ceramic cheeks with dark joints, inset dials and scale marks.
        for(int32 Side:{-1,1}){
            const auto Mirror=[Side](double A,double Len){return Side<0?A:540.-A-Len;};
            auto Arc=[&](ECoat M,double X,double D,double R0,double R1,double A,double Len,double B=.07){
                Band(M,X,D,R0,R1,Mirror(A,Len),Len,B);
            };
            const double Length=235-Start;
            Arc(Porcelain,-1.13,3.36,6.72,8.78,Start+1,Length,.25);
            Arc(Titanium,-.25,5.32,6.2,8.46,Start-1,5.4,.14);
            Arc(Signal,-.62,4.65,6.39,8.77,Start+5.5,5.9,.13);
            Arc(Graphite,-2.87,.24,7.05,8.38,Start+16,Length-21);
            Arc(Rubber,-3.02,.14,7.31,8.05,Start+18,Length-25);
            for(int32 J=0;J<6;++J)
                Arc(J<4?Flux:Titanium,-3.12,.14,7.46,7.91,Start+20+J*(Length-30)/6,2.8,.035);
            Arc(Graphite,-1.33,2.73,6.76,8.8,238,11,.19);
            for(int32 J=0;J<3;++J) Arc(Titanium,-2.72,.14,7.06,8.41,239+J*3.3,1.6,.035);
            // Concentric side pivots with an undercut shadow and illuminated center.
            const double Angle=FMath::DegreesToRadians(Mirror(Start+10,0));
            Frame=FTransform(FVector(-3,7.54*FMath::Cos(Angle),7.54*FMath::Sin(Angle)));
            Band(Rubber,0,.37,.02,.78);
            Band(Titanium,-.21,.21,.4,.69);
            Band(Flux,-.26,.2,.03,.27);
            Frame=FTransform::Identity;
        }
        Band(Titanium,-1.63,2.2,6.82,8.53,251,38,.17);
        Band(Graphite,-2.71,.31,6.91,8.41,252,36);
        for(int32 I=-3;I<=3;++I)
            Band(I==0?Signal:Flux,-2.94,.16,I==0?7.08:7.34,8.08,269+I*4.3,2,.035);
    }

    void Orbit(EForm Form,int32 Petals)
    {
        Band(Titanium,.08,.65,4.39,4.71);
        Band(Flux,-.28,.17,4.43,4.57);
        const double Span=360./Petals;
        for(int32 I=0;I<Petals;++I){
            const double A=90+I*Span;
            Band(Graphite,.04,1.37,4.14,5.19,A,Span*.69,.13);
            Band(Signal,-.42,.83,4.48,5.27,A+.9,Span*.22,.09);
            Band(Porcelain,-.35,.79,4.58,5.21,A+Span*.25,Span*.38);
            Band(Flux,-.72,.19,4.16,4.34,A+2,Span*.58);
            Band(Flux,.1,.38,4.94,5.16,A+Span*.74,Span*.16);
            if(Form==EForm::Spark) Band(Signal,.33,.6,3.45,4.3,A+4,12);
            if(Form==EForm::Beam) Band(Titanium,.07,.49,3.9,4.32,A+23,73);
            if(Form==EForm::SaltPrism) Band(Flux,-.21,.23,3.64,4.27,A+79,7);
            if(Form==EForm::Frost){
                Band(Flux,0,.54,3.1,4.1,A+11,6);
                Band(Porcelain,0,.48,3.68,3.95,A+5,19);
            }
            if(Form==EForm::Courier){
                for(int32 J=0;J<3;++J) Band(Flux,.08,.35,3.02+J*.37,3.28+J*.37,A+10*J,32);
            }
            if(Form==EForm::Warden){
                Band(Titanium,.08,.7,3.28,4.17,A-2,54);
                Band(Flux,-.23,.72,3.6,3.84,A+8,33);
            }
            if(Form==EForm::Tide){
                Band(Signal,.18,.31,3.56,3.79,A-24,128);
                Band(Flux,-.05,.29,3.08,3.24,A-56,97);
            }
            if(Form==EForm::Nova){
                Band(Titanium,0,.53,3.25,4.31,A+26,9);
                Band(Flux,-.32,.2,3.09,3.74,A+28,5);
            }
            // Distinct radial symbols stay visible from either side of a pickup.
            if(Form==EForm::Flux){
                Band(Signal,0,.54,3.25,4.2,A+23,32);
                Band(Flux,0,.61,3.05,3.57,A+28,22);
            }
            if(Form==EForm::Comet){
                Band(Flux,0,.42,3.23,3.92,A,17);
                Band(Signal,0,.35,3.68,3.93,A+20,103);
                Band(Flux,0,.25,3.25,3.38,A+20,61);
            }
            if(Form==EForm::Vortex){
                for(int32 J=0;J<3;++J)
                    Band(J==1?Flux:Signal,0,J==1?.46:.35,3.02+.35*J,3.45+.35*J,A+14*J,27);
            }
            if(Form==EForm::Arc){
                Band(Flux,0,.44,3.42,4.23,A+11,7);
                Band(Flux,0,.36,3.42,3.64,A+17,19);
                Band(Flux,0,.44,3.18,3.64,A+35,7);
            }
            if(Form==EForm::Prism){
                Band(Titanium,0,.46,3.79,4.21,A-13,26);
                Band(Flux,0,.52,3.52,3.95,A-4,8);
            }
            if(Form==EForm::Eclipse)
                Band(Signal,0,.43,3.42,4.22,A+7,10);
        }
        if(Form==EForm::Eclipse) Band(Flux,0,.5,3.12,3.46);
        if(Form==EForm::Wave){
            Band(Flux,0,.21,3.43,3.58);
            Band(Titanium,0,.24,3.78,3.91);
        }
    }

    // The original spinning crystal is hidden inside a collector receiver.
    // Move its charge cue onto a recessed, three-segment battery gauge on
    // the rear face. Reuse the barrel component and existing material set.
    void Gauge(EForm Form)
    {
        const bool Large=Form==EForm::Vortex || Form==EForm::Eclipse;
        const FVector Back(Large?-13.4:-9.4,Large?-4.15:-2.45,Large?3.3:2.25);
        const FVector Y(0,1.88,0),Z(0,0,1.12);
        const FVector A=Back-Y-Z,B=Back-Y+Z,C=Back+Y+Z,D=Back+Y-Z;
        const FVector X(Large?4.5:6.,0,0);
        Batch[Graphite].Face(A,B,C,D);
        Batch[Graphite].Face(A,A+X,B+X,B);
        Batch[Graphite].Face(B,B+X,C+X,C);
        Batch[Graphite].Face(C,C+X,D+X,D);
        Batch[Graphite].Face(D,D+X,A+X,A);
        for(int I=-1;I<=1;++I){
            const FVector P=Back+FVector(-.05,1.08*I,0);
            const FVector Side(0,.42,0),Up(0,.12,.72);
            Batch[Signal].Face(P-Side-Up,P-Side+Up,P+Side+Up,P+Side-Up);
        }
    }

    void FlashCone(FVector Center)
    {
        for(int I=0;I<8;++I){
            const double A=UE_TWO_PI*I/8.;
            const FVector D(0,FMath::Cos(A),FMath::Sin(A));
            const FVector T(0,-FMath::Sin(A),FMath::Cos(A));
            const FVector End=FVector(I%2?4:6,0,0)+D*(I%2?.6:1.8);
            const FVector Base=Center+D*.45;
            const FVector Point=Center+End;
            Batch[Flux].Face(Base-T*.28,Point-T*.04,Point+T*.04,Base+T*.28);
            Batch[Flux].Face(Base+T*.28,Point+T*.04,Point-T*.04,Base-T*.28);
        }
    }

    void Crystal(const FPalette& Style)
    {
        const int32 N=Style.Facets;
        const double R=Style.Radius,H=Style.Height;
        // Paired truncated facets spaced around a bright equatorial seam.
        for(int32 I=0;I<N;++I){
            auto P=[&](int32 J,double Z,double Scale){
                const double Angle=UE_TWO_PI*(I+J)/N;
                return FVector(R*Scale*FMath::Cos(Angle),R*Scale*FMath::Sin(Angle),H*Z);
            };
            for(int32 Dir:{-1,1}){
                auto Layer=[&](ECoat M,double Z1,double S1,double Z2,double S2){
                    const int32 A=Dir>0?0:1,B=1-A;
                    Batch[M].Face(P(A,Z1*Dir,S1),P(B,Z1*Dir,S1),P(B,Z2*Dir,S2),P(A,Z2*Dir,S2));
                };
                Layer(Flux,0,.95,.08,.95);
                Layer(Titanium,.08,.95,.115,1);
                Layer(Glass,.115,1,.69,.63);
                Layer(Flux,.69,.63,.72,.6);
                Layer(Glass,.72,.6,1,.005);
            }
        }
    }
};
}

namespace ArenaView
{
static float GunFlashScale(EForm Form)
{
    switch(Form){
    case EForm::Pulse: return .9f;
    case EForm::Minigun: return .85f;
    case EForm::M4A1S: return .32f;
    case EForm::Deagle: return 1.f;
    case EForm::Tide: return 1.55f;
    case EForm::Nova: return 1.2f;
    case EForm::Spark: return .69f;
    case EForm::Wave: return 1.f;
    case EForm::Skip: return .58f;
    case EForm::Chime: return .78f;
    case EForm::Reach: return 1.08f;
    case EForm::SaltPrism: return 1.32f;
    case EForm::Fold: return .9f;
    case EForm::Duet: return .95f;
    case EForm::Loop: return .75f;
    case EForm::Vault: return .90f;
    case EForm::Chorus: return .85f;
    case EForm::Needle: return 1.35f;
    case EForm::Nexus: return 1.15f;
    case EForm::Bloom: return 1.85f;
    case EForm::Wisp: return 1.60f;
    case EForm::Crown: return 1.75f;
    case EForm::Weaver: return 1.35f;
    case EForm::Kite: return .95f;
    case EForm::Anchor: case EForm::Incendiary: return 1.48f;
    case EForm::Warden: return 1.02f;
    case EForm::Courier: case EForm::Mender: return .62f;
    case EForm::RailPistol: return .73f;
    default: return 0.f;
    }
}

// Keep the pivot on the top port as the flash shrinks. Gameplay aim stays central.
FVector FlashOrigin(EForm Form,FVector MuzzleTip,bool SwiftRight=false)
{
    if(Form==EForm::Courier) MuzzleTip.Y+=SwiftRight?2.055:-2.055;
    if(Form==EForm::Weaver) MuzzleTip.Z+=3.91;
    return MuzzleTip;
}

// Reuse the translucent flame shader. Two narrow planes follow the bore,
// with a short end face for the view from behind the sights. No particles
// or lights remain in world space when the weapon kicks back.
int32 AddGunFlash(UProceduralMeshComponent* Part,EForm Form,FVector Tip)
{
    const float Scale=GunFlashScale(Form);
    if(!Scale) return INDEX_NONE;
    auto* Fire=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Effects/VFX/M_FireBloom.M_FireBloom"));
    if(!Fire) return INDEX_NONE;
    auto* Mat=UMaterialInstanceDynamic::Create(Fire,Part);
    Mat->SetScalarParameterValue(TEXT("Age"),.16f);
    Mat->SetScalarParameterValue(TEXT("Gain"),.68f);
    FBatch Faces;
    TArray<FVector2D> UV;
    const FVector Pair=BarrelOffset(Form);
    for(int32 I=0;I<(Pair.IsZero()?1:2);++I){
        const FVector Root=Tip+(I?Pair:-Pair)+FVector(.22,0,0);
        auto Card=[&](FVector Center,FVector U,FVector V){
            const FVector P=Root+Center*Scale;
            U*=Scale;
            V*=Scale;
            Faces.Face(P-U-V,P+U-V,P+U+V,P-U+V);
            UV.Append({{0,0},{1,0},{1,1},{0,1}});
        };
        Card({2.45,0,0},{3.15,0,0},{0,1.55,0});
        Card({2.45,0,0},{3.15,0,0},{0,0,1.55});
        Card({.65,0,0},{0,2.15,0},{0,0,2.15});
    }
    const int32 Section=Part->GetNumSections();
    Part->CreateMeshSection(Section,Faces.V,Faces.Tri,Faces.N,UV,{},{},false);
    Part->SetMaterial(Section,Mat);
    return Section;
}

static void ReportFallback(const ArenaCatalog::FRow& Entry,const TCHAR* Context,const TCHAR* Reason)
{
    // Factory calls run on the game thread. Bound repeat warnings by the
    // catalog and context, even when many bots switch to the same broken row.
    const TCHAR* Path=Entry.Collector && *Entry.Collector?Entry.Collector:TEXT("<unset>");
    const FString Key=FString::Printf(TEXT("%s context=%s action=%s reason=%s"),Path,Context,Entry.Action,Reason);
    static TSet<FString> Reported;
    if(Reported.Contains(Key)) return;
    Reported.Add(Key);
    UE_LOG(LogTemp,Warning,TEXT("COLLECTOR procedural fallback for %s"),*Key);
}

static UStaticMesh* CollectorMesh(const ArenaCatalog::FRow& Entry,const TCHAR* Context)
{
    const TCHAR* Path=Entry.Collector;
    if(!Path || !*Path || !FPackageName::DoesPackageExist(Path)){
        ReportFallback(Entry,Context,TEXT("package"));
        return nullptr;
    }
    auto* Mesh=LoadObject<UStaticMesh>(nullptr,Path);
    if(!Mesh){
        ReportFallback(Entry,Context,TEXT("mesh"));
        return nullptr;
    }
    const int32 Ion=Mesh->GetMaterialIndex(TEXT("Ion"));
    if(Ion==INDEX_NONE || !Mesh->GetMaterial(Ion)){
        ReportFallback(Entry,Context,TEXT("ion"));
        return nullptr;
    }
    return Mesh;
}

// Override only the four neutral surfaces. Each collector's authored Signal
// and Ion slots still own team colors and the live charge cue respectively.
static void FinishShell(UStaticMeshComponent* Shell)
{
    struct FFinish {
        FName Slot;
        const TCHAR* Path;
        TWeakObjectPtr<UMaterialInterface> Cached;
    };
    static FFinish Finishes[]={
        {TEXT("Carbon"),TEXT("/Game/Pickups/Aegis/M_MA_Carbon"),{}},
        {TEXT("Enamel"),TEXT("/Game/Pickups/Aegis/M_MA_Enamel"),{}},
        {TEXT("Titanium"),TEXT("/Game/Pickups/Aegis/M_MA_Titanium"),{}},
        {TEXT("Obsidian"),TEXT("/Game/Pickups/Aegis/M_MA_Obsidian"),{}}
    };
    for(auto& Finish:Finishes){
        const int32 Index=Shell->GetMaterialIndex(Finish.Slot);
        if(Index==INDEX_NONE) continue;
        if(!Finish.Cached.IsValid() && FPackageName::DoesPackageExist(Finish.Path))
            Finish.Cached=LoadObject<UMaterialInterface>(nullptr,Finish.Path);
        if(auto* Surface=Finish.Cached.Get()) Shell->SetMaterial(Index,Surface);
    }
}

// Preload both halves on equip. The intact mesh remains the authoritative
// grip/muzzle reference and the fallback if either cooked part is absent.
static void PrepareMagazine(UProceduralMeshComponent* Root,UStaticMeshComponent* Stock,EForm Form,bool Camera)
{
    Root->ComponentTags.Remove(TEXT("ArenaSplitReady"));
    TArray<USceneComponent*> Previous;
    Root->GetChildrenComponents(false,Previous);
    for(auto* Part:Previous)
        if(IsValid(Part) && Part->ComponentHasTag(TEXT("ArenaReloadPart"))) Part->DestroyComponent();
    Stock->SetVisibility(true);
    if(!Stock->GetStaticMesh() || !HasDetachableMagazine(Form)) return;
    const FString Prefix=TEXT("/Game/Pickups/Armory/Reloads/")+Stock->GetStaticMesh()->GetName();
    auto Load=[&](const FString& Suffix){
        const FString Path=Prefix+Suffix;
        return FPackageName::DoesPackageExist(Path)?LoadObject<UStaticMesh>(nullptr,*Path):nullptr;
    };
    auto* Receiver=Load(TEXT("_Open"));
    auto* Magazine=Load(TEXT("_Mag"));
    if(!Receiver || !Magazine) return;
    for(auto* Mesh:{Receiver,Magazine}){
        auto* Part=NewObject<UStaticMeshComponent>(Root->GetOwner());
        Part->ComponentTags.Add(TEXT("ArenaReloadPart"));
        if(Mesh==Magazine) Part->ComponentTags.Add(TEXT("ArenaReloadMag"));
        Part->SetupAttachment(Root);
        Part->SetStaticMesh(Mesh);
        FinishShell(Part);
        // Blender exports named materials, the parent uses short slot names.
        for(const auto& Slot:Part->GetMaterialSlotNames()){
            if(Slot==TEXT("Ion") || Slot.ToString().EndsWith(TEXT("_Ion"))){
                const int32 Ion=Stock->GetMaterialIndex(TEXT("Ion"));
                if(Ion!=INDEX_NONE) Part->SetMaterialByName(Slot,Stock->GetMaterial(Ion));
            }
        }
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(true);
        Part->SetAffectDynamicIndirectLighting(false);
        Part->SetOwnerNoSee(!Camera);
        if(Camera){
            Part->SetOnlyOwnerSee(true);
            Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
            Part->SetVisibleInRayTracing(false);
            Part->SetLightingChannels(true,false,true);
        }
        Part->SetVisibility(false);
        Part->RegisterComponent();
    }
    Root->ComponentTags.Add(TEXT("ArenaSplitReady"));
}

static void PoseMagazine(UProceduralMeshComponent* Root,const FReloadPose& Pose)
{
    if(!Root->ComponentHasTag(TEXT("ArenaSplitReady"))) return;
    for(const auto& Child:Root->GetAttachChildren()){
        if(!Child) continue;
        if(Child->ComponentHasTag(TEXT("ArenaCollector"))) Child->SetVisibility(!Pose.bSplit);
        if(!Child->ComponentHasTag(TEXT("ArenaReloadPart"))) continue;
        const bool Magazine=Child->ComponentHasTag(TEXT("ArenaReloadMag"));
        if(Magazine && Pose.bSplit) Child->SetRelativeTransform(Pose.Insert);
        Child->SetVisibility(Pose.bSplit && (!Magazine || Pose.bInsert));
    }
}

UStaticMeshComponent* CreateDrop(AArenaState* State,const ArenaCatalog::FRow& Entry,FVector Location)
{
    auto* Mesh=CollectorMesh(Entry,TEXT("drop"));
    auto* Model=NewObject<UStaticMeshComponent>(State);
    Model->ComponentTags.Add(TEXT("SaltDrop"));
    Model->SetMobility(EComponentMobility::Movable);
    Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Model->SetGenerateOverlapEvents(false);
    Model->SetCanEverAffectNavigation(false);
    Model->SetWorldLocation(Location);
    if(Mesh){
        Model->SetStaticMesh(Mesh);
        FinishShell(Model);
        Model->SetWorldScale3D(FVector(1.75));
    }else{
        Model->ComponentTags.Add(TEXT("ArenaCollectorFallback"));
        Model->SetStaticMesh(State->Sphere?State->Sphere.Get():State->Block.Get());
        Model->SetWorldScale3D(FVector(.28,.28,.38));
        Model->SetCastShadow(false);
        if(State->Alloy){
            auto* Marker=UMaterialInstanceDynamic::Create(State->Alloy,Model);
            Marker->SetVectorParameterValue(TEXT("Tint"),Entry.Tint);
            Marker->SetScalarParameterValue(TEXT("Glow"),1.8f);
            Model->SetMaterial(0,Marker);
        }
    }
    Model->RegisterComponent();
    if(Mesh) FMechanism::Mount(Model,Model,false,false);
    return Model;
}

UStaticMeshComponent* MountCollector(UProceduralMeshComponent* Root,UStaticMesh* Mesh,bool Carried)
{
    auto* Shell=NewObject<UStaticMeshComponent>(Root->GetOwner());
    Shell->ComponentTags.Add(TEXT("ArenaCollector"));
    Shell->SetupAttachment(Root);
    Shell->SetStaticMesh(Mesh);
    FinishShell(Shell);
    Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Shell->SetGenerateOverlapEvents(false);
    Shell->SetCanEverAffectNavigation(false);
    Shell->SetCastShadow(Carried);
    Shell->SetOwnerNoSee(Carried);
    Shell->SetAffectDynamicIndirectLighting(false);
    Shell->RegisterComponent();
    FMechanism::Mount(Root,Shell,false,Carried);
    return Shell;
}

void PaintCore(UObject* Owner,UMaterialInterface* Alloy,const FPalette& Style,UMaterialInstanceDynamic** Paint)
{
    auto Finish=[&](ECoat Coat,FLinearColor Tint,float Metal,float Roughness,float Glow){
        auto* M=UMaterialInstanceDynamic::Create(Alloy,Owner);
        M->SetVectorParameterValue(TEXT("Tint"),Tint);
        M->SetScalarParameterValue(TEXT("Metal"),Metal);
        M->SetScalarParameterValue(TEXT("Rough"),Roughness);
        M->SetScalarParameterValue(TEXT("Glow"),Glow);
        Paint[Coat]=M;
    };
    Finish(Rubber,{.008f,.012f,.019f},.04f,.76f,.12f);
    Finish(Graphite,{.046f,.066f,.093f},.56f,.39f,.16f);
    Finish(Titanium,{.36f,.44f,.51f},.77f,.29f,.12f);
    Finish(Porcelain,{.75f,.81f,.8f},.11f,.31f,.17f);
    Finish(Signal,Style.Enamel,.29f,.34f,.21f);
    Finish(Flux,Style.Light,.05f,.28f,2.15f);
    Finish(Glass,Style.Light*.42f,.57f,.16f,.75f);
}
}

static UProceduralMeshComponent* MakePickupCore(AArenaState* State,const ArenaCatalog::FRow& Entry)
{
    using namespace ArenaView;
    auto* Mesh=CollectorMesh(Entry,TEXT("pickup"));
    const auto Form=Entry.Form;
    const FPalette Style=Palette(Form);
    UMaterialInstanceDynamic* Paint[Count];
    PaintCore(State,State->Alloy,Style,Paint);
    auto* Part=NewObject<UProceduralMeshComponent>(State);
    if(!Mesh) Part->ComponentTags.Add(TEXT("ArenaCollectorFallback"));
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCastShadow(false);
    Part->SetWorldScale3D(FVector(Mesh?2.15:6.4));
    FShape Pickup;
    if(!Mesh){
        Pickup.Orbit(Form,Style.Petals);
        Pickup.Crystal(Style);
    }
    Pickup.Submit(Part,Paint);
    Part->RegisterComponent();
    if(Mesh){
        MountCollector(Part,Mesh,false);
        if(Form==EForm::Vault || Form==EForm::Wisp || Form==EForm::Chorus){
            // The hand rig pivots near the rear grip. Center both pieces
            // over the pickup pad without changing the world grant point.
            // Preserve Vault's existing hover height. The taller stocks
            // need vertical centering too, as the pad tilts while turning.
            FVector Shift=-Mesh->GetBoundingBox().GetCenter();
            if(Form==EForm::Vault) Shift.Z=0;
            for(USceneComponent* Child:Part->GetAttachChildren())
                if(Child) Child->SetRelativeLocation(Child->GetRelativeLocation()+Shift);
        }
    }
    return Part;
}

UProceduralMeshComponent* CreateArenaCore(AArenaState* State,uint8 Slot)
{
    return MakePickupCore(State,ArenaCatalog::View(State,Slot,0));
}

static UProceduralMeshComponent* MakeHeldCore(AArenaState* State,USkeletalMeshComponent* Rig,const ArenaCatalog::FRow& Entry,bool DuetLeft=false)
{
    using namespace ArenaView;
    if(!Rig || !Rig->GetOwner() || !Rig->GetSkeletalMeshAsset()) return nullptr;
    const FName Hand(DuetLeft?TEXT("hand_l"):TEXT("hand_r")),Arm(TEXT("lowerarm_r"));
    if(DuetLeft && (Entry.Form!=EForm::Duet || Rig->GetBoneIndex(Hand)==INDEX_NONE)) return nullptr;
    const FName Socket=Rig->GetBoneIndex(Hand)!=INDEX_NONE?Hand:Arm;
    if(Rig->GetBoneIndex(Socket)==INDEX_NONE) return nullptr;
    auto* Mesh=CollectorMesh(Entry,TEXT("hand"));
    const auto Form=Entry.Form;
    const auto Style=Palette(Form);
    auto* Outer=Rig->GetOwner();
    UMaterialInstanceDynamic* Paint[Count];
    PaintCore(Outer,State->Alloy,Style,Paint);
    auto* Part=NewObject<UProceduralMeshComponent>(Outer);
    if(!Mesh) Part->ComponentTags.Add(TEXT("ArenaCollectorFallback"));
    Part->ComponentTags.Add(FName(*(FString(TEXT("ArenaForm."))+Entry.Action)));
    Part->SetupAttachment(Rig,Socket);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    Part->SetOwnerNoSee(true);
    Part->SetCastShadow(true);
    Part->SetAffectDynamicIndirectLighting(false);
    // Place the weapon's measured grip directly inside the closed palm
    // using the canonical hand_r <-> weapon basis shared with UArenaLocomotionAnimInstance's 2-bone IK.
    const double HeldScale=Mesh?ArenaGripPose::HeldScale:1.65;
    if(Socket==Hand && Mesh){
        const EArenaGripStyle GripStyle=ArenaGripPose::Classify(Form);
        const auto* Contact=ArenaGripPose::Contacts(Form);
        const FArenaHeldGripAnchor Anchor=Contact?FArenaHeldGripAnchor{}:ArenaGripPose::HeldAnchor(Form);
        const FQuat WeaponRot=DuetLeft?ArenaGear::DuetLeftRotation():
            (ArenaGripPose::WeaponInHandRotation(GripStyle)*Anchor.LocalRotation.Quaternion()).GetNormalized();
        const FVector GripLocal=Contact?Contact->Rear:ArenaGripPose::MeasureWeaponGrip(Mesh,Form);
        const FVector PalmInHand=DuetLeft?ArenaGripPose::SupportPalmLocalOffset():ArenaGripPose::HandPalmLocalOffset();
        const FVector FinalLoc=PalmInHand-WeaponRot.RotateVector((GripLocal-Anchor.LocalOffset)*HeldScale);
        Part->SetRelativeLocationAndRotation(FinalLoc,WeaponRot);
    }else{
        const FTransform SocketFrame=Rig->GetSocketTransform(Socket);
        const FVector Axis=SocketFrame.InverseTransformVectorNoScale(
            SocketFrame.GetLocation()-Rig->GetSocketLocation(Rig->GetParentBone(Socket))).GetSafeNormal();
        const FVector Down=Axis.IsNearlyZero()?-FVector::UpVector:Axis;
        const FVector Up=-Down;
        const FVector Forward=SocketFrame.InverseTransformVectorNoScale(Rig->GetRightVector());
        const double Reach=Mesh?FMath::Clamp(Mesh->GetBounds().BoxExtent.Z*0.65+4.,7.,15.):14.;
        Part->SetRelativeLocationAndRotation(Down*(Reach+(Socket==Hand?0.:22.)),
            FRotationMatrix::MakeFromZX(Up,Forward).ToQuat());
    }
    Part->SetRelativeScale3D(FVector(HeldScale));
    FShape Piece;
    if(!Mesh){
        Piece.Orbit(Form,Style.Petals);
        Piece.Crystal(Style);
    }
    if(!Mesh){
        Piece.Band(Graphite,0,2.1,5.23,6.15,212,116,.15);
        Piece.Band(Signal,0,2.4,5.72,6.38,247,46,.12);
        Piece.Frame=FTransform(FQuat(FVector::UpVector,UE_PI*.5));
        Piece.Band(Titanium,0,.31,3.88,4.06);
        Piece.Band(Flux,0,.43,3.98,4.17,25,130);
    }
    Piece.Submit(Part,Paint);
    Part->RegisterComponent();
    if(Mesh) PrepareMagazine(Part,MountCollector(Part,Mesh,true),Form,false);
    return Part;
}

UProceduralMeshComponent* AttachArenaCore(AArenaState* State,USkeletalMeshComponent* Rig,uint8 Slot,int32 Kit)
{
    return MakeHeldCore(State,Rig,ArenaCatalog::View(State,Slot,Kit));
}

UProceduralMeshComponent* AttachArenaCoreRow(AArenaState* State,USkeletalMeshComponent* Rig,const ArenaCatalog::FRow& Entry,bool DuetLeft)
{
    return MakeHeldCore(State,Rig,Entry,DuetLeft);
}

void DestroyArenaCore(UProceduralMeshComponent* Part)
{
    if(!IsValid(Part)) return;
    // DestroyComponent reparents attached children. Remove our shell first.
    TArray<USceneComponent*> Children;
    Part->GetChildrenComponents(false,Children);
    for(auto* Child:Children)
        if(IsValid(Child) && (Child->ComponentHasTag(TEXT("ArenaCollector")) ||
            Child->ComponentHasTag(TEXT("ArenaReloadPart")) ||
            Child->ComponentHasTag(TEXT("ArenaMechanism")) ||
            Child->ComponentHasTag(TEXT("ArenaHeldInsert")))) Child->DestroyComponent();
    Part->DestroyComponent();
}

void FArenaHeldFlash::Bind(UProceduralMeshComponent* Part,ArenaCatalog::EForm Form)
{
    Remaining=0.f;
    Section=RightSection=INDEX_NONE;
    if(!Part || Part->ComponentHasTag(TEXT("ArenaCollectorFallback"))) return;
    if(Form==ArenaCatalog::EForm::Courier){
        RightSection=ArenaView::AddGunFlash(Part,Form,ArenaView::FlashOrigin(Form,ArenaView::Muzzle(Form),true));
        if(RightSection!=INDEX_NONE) Part->SetMeshSectionVisible(RightSection,false);
    }
    Section=ArenaView::AddGunFlash(Part,Form,ArenaView::FlashOrigin(Form,ArenaView::Muzzle(Form)));
    if(Section!=INDEX_NONE) Part->SetMeshSectionVisible(Section,false);
}

namespace ArenaView
{
// Camera-local motion only. The barrel, flash and firing hand are children of
// this same transform. These curves never alter aim, shot timing or spread.
struct FSaltKick
{
    double Travel, Lift, Pitch, Roll, Duration;

    static FSaltKick For(EForm Form)
    {
        // Centimeters back and up, degrees of rise and wrist roll, seconds.
        switch(Form){
        case EForm::Spark:     return {2.45,.78,4.25,-1.35,.126};
        case EForm::Veil:      return {1.36,.33,1.86, -.54,.094};
        case EForm::Skip:      return {1.63,.29,1.24,  .68,.078};
        case EForm::Chime:     return {2.28,.48,1.93,  .84,.133};
        case EForm::Reach:     return {3.16,.58,2.30,  .42,.165};
        case EForm::SaltPrism: return {4.74,.66,2.90, -.63,.242};
        case EForm::Fold:      return {4.29,.91,4.48, 1.14,.212};
        case EForm::M4A1S:     return {1.92,.38,1.56,  .52,.086};
        case EForm::Deagle:    return {3.86,1.04,5.45,-1.62,.185};
        // Wave uses the shared handling profile. The knife keeps its own thrust.
        default: return {};
        }
    }

    void Apply(FTransform& Body,double Age,double Fit,double Sights) const
    {
        if(Age<0 || Age>=Duration) return;
        const double T=Age/Duration;
        // The stock returns first. Rotation trails it by a few milliseconds,
        // followed by a small settling motion. No accumulation in a burst.
        const double Back=1.-FMath::SmoothStep(0.,.84,T);
        const double Rise=1.-FMath::SmoothStep(.08,.92,T);
        const double Settle=FMath::Square(FMath::Sin(UE_DOUBLE_PI*FMath::Clamp((T-.56)/.44,0.,1.)));
        const double Free=1.-Sights;
        Body.AddToTranslation(FVector(-Travel*Back*(1.-.40*Sights),0,Lift*Rise*Free)*Fit);
        const FRotator Arc(Pitch*(Rise-.045*Settle)*Free,0,Roll*(Back-.09*Settle)*Free);
        Body.SetRotation(Arc.Quaternion()*Body.GetRotation());
    }
};

// Weapon response is visual only. Slew follows angular velocity in camera
// space, never a world target or the camera's own shake.
struct FHandlingProfile
{
    double Weight;
    FSaltKick Shot;
    bool Gauntlet=false;

    static FHandlingProfile For(EForm Form)
    {
        switch(Form){
        case EForm::Spark: case EForm::Veil: return {.56,FSaltKick::For(Form)};
        case EForm::Skip: case EForm::Chime: return {.74,FSaltKick::For(Form)};
        case EForm::Reach: case EForm::SaltPrism: case EForm::Fold: return {1.14,FSaltKick::For(Form)};
        case EForm::M4A1S: return {.84,FSaltKick::For(Form)};
        case EForm::Deagle: return {.72,FSaltKick::For(Form)};
        case EForm::BFG10K: return {1.30,{3.90,.72,3.20,-1.10,.260}};
        case EForm::Wave: return {.94,{3.25,.61,2.64,.96,.108}};
        case EForm::Knot: return {};
        case EForm::Flux: return {.61,{0.,0.,0.,0.,.19},true};
        case EForm::Arc: return {1.03,{.74,.11,.63,-.37,.078}};
        case EForm::Nova: case EForm::Courier: case EForm::Mender:
            return {.78,{1.57,.25,1.48,.58,.087}};
        case EForm::Duet: case EForm::Kite: return {.66,{2.04,.52,2.91,-1.12,.128}};
        case EForm::Tide: case EForm::Bloom: return {1.12,{3.78,.84,4.24,1.35,.235}};
        case EForm::Comet: case EForm::Vault: case EForm::Warden:
            return {1.17,{3.43,.61,3.58,1.09,.228}};
        case EForm::Vortex: case EForm::Crown: case EForm::Wisp: case EForm::Anchor:
            return {1.25,{3.76,.65,3.08,-1.22,.263}};
        case EForm::Prism: case EForm::Needle: case EForm::Beam: case EForm::Sleeve:
            return {1.12,{3.51,.52,2.63,-.70,.195}};
        case EForm::Weaver: return {1.15,{1.78,.28,1.38,.43,.102}};
        case EForm::Loop: case EForm::Nexus: return {.93,{2.35,.50,2.67,-.82,.152}};
        case EForm::Chorus: case EForm::Eclipse: return {1.07,{2.02,.29,1.84,-.64,.124}};
        default: return {.88,{2.12,.39,2.14,.87,.116}};
        }
    }
};

struct FWeaponHandling
{
    FRotator Previous=FRotator::ZeroRotator;
    FVector2D Lag=FVector2D::ZeroVector,Rate=FVector2D::ZeroVector;
    double Age=-1.,Pressure=0.;
    bool Tracking=false;

    void Advance(FTransform& Body,const FHandlingProfile& Profile,FRotator Aim,double Dt,double Fit,
        bool Enabled,bool Fired)
    {
        if(!Enabled || Profile.Weight<=0.){
            *this={};
            return;
        }
        const double Weight=Profile.Weight;
        if(Tracking && Dt>0. && Dt<.15){
            const FRotator Delta=(Aim-Previous).GetNormalized();
            const FVector2D Demand=FVector2D(Delta.Yaw/(Dt*355.),Delta.Pitch/(Dt*270.)).GetClampedToMaxSize(1.);
            // Exact critically damped spring for constant demand over this
            // tick. Heavier barrels travel further and take longer to arrest.
            const double W=32./Weight;
            const double Decay=FMath::Exp(-W*Dt);
            const FVector2D Error=Lag-Demand;
            const FVector2D C=Rate+Error*W;
            Lag=Demand+(Error+C*Dt)*Decay;
            Rate=(Rate-C*(W*Dt))*Decay;
        }else if(Dt>=.15){
            Lag=Rate=FVector2D::ZeroVector;
        }
        Previous=Aim;
        Tracking=true;
        if(Fired) Age=0.;
        else if(Age>=0.) Age+=Dt;

        // Fingers retighten as the stock comes home. Rapid fire restarts
        // the single impulse, with a short release so the glove never pops.
        const double Duration=Profile.Shot.Duration;
        const double Regrip=(Age-.81*Duration)/(.08+.14*Weight);
        const double Squeeze=Regrip>0. && Regrip<1. ? FMath::Square(FMath::Sin(UE_DOUBLE_PI*Regrip))*Weight : 0.;
        if(Regrip>=1.) Age=-1.;
        if(Squeeze>0. || Pressure>0.){
            Pressure=FMath::Lerp(Pressure,Squeeze,1.-FMath::Exp(-40.*Dt));
            if(Pressure<.0001) Pressure=0.;
        }
        const FVector2D Drag=Lag*Weight;
        Body.AddToTranslation(FVector(0.,-.54*Drag.X,-.26*Drag.Y-.12*Pressure)*Fit);
        const FRotator Tilt(-.88*Drag.Y-.28*Pressure,-1.14*Drag.X,1.65*Drag.X-.64*Pressure);
        Body.SetRotation((Tilt.Quaternion()*Body.GetRotation()).GetNormalized());
        if(Profile.Gauntlet){
            if(Age>=0. && Age<Duration){
                const double Reach=FMath::Square(FMath::Sin(UE_DOUBLE_PI*Age/Duration));
                Body.AddToTranslation(FVector(2.8,0.,.55)*(Reach*Fit));
                Body.SetRotation((FRotator(-1.4*Reach,0.,-3.*Reach).Quaternion()*Body.GetRotation()).GetNormalized());
            }
        }else Profile.Shot.Apply(Body,Age,Fit,0.);
    }
};
}

static double PistolLift(double Phase)
{
    return FMath::SmoothStep(.615,.71,Phase)-FMath::SmoothStep(.888,.951,Phase);
}

// In camera space the left edge moves out of reach on wider displays.
// Lower the forearm before bringing it inboard so the hem clears the
// corner throughout the blend. Only the sleeve follows this target.
static FVector OverhandExit(FVector Left,double Aspect)
{
    if(Aspect<=16./9.) return Left;
    constexpr double Below=-29.;
    Left.Z=FMath::Lerp(Left.Z,Below,FMath::SmoothStep(16./9.,2.1,Aspect));
    return FMath::Lerp(Left,FVector(47.,-36.,Below),FMath::SmoothStep(16./9.,21./9.,Aspect));
}

// Keep the open palm below the magazine as it travels, then swing clear of
// the firing hand to reach the side lever. All paths are receiver-local.
static FVector CompactReloadPalm(ArenaCatalog::EForm Form,const FVector& Support,const FTransform& Insert,double T,double Pressure)
{
    auto Ramp=[T](double A,double B){return FMath::SmoothStep(A,B,T);};
    const bool Skip=Form==ArenaCatalog::EForm::Skip;
    const bool Reach=Form==ArenaCatalog::EForm::Reach;
    const bool QuietCarbine=Form==ArenaCatalog::EForm::M4A1S;
    const FVector Under=QuietCarbine?FVector(27.,-2.45,-21.4):
        Reach?FVector(26.,-2.45,-18.7):Skip?FVector(21.,-2.45,-18.7):FVector(14.,-1.6,-17.5);
    const FVector Outside=QuietCarbine?FVector(14.,-14.5,-19.9):FVector(13.,-14.5,-17.5);
    const FVector Seat=Insert.TransformPosition(
        QuietCarbine?FVector(20.5,-2.2+.29*Pressure,-15.32):
        Reach?FVector(20.1,-2.387+.28*Pressure,-10.88):
        Skip?FVector(14.1,-2.11+.30*Pressure,-11.85):FVector(13.1,-2.02+.30*Pressure,-10.74));
    FVector At=FMath::Lerp(Support,Under,Ramp(0.,.10));
    At=FMath::Lerp(At,Seat,Ramp(.09,.16));
    At=FMath::Lerp(At,Under,Ramp(.64,.674));
    At=FMath::Lerp(At,Outside,Ramp(.667,.698));
    const double Rack=Ramp(.725,.795)-Ramp(.81,.895);
    const double Rise=Ramp(.688,.725),Fall=Ramp(.856,.907);
    FVector Tab;
    if(QuietCarbine) Tab={8.7-2.6*Rack,-9.14+.60*Pressure,1.6};
    else if(Reach) Tab={7.8-3.3*Rack,-9.35+.456*Pressure,.91};
    else if(Skip) Tab={6.2-2.3*Rack,-9.29+(.38+.01*Rack)*(1.+Pressure),3.};
    else{
        // Follow the near knurl on Chime's hinged cover.
        const FVector Rim(13.65,-1.858,4.815),Pivot(12.8,1.94,4.47);
        const FQuat Swing(FVector::ForwardVector,FMath::DegreesToRadians(-37.*Rack));
        Tab=FVector(14.16,-7.52+.33*Pressure-.31*Rack,6.33)+Swing.RotateVector(Rim-Pivot)-(Rim-Pivot);
    }
    // Correct the palm target for the change of wrist about the bent
    // index finger. Preserve both the tab stroke and Chime's hinge arc.
    const FVector Index(0.,5.2,-.35);
    const double Inset=QuietCarbine?.31-.39*Pressure:Reach?.33-.265*Pressure:
        Skip?.31-.17*Pressure:.61-.20*Pressure+.25*Rack;
    Tab+=Index-FRotator(99.,-12.,1.).RotateVector(Index)+FVector(-1.,.1+Inset,-.95);
    At=FMath::Lerp(At,Tab,Rise);
    At=FMath::Lerp(At,Outside,Fall);
    At=FMath::Lerp(At,Under,Ramp(.894,.929));
    At=FMath::Lerp(At,Support,Ramp(.918,.965));
    At.Y-=10.*(Rise*(1.-Rise)+Fall*(1.-Fall));
    return At;
}

static void BuildReloadInsert(UProceduralMeshComponent* Insert,const AArenaState* State,ArenaCatalog::EForm Form)
{
    using namespace ArenaView;
    FShape Shape;
    UMaterialInstanceDynamic* Paint[Count];
    PaintCore(Insert,State->Alloy,Palette(Form),Paint);
    Paint[Porcelain]->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.68f,.39f,.107f));
    Paint[Porcelain]->SetScalarParameterValue(TEXT("Metal"),.84f);
    if(Form==EForm::Fold){
        // Red ribbed smoothbore shell with a stepped brass rim and primer.
        Paint[Signal]->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.42f,.023f,.015f));
        Shape.Band(Signal,0,5.4,.03,1.12);
        for(int32 I=0;I<7;++I) Shape.Band(Signal,-1.9+I*.61,.14,1.1,1.16);
        Shape.Band(Porcelain,-3.12,1.15,.05,1.14);
        Shape.Band(Porcelain,-3.71,.19,.05,1.23);
        Shape.Band(Titanium,-3.82,.1,.01,.42);
        Shape.Band(Graphite,2.69,.09,.04,.9);
    }
    Shape.Submit(Insert,Paint);
}

void ArenaView::DrawHeldReload(UProceduralMeshComponent* Gun,const AArenaState* State,EForm Form,float Progress)
{
    if(!Gun || !State || !State->Alloy) return;
    const auto Pose=HeldReloadPose(Form,Progress);
    if(Form!=EForm::Fold){
        PoseMagazine(Gun,Pose);
        return;
    }
    UProceduralMeshComponent* Insert=nullptr;
    for(const auto& Child:Gun->GetAttachChildren()){
        if(Child && Child->ComponentHasTag(TEXT("ArenaHeldInsert"))){
            Insert=Cast<UProceduralMeshComponent>(Child);
            break;
        }
    }
    if(!Pose.bInsert){
        if(Insert && Insert->IsVisible()) Insert->SetVisibility(false);
        return;
    }
    if(!Insert){
        Insert=NewObject<UProceduralMeshComponent>(Gun->GetOwner());
        Insert->ComponentTags.Add(TEXT("ArenaHeldInsert"));
        Insert->SetupAttachment(Gun);
        Insert->SetOwnerNoSee(true);
        Insert->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Insert->SetGenerateOverlapEvents(false);
        Insert->SetCanEverAffectNavigation(false);
        BuildReloadInsert(Insert,State,Form);
        Insert->RegisterComponent();
    }
    Insert->SetRelativeTransform(Pose.Insert);
    Insert->SetVisibility(true);
}

struct FArenaViewModel
{
    // Each camera hand follows its own displayed pawn. Cache even a missing
    // package until the outfit or kit changes. Team MIDs can change in place.
    struct FGripBinding
    {
        TWeakObjectPtr<USkeletalMesh> Source;
        bool Bound=false,Tactical=false,Character=false,Mirrored=false;

        static USkeletalMesh* Load(const FString& Path)
        {
            auto* Mesh=!Path.IsEmpty() && FPackageName::DoesPackageExist(Path)?
                LoadObject<USkeletalMesh>(nullptr,*Path):nullptr;
            if(!Mesh) return nullptr;
            for(const FName Bone:FArenaGripBoneCache::BoneNames)
                if(Mesh->GetRefSkeleton().FindBoneIndex(Bone)==INDEX_NONE) return nullptr;
            return Mesh;
        }

        // Returns true when the caller must solve a fresh pose. Keep the
        // original left mesh and mirrored-right fallback for older installs.
        bool Sync(UPoseableMeshComponent* Hand,const USkeletalMeshComponent* Outfit,bool Left,bool UseTactical,
            USkinnedAsset* MirrorFallback=nullptr,bool DualOffhand=false)
        {
            auto* Fabric=Outfit?Outfit->GetMaterial(0):nullptr;
            auto* Skin=Fabric?Outfit->GetSkeletalMeshAsset():nullptr;
            const bool Change=!Bound || Source.IsStale() || Source.Get()!=Skin || Tactical!=UseTactical;
            if(Change){
                Bound=true;
                Source=Skin;
                Tactical=UseTactical;
                auto* Mesh=Load(ArenaView::GripPackage(Skin,Left));
                // Keep the previous sleeve-only roster usable during partial installs.
                const int32 Slots=Mesh?Mesh->GetMaterials().Num():0;
                Character=(Slots==8 || Slots==9) && Mesh->GetMaterials()[7].MaterialSlotName==TEXT("Outfit") &&
                    (Slots==8 || Mesh->GetMaterials()[8].MaterialSlotName==TEXT("Hand"));
                if(!Character){
                    Mesh=Left && Tactical?Load(TEXT("/Game/Rigs/Grip/Tactical158/SK_Glove_L158")):nullptr;
                    if(!Mesh) Mesh=Load(Left?TEXT("/Game/Rigs/Grip/SK_Glove_L"):TEXT("/Game/Rigs/Grip/SK_Glove_R"));
                }
                // A partial install can also lack the stock left hand. Only
                // the mirrored pistol can use a right rig without re-aiming.
                if(!Mesh && DualOffhand) MirrorFallback=Load(TEXT("/Game/Rigs/Grip/SK_Glove_R"));
                Mirrored=!Mesh && MirrorFallback;
                USkinnedAsset* Next=Mesh?Mesh:MirrorFallback;
                Hand->EmptyOverrideMaterials();
                // PoseableMesh initializes RequiredBones on a bone-count
                // change. All roster extracts intentionally have equal counts.
                if(Hand->GetSkinnedAsset() && Hand->GetSkinnedAsset()!=Next)
                    Hand->SetSkinnedAssetAndUpdate(nullptr);
                Hand->SetSkinnedAssetAndUpdate(Next);
                if(Hand->GetSkinnedAsset()) ApplyGripSurface(Hand,Tactical);
            }
            // Both native sections use the exact same live body material,
            // even when a team update replaces only the MID on a held prop.
            if((Character || Mirrored) && Hand->GetMaterialIndex(TEXT("Outfit"))==7){
                if(Hand->GetMaterial(7)!=Fabric) Hand->SetMaterial(7,Fabric);
                if(Hand->GetMaterialIndex(TEXT("Hand"))==8 && Hand->GetMaterial(8)!=Fabric)
                    Hand->SetMaterial(8,Fabric);
            }
            return Change;
        }
    };
    FGripBinding RightBinding,SupportBinding,PrimeBinding;

    // G can be held through firing, reloading or changing slots. This
    // owner-only left hand has a constant grasp independent of recoil.
    TWeakObjectPtr<UPoseableMeshComponent> PrimeHand;
    TWeakObjectPtr<UStaticMeshComponent> PrimeProp;
    TWeakObjectPtr<UMaterialInstanceDynamic> PrimeLight;
    ERelayGrenadeKind PrimeKind=ERelayGrenadeKind::Frag;
    double LastPrimeRelease=-1.;

    double PrimeLower=0.;
    void HidePrime()
    {
        if(auto* Hand=PrimeHand.Get(); Hand && Hand->IsVisible()) Hand->SetVisibility(false,true);
    }

    bool PreparePrime(AArenaRunner* Hero,ERelayGrenadeKind Kind)
    {
        using K=ERelayGrenadeKind;
        struct FPrimeFit {
            K Type;
            const TCHAR* Path;
            FVector Seat;
            double Yaw,Size;
            float Pressure;
            double Ring,Pinky;
        };
        static const FPrimeFit Fits[]={
            {K::Frag,TEXT("/Game/Pickups/Relay/Crew/SM_Crew_Frag"),{.05,1.38,-11.95},44.,.94,.19f,3.5,7.},
            {K::Conc,TEXT("/Game/Pickups/Armory/SM_CrewConc158"),{.03,1.46,-12.1},37.,.96,.08f,9.4,16.9},
            {K::EMP,TEXT("/Game/Pickups/Armory/SM_CrewEMP158"),{.1,1.44,-10.85},62.,1.04,.37f,0.,0.},
            {K::MIRV,TEXT("/Game/Pickups/Armory/SM_CrewMIRV158"),{.17,1.26,-13.22},76.,.778,.38f,.8,4.},
            {K::Napalm,TEXT("/Game/Pickups/Armory/SM_CrewNapalm158"),{.09,1.215,-10.65},39.,1.10,.41f,.35,3.6}
        };
        const FPrimeFit* Fit=nullptr;
        for(const auto& Entry:Fits) if(Entry.Type==Kind){Fit=&Entry;break;}
        if(!Fit) return false;
        auto Mount=[](UPrimitiveComponent* Part,USceneComponent* Root){
            Part->SetupAttachment(Root);
            Part->SetOnlyOwnerSee(true);
            Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetCanEverAffectNavigation(false);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCastShadow(false);
            Part->SetVisibleInRayTracing(false);
            Part->SetAffectDynamicIndirectLighting(false);
            Part->SetLightingChannels(true,false,true);
            Part->SetVisibility(false);
            Part->RegisterComponent();
        };
        if(!PrimeHand.IsValid()){
            auto* Hand=NewObject<UPoseableMeshComponent>(Hero);
            Hand->ComponentTags.Add(TEXT("ArenaPrimeHand"));
            Mount(Hand,Body.Get());
            PrimeHand=Hand;
            PrimeBinding={};
        }
        auto* Hand=PrimeHand.Get();
        const bool Changed=PrimeBinding.Sync(Hand,Hero->GetMesh(),true,false);
        if(!Hand->GetSkinnedAsset()) return false;
        if(!Changed && PrimeKind==Kind && PrimeProp.IsValid() && PrimeLight.IsValid()) return true;
        auto* Mesh=FPackageName::DoesPackageExist(Fit->Path)?LoadObject<UStaticMesh>(nullptr,Fit->Path):nullptr;
        if(!Mesh || Mesh->GetMaterialIndex(TEXT("Ion"))==INDEX_NONE) return false;
        if(!PrimeProp.IsValid()){
            auto* Part=NewObject<UStaticMeshComponent>(Hero);
            Part->ComponentTags.Add(TEXT("ArenaPrimeProp"));
            Mount(Part,Hand);
            PrimeProp=Part;
        }
        PrimeKind=ERelayGrenadeKind::Frag;
        PrimeLight.Reset();
        FArenaGripBoneCache Bones;
        Bones.InitializeFromMesh(Hand);
        // Start with the wide fore-end grasp, then curl around the narrower
        // rounded heel. The cylindrical EMP needs no extra finger rotation.
        if(!ArenaGripPose::ApplyFirstPersonSupportPose(Hand,Bones,ArenaCatalog::EForm::Anchor,
            Fit->Pressure,true)) return false;
        if(Fit->Ring!=0. || Fit->Pinky!=0.){
            for(int32 Slot:{8,11}){
                const FName Name=FArenaGripBoneCache::BoneNames[Slot];
                auto Bone=Hand->GetBoneTransformByName(Name,EBoneSpaces::ComponentSpace);
                const FQuat Curl(FVector::UpVector,FMath::DegreesToRadians(Slot==8?Fit->Ring:Fit->Pinky));
                Bone.SetRotation((Curl*Bone.GetRotation()).GetNormalized());
                Hand->SetBoneTransformByName(Name,Bone,EBoneSpaces::ComponentSpace);
            }
        }
        // Keep the sleeve end outside the widest frame without scaling
        // the palm. The hand mesh is independent of the fore-end FK cache.
        auto Sleeve=Hand->GetBoneTransformByName(TEXT("cuff"),EBoneSpaces::ComponentSpace);
        const auto Palm=Hand->GetBoneTransformByName(TEXT("hand"),EBoneSpaces::ComponentSpace);
        const FVector Joint=Sleeve.InverseTransformPosition(Palm.GetLocation());
        auto Scale=Sleeve.GetScale3D();
        const auto Axis=Joint.GetAbs();
        Scale[Axis.X>=Axis.Y && Axis.X>=Axis.Z?0:Axis.Y>Axis.Z?1:2]*=1.5;
        Sleeve.SetScale3D(Scale);
        Sleeve.AddToTranslation(Palm.GetLocation()-Sleeve.TransformPosition(Joint));
        Hand->SetBoneTransformByName(TEXT("cuff"),Sleeve,EBoneSpaces::ComponentSpace);
        Hand->SetBoneTransformByName(TEXT("hand"),Palm,EBoneSpaces::ComponentSpace);
        Hand->RefreshBoneTransforms();
        const int32 Signal=Hand->GetMaterialIndex(TEXT("Signal"));
        if(Signal!=INDEX_NONE && GripSignal.IsValid()) Hand->SetMaterial(Signal,GripSignal.Get());
        PrimeProp->EmptyOverrideMaterials();
        PrimeProp->SetStaticMesh(Mesh);
        PrimeLight=PrimeProp->CreateDynamicMaterialInstance(PrimeProp->GetMaterialIndex(TEXT("Ion")));
        if(!PrimeLight.IsValid()) return false;
        if(Kind==K::Frag){
            // Mirror both material slots on the live shell through release.
            const int32 Stripe=Mesh->GetMaterialIndex(TEXT("Signal"));
            auto* Band=Stripe==INDEX_NONE?nullptr:PrimeProp->CreateDynamicMaterialInstance(Stripe);
            for(auto* FuseMID:{PrimeLight.Get(),Band}){
                if(!FuseMID) continue;
                FuseMID->SetVectorParameterValue(TEXT("Tint"),FLinearColor(1.f,.64f,.10f));
                FuseMID->SetVectorParameterValue(TEXT("Signal"),RelayBlast::PrimeSignal(Kind,0.f,true));
            }
        }
        PrimeProp->SetRelativeTransform(FTransform(FRotator(0.,Fit->Yaw,0.),Fit->Seat,FVector(Fit->Size)));
        PrimeKind=Kind;
        return true;
    }

    bool DrawPrime(AArenaRunner* Hero,ERelayGrenadeKind Kind,float Age,bool Animate,double Fit,FTransform& Ready)
    {
        if(!(Age>=0.f && Age<4.f) ||
            !Grip.IsValid() || Grip->bHiddenInGame || !PreparePrime(Hero,Kind)) return false;
        const double Rise=Animate?FMath::SmoothStep(0.,.17,double(Age)):1.;
        // Translate the active weapon gently, retaining support for every
        // normal shot, sight and reload transform as well as slot changes.
        PrimeLower=Animate?Rise:0.;
        Ready.AddToTranslation(FVector(0.,0.,-1.25*Fit*PrimeLower));
        const FQuat Wrist=FRotator(13.,36.,-6.).Quaternion();
        const FVector Center(49.,-17.*Fit,(-9.4-25.*(1.-Rise))*Fit);
        const FVector Seat=PrimeProp->GetRelativeLocation();
        const FTransform Camera(Wrist,Center-Wrist.RotateVector(Seat*Fit),FVector(Fit));
        PrimeHand->SetRelativeTransform(Camera.GetRelativeTransform(Ready));
        PrimeLight->SetVectorParameterValue(TEXT("Signal"),RelayBlast::PrimeSignal(Kind,Age,!Animate));
        if(!PrimeHand->IsVisible() || !PrimeProp->IsVisible()) PrimeHand->SetVisibility(true,true);
        return true;
    }

    // Lazily allocate the second camera rig only for a paired Duet.
    TSharedPtr<FArenaViewModel> Offhand;
    bool LastLeft=false, NextLeft=false, bDuetLeft=false;
    void HidePair()
    {
        LastLeft=NextLeft=false;
        if(!Offhand || !Offhand->Body.IsValid() || !Offhand->Body->IsVisible()) return;
        if(auto* Light=MuzzleLight.Get()) Light->SetIntensity(0.f);
        Offhand->Body->SetVisibility(false,true);
        Offhand->Mechanism.Advance(0.f,0.,false);
        Offhand->Handling={};
        Offhand->Motion={};
    }
    ArenaView::FMechanism Mechanism;
    const TCHAR* CollectorPath=nullptr;
    uint32 SeenShot=0;
    uint32 SeenSwift=0, SeenHeat=0;
    float SwiftFlash=0.f;
    uint64 CycleFrame=MAX_uint64;
    float PreviousFlash=0;
    double SeenBlade=-1.;
    FArenaCasings Casings;
    FArenaBarrelSmoke Smoke;
    uint64 ShotFrame=MAX_uint64;
    void ClearShotEffects()
    {
        Casings.Clear();
        Smoke.Clear();
    }
    ArenaView::FWeaponHandling Handling;
    TWeakObjectPtr<UProceduralMeshComponent> Body,Ring,Core;
    TWeakObjectPtr<UPointLightComponent> MuzzleLight;
    TWeakObjectPtr<UStaticMeshComponent> Collector,LanceArm;
    TWeakObjectPtr<USkeletalMesh> ArmSource;

    void SyncArm(AArenaRunner* Subject)
    {
        auto* Arm=LanceArm.Get();
        if(!Arm) return;
        const auto* Outfit=Subject->GetMesh();
        auto* Skin=Outfit?Outfit->GetSkeletalMeshAsset():nullptr;
        if(ArmSource.Get()!=Skin || ArmSource.IsStale()){
            ArmSource=Skin;
            const FString Path=ArenaView::ArmPackage(Skin);
            auto* Part=!Path.IsEmpty() && FPackageName::DoesPackageExist(Path)?LoadObject<UStaticMesh>(nullptr,*Path):nullptr;
            // Don't display the previous character during replication or on
            // an unsupported rig. Leave the weapon itself fully operational.
            Arm->EmptyOverrideMaterials();
            Arm->SetStaticMesh(Part);
            if(!Part && !Path.IsEmpty()) UE_LOG(LogTemp,Warning,TEXT("Missing character forearm %s"),*Path);
        }
        // A team change can replace the MID without changing the rig.
        if(Arm->GetStaticMesh() && Outfit && Arm->GetMaterial(0)!=Outfit->GetMaterial(0))
            Arm->SetMaterial(0,Outfit->GetMaterial(0));
    }
    TWeakObjectPtr<UPoseableMeshComponent> Grip;
    TWeakObjectPtr<UMaterialInstanceDynamic> GripSignal;
    bool bTacticalGrip=false;
    FArenaGripBoneCache GripBones;
    FTransform ClosedIndex=FTransform::Identity;
    int32 LastGripTeam=-2;
    ArenaView::EForm LastGripForm=ArenaView::EForm::Count;
    float LastGripStamp=-1.f;
    double LastPressure=0.;
    ArenaView::EForm LastFittedGrip=ArenaView::EForm::Count;
    FVector BarrelTip=FVector::ZeroVector;

    static bool TacticalGlove(ArenaView::EForm Item)
    {
        using ArenaView::EForm;
        return Item==EForm::Spark || Item==EForm::Wave || Item==EForm::SaltPrism ||
            Item==EForm::Fold || Item==EForm::Skip || Item==EForm::Chime ||
            Item==EForm::Reach || Item==EForm::M4A1S || Item==EForm::Veil || Item==EForm::Deagle || Item==EForm::Knot;
    }

    static void ApplyGripSurface(UPoseableMeshComponent* Hand,bool Tactical)
    {
        // Bind a complete kit on equip. Keep the mesh defaults if a slot or package is missing.
        static constexpr const TCHAR* Labels[]={TEXT("Woven"),TEXT("Rubber"),TEXT("Leather"),
            TEXT("Ceramic"),TEXT("Binding"),TEXT("Titanium"),TEXT("Signal")};
        UMaterialInterface* Surfaces[UE_ARRAY_COUNT(Labels)];
        int32 Slots[UE_ARRAY_COUNT(Labels)];
        for(int32 i=0;i<UE_ARRAY_COUNT(Labels);++i){
            const FString Path=FString::Printf(TEXT("/Game/Rigs/Grip/Surface158/MI_Grip158_%s_%s"),
                Tactical?TEXT("Tactical"):TEXT("Field"),Labels[i]);
            Slots[i]=Hand->GetMaterialIndex(FName(Labels[i]));
            Surfaces[i]=LoadObject<UMaterialInterface>(nullptr,*Path);
            if(Slots[i]==INDEX_NONE || !Surfaces[i]){
                UE_LOG(LogTemp,Warning,TEXT("GRIP surface unavailable %s on %s"),*Path,*GetNameSafe(Hand->GetSkinnedAsset()));
                return;
            }
        }
        for(int32 i=0;i<UE_ARRAY_COUNT(Labels);++i) Hand->SetMaterial(Slots[i],Surfaces[i]);
    }

    void SyncGrip(AArenaRunner* Hero)
    {
        if(!Grip.IsValid()) return;
        // The hidden Lance glove stays stock. Its visible arm is handled by SyncArm.
        const auto* Outfit=Form==ArenaView::EForm::Sleeve?nullptr:Hero->GetMesh();
        const bool Tactical=TacticalGlove(Form) && !Hero->IsA<ARelayRunner>();
        if(!RightBinding.Sync(Grip.Get(),Outfit,bDuetLeft,Tactical,nullptr,bDuetLeft)) return;
        // The pistol mount reflects the entire weapon. Cancel that reflection
        // only on the already left-handed mesh. Its sibling slide stays mirrored.
        if(bDuetLeft){
            Grip->ComponentTags.AddUnique(TEXT("ArenaDuetOffhand"));
            Grip->SetRelativeScale3D(FVector(1.,RightBinding.Mirrored?1.:-1.,1.));
        }
        bTacticalGrip=Tactical;
        GripBones.InitializeFromMesh(Grip.Get());
        ClosedIndex=GripBones.bValid[3]?GripBones.RefCS[3]:FTransform::Identity;
        LastPressure=-1.;
        LastGripStamp=-1.f;
        const int32 Signal=Grip->GetMaterialIndex(TEXT("Signal"));
        GripSignal=Signal==INDEX_NONE?nullptr:Grip->CreateDynamicMaterialInstance(Signal);
        LastGripTeam=-2;
        LastGripForm=ArenaView::EForm::Count;
        if(PrimeHand.IsValid() && GripSignal.IsValid()){
            const int32 PrimeSlot=PrimeHand->GetMaterialIndex(TEXT("Signal"));
            if(PrimeSlot!=INDEX_NONE) PrimeHand->SetMaterial(PrimeSlot,GripSignal.Get());
        }
    }

    void UpdateGrip(float Flash,bool Stable,bool Reduced)
    {
        UpdateGrip(Flash,1.f,0.f,0.f,0.f,Stable,Reduced,-1,false);
    }

    void UpdateGrip(float Flash,float Reveal,float Run,float Stride,float Air,bool Stable,bool Reduced,int32 Team,bool bAlignToWeapon=true)
    {
        if(!Grip.IsValid() || Grip->bHiddenInGame || !Grip->GetSkinnedAsset()) return;
        if(!GripBones.bInitialized) GripBones.InitializeFromMesh(Grip.Get());
        if(GripSignal.IsValid() && (LastGripTeam!=Team || LastGripForm!=Form)){
            using ArenaView::EForm;
            LastGripTeam=Team;
            LastGripForm=Form;
            // Mute the bright sci-fi wristwatch/LED signal bars on Modern Strike firearms
            // so realistic walnut/steel CS guns aren't flanked by glowing neon bracelets.
            if(bTacticalGrip){
                const FLinearColor TacticalMatte(.055f,.062f,.068f,1.f);
                GripSignal->SetVectorParameterValue(TEXT("Tint"),TacticalMatte);
                GripSignal->SetVectorParameterValue(TEXT("Signal"),FLinearColor::Black);
                GripSignal->SetScalarParameterValue(TEXT("Glow"),0.f);
            }else{
                const FLinearColor TeamSig=ArenaGripPose::TeamSignalColor(Team,LightColor);
                GripSignal->SetVectorParameterValue(TEXT("Tint"),TeamSig);
                GripSignal->SetVectorParameterValue(TEXT("Signal"),TeamSig*1.35f);
                GripSignal->SetScalarParameterValue(TEXT("Glow"),1.0f);
            }
        }
        FArenaGripInputs Inputs;
        // Fit both deep grips locally while preserving their world poses.
        Inputs.bFold=bAlignToWeapon && Form==ArenaCatalog::EForm::Fold;
        Inputs.bVault=bAlignToWeapon && Form==ArenaCatalog::EForm::Vault;
        Inputs.bDuetLeft=bDuetLeft && !RightBinding.Mirrored;
        Inputs.bPulse=bAlignToWeapon && Form==ArenaCatalog::EForm::Pulse;
        Inputs.bFlux=bAlignToWeapon && Form==ArenaCatalog::EForm::Flux;
        Inputs.bAnchor=bAlignToWeapon && Form==ArenaCatalog::EForm::Anchor;
        Inputs.bTranslocator=bAlignToWeapon && Form==ArenaCatalog::EForm::Translocator;
        Inputs.bHammer=bAlignToWeapon && Form==ArenaCatalog::EForm::ImpactHammer;
        Inputs.bMinigun=bAlignToWeapon && Form==ArenaCatalog::EForm::Minigun;
        Inputs.bChorus=bAlignToWeapon && Form==ArenaCatalog::EForm::Chorus;
        Inputs.bGlacier=bAlignToWeapon && Form==ArenaCatalog::EForm::Beam;
        Inputs.bVortex=bAlignToWeapon && Form==ArenaCatalog::EForm::Vortex;
        Inputs.bVeil=bAlignToWeapon && Form==ArenaCatalog::EForm::Veil;
        Inputs.bSaltDeagle=bAlignToWeapon && Form==ArenaCatalog::EForm::Deagle;
        const bool bInjector=bAlignToWeapon && ArenaView::IsInjector(CollectorPath);
        const bool bFieldGrip=bAlignToWeapon && (Form==ArenaCatalog::EForm::Courier ||
            (Form==ArenaCatalog::EForm::Mender && !bInjector));
        Inputs.bCloseGrip=bFieldGrip || (bAlignToWeapon && (Form==ArenaCatalog::EForm::Surge || Form==ArenaCatalog::EForm::Anchor || Form==ArenaCatalog::EForm::Kite ||
            Form==ArenaCatalog::EForm::Incendiary || Form==ArenaCatalog::EForm::Frost ||
            Form==ArenaCatalog::EForm::Flamethrower || Form==ArenaCatalog::EForm::Skip || Form==ArenaCatalog::EForm::Reach || Form==ArenaCatalog::EForm::M4A1S));
        Inputs.bDeagle=bInjector || (bAlignToWeapon &&
            (Form==ArenaCatalog::EForm::Deagle || Form==ArenaCatalog::EForm::RailPistol ||
             Form==ArenaCatalog::EForm::Tranquilizer));
        Inputs.bChime=Inputs.bCloseGrip || Inputs.bFold || Inputs.bDeagle || (bAlignToWeapon && Form==ArenaCatalog::EForm::Chime);
        Inputs.Style=(Form==ArenaCatalog::EForm::Wisp || Inputs.bChime)?
            EArenaGripStyle::HeavyLauncher:ArenaGripPose::Classify(Form);
        Inputs.RootOffset=(bAlignToWeapon && Collector.IsValid() && Collector->GetStaticMesh())
            ? ArenaGripPose::FirstPersonGloveOffset(Collector->GetStaticMesh(),Form)
            : FVector::ZeroVector;
        if(bInjector) Inputs.RootOffset={1.587,-1.342,7.78};
        else if(bFieldGrip) Inputs.RootOffset={1.15,-1.342,7.28};
        Inputs.bKnot=bAlignToWeapon && Form==ArenaCatalog::EForm::Knot;
        Inputs.bWrench=bAlignToWeapon && Form==ArenaCatalog::EForm::Wrench;
        Inputs.bInjector=bInjector;
        Inputs.Flash=Flash;
        Inputs.Reveal=Reveal;
        Inputs.Run=Run;
        Inputs.Stride=Stride;
        Inputs.Air=Air;
        Inputs.bStable=Stable;
        Inputs.bReduced=Reduced;
        // Keep the fitted wrist on the housing through jumps and equip motion.
        const bool Fitted=Inputs.bVortex || Inputs.bPulse || Inputs.bGlacier || Inputs.bFlux || Inputs.bChorus || Inputs.bMinigun || Inputs.bHammer || Inputs.bTranslocator;
        const auto FitForm=Fitted?Form:ArenaView::EForm::Count;
        if(Inputs.bKnot || Inputs.bWrench || Inputs.bVault || Fitted || Inputs.bChime || Form==ArenaCatalog::EForm::Flux || Form==ArenaCatalog::EForm::Translocator ||
           Form==ArenaCatalog::EForm::Chorus || Form==ArenaCatalog::EForm::Wisp || Form==ArenaCatalog::EForm::Weaver ||
           Form==ArenaCatalog::EForm::Veil || Form==ArenaCatalog::EForm::Duet || Form==ArenaCatalog::EForm::Minigun){
            Inputs.Run=Inputs.Air=0.f;
            Inputs.Reveal=1.f;
        }
        const float Stamp=Stable?(float(Inputs.Style)*100.f+float(Inputs.RootOffset.Z)*19.f+float(Inputs.RootOffset.X)*11.f)
            :(float(Inputs.Style)*100.f+float(Inputs.RootOffset.Z)*19.f+float(Inputs.RootOffset.X)*11.f+Flash*37.f+Reveal*13.f+Run*7.f+Stride*3.f+Air*5.f+(Reduced?0.5f:0.f));
        const double Pressure=Inputs.bVault?.75+.25*Handling.Pressure:
            Handling.Pressure*(Inputs.bGlacier?.15:1.);
        if(FitForm==LastFittedGrip && FMath::IsNearlyEqual(Stamp,LastGripStamp,1e-4f) && LastPressure==Pressure) return;
        const bool bRebound=LastPressure<0.;
        LastGripStamp=Stamp;
        LastPressure=Pressure;
        if(!ArenaGripPose::ApplyFirstPersonPose(Grip.Get(),GripBones,Inputs)) return;
        // A cold swap can follow the component tick. Commit the new grip
        // before this frame is skinned, including at zero trigger pressure.
        const bool bCommitGrip=Fitted || Form==ArenaCatalog::EForm::Duet ||
            LastFittedGrip!=ArenaView::EForm::Count || bRebound;
        LastFittedGrip=FitForm;
        ON_SCOPE_EXIT { if(bCommitGrip) Grip->RefreshBoneTransforms(); };
        if(Pressure<=0.) return;
        // Curl only the three gripping fingers from the freshly solved FK.
        // Keep the palm and trigger finger locked to the measured grip.
        for(const int32 Slot:{5,8,11}){
            if(!GripBones.bValid[Slot]) continue;
            const FName Finger=FArenaGripBoneCache::BoneNames[Slot];
            auto Bone=Grip->GetBoneTransformByName(Finger,EBoneSpaces::ComponentSpace);
            const double Degrees=Slot==5?-2.:Slot==8?-2.6:-3.;
            const FQuat Curl(FVector::UpVector,FMath::DegreesToRadians((Inputs.bDuetLeft?-Degrees:Degrees)*Pressure));
            Bone.SetRotation((Curl*Bone.GetRotation()).GetNormalized());
            Grip->SetBoneTransformByName(Finger,Bone,EBoneSpaces::ComponentSpace);
        }
    }
    TWeakObjectPtr<UMaterialInstanceDynamic> Charge,Trim,Gauge;
    FLinearColor ReadyTint=FLinearColor::White;
    FLinearColor LightColor=FLinearColor::White;
    static_assert(uint32(ArenaCatalog::EForm::Count)<=64);
    uint64 LoggedForms=0;
    ArenaView::EForm Form=ArenaView::EForm::Pulse;
    ArenaView::FViewMotion Motion;

    // Only the viewed pawn needs a feed prop and support glove. These are
    // allocated lazily and reused across shots, shells and changed kits.
    TWeakObjectPtr<UProceduralMeshComponent> Insert;
    TWeakObjectPtr<UPoseableMeshComponent> Support;
    FArenaGripBoneCache SupportBones;
    bool bSupportIsLeft=false;
    bool bTacticalSupport=false;
    ArenaView::EForm InsertForm=ArenaView::EForm::Count;
    ArenaView::EForm SupportForm=ArenaView::EForm::Count;
    float LastSupportPressure=-1.f;
    float LastReloadGrip=0.f,LastHook=0.f,LastBelt=0.f,LastLift=0.f;
    double LastCuffPhase=-1.,LastCuffWidth=0.;
    bool bSupportInjector=false;
    double ShellDeadline=-1.;
    bool bChainingShells=false;

    void DrawReload(AArenaRunner* Hero,const AArenaState* State,const ArenaView::FReloadPose& Pose,const FTransform& Parent,float Release,double Phase,double Aspect)
    {
        using namespace ArenaView;
        const bool Show=Pose.bSupport && Grip.IsValid() && !Grip->bHiddenInGame && Grip->GetSkinnedAsset();
        PoseMagazine(Body.Get(),Show?Pose:FReloadPose{});
        if(Insert.IsValid() && !(Show && Pose.bInsert && Form==EForm::Fold)) Insert->SetVisibility(false);
        if(!Show){
            if(Support.IsValid()) Support->SetVisibility(false);
            return;
        }
        auto Mount=[this](UPrimitiveComponent* Part){
            Part->SetupAttachment(Body.Get());
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
            Part->SetOnlyOwnerSee(true);
            Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
            Part->SetCastShadow(false);
            Part->SetVisibleInRayTracing(false);
            Part->SetAffectDynamicIndirectLighting(false);
            Part->SetLightingChannels(true,false,true);
            Part->SetVisibility(false);
            Part->RegisterComponent();
        };
        if(!Support.IsValid()){
            auto* Hand=NewObject<UPoseableMeshComponent>(Hero);
            Hand->ComponentTags.Add(TEXT("ArenaSupportGrip"));
            Mount(Hand);
            Support=Hand;
            SupportBinding={};
        }
        const bool Rebound=SupportBinding.Sync(Support.Get(),Hero->GetMesh(),true,bTacticalGrip,Grip->GetSkinnedAsset());
        if(Rebound){
            bSupportIsLeft=!SupportBinding.Mirrored;
            bTacticalSupport=bTacticalGrip;
            SupportBones.InitializeFromMesh(Support.Get());
            SupportForm=EForm::Count;
            LastSupportPressure=-1.f;
        }
        const bool bInjector=ArenaView::IsInjector(CollectorPath);
        const bool bDeepPad=Form==EForm::Frost || Form==EForm::Surge || Form==EForm::Flamethrower || Form==EForm::Incendiary ||
            Form==EForm::Courier || Form==EForm::Anchor || Form==EForm::Kite || (Form==EForm::Mender && !bInjector);
        const bool Sidearm=bSupportIsLeft && (Form==EForm::Veil || Form==EForm::Deagle);
        const float Overhand=Sidearm?float(FMath::SmoothStep(.643,.698,Phase)-FMath::SmoothStep(.909,.944,Phase)):0.f;
        // The forward post already fills the closed glove at rest. Limit
        // the extra finger curl under load without damping weapon recoil.
        const double Braced=(Form==EForm::Chorus || Form==EForm::Minigun || Form==EForm::ImpactHammer)?.08*Handling.Pressure:
            (Form==EForm::Beam || Form==EForm::Pulse)?.15*Handling.Pressure:Handling.Pressure;
        const float CurPressure=float(Braced)*(1.f-Overhand)*(Form==EForm::Vortex?.08f:1.f);
        const FArenaGripBoneCache& ActiveSupBones=SupportBones.bInitialized?SupportBones:GripBones;
        const bool Compact=bSupportIsLeft && (Form==EForm::Skip || Form==EForm::Reach || Form==EForm::M4A1S || Form==EForm::Chime);
        const double T=Compact && Release>0.f?Phase:0.;
        auto Blend=[T](double A,double B){return FMath::SmoothStep(A,B,T);};
        // The support palm arrives at .16. Leave the fingers open until the
        // magazine is between them, and relax them as the hand leaves the tab.
        const float ReloadGrip=Sidearm?Overhand:float(Blend(.087,.158)-Blend(.879,.947));
        const float Hook=float(Blend(.674,.717)-Blend(.875,.905));
        const float Belt=float(Blend(.18,.332)-Blend(.408,.59));
        // Start the sleeve turn before the fingers close on the magazine.
        const float Lift=float(Blend(.055,.16)-Blend(.88,.95));
        const double Extra=Compact?FMath::Clamp(Aspect*(9./16.)-1.,0.,1.):
            Form==EForm::Pulse?FMath::Clamp((1.-Aspect*9./16.)/.12,0.,1.):0.;
        // Supinated palm-cup & diagonal bottom-left forearm orientation per weapon grip family.
        // Looking down +X, Roll ~ -108..-122 puts the palm UP cradling the underside of the forend,
        // the thumb low/horizontal along the -Y rail, and the cuff underside hidden below the wrist;
        // Pitch ~ +30..+40 tilts the forearm back toward the shooter instead of straight vertically.
        FVector PalmRef(-1.0,0.4,-13.0);
        FRotator BaseWrist(30.-1.4*Handling.Pressure,26.,-90.+2.6*Handling.Pressure);
        switch(Form){
        case EForm::Wave:
            PalmRef={-0.6,0.5,-12.2};
            BaseWrist={32.-1.4*Handling.Pressure,28.,-92.+2.4*Handling.Pressure};
            break;
        case EForm::SaltPrism:
            PalmRef={-0.8,0.6,-12.5};
            BaseWrist={30.-1.2*Handling.Pressure,26.,-94.+2.2*Handling.Pressure};
            break;
        case EForm::Deagle: case EForm::Veil:
        case EForm::M4A1S: case EForm::Reach: case EForm::Fold: case EForm::Skip: case EForm::Chime:
            PalmRef={0.,0.,-12.6};
            BaseWrist={.342-1.4*Handling.Pressure,71.841,-61.859+2.4*Handling.Pressure};
            break;
        case EForm::Vault:
            // Keep the glove seated on the vertical post through the collar stroke.
            PalmRef={-.8,.5,-12.6};
            BaseWrist={4.65-.31*Handling.Pressure,11.55+.03*Handling.Pressure,-33.6-.09*Handling.Pressure};
            break;
        case EForm::Vortex: case EForm::ImpactHammer:
            PalmRef={-.8,.5,-12.6};
            BaseWrist={5.74-1.4*CurPressure,11.55+.03*CurPressure,-33.29-.4*CurPressure};
            break;
        case EForm::Warden: case EForm::Weaver:
            PalmRef={-.8,.5,-12.6};
            BaseWrist={5.74-1.4*Handling.Pressure,11.55+.03*Handling.Pressure,-33.29-.4*Handling.Pressure};
            break;
        case EForm::Comet: case EForm::Prism:
            PalmRef=Form==EForm::Comet?FVector(-2.6773,1.8451,-14.4203):FVector(-2.95,.35,-13.92);
            BaseWrist={-5.-1.2*Handling.Pressure,31.,-80.+2.4*Handling.Pressure};
            break;
        case EForm::Wisp:
            PalmRef={0.,0.,-12.6};
            BaseWrist={-25.5-1.4*Handling.Pressure,26.31,-75.+2.4*Handling.Pressure};
            break;
        case EForm::Beam:
        case EForm::Bloom:
        case EForm::Crown: case EForm::Anchor:
        case EForm::Flamethrower: case EForm::Incendiary:
            PalmRef={-0.8,0.8,-13.0};
            BaseWrist={34.-1.2*Braced,22.,-96.+2.4*Braced};
            break;
        case EForm::Chorus: case EForm::Minigun:
            // The fixed Chorus ribs leave only a small amount of squeeze
            // during recovery. Keep full recoil on the weapon itself.
            PalmRef={0.,0.,-12.6};
            BaseWrist={-17.24-1.4*Braced,18.65,-77.2+2.4*Braced};
            break;
        case EForm::Needle: case EForm::Nexus:
        case EForm::Pulse: case EForm::Tide:
        case EForm::Nova: case EForm::Loop: case EForm::Frost:
        case EForm::Surge: case EForm::Courier: case EForm::Mender: case EForm::Kite:
            PalmRef={-0.8,0.5,-12.6};
            BaseWrist={30.-1.4*Braced,26.,-90.+2.4*Braced};
            break;
        case EForm::Arc:
            PalmRef={-.8,.5,-12.6};
            BaseWrist={8.-1.4*Handling.Pressure,18.,-32.-.4*Handling.Pressure};
            break;
        case EForm::Eclipse:
            PalmRef={.74,-1.32,-8.08};
            BaseWrist={30.-1.4*Handling.Pressure,23.5,-54.+2.4*Handling.Pressure};
            break;
        default: break;
        }
        if(bInjector || bDeepPad){
            PalmRef={0.,0.,-12.6};
            BaseWrist={.342-1.4*Handling.Pressure,71.841,-61.859+2.4*Handling.Pressure};
        }
        // Keep both fitted palms on their pads while the collars turn and the stocks recoil.
        const FQuat Reference=Form==EForm::ImpactHammer?FRotator(-1.08,-18.,-2.53).Quaternion():
            (Form==EForm::Chorus || Form==EForm::Minigun)?FRotator(.2,-20.,-14.).Quaternion():
            (bInjector || bDeepPad || Form==EForm::Veil || Form==EForm::Deagle || Form==EForm::M4A1S || Form==EForm::Reach || Form==EForm::Chime || Form==EForm::Skip || Form==EForm::Fold)?FRotator(-3.15,-15.,-10.).Quaternion():
            Form==EForm::Pulse?FRotator(.05,-15.,-6.).Quaternion():
            Form==EForm::Beam?FRotator(-1.35,-5.25,-6.).Quaternion():
            Form==EForm::Eclipse?FRotator(1.,-27.,-24.).Quaternion():
            (Form==EForm::Wisp || Form==EForm::Vault || Form==EForm::Vortex || Form==EForm::Warden || Form==EForm::Weaver)?FRotator(-1.4,-18.,-2.).Quaternion():Parent.GetRotation();
        FQuat Wrist=Reference.Inverse()*BaseWrist.Quaternion();
        // Wrap the support hand around the forward post. Keep this pose
        // in weapon space through the equip swing and all three indexes.
        if(Form==EForm::Vortex){
            Wrist=FQuat(FVector::UpVector,FMath::DegreesToRadians(9.60677))*
                FQuat(FVector::RightVector,FMath::DegreesToRadians(19.23388))*
                FQuat(FVector::ForwardVector,FMath::DegreesToRadians(-4.7545))*Wrist;
        }
        FVector PalmTarget=Pose.Palm;
        const auto SeatRotation=[](double X,double Y,double Z){
            return FQuat(FVector::UpVector,FMath::DegreesToRadians(Z))*
                   FQuat(FVector::RightVector,FMath::DegreesToRadians(Y))*
                   FQuat(FVector::ForwardVector,FMath::DegreesToRadians(X));
        };
        if(bSupportIsLeft && Form==EForm::Minigun){
            // Bring the fingers over the far edge of the rubber saddle.
            Wrist=SeatRotation(-1.803,-4.519,37.036)*Wrist;
        }
        if(bSupportIsLeft && Form==EForm::Chorus){
            // Cradle the rubber pad across the palm below the rotating collar.
            Wrist=SeatRotation(.584,-.509,37.017)*Wrist;
        }
        if(bSupportIsLeft && (Form==EForm::Pulse || Form==EForm::Beam)){
            // Cup the underside without pushing the palm through the forend.
            const bool Carbine=Form==EForm::Pulse;
            const FQuat Seat=Carbine?SeatRotation(-22.26,47.475,31.02):SeatRotation(-.050198,49.2977,62.9495);
            Wrist=Seat*Wrist;
        }
        if(Form==EForm::Vault){
            // Frame.Support already contains the rotated palm center.
            Wrist=FQuat(FVector::UpVector,FMath::DegreesToRadians(-36.))*Wrist;
        }
        if(Form==EForm::Veil || Form==EForm::Deagle){
            // Meet the heel from below. Turn the wrist outside the firing
            // hand before following the slide along FMechanism's rack path.
            const bool Veil=Form==EForm::Veil;
            auto Ramp=[Phase](double A,double B){return FMath::SmoothStep(A,B,Phase);};
            const double Rack=Ramp(.725,.795)-Ramp(.81,.895);
            const double Rise=Ramp(.672,.702),Fall=Ramp(.917,.945);
            const double Across=Ramp(.692,.718)-Ramp(.902,.925);
            const double Close=Ramp(.708,.725)-Ramp(.888,.903);
            const FVector Stowed(2.,-17.,-35.),Outside(1.,-17.,-16.);
            const FVector Heel(-.4,-2.,(Veil?-17.5:-17.84)+.40*Handling.Pressure);
            const FVector Seat=Pose.Insert.TransformPosition(Heel);
            const double Height=Veil?1.32:3.03;
            const FVector Slide(9.5-(Veil?2.6:3.6)*Rack,-2.18,Height);
            PalmTarget=FMath::Lerp(Stowed,Seat,Ramp(.025,.16));
            PalmTarget=FMath::Lerp(PalmTarget,Outside,Ramp(.64,.673));
            // Lift above the crown before crossing. Drop the thumb and
            // finger pads onto opposite slide flats for the actual stroke.
            PalmTarget=FMath::Lerp(PalmTarget,FVector(8.,-17.,Height+9.),Rise*(1.-Fall));
            PalmTarget=FMath::Lerp(PalmTarget,Slide+FVector(0.,0.,9.*(1.-Close)),Across);
            PalmTarget=FMath::Lerp(PalmTarget,Stowed,Ramp(.938,.955));
            BaseWrist={.342-1.4*CurPressure,71.841,-61.859+2.4*CurPressure};
            const FQuat Turn=FRotator(-29.5,0.,130.6).Quaternion()*FRotator(0.,-177.5,0.).Quaternion();
            Wrist=FQuat::Slerp(FQuat::Identity,Turn,double(Overhand))*Pose.Insert.GetRotation()*
                FRotator(0.,0.,-52.).Quaternion()*Reference.Inverse()*BaseWrist.Quaternion();
        }
        if(Compact && ReloadGrip>0.f) Wrist=FRotator(-5.*ReloadGrip,0.,11.*Hook).Quaternion()*Wrist;
        if((Form==EForm::M4A1S || Form==EForm::Reach || Form==EForm::Chime || Form==EForm::Skip) && Pose.bSplit) Wrist=Pose.Insert.GetRotation()*Wrist;
        if(Compact && Hook>0.f) Wrist=FRotator(99.*Hook,-12.*Hook,Hook).Quaternion()*Wrist;
        if(Form==EForm::Fold && Release>0.f)
            Wrist=FQuat::Slerp(FQuat::Identity,Pose.Insert.GetRotation(),Release)*Wrist;
        // True unmirrored SK_Glove_L uses positive scale (no negative-Y flip!).
        const FVector HandScale=bSupportIsLeft?FVector::OneVector:FVector(1,-1,1);
        const FVector Mirror(1,-1,1);
        const FTransform HandTransform(Wrist,PalmTarget-Wrist.RotateVector(PalmRef*Mirror),HandScale);
        if(SupportForm!=Form || bSupportInjector!=bInjector || LastReloadGrip!=ReloadGrip || LastHook!=Hook || LastBelt!=Belt || LastLift!=Lift ||
           Sidearm || LastCuffPhase!=T || LastCuffWidth!=Extra ||
           !FMath::IsNearlyEqual(CurPressure,LastSupportPressure,ReloadGrip>0.f?.0001f:.02f)){
            SupportForm=Form;
            bSupportInjector=bInjector;
            LastSupportPressure=CurPressure;
            LastReloadGrip=ReloadGrip;
            LastHook=Hook;
            LastBelt=Belt;
            LastLift=Lift;
            LastCuffPhase=T;
            LastCuffWidth=Extra;
            ArenaGripPose::ApplyFirstPersonSupportPose(Support.Get(),ActiveSupBones,Form,CurPressure,bSupportIsLeft,bInjector,ReloadGrip,Hook);
            // Moderate forearm sleeve reach along the bone axis so the wrist exits the
            // lower viewport cleanly without distorting fingers or creating a floating stump.
            if(ActiveSupBones.bValid[0] && ActiveSupBones.bValid[1]){
                FTransform Sleeve=Support->GetBoneTransformByName(TEXT("cuff"),EBoneSpaces::ComponentSpace);
                const auto Palm=Support->GetBoneTransformByName(TEXT("hand"),EBoneSpaces::ComponentSpace);
                const FVector Joint=Sleeve.InverseTransformPosition(Palm.GetLocation());
                FVector Scale=Sleeve.GetScale3D();
                const FVector Axis=Joint.GetAbs();
                double Length=bInjector?3.65:(Form==EForm::Veil || Form==EForm::Deagle)?2.15:Form==EForm::Reach?2.29:
                    Form==EForm::Fold?3.9:Form==EForm::Weaver?2.25:Form==EForm::Wisp?1.95:
                    (Form==EForm::Chime || Form==EForm::Skip)?1.75:1.32;
                if(Form==EForm::Courier && bSupportIsLeft){
                    // Let the elbow drop while keeping the same hand pivot on the pad.
                    const FQuat Down=SeatRotation(8.,-4.,0.);
                    Sleeve.SetRotation((Wrist.Inverse()*Down*Wrist*Sleeve.GetRotation()).GetNormalized());
                }
                if(Form==EForm::Minigun && bSupportIsLeft){
                    // Drop the elbow below the lens without moving the grip.
                    // Keep the open end of the selected outfit out of view.
                    const FQuat Down=SeatRotation(12.,-8.,0.);
                    Sleeve.SetRotation((Wrist.Inverse()*Down*Wrist*Sleeve.GetRotation()).GetNormalized());
                    Length=1.68;
                }
                if(Form==EForm::Pulse && bSupportIsLeft){
                    Length+=.28*Extra;
                    const FQuat Down=SeatRotation(45.,-23.,-36.);
                    Sleeve.SetRotation((Wrist.Inverse()*Down*Wrist*Sleeve.GetRotation()).GetNormalized());
                }
                if((Form==EForm::Vault || Form==EForm::Beam) && bSupportIsLeft && !Joint.IsNearlyZero()){
                    // Lead the sleeve down toward the left elbow while
                    // keeping the hand fixed on the post.
                    const FVector Rest=Sleeve.TransformVector(-Joint).GetSafeNormal();
                    const FVector Down=Wrist.UnrotateVector(FVector(-6.,-5.,-11.).GetSafeNormal());
                    Sleeve.SetRotation((FQuat::FindBetweenNormals(Rest,Down)*Sleeve.GetRotation()).GetNormalized());
                    Length=1.55;
                }
                if((Form==EForm::Fold || bInjector) && bSupportIsLeft){
                    // The pump and Injector lunge both expose the sleeve hem.
                    // Bend in the rest frame with wrist and fingers fixed.
                    const FQuat Base=Reference.Inverse()*BaseWrist.Quaternion();
                    const FQuat Down(FVector::ForwardVector,FMath::DegreesToRadians(bInjector?16.:38.));
                    Sleeve.SetRotation((Base.Inverse()*Down*Base*Sleeve.GetRotation()).GetNormalized());
                }
                if(Sidearm && !Joint.IsNearlyZero()){
                    const FTransform InView=HandTransform*Parent;
                    const FVector Here=InView.TransformPosition(Palm.GetLocation());
                    const FVector Below(43.,FMath::Min(-37.,Here.Y-17.),FMath::Min(-30.,Here.Z-8.));
                    const FVector Left(49.,-49.*(.424*FMath::Max(Aspect,16./9.)+.19),-12.);
                    const FVector Exit=FMath::Lerp(Below,OverhandExit(Left,Aspect),PistolLift(Phase));
                    const FVector Goal=InView.InverseTransformPosition(Exit)-Palm.GetLocation();
                    const FVector Rest=Sleeve.TransformVector(-Joint).GetSafeNormal();
                    Sleeve.SetRotation((FQuat::FindBetweenNormals(Rest,Goal.GetSafeNormal())*Sleeve.GetRotation()).GetNormalized());
                    Length=.82*Goal.Size()/Joint.Size();
                }
                if(Compact || (bDeepPad && bSupportIsLeft)){
                    const bool Quiet=Form==EForm::M4A1S || bDeepPad;
                    const bool Long=Form==EForm::Reach;
                    const double Idle=Quiet?4.:Long?3.26:Form==EForm::Skip?3.07:3.1;
                    // Follow the wrist up toward the side tab. Driving the
                    // forearm toward the floor here folds it across the palm.
                    const double Raise=Blend(.054,.14)-Blend(.895,.952);
                    const double Turn=Blend(.637,.725)-Blend(.854,.914);
                    const double ReachOut=Blend(.59,.662)-Blend(.88,.922);
                    const double Grasp=Blend(.675,.730)-Blend(.826,.863);
                    const bool Short=Form==EForm::Chime || Form==EForm::Skip;
                    const double SeatAngle=32.+(Short?36.:22.)*FMath::Min(1.,3.6*Extra);
                    const double PullAngle=Quiet?13.:Long?9.:23.;
                    const double SeatSteer=Quiet || Long?3.:Form==EForm::Chime?26.5:17.;
                    const double PullSteer=Quiet?16.:Long?19.:Form==EForm::Chime?34.:30.;
                    const double Sweep=4.*Hook*(1.-Hook);
                    const double Arc=FMath::Min(1.,1.5*Extra+.25)*Sweep;
                    const double Across=T<.8?10.:Short?18.5:28.;
                    const double Outward=T<.8?6.:Short?16.:5.;
                    Length=FMath::Lerp(Idle,5.65,double(Lift))-1.15*Belt+
                        (.35+3.1*Extra)*ReachOut-(.65+2.*Extra)*Grasp+(.35+2.1*Extra)*Sweep;
                    const double BendDeg=FMath::Lerp(Quiet?15.5:7.,SeatAngle,Raise)+
                        (PullAngle-SeatAngle)*Turn-10.*Belt-Arc*Across;
                    const double SteerDeg=SeatSteer*Raise+(PullSteer-SeatSteer)*Turn+
                        (Quiet?13.:Long?-6.:0.)*Grasp-Arc*Outward;
                    const FQuat Bend(FVector(-.04,-.17,.985).GetSafeNormal(),FMath::DegreesToRadians(BendDeg));
                    const FQuat Steer(FVector(-.83,.44,.32).GetSafeNormal(),FMath::DegreesToRadians(SteerDeg));
                    Sleeve.SetRotation((Steer*Bend*Sleeve.GetRotation()).GetNormalized());

                    // Keep the fingers on the local tab while the elbow follows
                    // the lower left edge of the camera through the wrist roll.
                    const double Guide=Blend(.605,.694)-Blend(.902,.949);
                    if(Guide>0. && !Joint.IsNearlyZero()){
                        const FTransform InView=HandTransform*Parent;
                        const double HalfWidth=.415*FMath::Max(Aspect,16./9.);
                        const FVector Exit=OverhandExit(FVector(47.,-47.*(HalfWidth+.17),-13.),Aspect);
                        const FVector Goal=InView.InverseTransformPosition(Exit)-Palm.GetLocation();
                        const FVector Rest=Sleeve.TransformVector(-Joint).GetSafeNormal();
                        const FVector Heading=FMath::Lerp(Rest,Goal.GetSafeNormal(),Guide).GetSafeNormal();
                        Sleeve.SetRotation((FQuat::FindBetweenNormals(Rest,Heading)*Sleeve.GetRotation()).GetNormalized());
                        // On SK_Glove_L, the pivot is 9 cm from the joint and
                        // the hem continues another 2.6 cm past the pivot.
                        Length=FMath::Lerp(Length,.82*Goal.Size()/Joint.Size(),Guide);
                    }
                }
                Scale[Axis.X>=Axis.Y && Axis.X>=Axis.Z?0:Axis.Y>Axis.Z?1:2]*=Length;
                Sleeve.SetScale3D(Scale);
                Sleeve.AddToTranslation(Palm.GetLocation()-Sleeve.TransformPosition(Joint));
                Support->SetBoneTransformByName(TEXT("cuff"),Sleeve,EBoneSpaces::ComponentSpace);
                Support->SetBoneTransformByName(TEXT("hand"),Palm,EBoneSpaces::ComponentSpace);
                // The wrist transform changes immediately. Supply the matching
                // local bones in this frame, including the first frame at rest.
                if(Rebound || Compact || Sidearm || Form==EForm::Fold || Form==EForm::Vault || Form==EForm::Vortex ||
                   Form==EForm::Pulse || Form==EForm::Beam || Form==EForm::Minigun || Form==EForm::Courier ||
                   Form==EForm::ImpactHammer || bInjector) Support->RefreshBoneTransforms();
            }
        }
        Support->SetRelativeTransform(HandTransform);
        const int32 SignalIndex=Support->GetMaterialIndex(TEXT("Signal"));
        if(!bTacticalSupport && SignalIndex!=INDEX_NONE && GripSignal.IsValid()) Support->SetMaterial(SignalIndex,GripSignal.Get());
        Support->SetVisibility(true);
        if(!Pose.bInsert || Form!=EForm::Fold) return;

        if(!Insert.IsValid()){
            Insert=NewObject<UProceduralMeshComponent>(Hero);
            Insert->ComponentTags.Add(TEXT("ArenaViewInsert"));
            Mount(Insert.Get());
            InsertForm=EForm::Count;
        }
        if(InsertForm!=Form){
            BuildReloadInsert(Insert.Get(),State,Form);
            InsertForm=Form;
        }
        Insert->SetRelativeTransform(Pose.Insert);
        Insert->SetVisibility(true);
    }

    TWeakObjectPtr<UPointLightComponent> PrivateFill;
    void SyncLight(AArenaRunner* Hero,bool Owner)
    {
        if(!Owner){
            if(auto* Fill=PrivateFill.Get()) Fill->DestroyComponent();
            PrivateFill.Reset();
        }else if(!PrivateFill.IsValid()){
            // A local fill isolates the edge highlights in unlit corners. Channel
            // two excludes the world, so this never advertises a player's location.
            auto* Fill=NewObject<UPointLightComponent>(Hero);
            Fill->SetupAttachment(Body.Get());
            Fill->SetRelativeLocation({-14,-9,14});
            Fill->SetLightingChannels(false,false,true);
            Fill->SetCastShadows(false);
            Fill->SetAffectGlobalIllumination(false);
            Fill->SetAffectReflection(false);
            Fill->SetUseInverseSquaredFalloff(false);
            Fill->SetAttenuationRadius(53);
            Fill->SetLightFalloffExponent(2);
            Fill->SetSourceRadius(3.4f);
            Fill->SetLightColor({.73f,.89f,1.f});
            Fill->SetIntensity(3.3f);
            Fill->RegisterComponent();
            PrivateFill=Fill;
        }
    }

    // Body and action share one atlas on these collectors. Give the
    // streamer a head start on cold equip without blocking on texture IO.
    void RequestCollectorDetail() const
    {
        using ArenaCatalog::EForm;
        const TCHAR* Name=Form==EForm::Vortex?TEXT("Vortex158"):
            Form==EForm::Pulse?TEXT("Pulse158"):Form==EForm::Beam?TEXT("Glacier158"):nullptr;
        if(!Name) return;
        const FString Prefix=FString::Printf(TEXT("/Game/Pickups/Armory/Atelier/%s/T_%s_"),Name,Name);
        if(!FApp::CanEverRender() || !IStreamingManager::Get().IsStreamingEnabled() ||
           !IStreamingManager::Get().IsTextureStreamingEnabled()) return;
        const double StartTime=FPlatformTime::Seconds();
        TArray<UTexture*> Used;
        for(auto* Material:Collector->GetMaterials()){
            if(!Material) continue;
            TArray<UTexture*> Textures;
            Material->GetUsedTextures(Textures);
            for(auto* Tex:Textures) Used.AddUnique(Tex);
        }
        int32 Requests=0;
        for(auto* Tex:Used){
            auto* Map=Cast<UTexture2D>(Tex);
            if(!Map || !Map->IsStreamable() || !Map->RenderResourceSupportsStreaming() ||
               !Map->GetOutermost()->GetName().StartsWith(Prefix) ||
               Map->IsFullyStreamedIn()) continue;
            if(!Map->ShouldMipLevelsBeForcedResident()) Map->SetForceMipLevelsToBeResident(.5f);
            IStreamingManager::Get().GetRenderAssetStreamingManager().UpdateIndividualRenderAsset(Map);
            ++Requests;
        }
        UE_LOG(LogTemp,Display,TEXT("COLLECTOR_DETAIL item=%s textures=%d updateMs=%.3f"),Name,Requests,(FPlatformTime::Seconds()-StartTime)*1000.);
    }

    bool EquipCollector(const ArenaCatalog::FRow& Entry)
    {
        Trim.Reset();
        Collector->EmptyOverrideMaterials();
        UStaticMesh* Mesh=ArenaView::CollectorMesh(Entry,TEXT("camera"));
        Collector->SetStaticMesh(Mesh);
        if(Mesh){
            ArenaView::FinishShell(Collector.Get());
            const int32 IonIndex=Collector->GetMaterialIndex(TEXT("Ion"));
            if(IonIndex!=INDEX_NONE) Trim=Collector->CreateDynamicMaterialInstance(IonIndex);
            if(Trim.IsValid() && (Entry.Form==ArenaCatalog::EForm::Sleeve || Entry.Form==ArenaCatalog::EForm::Beam))
                ReadyTint=Trim->K2_GetVectorParameterValue(TEXT("Tint"));
            if(Trim.IsValid() && Entry.Form==ArenaCatalog::EForm::Frost){
                // The sloped charge strips face the camera fill. Suppress the
                // specular return so the emissive cooldown remains legible.
                Trim->SetVectorParameterValue(TEXT("Tint"),FLinearColor::Black);
                Trim->SetScalarParameterValue(TEXT("Metal"),1.f);
                Trim->SetScalarParameterValue(TEXT("Rough"),1.f);
            }
            if(!Trim.IsValid()){
                Collector->SetStaticMesh(nullptr);
                ArenaView::ReportFallback(Entry,TEXT("camera"),TEXT("trim"));
            }
        }
        ArenaView::FMechanism::Mount(Body.Get(),Collector.Get(),true,false);
        Mechanism.Bind(Body.Get(),Form);
        if(Trim.IsValid()) RequestCollectorDetail();
        PreviousFlash=0;
        ArenaView::PrepareMagazine(Body.Get(),Collector.Get(),Form,true);
        const uint64 Bit=uint64(1)<<uint32(Form);
        if(Trim.IsValid() && !(LoggedForms&Bit)){
            LoggedForms|=Bit;
            UE_LOG(LogTemp,Display,TEXT("COLLECTOR equipped %s slots=%d"),*Mesh->GetName(),Collector->GetNumMaterials());
        }
        return Trim.IsValid();
    }

    void Build(AArenaRunner* Hero,UMaterialInterface* Alloy,const ArenaCatalog::FRow& Entry)
    {
        using namespace ArenaView;
        Form=Entry.Form;
        const FPalette Style=Palette(Form);
        LightColor=Style.Light;
        UMaterialInstanceDynamic* Paint[Count];
        PaintCore(Hero,Alloy,Style,Paint);
        Charge=Paint[Flux];
        auto Make=[](auto* Part,USceneComponent* Parent){
            Part->SetupAttachment(Parent);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
            Part->SetOnlyOwnerSee(true);
            Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
            Part->SetCastShadow(true);
            Part->SetVisibleInRayTracing(false);
            Part->SetAffectDynamicIndirectLighting(false);
            Part->SetLightingChannels(true,false,true);
            Part->RegisterComponent();
            return Part;
        };
        if(!Body.IsValid()){
            Body=Make(NewObject<UProceduralMeshComponent>(Hero),Hero->Eyes);
            Ring=Make(NewObject<UProceduralMeshComponent>(Hero),Body.Get());
            Core=Make(NewObject<UProceduralMeshComponent>(Hero),Body.Get());
            // Keep the shared weapon atlas sharp only on the equipped camera mesh.
            auto* LocalShell=NewObject<UStaticMeshComponent>(Hero);
            LocalShell->bForceMipStreaming=true;
            Collector=Make(LocalShell,Body.Get());
            Collector->ComponentTags.Add(TEXT("ArenaCollector"));
            auto* Glove=NewObject<UPoseableMeshComponent>(Hero);
            Glove->ComponentTags.Add(TEXT("ArenaGrip"));
            Grip=Make(Glove,Body.Get());
            RightBinding={};
            Hero->Eyes->SetEnableFirstPersonFieldOfView(true);
            Hero->Eyes->SetFirstPersonFieldOfView(76.f);
            Hero->Eyes->SetEnableFirstPersonScale(true);
            Hero->Eyes->SetFirstPersonScale(.309f);
        }
        SyncGrip(Hero);
        // Body remains the shared transform and visibility parent. Removing the
        // inactive geometry keeps the previous form hidden after any menu closes.
        if(LanceArm.IsValid()){
            LanceArm->DestroyComponent();
            LanceArm.Reset();
            ArmSource.Reset();
        }
        if(EquipCollector(Entry)){
            // Only the hardware belongs to the weapon. The owner supplies
            // the seated forearm. World and pickup meshes never get a copy.
            if(Form==EForm::Sleeve){
                auto* Arm=NewObject<UStaticMeshComponent>(Hero);
                Arm->ComponentTags.Add(TEXT("ArenaLanceArm"));
                Arm->bForceMipStreaming=true;
                ArmSource.Reset();
                LanceArm=Make(Arm,Body.Get());
                SyncArm(Hero);
            }
            if(Grip.IsValid()) Grip->SetHiddenInGame(Form==EForm::Sleeve);
            Body->ComponentTags.Remove(TEXT("ArenaCollectorFallback"));
            Body->ClearAllMeshSections();
        }else{
            if(Grip.IsValid()) Grip->SetHiddenInGame(true);
            Body->ComponentTags.AddUnique(TEXT("ArenaCollectorFallback"));
            FShape Shell;
            Shell.Cradle(Form);
            Shell.Submit(Body.Get(),Paint);
        }
        FShape Orbit,Gem;
        BarrelTip=Trim.IsValid()?Muzzle(Form):FVector::ZeroVector;
        if(!BarrelTip.IsZero()){
            const FVector Offset=BarrelOffset(Form);
            if(!GunFlashScale(Form) && Form!=EForm::Sleeve && Form!=EForm::Flux && Form!=EForm::Flamethrower &&
               Form!=EForm::Veil && Form!=EForm::Knot && Form!=EForm::Wrench && Form!=EForm::Translocator && Form!=EForm::ImpactHammer){
                Gem.FlashCone(-Offset);
                if(!Offset.IsZero()) Gem.FlashCone(Offset);
            }
            Charge->SetVectorParameterValue(TEXT("Tint"),Form==EForm::Prism || Form==EForm::Beam || Form==EForm::Arc || Form==EForm::Eclipse?
                Style.Light:FLinearColor(1.f,.36f,.046f));
            Ring->SetRelativeRotation(FRotator::ZeroRotator);
            Core->SetRelativeTransform(FTransform(FQuat::Identity,BarrelTip,FVector::ZeroVector));
        }else{
            Orbit.Orbit(Form,Style.Petals);
            Gem.Crystal(Style);
        }
        Gauge.Reset();
        Orbit.Submit(Ring.Get(),Paint);
        Gem.Submit(Core.Get(),Paint);
        const bool Gun=GunFlashScale(Form)>0 && !BarrelTip.IsZero() && !ArenaView::IsInjector(Entry.Collector);
        Core->SetCastShadow(!Gun);
        if(Gun){
            AddGunFlash(Core.Get(),Form,FVector::ZeroVector);
            Charge.Reset();
        }
        Handling={};
        Motion.Reveal=0;
        Motion.LastYaw=Hero->GetControlRotation().Yaw;
    }
};

ArenaView::FViewPose ArenaView::FViewMotion::Advance(float Dt,double Fit,float Yaw,float Speed,float VerticalSpeed,
    bool Grounded,bool Stable,bool Reduced,float Flash,float Confirm,float Hurt,float NextPulse,bool Driven)
{
    const float Pulse=FMath::Clamp(Flash/.085f,0.f,1.f);
    const float FeedbackGlow=FMath::Clamp(Confirm/.17f,0.f,1.f);
    const float Refill=1-FMath::Clamp(NextPulse/.67f,0.f,1.f);
    const float ReadyGlow=.75f+Refill*1.44f;
    const FRotator Aim(2,-5.5,-15);
    if(Stable){
        // Reset rather than pause. Leaving stable view should not replay a
        // previous turn, mid-air lean, selection dip or stored spin phase.
        *this=FViewMotion{};
        LastYaw=Yaw;
        Reveal=1;
        return {
            FTransform(Aim,MountPivot+FVector(0,0,-12.25)*Fit,FVector(Fit)),
            FRotator(0,21,0),
            FTransform(FRotator(0,0,12),FVector::ZeroVector),
            ReadyGlow+.52f*Pulse+.22f*FeedbackGlow
        };
    }
    const float Pan=FMath::FindDeltaAngleDegrees(LastYaw,Yaw)/FMath::Max(Dt,.001f);
    LastYaw=Yaw;
    Turn=Driven?0.f:FMath::FInterpTo(Turn,FMath::Clamp(Pan/425.f,-1.f,1.f),Dt,10.f);
    Air=FMath::FInterpTo(Air,FMath::Clamp(VerticalSpeed/670.f,-1.f,1.f),Dt,8.f);
    Run=FMath::FInterpTo(Run,Grounded?Speed:0.f,Dt,8.f);
    Stride=FMath::Fmod(Stride+Dt*Run*12.f,2.f*PI);
    Phase=FMath::Fmod(Phase+Dt*1.7f,2.f*PI);
    Reveal=FMath::Min(1.f,Reveal+Dt*4.4f);
    const float Motion=Reduced?.22f:1.f;
    const float Float=FMath::Sin(Phase);
    const float Sway=Run*FMath::Sin(Stride);
    const float Bob=Run*FMath::Cos(2*Stride);
    const float Rise=FMath::Square(1-Reveal);
    const float Kick=Driven?0.f:FMath::Pow(Pulse,.65f);
    const float KickBack=-Motion*3.8f*Kick;
    const float Lateral=Motion*(.43f*Sway-.74f*Turn);
    const float Vertical=Motion*(.19f*Float+.29f*Bob-.82f*Air+1.25f*Kick-1.35f*Hurt);
    const FVector Place=MountPivot+FVector(KickBack,Lateral,-12.25+Vertical-11*Rise)*Fit;
    const FRotator Attitude(Aim.Pitch+Motion*(Air*1.4f+Kick*5.4f),Aim.Yaw+Motion*Turn*2,
                            Aim.Roll+Motion*(1.4f*Sway+2.2f*Turn+Kick*3.2f)+Rise*17);
    Spin=FMath::Fmod(Spin+Dt*(11+Motion*(Run*9+Pulse*545+FeedbackGlow*180)),360.f);
    const float Size=1.f+Motion*(.11f*Pulse+.04f*FeedbackGlow)-.13f*(1-Refill);
    return {
        FTransform(Attitude,Place,FVector(Fit)),
        FRotator(9*Float,14+7*FMath::Cos(Phase),Spin),
        FTransform(FRotator(0,-2*Spin,12),FVector(0,0,.23f*Float),FVector(Size)),
        ReadyGlow+.16f*Float+Motion*(Pulse*4+FeedbackGlow*1.7f)
    };
}

namespace ArenaView
{
// Grenade release is a single server-timed action. Ease down quickly, leave
// the center clear through release, then restore the current pose, even in ADS.
static float ThrowWeight(double Remaining,bool Stable,bool Reduced)
{
    if(Stable || Remaining<=0. || Remaining>=.55) return 0.f;
    const float T=float(.55-Remaining);
    const float Lower=FMath::SmoothStep(0.f,.135f,T);
    const float Recover=FMath::SmoothStep(.275f,.55f,T);
    return (Lower-Recover)*(Reduced?.16f:1.f);
}
}

// Sample the same hand as this pose's flash, even with effects disabled.
const UStaticMeshComponent* AArenaRunner::FiringCollector(uint8 FormId,TOptional<bool> DuetLeft) const
{
    const auto* Model=ViewModel.Get();
    if(!Model || uint8(Model->Form)!=FormId) return nullptr;
    if(Model->Form==ArenaCatalog::EForm::Sleeve) return Model->Mechanism.Part.Get();
    if(Model->Form==ArenaCatalog::EForm::Duet && DuetLeft.Get(Model->LastLeft))
        Model=Model->Offhand.Get();
    return Model?Model->Collector.Get():nullptr;
}

bool RelayBlast::HandOffPrime(AArenaRunner& Owner,ERelayGrenadeKind Kind,double ReleasedAt)
{
    auto* Rig=Owner.ViewModel.Get();
    const auto* Field=Cast<ARelayRunner>(&Owner);
    if(!Rig || !Field || Rig->PrimeKind!=Kind || Field->PrimeStartedAt>ReleasedAt ||
       Rig->LastPrimeRelease>=ReleasedAt) return false;
    // Server replication of the release can trail the grenade on its own channel.
    Rig->LastPrimeRelease=ReleasedAt;
    if(Rig->PrimeProp.IsValid()) Rig->PrimeProp->SetVisibility(false);
    return true;
}

void AArenaRunner::UpdateViewModel(const AArenaState* State,float Dt)
{
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC || !PC->IsLocalController()) PC=GetWorld()->GetFirstPlayerController();
    const auto* Viewer=PC?Cast<AArenaRunner>(PC->GetPawn()):nullptr;
    const auto* SaltViewer=Cast<ASaltRunner>(Viewer);
    const bool Teammate=SaltViewer && SaltViewer->CanFollowSalt(this,State);
    const bool Watched=Teammate || (Viewer && Viewer->CanFollowFrag(this,State));
    const auto* Field=Cast<ARelayRunner>(this);
    const bool Visible=(!Field || (!Field->bFeigning && !Field->bLocalScope)) && PC && PC->IsLocalController() && (Viewer==this || Watched) && State && State->bFromLobby && State->Ready &&
        !State->bLobbyOpen && State->Winner<0 && !Viewer->bMenu && !Viewer->bFrontTravel && !Viewer->bCleanView && Health>0 &&
        State->Alloy && Eyes && PC->GetViewTarget()==this;
    if(!Visible){
        if(ViewModel){
            ViewModel->HidePrime();
            ViewModel->PrimeLower=0.;
            // The mounted camera rig survives menus. Don't resume a frozen
            // discharge on reveal, but let the charge indicator catch up.
            if(ViewModel->Mechanism.GlacierWindow.IsValid()){
                // F7 hides the model without disabling fire. Consume the
                // flash edge here so a decaying shot cannot replay on reveal.
                ViewModel->PreviousFlash=Flash;
                ViewModel->Mechanism.Advance(Dt,0.,false);
            }
        }
        if(ViewModel) ViewModel->HidePair();
        if(ViewModel && ViewModel->Body.IsValid() && ViewModel->Body->IsVisible()){
            ViewModel->ClearShotEffects();
            ViewModel->Body->SetVisibility(false,true);
            ViewModel->Handling={};
            ViewModel->Motion.Reveal=0;
        }
        return;
    }
    using ArenaView::EForm;
    const auto* Gear=FindComponentByClass<UArenaGear>();
    const uint8 VisualSlot=Gear?(Watched?Gear->ConfirmedSlot():Gear->DisplaySlot()):0;
    const auto* Displayed=&ArenaCatalog::View(State,VisualSlot,ArenaCatalog::Kit(this));
    bool Legacy=false;
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    if(ArenaView::Review.Subject.Get()==this && ArenaView::Review.Item){
        Displayed=ArenaView::Review.Item;
        Legacy=ArenaView::Review.Legacy;
    }
#endif
    const auto& Entry=*Displayed;
    if(!ViewModel) ViewModel=MakeShared<FArenaViewModel>();
    auto& Model=*ViewModel;
    if(!Model.Body.IsValid() || Model.Form!=Entry.Form || Model.CollectorPath!=Entry.Collector){
        Model.CollectorPath=Entry.Collector;
        Model.Build(this,State->Alloy,Entry);
        Model.SeenShot=Gear?Gear->ShotSequence():0;
        Model.SeenSwift=Gear?Gear->SwiftSequence():0;
        Model.SwiftFlash=0.f;
        Model.SeenHeat=Gear?Gear->HeatSequence():0;
    }else Model.SyncGrip(this);
    Model.SyncLight(this,Viewer==this);
    if(!Model.Body->IsVisible()) Model.Body->SetVisibility(true,true);
    const bool Dual=Entry.Form==EForm::Duet && Gear && Gear->IsDualWielding() &&
        ArenaCatalog::IsCircuit(State);
    if(!Dual) Model.HidePair();
    else{
        if(!Model.Offhand) Model.Offhand=MakeShared<FArenaViewModel>();
        auto& Other=*Model.Offhand;
        if(!Other.Body.IsValid()){
            Other.bDuetLeft=true;
            Other.CollectorPath=Entry.Collector;
            Other.Build(this,State->Alloy,Entry);
        }else Other.SyncGrip(this);
        if(!Other.Body->IsVisible()) Other.Body->SetVisibility(true,true);
    }

    int32 W=0,H=0;
    PC->GetViewportSize(W,H);
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    if(ArenaView::Review.Subject.Get()==this && ArenaView::Review.Viewport.Y>0){
        W=ArenaView::Review.Viewport.X;
        H=ArenaView::Review.Viewport.Y;
    }
#endif
    const double Ratio=W>0 && H>0?double(W)/H:16./9.;
    const ULocalPlayer* Local=PC->GetLocalPlayer();
    const EAspectRatioAxisConstraint Axis=Eyes->bOverrideAspectRatioAxisConstraint
        ? Eyes->AspectRatioAxisConstraint.GetValue()
        : (Local?Local:GetDefault<ULocalPlayer>())->AspectRatioAxisConstraint.GetValue();
    const bool bMaintainX=Axis==AspectRatio_MaintainXFOV || (Axis==AspectRatio_MajorAxisFOV && W>H);
    const double Fit=ArenaView::ViewFit(Ratio,bMaintainX);
    const auto Frame=Legacy?ArenaView::FFraming{}:ArenaView::Framing(Entry.Form,Ratio,ArenaView::IsInjector(Entry.Collector));
    if(Eyes->FirstPersonFieldOfView!=Frame.Lens) Eyes->SetFirstPersonFieldOfView(Frame.Lens);
    if(Eyes->FirstPersonScale!=Frame.Depth) Eyes->SetFirstPersonScale(Frame.Depth);
    const FVector V=GetVelocity();
    const float Speed=FMath::Clamp(float(V.Size2D())/FMath::Max(State->Rules.Speed,1.f),0.f,1.3f);
    // The viewed pawn supplies the item and feedback. Only the local viewer
    // decides whether it moves, including during a teammate or frag follow.
    const bool FullMotion=!Viewer->bStableView && !Viewer->bReduced && Viewer->EffectsPreset!=0;
    // Raise the weapon with the character already seated in the cuff.
    Model.SyncArm(this);
    const bool Driven=FullMotion && Viewer==this && !Legacy && Entry.Form!=EForm::Knot;
    const bool Busy=SaltViewer && (SaltViewer->Ammo.Reloading() || SaltViewer->ThrowingGrenade());
    // Local input sets Flash to .085 on a shot, then counts it down before
    // sampling input again. Salt provides a dedicated primary-fire stamp,
    // excluding utility actions. A held button or confirmation is not a shot.
    const bool Trigger=SaltViewer?SaltViewer->LocalShotFrame==GFrameCounter:Flash>=.085f;
    const bool PairShot=Dual && (Watched?Model.SeenShot!=Gear->ShotSequence():Trigger);
    if(PairShot && Model.CycleFrame!=GFrameCounter){
        if(Watched) Model.LastLeft=Gear->LastDuetLeft();
        else if(HasAuthority() && Gear && Gear->HasCommittedDuetShot()) Model.LastLeft=Gear->CommittedDuetLeft();
        else Model.LastLeft=Gear->PredictedDuetSide().Get(Model.NextLeft);
        Model.NextLeft=!Model.LastLeft;
    }
    const float RightFlash=Dual && Model.LastLeft?0.f:Flash;
    const auto Facing=GetControlRotation();
    const float PulseNormPeriod=LocalPulsePeriod>0.05f?LocalPulsePeriod:0.67f;
    auto Pose=Model.Motion.Advance(Dt,Fit,Facing.Yaw,Speed,float(V.Z),
        GetCharacterMovement()->IsMovingOnGround(),Viewer->bStableView,Viewer->bReduced || Viewer->EffectsPreset==0,
        RightFlash,Confirm,Hurt,NextPulse*.67f/PulseNormPeriod,Driven);
    // Work in hip space before viewport fitting, depth protection and the
    // sight blend. At full ADS the exact authored optic transform wins.
    Model.Handling.Advance(Pose.Body,ArenaView::FHandlingProfile::For(Entry.Form),Facing,Dt,Fit,Driven && !Busy,
        Dual?PairShot && !Model.LastLeft:Trigger);
    const int32 GripTeam=Scorecard()?Scorecard()->Team:-1;
    Model.UpdateGrip(RightFlash,Model.Motion.Reveal,Model.Motion.Run,Model.Motion.Stride,Model.Motion.Air,
        Viewer->bStableView,Viewer->bReduced || Viewer->EffectsPreset==0,GripTeam);
    const FTransform Hip=Legacy?Pose.Body:Frame.Apply(Pose.Body,Fit);
    FTransform Ready=Hip;
    if(Viewer==this && WeaponFocus.Sights()>0){
        if(Entry.Form==EForm::SaltPrism || Entry.Form==EForm::Reach){
            Ready.Blend(Hip,Frame.RaisedScope(Entry.Form,Fit),WeaponFocus.Sights());
        }else{
            // Raise and square the entire assembly around each model's authored
            // sight line. Keep the top of the sight just below the center dot.
            double Sight=4.;
            switch(Entry.Form){
            case EForm::Spark: Sight=2.39; break;
            case EForm::Wave: Sight=5.7; break;
            case EForm::M4A1S: Sight=6.20; break;
            case EForm::Skip: Sight=4.31; break;
            case EForm::Fold: Sight=4.73; break;
            case EForm::Chime: Sight=4.72; break;
            case EForm::Veil: Sight=4.09; break;
            case EForm::Deagle: Sight=6.15; break;
            default: break;
            }
            const bool Blade=Entry.Form==EForm::Knot;
            const FRotator Rotation=Blade?FRotator(-5.,-21.,16.):FRotator::ZeroRotator;
            const FVector At=Blade?FVector(51,13,-7.*Fit):FVector(54,0,-(Sight+2.9)*Fit);
            Ready.Blend(Hip,FTransform(Rotation,At,FVector(Fit)),WeaponFocus.Sights());
        }
    }
    const bool ContactTool=Field && Field->HasContactTool();
    const double Strike=ContactTool?Field->ContactWeight(Viewer==this):0.;
    if(ContactTool && FullMotion){
        const bool Inject=Field->RelayRole==Relay::Mender;
        const bool Swing=Field->RelayRole==Relay::Engineer;
        const FVector Reach=Inject?FVector(13.,-4.,2.):Swing?FVector(10.,-7.,1.):FVector(16.,-8.,3.);
        const FRotator Arc=Inject?FRotator(-4.,-3.,7.):Swing?FRotator(-15.,-18.,24.):FRotator(-12.,-9.,12.);
        Ready.AddToTranslation(Reach*(Strike*Fit));
        Ready.SetRotation(((Arc*Strike).Quaternion()*Ready.GetRotation()).GetNormalized());
    }else if(Entry.Form==EForm::Knot){
        if(const auto* Salt=Cast<ASaltRunner>(this); Salt && FullMotion){
            const double Thrust=SaltShop::BladeThrust(GetWorld()->GetTimeSeconds()-Salt->BladeStartedAt);
            Ready.AddToTranslation(FVector(16.,-6.,3.)*(Thrust*Fit));
            Ready.SetRotation((FRotator(-12.*Thrust,-5.*Thrust,8.*Thrust).Quaternion()*Ready.GetRotation()).GetNormalized());
        }
    }else if(!Driven && State->Playlist=="SALTRUN" && FullMotion){
        const float Kick=SaltBallistics::Profile(ArenaCatalog::Kit(this)).Kick;
        const float Impulse=FMath::Clamp(Flash/.085f,0.f,1.f)*(Kick-1.f+WeaponFocus.Sights());
        Ready.AddToTranslation(FVector(-2.5*Impulse,0,.45*Impulse));
    }
    // Subtle weapon-family mechanical firing animations (hip-fire only; ADS stays dead-locked on sight line).
    if(FullMotion && WeaponFocus.Sights()<=0.05f && Flash>0.f){
        const float FirePulse=FMath::Clamp(Flash/.085f,0.f,1.f);
        if(Entry.Form==EForm::Weaver){
            const float SpinPhase=GetWorld()?FMath::Sin(GetWorld()->GetTimeSeconds()*95.f):0.f;
            Ready.SetRotation((FRotator(FirePulse*0.6f,0.f,SpinPhase*FirePulse*2.4f).Quaternion()*Ready.GetRotation()).GetNormalized());
            Ready.AddToTranslation(FVector(-0.9*FirePulse*Fit,0.,0.3*FirePulse*Fit));
        }else if(Entry.Form==EForm::ImpactHammer){
            const float Lunge=FMath::Sin(FirePulse*PI);
            Ready.AddToTranslation(FVector(5.5*Lunge*Fit,0.,0.6*Lunge*Fit));
        }else if(Entry.Form==EForm::Bloom){
            Ready.AddToTranslation(FVector(-3.4*FirePulse*Fit,0.,0.9*FirePulse*Fit));
            Ready.SetRotation((FRotator(3.6*FirePulse,0.,0.).Quaternion()*Ready.GetRotation()).GetNormalized());
        }else if(Entry.Form==EForm::Wave || Entry.Form==EForm::Reach || Entry.Form==EForm::SaltPrism || Entry.Form==EForm::Kite || Entry.Form==EForm::Needle){
            const float BoltSnap=FMath::Pow(FirePulse,1.6f);
            Ready.AddToTranslation(FVector(-1.8*BoltSnap*Fit,0.,0.35*BoltSnap*Fit));
            Ready.SetRotation((FRotator(1.8*BoltSnap,0.,0.).Quaternion()*Ready.GetRotation()).GetNormalized());
        }
    }
    ArenaView::FReloadPose Reload;
    float SupportRelease=0.f;
    double ReloadPhase=0.;
    if(const auto* Salt=Cast<ASaltRunner>(this)){
        const double Now=State->GetServerWorldTimeSeconds();
        const bool Reduced=Viewer->bReduced || Viewer->EffectsPreset==0;
        const float Dip=ArenaView::ThrowWeight(Salt->GrenadeReadyAt-Now,Viewer->bStableView,Reduced);
        if(Entry.Form!=EForm::Fold || !Salt->Ammo.Reloading()) Model.ShellDeadline=-1.;
        if(Dip>0){
            const FTransform Base=Ready;
            const FTransform Stowed(FRotator(-25.,6.,-27.),FVector(52.,16.2+Fit*6.,-Fit*32.),FVector(Fit));
            Ready.Blend(Base,Stowed,Dip);
        }else if(Salt->Ammo.Reloading() && Salt->Ammo.Kit==Salt->Kit){
            const float Progress=Salt->Ammo.Progress(Now);
            ReloadPhase=Progress;
            const bool Pump=Entry.Form==EForm::Fold;
            if(!Viewer->bStableView && !Reduced) SupportRelease=FMath::SmoothStep(Pump?.145f:0.f,Pump?.30f:.15f,Progress)
                -FMath::SmoothStep(Pump?.68f:.81f,Pump?.89f:.965f,Progress);
            Reload=ArenaView::ReloadPose(Entry.Form,Progress,Fit,Viewer->bStableView,Reduced);
            if(Entry.Form==EForm::Fold){
                // Keep the receiver canted between consecutive inserts. Only
                // the first and last shell should swing the whole gun.
                const auto& Ammo=Salt->Ammo;
                if(Model.ShellDeadline!=Ammo.ReloadEnd){
                    Model.bChainingShells=Model.ShellDeadline==Ammo.ReloadStart;
                    Model.ShellDeadline=Ammo.ReloadEnd;
                }
                const bool More=Ammo.Loaded+1<Ammo.Capacity() && Ammo.Reserve>1;
                if((Model.bChainingShells && Progress<.26f) || (More && Progress>.81f)){
                    const auto Held=ArenaView::ReloadPose(Entry.Form,.5f,Fit,Viewer->bStableView,Reduced);
                    Reload.Weight=Held.Weight;
                    Reload.Weapon=Held.Weapon;
                }
            }
            if(Reload.Weight>0){
                // At full reload weight the authored camera pose replaces
                // hip framing. Move the assembly together, preserving the
                // local pump, shell, magazine and both hand paths.
                if(Entry.Form==EForm::M4A1S){
                    const double Narrow=FMath::Clamp((16./9.-Ratio)/(16./9.-4./3.),0.,1.);
                    Reload.Weapon.SetScale3D(FVector(Fit*.92));
                    Reload.Weapon.AddToTranslation(FVector(4.,-4.*Narrow,-.6)*Fit);
                    Reload.Weapon.SetRotation((Reload.Weapon.Rotator()+FRotator(-9.,14.,-6.)).Quaternion());
                }else if(Entry.Form==EForm::Reach){
                    // Retain the hip scale and frame the long barrel clear of the center.
                    Reload.Weapon.SetScale3D(FVector(Fit*Frame.Size));
                    Reload.Weapon.AddToTranslation(FVector(2.4,-4.2,-6.)*Fit);
                    Reload.Weapon.SetRotation((Reload.Weapon.Rotator()+FRotator(-7.,15.,-6.)).Quaternion());
                }else if(Entry.Form==EForm::Fold || Entry.Form==EForm::Skip){
                    const double Narrow=FMath::Clamp((16./9.-Ratio)/(16./9.-4./3.),0.,1.);
                    if(Entry.Form==EForm::Fold){
                        Reload.Weapon.AddToTranslation(FVector(1.+2.*Narrow,-2.8*Narrow,0.)*Fit);
                    }else{
                        Reload.Weapon.AddToTranslation(FVector(6.+2.*Narrow,-4.*Narrow,-1.)*Fit);
                        Reload.Weapon.SetRotation((FRotator(0.,5.,0.).Quaternion()*Reload.Weapon.GetRotation()).GetNormalized());
                    }
                }
                if(!Viewer->bStableView && !Reduced && (Entry.Form==EForm::Veil || Entry.Form==EForm::Deagle)){
                    const double Lift=PistolLift(Progress);
                    Reload.Weapon.AddToTranslation(FVector(0.,0.,-5.*Lift*Fit));
                    Reload.Weapon.SetRotation((Reload.Weapon.Rotator()+FRotator(-11.,0.,-59.)*Lift).Quaternion());
                }
                // Ease the receiver back toward upright for an overhand grip.
                // This preserves the authored local contacts on the tab and lid.
                const bool Medic=Entry.Form==EForm::Chime;
                if(!Viewer->bStableView && !Reduced && (Medic || Entry.Form==EForm::M4A1S ||
                    Entry.Form==EForm::Reach || Entry.Form==EForm::Skip)){
                    const double Narrow=FMath::Clamp((16./9.-Ratio)/(16./9.-4./3.),0.,1.);
                    const double Pull=FMath::SmoothStep(Medic?.552f:.605f,Medic?.717f:.719f,Progress)-
                        FMath::SmoothStep(.862f,Medic?.947f:.940f,Progress);
                    const bool Carbine=Entry.Form==EForm::M4A1S;
                    const bool Long=Entry.Form==EForm::Reach;
                    const FVector Move=Medic?FVector(1.,-1.-2.65*Narrow,-9.7):
                        Carbine?FVector(0.,-1.-2.25*Narrow,-2.):Long?FVector(0.,0.,1.):FVector(1.,-.5,-4.);
                    const FRotator Tilt(Medic?-4.:Carbine || Long?0.:-2.,0.,Medic?-40.:Carbine?-30.:Long?-26.:-38.);
                    // Preserve the right sleeve hem below narrow frames.
                    const double Drop=(Carbine?3.05:Entry.Form==EForm::Skip?1.08:0.)*FMath::Min(1.,2.3*Narrow);
                    Reload.Weapon.AddToTranslation((Move*Pull-FVector(0.,0.,Drop))*Fit);
                    Reload.Weapon.SetRotation((Reload.Weapon.Rotator()+Tilt*Pull).Quaternion());
                }
                const FTransform Base=Ready;
                Ready.Blend(Base,Reload.Weapon,Reload.Weight);
            }
        }
    }
    if(Field && Field->ReloadEnd>0 && FullMotion){
        ReloadPhase=Field->LoadProgress();
        const double Dip=FMath::Sin(PI*ReloadPhase);
        const double Pull=FMath::Sin(2.*PI*ReloadPhase);
        const bool Tube=Entry.Form==EForm::Anchor || Entry.Form==EForm::Incendiary;
        // Keep the broad right cuff on screen through the dip and return.
        const bool Tuck=Entry.Form==EForm::Tranquilizer || Entry.Form==EForm::RailPistol ||
            Entry.Form==EForm::Courier || Entry.Form==EForm::Kite || Entry.Form==EForm::Flamethrower || Entry.Form==EForm::Incendiary ||
            (Entry.Form==EForm::Mender && !ArenaView::IsInjector(Entry.Collector));
        const FVector Drop=Tuck?FVector(-1.,-1.5,-5.):FVector(-5.,3.,-6.);
        Ready.AddToTranslation(Drop*(Dip*Fit));
        Ready.SetRotation((FRotator((Tube?17.:-9.)*Dip,4.*Pull,(Tuck?-12.:-23.)*Dip).Quaternion()*Ready.GetRotation()).GetNormalized());
        // Brace the fixed fore-end during the collar stroke. The support
        // thumb would pass through the long side guard on a generic release.
        SupportRelease=(Entry.Form==EForm::Anchor || Entry.Form==EForm::Weaver || Entry.Form==EForm::Courier || Entry.Form==EForm::Kite ||
            Entry.Form==EForm::Flamethrower || Entry.Form==EForm::Incendiary)?0.f:float(Dip);
        Reload.Palm=Frame.Support+FVector(-9.*Dip,-2.*Dip,-6.*Dip+3.*Pull);
    }
    const bool RemoteShot=Watched && Gear && Model.SeenShot!=Gear->ShotSequence();
    if(Gear) Model.SeenShot=Gear->ShotSequence();
    const bool BladeShot=SaltViewer && Entry.Form==EForm::Knot &&
        SaltViewer->BladeStartedAt>Model.SeenBlade && GetWorld()->GetTimeSeconds()-SaltViewer->BladeStartedAt<.1;
    if(SaltViewer) Model.SeenBlade=SaltViewer->BladeStartedAt;
    // With Haste, two consecutive frames can each carry a fresh Pulse
    // discharge. Testing only the rising edge would lose the second stroke.
    const bool LocalShot=!Watched && (SaltViewer?(Trigger || BladeShot):
        (Entry.Form==EForm::Flux || Entry.Form==EForm::Vault || Entry.Form==EForm::Minigun)?Trigger:
        ((Entry.Form==EForm::Pulse || Entry.Form==EForm::Arc || Entry.Form==EForm::Chorus || Entry.Form==EForm::Vortex) && Trigger) ||
        Flash>Model.PreviousFlash+.0001f);
    Model.PreviousFlash=Flash;
    const bool ToolStroke=ContactTool && !Watched && Field->LocalContactAt>Model.SeenBlade &&
        GetWorld()->GetTimeSeconds()-Field->LocalContactAt<.1;
    if(ContactTool) Model.SeenBlade=Field->LocalContactAt;
    ArenaView::FLoadCue DisplayLoad;
    if(Entry.Form==EForm::Surge) DisplayLoad.Count=Surge::Multiplier(GetActorLocation());
    else if(Model.Mechanism.MeterSize && Gear) DisplayLoad=Gear->LoadCue();
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    // ArmoryFilm feeds one actual indexed load instead of a muzzle flash.
    if(ArenaView::Review.Subject.Get()==this && ArenaView::Review.Item==&Entry && ArenaView::Review.LoadCount)
        DisplayLoad={ArenaView::Review.LoadCount,false,false};
#endif
    if(Dual){
        if(PairShot && Model.CycleFrame!=GFrameCounter){
            const float Period=Watched?Gear->RemoteShotPeriod():LocalPulsePeriod*2.f;
            (Model.LastLeft?Model.Offhand->Mechanism:Model.Mechanism).Fire(Period,FullMotion);
            Model.CycleFrame=GFrameCounter;
        }
    }else if(Entry.Form==EForm::Flamethrower && Field && Gear){
        // Accepted cues reach both local and watched cameras before audio
        // deduplication. No glow from prediction, a barrier or the backup.
        if(Model.SeenHeat!=Gear->HeatSequence()){
            Model.SeenHeat=Gear->HeatSequence();
            Model.Mechanism.Fire(0.f,FullMotion,Gear->LastAirblast());
        }
    }else if(Entry.Form==EForm::Courier && Field && Gear){
        // Exact side arrives with the accepted action, independent of audio
        // prediction. Consume even in comfort mode to avoid a stale replay.
        Model.SwiftFlash=FMath::Max(0.f,Model.SwiftFlash-Dt);
        if(Model.SeenSwift!=Gear->SwiftSequence()){
            Model.SwiftFlash=.025f;
            Model.SeenSwift=Gear->SwiftSequence();
            Model.Mechanism.SelectSwiftFeed(Gear->LastSwiftRight());
            Model.Mechanism.Fire(Entry.DelayMS*.001f,FullMotion);
        }
    }else if(Entry.Form==EForm::Minigun && Watched && Gear){
        // The observed rig advances immediately after this camera update.
        // Join in flight or during coast without replaying an old shot.
        Model.Mechanism.Drum=Gear->RemoteDrum();
    }else if(Entry.Form==EForm::Wisp){
        Model.Mechanism.IndexWisp(DisplayLoad,FullMotion,
            CircuitPlay::FTriggerState::RocketLoadIntervalSec*(HasteTime>0.f?.74f:1.f));
    }else if((FullMotion || Entry.Form==EForm::Chorus) && (LocalShot || RemoteShot || ToolStroke) && Model.CycleFrame!=GFrameCounter){
        float Interval=Watched && Gear?Gear->RemoteShotPeriod():LocalPulsePeriod;
        if(!Watched && (Entry.Form==EForm::Pulse || Entry.Form==EForm::Chorus) && NextPulse>0.f)
            Interval=FMath::Min(Interval,NextPulse);
        const bool HeavyTurn=Entry.Form==EForm::Flux &&
            (Watched?(Gear && Gear->RemoteFluxHeavy()):FluxHeavyFrame==GFrameCounter);
        const bool BothBanks=Entry.Form==EForm::Chorus &&
            (Watched?(Gear && Gear->RemoteChorusBeam()):ChorusBeamFrame==GFrameCounter);
        Model.Mechanism.Fire(Interval,FullMotion,HeavyTurn || BothBanks);
        Model.CycleFrame=GFrameCounter;
    }
    if(Model.Mechanism.Weaver){
        Model.Mechanism.SpinDemand=Gear?Gear->WeaverDrive():0.f;
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
        if(ArenaView::Review.Subject.Get()==this && ArenaView::Review.Item==&Entry)
            Model.Mechanism.SpinDemand=float(ArenaView::Review.LoadCount)/8.f;
#endif
    }
    const float ChamberPulse=Model.Mechanism.Advance(Dt,ReloadPhase,FullMotion);
    if(Entry.Form==EForm::Translocator)
        Model.Mechanism.SyncCradle(State->HasDeployedBeacon(Scorecard()?Scorecard()->GetPlayerId():INDEX_NONE));
    // Keep the same mirrored glove attached to the fore-end and ease its
    // palm onto the moving magazine or pump. ADS, bob and recoil move both.
    if(!Frame.Support.IsZero()){
        FVector ForeEnd=Frame.Support;
        if((Entry.Form==EForm::Tide || Entry.Form==EForm::Fold) &&
           Model.Mechanism.Part.IsValid())
            ForeEnd+=Model.Mechanism.Part->GetRelativeLocation();
        if((Entry.Form==EForm::Chime || Entry.Form==EForm::Skip || Entry.Form==EForm::Reach || Entry.Form==EForm::M4A1S) && SaltViewer && SupportRelease>0.f)
            Reload.Palm=CompactReloadPalm(Entry.Form,ForeEnd,Reload.Insert,ReloadPhase,Model.Handling.Pressure);
        else if(Entry.Form==EForm::Fold && SaltViewer && SupportRelease>0.f){
            // Follow the red shell from pickup to insertion. Lower the palm
            // beneath the receiver on departure and return to the moving pump.
            const double Reach=SupportRelease;
            const FVector Cradle=Reload.Insert.TransformPosition(FVector(-.6,-1.65,1.4));
            Reload.Palm=FMath::Lerp(ForeEnd,Cradle,Reach);
            Reload.Palm.Z-=39.*Reach*(1.-Reach);
        }else
            Reload.Palm=FMath::Lerp(ForeEnd,Reload.Palm,double(SupportRelease));
        Reload.bSupport=true;
    }
    if(Field || Model.PrimeHand.IsValid()){
        // Use confirmed server time only. Never inspect a watched pawn's
        // fuse, even on a listen host with access to its private state.
        const bool Own=Field && Viewer==this && !Watched && !Frozen && !Field->bRoleMenu && !Field->bRoleRelease;
        const bool Priming=Own && Field->PrimeStartedAt>=0.f && Field->PrimeStartedAt>Model.LastPrimeRelease &&
            Model.DrawPrime(this,ARelayGrenade::KindForRole(Field->RelayRole),
                float(State->GetServerWorldTimeSeconds()-Field->PrimeStartedAt),FullMotion,Fit,Ready);
        if(Priming) Reload.bSupport=false;
        else{
            Model.HidePrime();
            if(Model.PrimeLower>0.){
                Model.PrimeLower=Own && FullMotion?FMath::Max(0.,Model.PrimeLower-FMath::Max(0.f,Dt)/.12):0.;
                Ready.AddToTranslation(FVector(0.,0.,-1.25*Fit*Model.PrimeLower));
            }
        }
    }
    Model.DrawReload(this,State,Reload,Ready,SupportRelease,ReloadPhase,Ratio);
    Model.Body->SetRelativeTransform(Ready);
    if(Dual){
        auto& Other=*Model.Offhand;
        const float LeftFlash=Model.LastLeft?Flash:0.f;
        auto LeftPose=Other.Motion.Advance(Dt,Fit,Facing.Yaw,Speed,float(V.Z),
            GetCharacterMovement()->IsMovingOnGround(),Viewer->bStableView,Viewer->bReduced || Viewer->EffectsPreset==0,
            LeftFlash,Confirm,Hurt,NextPulse*.67f/PulseNormPeriod,Driven);
        Other.Handling.Advance(LeftPose.Body,ArenaView::FHandlingProfile::For(Entry.Form),Facing,Dt,Fit,Driven && !Busy,
            PairShot && Model.LastLeft);
        Other.UpdateGrip(LeftFlash,Other.Motion.Reveal,Other.Motion.Run,Other.Motion.Stride,Other.Motion.Air,
            Viewer->bStableView,Viewer->bReduced || Viewer->EffectsPreset==0,GripTeam);
        const float Pulse=Other.Mechanism.Advance(Dt,0.,FullMotion);
        const FTransform RightSpace=Frame.Apply(LeftPose.Body,Fit);
        const FVector Reflection(1.,-1.,1.);
        const FRotator Angle=RightSpace.Rotator();
        Other.Body->SetRelativeTransform(FTransform(FRotator(Angle.Pitch,-Angle.Yaw,-Angle.Roll),
            RightSpace.GetTranslation()*Reflection,RightSpace.GetScale3D()*Reflection));
        if(Other.Trim.IsValid()) Other.Trim->SetVectorParameterValue(TEXT("Signal"),
            Other.Mechanism.Tune.Light*(2.1f+3.9f*Pulse));
    }
    if(SaltViewer && Viewer==this && FullMotion && Model.Trim.IsValid()){
        const bool Fired=SaltViewer->LocalShotFrame==GFrameCounter && Model.ShotFrame!=GFrameCounter;
        if(Fired) Model.ShotFrame=GFrameCounter;
        Model.Casings.Update(this,State,Model.Collector.Get(),Entry.Form,Dt,Fired);
        Model.Smoke.Update(this,Model.Collector.Get(),Entry.Form,Dt,Fired);
    }else if(Model.ShotFrame!=MAX_uint64){
        Model.ClearShotEffects();
        Model.ShotFrame=MAX_uint64;
    }
    if(Model.BarrelTip.IsZero()){
        if(auto* Light=Model.MuzzleLight.Get()) Light->SetIntensity(0.f);
        Model.Ring->SetRelativeRotation(Pose.Ring);
        Model.Core->SetRelativeTransform(Pose.Core);
    }else if(ArenaView::GunFlashScale(Model.Form)){
        const float Remaining=ContactTool?0.f:Model.Form==EForm::Courier && Gear?Model.SwiftFlash:
            Watched && Gear?Gear->RemoteFlashTime():Flash-.060f;
        const bool Quiet=Model.Form==EForm::M4A1S && SaltPresentation::QuietCarbine(this);
        const float Power=Quiet || Viewer->bStableView || Viewer->bReduced || Viewer->EffectsPreset==0
            ?0.f:FMath::Clamp(Remaining/.025f,0.f,1.f);
        const float Strength=Dual && Model.LastLeft?0.f:Power;
        if(Dual){
            auto& Other=*Model.Offhand;
            Other.Core->SetRelativeTransform(FTransform(FQuat::Identity,ArenaView::FlashOrigin(Other.Form,Other.BarrelTip),
                FVector(Model.LastLeft?FMath::Sqrt(Power):0.f)));
        }
        Model.Core->SetRelativeTransform(FTransform(FQuat::Identity,ArenaView::FlashOrigin(Model.Form,Model.BarrelTip,Gear && Gear->LastSwiftRight()),FVector(FMath::Sqrt(Strength))));
        if(Power>0.f && !Model.MuzzleLight.IsValid() && GetNetMode()!=NM_DedicatedServer){
            auto* Light=NewObject<UPointLightComponent>(this);
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetCastShadows(false);
            Light->SetIntensityUnits(ELightUnits::Candelas);
            Light->SetupAttachment(Model.Core.Get());
            Light->RegisterComponent();
            Model.MuzzleLight=Light;
        }
        if(auto* Light=Model.MuzzleLight.Get()){
            auto* Socket=Dual && Model.LastLeft?Model.Offhand->Core.Get():Model.Core.Get();
            if(Light->GetAttachParent()!=Socket)
                Light->AttachToComponent(Socket,FAttachmentTransformRules::SnapToTargetIncludingScale);
            if(!Light->IsVisible()) Light->SetVisibility(true);
            const FLinearColor FlashCol=(Model.Form==EForm::Chorus || Model.Form==EForm::Vault)?Model.LightColor:
                (Model.Form==EForm::Nexus || Model.Form==EForm::Prism)?Model.LightColor:
                FLinearColor(1.f,.72f,.28f);
            Light->SetLightColor(FlashCol.ToFColor(true));
            const bool Compact=Model.Form==EForm::Pulse || Model.Form==EForm::Minigun ||
                Model.Form==EForm::M4A1S || Model.Form==EForm::Vault;
            Light->SetAttenuationRadius(Compact?125.f:360.f);
            const float Scale=ArenaView::GunFlashScale(Model.Form);
            Light->SetIntensity(Power*(Compact?10.f*Scale:42.f*FMath::Clamp(Scale,.6f,2.f)));
        }
    }else{
        if(auto* Light=Model.MuzzleLight.Get()) Light->SetIntensity(0.f);
        const float Burst=ContactTool || Model.Form==EForm::Wrench || Model.Form==EForm::Sleeve || Model.Form==EForm::Flamethrower ||
            Model.Form==EForm::Flux || Model.Form==EForm::Knot || Model.Form==EForm::Veil ||
            Model.Form==EForm::Translocator || Model.Form==EForm::ImpactHammer ||
            Viewer->bStableView || Viewer->bReduced || Viewer->EffectsPreset==0?0.f:FMath::Clamp((Flash-.035f)*20.f,0.f,1.f);
        // Collapse the flare along the bore so paired muzzles stay aligned.
        const double Width=Burst>0?1.:0.;
        Model.Core->SetRelativeTransform(FTransform(FQuat::Identity,Model.BarrelTip,FVector(Burst,Width,Width)));
    }
    if(Model.Charge.IsValid()) Model.Charge->SetScalarParameterValue(TEXT("Glow"),Pose.Glow);
    if(Model.Gauge.IsValid()){
        const float Period=State->Rules.IntervalsMS.IsEmpty()?.67f:LocalPulsePeriod;
        const float Recharged=1.f-FMath::Clamp(NextPulse/FMath::Max(.001f,Period),0.f,1.f);
        Model.Gauge->SetScalarParameterValue(TEXT("Glow"),.04f+1.48f*Recharged);
    }
    if(Model.Trim.IsValid()){
        float Glow=State->Playlist=="SALTRUN"?1.f:Pose.Glow;
        const auto& Accent=Model.Mechanism.Tune.Light;
        float Level=(State->Playlist=="SALTRUN"?1.65f:1.24f)*Glow+5.4f*ChamberPulse;
        if(Dual) Level=2.1f+3.9f*ChamberPulse;
        else if(Model.Form==EForm::Duet){
            // In single-hand mode the rear dots track return to battery.
            const float Recovery=Watched && Gear?ChamberPulse:FMath::Clamp(NextPulse/PulseNormPeriod,0.f,1.f);
            Level=FMath::Lerp(2.1f,.06f,Recovery);
        }
        if(Model.Form==EForm::Minigun){
            // Keep the rear status band responsive even with motion off.
            const float Recovery=Watched && Gear?FMath::Clamp(Gear->RemoteFlashTime()/.038f,0.f,1.f):
                FMath::Clamp(NextPulse/FMath::Max(.001f,LocalPulsePeriod),0.f,1.f);
            Level=.16f+3.4f*FMath::Max(ChamberPulse,Recovery);
        }
        if(Model.Form==EForm::Knot) Level=0.f;
        // Keep the narrow amber cells legible against the recessed dark plate.
        if(Model.Form==EForm::Courier){
            const float Peak=FullMotion?2.45f:1.35f;
            Level=FMath::Min(.32f*Level,Peak);
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
            // The stationary rig has no Relay inputs. Pair peak discharge
            // with the normal recovery endpoint while the gun is held still.
            if(ArenaView::Review.SampleCue && ArenaView::Review.Subject.Get()==this &&
               ArenaView::Review.Item==&Entry && NextPulse<=0.f) Level=Peak;
#endif
        }
        if(Model.Form==EForm::Pulse){
            // Red drives the seven UV-coded meter rows. The low glow reads
            // during recovery and the full display peaks only on discharge.
            const float MeterPulse=FullMotion?ChamberPulse:
                .24f*FMath::Clamp((Watched && Gear?Gear->RemoteFlashTime():Flash)/.085f,0.f,1.f);
            Level=FMath::Clamp(.96f*Glow+6.1f*MeterPulse,.95f,6.f);
        }
        if(Model.Form==EForm::Arc){
            // Preserve load feedback in reduced FX, even with the needle at rest.
            const float Period=LocalPulsePeriod>0.f?LocalPulsePeriod:.05f;
            const float Load=Watched && Gear?Gear->RemoteDial():
                FMath::Clamp(NextPulse/Period,0.f,1.f);
            Level=ArenaView::FMechanism::DialLevel(FMath::Max(ChamberPulse,Load));
        }
        if(Model.Mechanism.Tune.Recharge){
            // Each model has a single Ion slot. A discharge empties the
            // gauge even if motion is disabled. The player's actual cooldown
            // owns the refill. Spectators follow the observed discharge clock.
            const float ReadyLevel=Watched && Gear?Gear->RemoteCharge():
                1.f-FMath::Clamp(NextPulse/PulseNormPeriod,0.f,1.f);
            Level=ArenaView::FMechanism::ChargeLevel(ReadyLevel);
            if(Model.Form==EForm::Sleeve || Model.Form==EForm::Beam){
                // A bright cyan base still reflects the sky when the cell is
                // empty. Darken the backing under the glass with the charge.
                const float Transmission=FMath::Lerp(.025f,1.f,FMath::Square(ReadyLevel));
                const auto Tint=Model.ReadyTint*Transmission;
                Model.Trim->SetVectorParameterValue(TEXT("Tint"),FLinearColor(Tint.R,Tint.G,Tint.B,Model.ReadyTint.A));
            }
        }
        if(Model.Mechanism.MeterSize) Model.Mechanism.SyncMeter(DisplayLoad.Count);
        else if(Model.Form==EForm::Wrench || ArenaView::IsInjector(Entry.Collector)){
            Relay::EToolOutcome Outcome=Relay::EToolOutcome::None;
            float Pulse=Field && Viewer==this?Field->ToolPulse(Outcome):0.f;
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
            if(ArenaView::Review.SampleTreatment && ArenaView::Review.Subject.Get()==this &&
               ArenaView::Review.Item==&Entry && ArenaView::IsInjector(Entry.Collector)){
                Outcome=Relay::EToolOutcome::Heal;
                Pulse=.5f;
            }
#endif
            Model.Trim->SetVectorParameterValue(TEXT("Signal"),
                ArenaView::ToolDisplay(Model.Form==EForm::Mender,Outcome,Pulse,!FullMotion));
        }
        else if(Model.Form==EForm::Kite){
            const bool Holding=Field && Viewer==this && !Watched && Field->RelayRole==Relay::Kite &&
                !Field->RelayWeaponSlot && Field->ReloadEnd<=0 && Field->Loaded()>0 && Field->LocalKiteCharge.Active();
            Model.Trim->SetVectorParameterValue(TEXT("Signal"),ArenaView::KiteSectors(
                Holding?&Field->LocalKiteCharge:nullptr,GetWorld()->GetTimeSeconds(),
                Holding?UArenaGear::Delay(this,false):0.f,NextPulse));
        }
        else if(Model.Form==EForm::Anchor){
            // Only the owner knows the shield cooldown. Suppress the ready
            // indication on other kits and watched players.
            const bool ShieldReady=Field && Viewer==this && Field->RelayRole==Relay::Anchor &&
                Field->RelayWeaponSlot==0 && Field->SupportReady();
            Model.Trim->SetVectorParameterValue(TEXT("Signal"),Accent*(ShieldReady?2.45f:.36f));
        }
        else if(Model.Form==EForm::Warden){
            // The team barrier cooldown is private. Match the HUD clock.
            const float BarrierCharge=Field && Viewer==this && Field->RelayRole==Relay::Warden?
                Field->SupportFraction(State->Elapsed):.25f;
            Model.Trim->SetVectorParameterValue(TEXT("Signal"),ArenaView::ShieldSectors(BarrierCharge));
        }
        else if(Model.Form==EForm::RailPistol){
            const float Aid=Field && Viewer==this?Field->RailSupportPulse(State->GetServerWorldTimeSeconds()):0.f;
            Model.Trim->SetVectorParameterValue(TEXT("Signal"),ArenaView::RailCell(Accent,ChamberPulse,Aid,!FullMotion));
        }
        else if(Model.Form==EForm::Chime || Model.Form==EForm::Veil){
            const auto Icon=SaltViewer && Viewer==this?
                SaltShop::UtilityTile(SaltViewer->Kit,SaltViewer->bUtilitySpent,SaltViewer->ShopNotice,
                    SaltViewer->ShopNoticeUntil-GetWorld()->GetTimeSeconds()):FLinearColor::Red;
            Model.Trim->SetVectorParameterValue(TEXT("Signal"),Icon);
        }
        else if(Model.Form==EForm::M4A1S)
            Model.Trim->SetVectorParameterValue(TEXT("Signal"),SaltPresentation::Selector(SaltPresentation::QuietCarbine(this)));
        else if(Model.Form!=EForm::Chorus && Model.Form!=EForm::Weaver && Model.Form!=EForm::Flamethrower) Model.Trim->SetVectorParameterValue(TEXT("Signal"),Accent*Level);
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
        // Clearance holds a stationary pose and switches only the status
        // light. These two displays follow the trigger, not the cooldown.
        if(ArenaView::Review.SampleCue && ArenaView::Review.Subject.Get()==this &&
           ArenaView::Review.Item==&Entry){
            const bool ReadyCue=NextPulse<=0.f;
            if(Model.Mechanism.MeterSize && Model.Form!=EForm::Surge)
                Model.Mechanism.SyncMeter(ReadyCue?Model.Mechanism.MeterSize:0);
            // In the clearance rig there is no Relay inventory. Sample the
            // endpoints of the shield display without exposing a remote cooldown.
            if(Model.Form==EForm::Anchor)
                Model.Trim->SetVectorParameterValue(TEXT("Signal"),Accent*(ReadyCue?2.45f:.36f));
            // Test the real service-event colors at a fixed pose. There is no
            // Relay target in this geometry fixture. Live events have separate tests.
            if(Model.Form==EForm::Wrench || ArenaView::IsInjector(Entry.Collector)){
                const bool Treat=ArenaView::IsInjector(Entry.Collector);
                const auto Outcome=Treat?Relay::EToolOutcome::Heal:Relay::EToolOutcome::Barrier;
                Model.Trim->SetVectorParameterValue(TEXT("Signal"),
                    ArenaView::ToolDisplay(Treat,Outcome,ReadyCue?(Treat?.5f:1.f):0.f,!FullMotion));
            }
            if(Model.Form==EForm::RailPistol)
                Model.Trim->SetVectorParameterValue(TEXT("Signal"),ArenaView::RailCell(Accent,0.f,ReadyCue?1.f:0.f,!FullMotion));
            if(Model.Form==EForm::Chorus){
                // Sample the production link onset, including reduced light.
                // A copy keeps shot order and the real collar clock intact.
                if(ReadyCue){
                    auto Sample=Model.Mechanism;
                    if(auto* SharedPart=Sample.Part.Get()){
                        const FTransform SavedPose=SharedPart->GetRelativeTransform();
                        Sample.Fire(.065f,FullMotion,true);
                        Sample.Advance(0.f,0.,FullMotion);
                        if(Sample.Part.IsValid()) SharedPart->SetRelativeTransform(SavedPose);
                    }
                }else Model.Mechanism.SyncBanks(0.f);
            }
        }
#endif
        // Channel two only lights the local weapon and hands. Reuse the fill
        // instead of spawning a world light for every discharge.
        if(auto* Fill=Model.PrivateFill.Get()){
            // Spill from the status light should read on the surrounding metal,
            // even when the stock hides individual LEDs in first person.
            // The legacy Circuit receivers use the same emissive inlay as
            // their trim above. Reflect its real firing cycle on nearby metal.
            // This is a cooldown cue, independent of the magazine count.
            const bool CircuitTrim=Model.Form==EForm::Loop || Model.Form==EForm::Nexus ||
                Model.Form==EForm::Needle || Model.Form==EForm::Crown || (Model.Form==EForm::Bloom && !Watched);
            const bool ReadySpill=Model.Form==EForm::Pulse || (CircuitTrim && !Watched) ||
                (Model.Form>=EForm::Tide && Model.Form<=EForm::Eclipse);
            const float ReadyLevel=Watched && Gear && Model.Mechanism.Tune.Recharge?Gear->RemoteCharge():
                1.f-FMath::Clamp(NextPulse/PulseNormPeriod,0.f,1.f);
            const float Energy=ReadySpill?ReadyLevel:0.f;
            const bool Sleeve=Model.Form==EForm::Sleeve;
            const FLinearColor Cool=Sleeve?FLinearColor(1.f,.935f,.82f):FLinearColor(.73f,.89f,1.f);
            const bool Quiet=Model.Form==EForm::M4A1S && SaltPresentation::QuietCarbine(this);
            const float SpillPulse=ContactTool || Model.Form==EForm::Knot || Model.Form==EForm::Wrench || Quiet?0.f:ChamberPulse;
            Fill->SetLightColor(FMath::Lerp(Cool,Accent,.39f*Energy+.56f*SpillPulse));
            // Tide's broad rubber cheek rest masks the breech at steep angles.
            // Bounce more of its amber charge light onto the matte shoulder.
            const float Spill=Model.Form==EForm::Tide?10.f:5.75f;
            // The integrated cuff masks the old rear fill. Bounce off the
            // flank of the housing so it remains legible in a dark corner.
            // The first-person primitive is depth-scaled in the renderer,
            // whereas the attached point light stays in world space. Place
            // the light behind the rendered heel, on its visible flank.
            const bool Glacier=Model.Form==EForm::Beam;
            const bool Eclipse=Model.Form==EForm::Eclipse;
            FVector Lamp;
            {
                FMinimalViewInfo View;
                View.Location=FVector::ZeroVector;
                View.Rotation=FRotator::ZeroRotator;
                View.FOV=Eyes->FieldOfView;
                View.FirstPersonFOV=Eyes->FirstPersonFieldOfView;
                View.FirstPersonScale=Eyes->FirstPersonScale;
                const auto LocalLamp=Ready.TransformPosition(Sleeve?FVector(-16.,-26.,22.):
                    Eclipse?FVector(-26.,-20.,13.):FVector(-29.,-16.,10.));
                Lamp=Ready.InverseTransformPosition(View.TransformWorldToFirstPerson(LocalLamp,false));
            }
            Fill->SetRelativeLocation(Lamp);
            const float Ambient=Sleeve?3.8f:Glacier?4.2f:Eclipse?3.f+4.f*Energy:
                Model.Form==EForm::Pulse?2.9f+2.8f*Energy:(ReadySpill?1.35f+Spill*Energy:3.3f);
            Fill->SetIntensity(Ambient+5.4f*SpillPulse);
        }
    }
}

#if WITH_EDITOR
bool ASaltRunner::VerifyWaveReload(bool Detached) const
{
    const auto* Model=ViewModel.Get();
    if(!Model || Model->Form!=ArenaCatalog::EForm::Wave || !Model->Body.IsValid() ||
       !Model->Collector.IsValid() || Model->Collector->IsVisible()==Detached) return false;
    int32 Parts=0,Magazines=0;
    for(const auto& Child:Model->Body->GetAttachChildren()){
        if(!Child || !Child->ComponentHasTag(TEXT("ArenaReloadPart"))) continue;
        auto* Part=Cast<UStaticMeshComponent>(Child);
        if(!Part || !Part->GetStaticMesh() || !Part->IsRegistered() || !Part->bOnlyOwnerSee ||
           Part->IsVisible()!=Detached) return false;
        ++Parts;
        if(Part->ComponentHasTag(TEXT("ArenaReloadMag"))){
            ++Magazines;
            if(Detached && Part->GetRelativeLocation().Size()<5.) return false;
        }
    }
    return Parts==2 && Magazines==1 && (!Detached || (Model->Support.IsValid() && Model->Support->IsVisible()));
}

bool ASaltRunner::VerifyWaveFlash(bool Fired) const
{
    const auto* Model=ViewModel.Get();
    if(!Model || Model->Form!=ArenaCatalog::EForm::Wave || !Model->Collector.IsValid() ||
       !Model->Collector->GetStaticMesh() || !Model->Core.IsValid()) return false;
    const auto* Core=Model->Core.Get();
    const FVector Tip=Model->Collector->GetComponentTransform().TransformPosition(ArenaView::Muzzle(Model->Form));
    return Core->IsRegistered() && Core->IsVisible() && Core->GetNumSections()==1 && Core->GetMaterial(0) &&
        Core->GetMaterial(0)->GetBlendMode()==BLEND_Translucent &&
        Core->GetAttachParent()==Model->Collector->GetAttachParent() &&
        Core->GetComponentLocation().Equals(Tip,.01) &&
        Core->GetRelativeScale3D().IsNearlyZero()!=Fired;
}

bool ASaltRunner::VerifySpectatorGear(const AArenaRunner* Focus,const AArenaState* State) const
{
    if(!State || !State->bFromLobby || !Focus || !Focus->Scorecard() || !Scorecard() ||
       Focus->Scorecard()->Team!=Scorecard()->Team || Focus->Health<=0) return false;
    const bool Watching=Focus!=this;
    const auto Expected=Watching?ArenaCatalog::EForm::SaltPrism:ArenaCatalog::EForm::Spark;
    const FName Tag(Watching?TEXT("ArenaForm.saltprism"):TEXT("ArenaForm.spark"));
    int32 Bodies=0,Hands=0;
    for(const auto& PS:State->PlayerArray){
        const auto* P=PS?Cast<AArenaRunner>(PS->GetPawn()):nullptr;
        if(!P) continue;
        const auto* Model=P->ViewModel.Get();
        if(Model && Model->Body.IsValid() && Model->Body->IsVisible()){
            if(P!=Focus || Model->Form!=Expected || !Model->Body->IsRegistered() ||
               !Model->Body->bOnlyOwnerSee || Model->Body->GetAttachParent()!=P->Eyes ||
               Model->Body->GetNumSections()!=0 || !Model->Collector.IsValid() ||
               !Model->Collector->IsRegistered() || !Model->Collector->IsVisible() ||
               !Model->Collector->bOnlyOwnerSee || !Model->Collector->GetStaticMesh() ||
               Model->Collector->GetStaticMesh()!=ArenaView::CollectorMesh(ArenaCatalog::Rows(TEXT("salt"))[Watching?2:0],TEXT("camera")) ||
               !Model->Ring.IsValid() || !Model->Core.IsValid() ||
               !Model->Ring->IsVisible() || !Model->Core->IsVisible()) return false;
            ++Bodies;
        }
        if(P!=this && P!=Focus) continue;
        TInlineComponentArray<UProceduralMeshComponent*> Parts(P);
        for(const auto* Part:Parts){
            if(Part->GetAttachSocketName()!=TEXT("hand_r")) continue;
            if(P!=Focus || !Part->ComponentHasTag(Tag) || !Part->IsRegistered() || !Part->bOwnerNoSee ||
               Part->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) return false;
            ++Hands;
        }
    }
    if(Bodies!=1 || Hands!=1) return false;
    UE_LOG(LogTemp,Display,TEXT("SESSION salt gear %s bodies=1 hands=1"),Watching?TEXT("teammate-prism"):TEXT("own-spark"));
    return true;
}
#endif

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "ArenaCollectorProof.inl"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaCharacterGripTest,"ModArena.Gear.CharacterGrip",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaCharacterGripTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    const auto Previous=ArenaView::Review;
    ON_SCOPE_EXIT { ArenaView::Review=Previous; World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Hero=World->SpawnActor<AArenaRunner>();
    if(!Hero || !PC || !State || !State->Alloy) return false;
    State->bFromLobby=State->Ready=true;
    PC->SetAsLocalPlayerController();
    PC->Possess(Hero);
    PC->SetViewTarget(Hero);
    ArenaView::Review={};
    ArenaView::Review.Subject=Hero;
    ArenaView::Review.Item=&ArenaCatalog::Base[0];
    auto* Outfit=Hero->GetMesh();
    auto Wear=[&](USkeletalMesh* Skin){
        Outfit->EmptyOverrideMaterials();
        Outfit->SetSkeletalMesh(Skin);
        Hero->UpdateViewModel(State,0.f);
    };
    // Start before the replicated outfit is available, keeping the same
    // hands and carbine through all eight skin changes at zero recoil.
    Wear(nullptr);
    auto* Model=Hero->ViewModel.Get();
    if(!Model || !Model->Grip.IsValid() || !Model->Support.IsValid()) return false;
    auto* Right=Model->Grip.Get();
    auto* Left=Model->Support.Get();
    // Resolve the expected asset from the fixture, independently of the
    // package lookup shared by the live binding and MatchesCharacterGrip.
    auto Bound=[](AArenaRunner* Pawn,UPoseableMeshComponent* Hand,const TCHAR* Name,bool IsLeft){
        const auto* Rig=Pawn->ViewModel.Get();
        const FString Asset=FString::Printf(TEXT("/Game/Rigs/Grip/Roster158/SK_%s_%s"),Name,IsLeft?TEXT("L"):TEXT("R"));
        return Rig && Hand && Hand->GetOwner()==Pawn && Hand->GetAttachParent()==Rig->Body.Get() &&
            Hand->IsRegistered() && Hand->IsVisible() && !Hand->bHiddenInGame && Hand->bOnlyOwnerSee &&
            Hand->GetSkinnedAsset() && Hand->GetSkinnedAsset()==LoadObject<USkeletalMesh>(nullptr,*Asset) &&
            Hand->GetMaterial(7)==Pawn->GetMesh()->GetMaterial(0) && Hand->GetMaterial(8)==Hand->GetMaterial(7) &&
            ArenaView::MatchesCharacterGrip(Hand,IsLeft);
    };
    // Check the committed skinning buffer before another tick can repair
    // a missed refresh. GetBoneTransformByName recomputes from local FK.
    auto Committed=[](UPoseableMeshComponent* Hand){
        const auto& Poses=Hand->GetComponentSpaceTransforms();
        for(const FName Bone:FArenaGripBoneCache::BoneNames){
            const int32 Index=Hand->GetBoneIndex(Bone);
            if(!Poses.IsValidIndex(Index) || Poses[Index].ContainsNaN() ||
               !Poses[Index].Equals(Hand->GetBoneTransformByName(Bone,EBoneSpaces::ComponentSpace),.01)) return false;
        }
        return true;
    };
    auto Fallback=[&]{
        return Right->GetSkinnedAsset() && Right->GetSkinnedAsset()->GetName()==TEXT("SK_Glove_R") &&
            Left->GetSkinnedAsset() && Left->GetSkinnedAsset()->GetName()==TEXT("SK_Glove_L") &&
            Right->GetNumMaterials()==7 && Left->GetNumMaterials()==7 &&
            !Right->GetMaterial(7) && !Right->GetMaterial(8) && !Left->GetMaterial(7) && !Left->GetMaterial(8);
    };
    auto Matched=[&]{
        return Right==Model->Grip.Get() && Left==Model->Support.Get() && Right->IsVisible() && Left->IsVisible() &&
            ArenaView::MatchesCharacterGrip(Right,false) && ArenaView::MatchesCharacterGrip(Left,true) &&
            !ArenaView::MatchesCharacterGrip(Right,true);
    };
    if(!TestTrue(TEXT("Late outfit uses fallback"),Fallback())) return false;
    TArray<FTransform> Rest;
    for(auto* Hand:{Right,Left}) for(const FName Bone:FArenaGripBoneCache::BoneNames)
        Rest.Add(Hand->GetBoneTransformByName(Bone,EBoneSpaces::ComponentSpace));
    const TCHAR* Names[]={TEXT("Variant_Cryo"),TEXT("Q3_Ranger"),TEXT("Q3_Visor"),TEXT("Q3F_Trooper"),
        TEXT("UT_Commando"),TEXT("UT_Xan"),TEXT("CS_CT"),TEXT("CS_T")};
    TArray<USkeletalMesh*> Skins;
    for(const TCHAR* Name:Names){
        auto* Skin=LoadObject<USkeletalMesh>(nullptr,*(FString(TEXT("/Game/Rigs/Roster/SK_"))+Name));
        if(!TestNotNull(Name,Skin)) return false;
        Skins.Add(Skin);
        Wear(Skin);
        if(!TestTrue(FString::Printf(TEXT("Exact matched pair %s"),Name),Matched() &&
            Bound(Hero,Right,Name,false) && Bound(Hero,Left,Name,true) && Committed(Right) && Committed(Left))) return false;
        int32 I=0;
        for(auto* Hand:{Right,Left}) for(const FName Bone:FArenaGripBoneCache::BoneNames)
            if(!TestTrue(FString::Printf(TEXT("Grip pose %s %s"),Name,*Bone.ToString()),
                Rest[I++].Equals(Hand->GetBoneTransformByName(Bone,EBoneSpaces::ComponentSpace),.01))) return false;
    }
    const auto* Signal=Model->GripSignal.Get();
    auto* PreviousFabric=Outfit->GetMaterial(0);
    if(!TestNotNull(TEXT("Team material"),Outfit->CreateDynamicMaterialInstance(0))) return false;
    Hero->UpdateViewModel(State,0.f);
    TestTrue(TEXT("Team-only change preserves the wrist"),Matched() && Signal && Signal==Model->GripSignal.Get());
    // A stale contact override must be detectable even when the sleeve
    // already has the new material and neither the skin nor kit changed.
    for(auto* Hand:{Right,Left}) Hand->SetMaterial(8,PreviousFabric);
    TestTrue(TEXT("Reject stale contact material alone"),Right->GetMaterial(7)==Outfit->GetMaterial(0) &&
        Left->GetMaterial(7)==Outfit->GetMaterial(0) && !ArenaView::MatchesCharacterGrip(Right,false) &&
        !ArenaView::MatchesCharacterGrip(Left,true));
    Hero->UpdateViewModel(State,0.f);
    TestTrue(TEXT("Restores contact material on both stationary hands"),Matched() &&
        Right->GetMaterial(8)==Outfit->GetMaterial(0) && Left->GetMaterial(8)==Outfit->GetMaterial(0) &&
        Signal==Model->GripSignal.Get());
    ArenaView::Review.Item=&ArenaCatalog::Rows(TEXT("salt"))[3];
    Hero->UpdateViewModel(State,0.f);
    TestTrue(TEXT("Tactical handoff"),Matched() && Model->bTacticalGrip && Model->bTacticalSupport);
    ArenaView::Review.Item=&ArenaCatalog::Rows(TEXT("instafreeze"))[0];
    Hero->UpdateViewModel(State,0.f);
    TestTrue(TEXT("Glacier restores Field"),Matched() && !Model->bTacticalGrip && !Model->bTacticalSupport);
    Wear(nullptr);
    TestTrue(TEXT("Outfit loss clears both overrides"),Fallback() && !ArenaView::MatchesCharacterGrip(Left,true));

    // Lance is a separate arm-only path. Swap on the same mounted receiver
    // and then go back to the same carbine components at zero elapsed time.
    ArenaView::Review.Item=&ArenaCatalog::Rows(TEXT("beam"))[0];
    Hero->UpdateViewModel(State,0.f);
    auto* Arm=Model->LanceArm.Get();
    if(!TestTrue(TEXT("Lance waits for the outfit"),Arm && !Arm->GetStaticMesh())) return false;
    for(int32 I=0;I<Skins.Num();++I){
        Wear(Skins[I]);
        const FString Path=FString(TEXT("/Game/Rigs/FirstPerson/SM_Arm_"))+Names[I];
        if(!TestTrue(FString::Printf(TEXT("Seated forearm %s"),Names[I]),Model->LanceArm.Get()==Arm &&
            Arm->IsVisible() && Arm->IsRegistered() && !Arm->bHiddenInGame && Arm->GetOwner()==Hero &&
            Arm->GetStaticMesh()==LoadObject<UStaticMesh>(nullptr,*Path) && ArenaView::MatchesCharacter(Arm) &&
            Right->bHiddenInGame && !Left->IsVisible())) return false;
    }
    Wear(nullptr);
    TestTrue(TEXT("Lance drops a stale arm"),!Arm->GetStaticMesh());
    const TWeakObjectPtr<UStaticMeshComponent> PriorArm=Arm;
    ArenaView::Review.Item=&ArenaCatalog::Base[0];
    Wear(Skins[0]);
    if(!TestTrue(TEXT("Carbine restores both grips without a third arm"),!Model->LanceArm.IsValid() &&
        !PriorArm.IsValid() && Matched() && Bound(Hero,Right,Names[0],false) && Bound(Hero,Left,Names[0],true) &&
        Committed(Right) && Committed(Left))) return false;

    // Use the actual DM respawn camera and inventory lookup. A watched
    // player can receive an outfit while already in the viewer's camera.
    ArenaView::Review={};
    auto* Focus=World->SpawnActor<AArenaRunner>(FVector(600.,0.,0.),FRotator::ZeroRotator);
    auto* Card=World->SpawnActor<AArenaPlayer>();
    if(!Focus || !Card) return false;
    Focus->SetPlayerState(Card);
    Focus->GetMesh()->EmptyOverrideMaterials();
    Focus->GetMesh()->SetSkeletalMesh(Skins[1]);
    Hero->Health=0;
    Hero->RespawnFocus=Focus;
    Hero->UpdateRespawnView(PC,State);
    Hero->UpdateViewModel(State,0.f);
    Focus->UpdateViewModel(State,0.f);
    auto* Watched=Focus->ViewModel.Get();
    if(!TestTrue(TEXT("Follow uses subject hands, hides observer hands"),PC->GetViewTarget()==Focus &&
        !Right->IsVisible() && !Left->IsVisible() && Watched && !Watched->PrivateFill.IsValid() &&
        Bound(Focus,Watched->Grip.Get(),Names[1],false) && Bound(Focus,Watched->Support.Get(),Names[1],true))) return false;
    auto* WatchR=Watched->Grip.Get();
    auto* WatchL=Watched->Support.Get();
    Focus->GetMesh()->SetSkeletalMesh(Skins[4]);
    if(!TestNotNull(TEXT("Follow team material"),Focus->GetMesh()->CreateDynamicMaterialInstance(0))) return false;
    Focus->UpdateViewModel(State,0.f);
    TestTrue(TEXT("Follow rebinds Commando on both sides in one update"),
        WatchR==Watched->Grip.Get() && WatchL==Watched->Support.Get() &&
        Bound(Focus,WatchR,Names[4],false) && Bound(Focus,WatchL,Names[4],true) &&
        Committed(WatchR) && Committed(WatchL));
    Wear(Skins[2]);
    Hero->Health=100;
    Hero->RespawnFocus=nullptr;
    Hero->UpdateRespawnView(PC,State);
    Focus->UpdateViewModel(State,0.f);
    Hero->UpdateViewModel(State,0.f);
    TestTrue(TEXT("Return displays the outfit changed while watching"),PC->GetViewTarget()==Hero &&
        !WatchR->IsVisible() && !WatchL->IsVisible() && Matched() &&
        Bound(Hero,Right,Names[2],false) && Bound(Hero,Left,Names[2],true));

    // During a held grenade the fore-end is dormant. Rebind the *visible*
    // left hand immediately and the other one on its first frame back.
    auto* RelayState=World->SpawnActor<ARelayState>();
    auto* Courier=World->SpawnActor<ARelayRunner>(FVector(-600.,0.,0.),FRotator::ZeroRotator);
    if(!Courier || !RelayState || !RelayState->Alloy) return false;
    World->SetGameState(RelayState);
    RelayState->GameModeClass=ARelayMode::StaticClass();
    RelayState->Playlist=TEXT("CTF");
    RelayState->bFromLobby=RelayState->Ready=true;
    PC->Possess(Courier);
    PC->SetViewTarget(Courier);
    Courier->RelayRole=Relay::Courier;
    Courier->GetMesh()->EmptyOverrideMaterials();
    Courier->GetMesh()->SetSkeletalMesh(Skins[3]);
    auto Step=[&]{Courier->UpdateViewModel(RelayState,0.f);};
    Step();
    auto* Field=Courier->ViewModel.Get();
    if(!TestTrue(TEXT("Courier begins supported"),Field && Bound(Courier,Field->Support.Get(),Names[3],true))) return false;
    auto* ForeEnd=Field->Support.Get();
    Courier->PrimeStartedAt=RelayState->GetServerWorldTimeSeconds();
    Step();
    auto* Prime=Field->PrimeHand.Get();
    if(!TestTrue(TEXT("Held shell swaps to character left"),Prime && Prime!=ForeEnd &&
        Bound(Courier,Prime,Names[3],true) && !ForeEnd->IsVisible() && Field->PrimeProp.IsValid())) return false;
    const auto Grasp=Prime->GetComponentSpaceTransforms();
    auto Holding=[&](const TCHAR* Name){
        if(Field->PrimeHand.Get()!=Prime || ForeEnd->IsVisible() || !Field->PrimeProp.IsValid() ||
           !Field->PrimeProp->IsVisible() || Field->PrimeProp->GetAttachParent()!=Prime ||
           !Bound(Courier,Field->Grip.Get(),Name,false) || !Bound(Courier,Prime,Name,true) || !Committed(Prime) ||
           Grasp.Num()!=Prime->GetComponentSpaceTransforms().Num()) return false;
        for(int32 I=0;I<Grasp.Num();++I)
            if(!Grasp[I].Equals(Prime->GetComponentSpaceTransforms()[I],.01)) return false;
        return true;
    };
    Courier->GetMesh()->SetSkeletalMesh(Skins[4]);
    Step();
    TestTrue(TEXT("Same held shell rebinds Commando without losing finger pose"),Holding(Names[4]));
    if(!TestNotNull(TEXT("Prime team material"),Courier->GetMesh()->CreateDynamicMaterialInstance(0))) return false;
    Step();
    TestTrue(TEXT("Held grenade shares the replacement team material"),Holding(Names[4]));
    Courier->PrimeStartedAt=-1.f;
    Step();
    TestTrue(TEXT("Release restores the refreshed support only"),!Prime->IsVisible() &&
        Field->PrimeProp.IsValid() && !Field->PrimeProp->IsVisible() && Field->Support.Get()==ForeEnd &&
        Bound(Courier,ForeEnd,Names[4],true) && Committed(ForeEnd));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaThrowMotionTest,"ModArena.Salt.GrenadeMotion",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaThrowMotionTest::RunTest(const FString&)
{
    using ArenaView::ThrowWeight;
    TestEqual(TEXT("Ready before release"),ThrowWeight(.55,false,false),0.f);
    TestEqual(TEXT("Clears the sight line"),ThrowWeight(.35,false,false),1.f);
    TestEqual(TEXT("Recovers on deadline"),ThrowWeight(0.,false,false),0.f);
    TestEqual(TEXT("Stable weapon"),ThrowWeight(.35,true,false),0.f);
    TestTrue(TEXT("Small dip in reduced mode"),ThrowWeight(.35,false,true)<=.16f);
    return true;
}
#endif

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "StaticMeshCompiler.h"
#include "StaticMeshResources.h"

TArray<FTransform> ArenaView::SleeveEntrySamples(double Fit,double Ratio)
{
    TArray<FTransform> Samples;
    FViewMotion Draw;
    FWeaponHandling Handling;
    const auto Frame=Framing(EForm::Sleeve,Ratio);
    for(int32 I=0;I<=30;++I){
        const float Dt=I?1.f/60:0.f;
        const FRotator Facing(0.,7.*I,0.);
        auto Step=Draw.Advance(Dt,Fit,Facing.Yaw,.8f,0.f,true,false,false,
            I>=14?FMath::Max(0.f,.085f-(I-14)/60.f):0.f,0.f,0.f,0.f,true);
        Handling.Advance(Step.Body,FHandlingProfile::For(EForm::Sleeve),Facing,Dt,Fit,true,I==14);
        Samples.Add(Frame.Apply(Step.Body,Fit));
    }
    return Samples;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaSleeveEntryTest,"ModArena.Gear.SleeveEntry",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaSleeveEntryTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Sleeve world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Hero=World->SpawnActor<AArenaRunner>();
    if(!TestTrue(TEXT("Sleeve camera"),Hero && PC && State && State->Alloy)) return false;
    State->bFromLobby=State->Ready=true;
    State->Playlist=TEXT("INSTAGIB");
    PC->SetAsLocalPlayerController();
    PC->Possess(Hero);
    PC->SetViewTarget(Hero);
    Hero->bStableView=Hero->bReduced=false;
    Hero->EffectsPreset=1;
    auto* Outfit=Hero->GetMesh();
    auto* Stock=Outfit->GetSkeletalMeshAsset();
    auto Wear=[&](const FString& Name){
        auto* Skin=LoadObject<USkeletalMesh>(nullptr,*(TEXT("/Game/Rigs/Roster/SK_")+Name));
        if(!TestNotNull(Name,Skin)) return false;
        Outfit->EmptyOverrideMaterials();
        Outfit->SetSkeletalMesh(Skin);
        return true;
    };
    if(!Wear(TEXT("Variant_Cryo"))) return false;
    Hero->UpdateViewModel(State,.016f);
    const auto* Model=Hero->ViewModel.Get();
    if(!TestTrue(TEXT("Sleeve arm"),Model && Model->LanceArm.IsValid())) return false;
    auto* Arm=Model->LanceArm.Get();
    auto Seated=[&]{return Arm->GetRelativeTransform().Equals(FTransform::Identity,.0001);};
    TestTrue(TEXT("Character starts seated and private"),Arm->bOnlyOwnerSee && Seated());
    TestTrue(TEXT("First entry uses actual Cryo arm"),ArenaView::MatchesCharacter(Arm));
    const auto EntryPose=Arm->GetRelativeTransform();
    if(!Wear(TEXT("Q3_Ranger"))) return false;
    Hero->UpdateViewModel(State,0.f);
    TestTrue(TEXT("Outfit swap retains mount"),ArenaView::MatchesCharacter(Arm) && Arm->GetRelativeTransform().Equals(EntryPose));
    Hero->Flash=.085f;
    Hero->UpdateViewModel(State,.1f);
    TestTrue(TEXT("Immediate shot with arm seated"),Model->Mechanism.Active && Seated());
    Hero->Flash=0.f;
    Hero->bMenu=true;
    Hero->UpdateViewModel(State,.016f);
    TestTrue(TEXT("Interrupted arm seated while hidden"),!Model->Body->IsVisible() && !Arm->IsVisible() && Seated());
    Hero->bMenu=false;
    Hero->UpdateViewModel(State,.016f);
    TestTrue(TEXT("Menu interrupt does not replay entry"),Seated());
    ++Hero->Wounds.Life;
    Hero->UpdateViewModel(State,.14f);
    Model->Body->SetVisibility(false,true);
    Hero->bCleanView=true;
    Hero->UpdateViewModel(State,.01f);
    Hero->bCleanView=false;
    Hero->UpdateViewModel(State,.01f);
    TestTrue(TEXT("Interrupted external hide resumes seated"),Arm->IsVisible() && Seated());
    for(int32 Hz:{24,60,144}){
        Hero->Health=0;
        Hero->UpdateViewModel(State,.01f);
        Hero->Health=100;
        ++Hero->Wounds.Life;
        for(int32 I=0;I<Hz/2;++I){
            Hero->UpdateViewModel(State,1.f/Hz);
            if(!TestTrue(TEXT("Respawn keeps arm inside cuff"),Seated() && ArenaView::MatchesCharacter(Arm))) return false;
        }
        TestTrue(TEXT("Arm reaches exact seat"),Seated());
    }
    for(int32 Mode:{0,1,2,3}){
        ++Hero->Wounds.Life;
        Hero->UpdateViewModel(State,.14f);
        Hero->bReduced=Mode==0;
        Hero->bStableView=Mode==1;
        Hero->EffectsPreset=Mode==2?0:1;
        Hero->UpdateViewModel(State,Mode==3?.56f:.016f);
        Hero->bReduced=Hero->bStableView=false;
        Hero->EffectsPreset=1;
        Hero->UpdateViewModel(State,.016f);
        TestTrue(TEXT("Disabling motion or hitch keeps arm seated"),Seated());
    }
    // Change character, then material only, without switching weapons or respawning.
    for(const FString& Name:TArray<FString>{TEXT("CS_CT"),TEXT("CS_T"),TEXT("UT_Xan"),TEXT("UT_Commando"),
        TEXT("Q3F_Trooper"),TEXT("Q3_Ranger"),TEXT("Q3_Visor"),TEXT("Variant_Cryo")}){
        if(!Wear(Name)) return false;
        Hero->UpdateViewModel(State,.016f);
        if(!TestTrue(*Name,ArenaView::MatchesCharacter(Arm) && Seated() && Model->LanceArm.Get()==Arm &&
            Arm->GetStaticMesh()->GetName()==TEXT("SM_Arm_")+Name && Arm->GetStaticMesh()->GetNumLODs()==1)) return false;
        auto* Team=Outfit->CreateDynamicMaterialInstance(0);
        Hero->UpdateViewModel(State,.016f);
        TestTrue(TEXT("Live team material follows pawn"),Team && Arm->GetMaterial(0)==Team && ArenaView::MatchesCharacter(Arm));
        UE_LOG(LogTemp,Display,TEXT("CHARACTER_ARM skin=%s arm=%s live=%d"),*Name,*Arm->GetStaticMesh()->GetName(),int32(Team && Arm->GetMaterial(0)==Team));
    }
    Outfit->EmptyOverrideMaterials();
    Outfit->SetSkeletalMesh(Stock);
    Hero->UpdateViewModel(State,.016f);
    TestNull(TEXT("Undressed pawn cannot retain another skin"),Arm->GetStaticMesh());
    if(!Wear(TEXT("Variant_Cryo"))) return false;
    Hero->UpdateViewModel(State,.016f);
    TestTrue(TEXT("Delayed dressing restores arm without replay"),ArenaView::MatchesCharacter(Arm) && Seated());
    return !HasAnyErrors();
}

#include "Conversion/CircuitMode.h"
#include "Conversion/CircuitPlay.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaDuetCameraTest,"ModArena.Gear.DuetCamera",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaDuetCameraTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Hero=World->SpawnActor<AArenaRunner>();
    auto* Local=World->SpawnActor<AArenaPlayer>();
    auto* Gear=Hero?Hero->FindComponentByClass<UArenaGear>():nullptr;
    if(!State || !PC || !Local || !Gear || !State->Alloy) return false;
    World->SetGameState(State);
    State->GameModeClass=ACircuitMode::StaticClass();
    State->bFromLobby=State->Ready=true;
    State->bLobbyOpen=false;
    State->Playlist=TEXT("DM");
    State->Warmup=0;
    PC->SetAsLocalPlayerController();
    PC->Possess(Hero);
    PC->SetViewTarget(Hero);
    Local->SetPlayerId(1);
    Hero->SetPlayerState(Local);
    Hero->Health=100;
    Hero->bReduced=Hero->bStableView=false;
    Hero->EffectsPreset=1;
    auto* Outfit=Hero->GetMesh();
    auto* Xan=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Rigs/Roster/SK_UT_Xan"));
    if(!Outfit || !TestNotNull(TEXT("Duet owner outfit"),Xan)) return false;
    Outfit->EmptyOverrideMaterials();
    Outfit->SetSkeletalMesh(Xan);
    Gear->Local.Selected=Gear->Equipped=CircuitPlay::Duet;
    Hero->UpdateViewModel(State,.1f);
    auto* Rig=Hero->ViewModel.Get();
    if(!TestTrue(TEXT("Starts with one camera pistol"),Rig && !Rig->Offhand &&
        Rig->Form==ArenaCatalog::EForm::Duet && Rig->Mechanism.Part.IsValid())) return false;
    if(!TestTrue(TEXT("Dropped pistol granted once"),Gear->GrantDualDuet() && !Gear->GrantDualDuet())) return false;
    for(int32 I=0;I<32;++I) Hero->UpdateViewModel(State,.02f);
    auto* Left=Rig->Offhand.Get();
    if(!TestTrue(TEXT("Private complete mirrored second rig"),Left && Left->Collector.IsValid() &&
        Left->Grip.IsValid() && Left->Mechanism.Part.IsValid() && Left->Body->IsVisible() &&
        Left->Body->bOnlyOwnerSee && Left->Grip->bOnlyOwnerSee && Left->Collector->bOnlyOwnerSee &&
        Left->Body->GetRelativeScale3D().Y<0. && Left->Body->GetRelativeLocation().Y<0. &&
        Rig->Body->GetRelativeLocation().Y>0. && Left->Collector->GetStaticMesh()==Rig->Collector->GetStaticMesh() &&
        Left->Mechanism.Part!=Rig->Mechanism.Part && Left->Trim!=Rig->Trim)) return false;
    auto Matched=[&]{
        return ArenaView::MatchesCharacterGrip(Rig->Grip.Get(),false) &&
            ArenaView::MatchesCharacterGrip(Left->Grip.Get(),true) &&
            Left->GripBones.RootBoneName==TEXT("WristRig_L") &&
            Left->Grip->GetRelativeScale3D().Y<0. && Left->Grip->GetComponentScale().Y>0.;
    };
    if(!TestTrue(TEXT("Duet uses the actual left outfit and unreflected skin"),Matched())) return false;
    // Compare each posed joint and three skin-space offsets in the respective
    // pistol's local space. World coordinates differ throughout recoil.
    using FProbes=TArray<FVector>;
    auto Sample=[](const FArenaViewModel& Hand,FProbes& Points){
        Points.Reset();
        const auto& Bones=Hand.GripBones;
        const auto& Pose=Hand.Grip->GetComponentSpaceTransforms();
        const FVector Sign(1.,Hand.bDuetLeft?-1.:1.,1.);
        const FTransform& GripWorld=Hand.Grip->GetComponentTransform();
        const FTransform& BodyWorld=Hand.Body->GetComponentTransform();
        for(int32 J=0;J<FArenaGripBoneCache::BoneCount;++J){
            const int32 Bone=Bones.SkeletonIndices[J];
            if(!Bones.bValid[J] || !Pose.IsValidIndex(Bone)) return false;
            const auto& Bind=Bones.RefCS[J];
            for(const auto& Axis:{FVector::ZeroVector,FVector::ForwardVector,FVector::RightVector,FVector::UpVector}){
                const FVector Local=Bind.InverseTransformPosition(Bind.GetLocation()+Axis*Sign);
                const FVector At=BodyWorld.InverseTransformPosition(GripWorld.TransformPosition(Pose[Bone].TransformPosition(Local)));
                if(At.ContainsNaN()) return false;
                Points.Add(At);
            }
        }
        return true;
    };
    auto Same=[](const FProbes& A,const FProbes& B){
        if(A.Num()!=4*FArenaGripBoneCache::BoneCount || B.Num()!=A.Num()) return false;
        for(int32 J=0;J<A.Num();++J) if(!A[J].Equals(B[J],.005)) return false;
        return true;
    };
    FProbes Rest,OffRest,Trigger,Squeeze;
    if(!TestTrue(TEXT("Duet mirrored grip at idle"),Sample(*Rig,Rest) && Sample(*Left,OffRest) &&
        Same(Rest,OffRest))) return false;
    for(int32 I=0;I<4;++I){
        Rig->CycleFrame=MAX_uint64;
        Hero->HasteTime=I%2?1.f:0.f;
        Hero->LocalPulsePeriod=UArenaGear::Delay(Hero,I>=2);
        Hero->Flash=.085f;
        Hero->UpdateViewModel(State,.015f);
        auto* Active=I%2?Left:Rig;
        auto* Idle=I%2?Rig:Left;
        const float Nominal=(I>=2?.125f:.240f)*.55f*2.f*(I%2?.74f:1.f);
        TestTrue(TEXT("Per-hand period follows both triggers and Haste"),
            FMath::IsNearlyEqual(Active->Mechanism.ShotPeriod,Nominal,.0001f));
        TestTrue(TEXT("Only firing hand cycles and lights"),Active->Mechanism.Active &&
            !Idle->Mechanism.Active && !Active->Core->GetRelativeScale3D().IsNearlyZero() &&
            Idle->Core->GetRelativeScale3D().IsNearlyZero() && Rig->MuzzleLight.IsValid() &&
            Rig->MuzzleLight->GetAttachParent()==Active->Core.Get());
        Hero->UpdateViewModel(State,0.f);
        TestEqual(TEXT("Repeated camera query preserves side"),Rig->LastLeft,bool(I%2));
        TestTrue(TEXT("A delayed glint retains the firing pistol even after another shot"),
            Hero->FiringCollector(uint8(Rig->Form),!Rig->LastLeft)==Idle->Collector.Get() &&
            Hero->FiringCollector(uint8(Rig->Form))==Active->Collector.Get());
        FProbes Fired,Quiet,Recovery;
        if(!TestTrue(TEXT("Active index flexes while idle hand stays seated"),Matched() &&
            Sample(*Active,Fired) && Sample(*Idle,Quiet) && Same(Rest,Quiet) &&
            !Fired[4*4].Equals(Rest[4*4],.005))) return false;
        Hero->Flash=0.f;
        Hero->UpdateViewModel(State,.18f);
        if(!TestTrue(TEXT("Regrip moves the middle finger on the firing side"),
            Active->Handling.Pressure>.1 && Sample(*Active,Recovery) &&
            !Recovery[4*7].Equals(Rest[4*7],.005))) return false;
        if(I%2){
            TestTrue(TEXT("Both Duet grips match during discharge and recovery"),
                Same(Trigger,Fired) && Same(Squeeze,Recovery));
        }else{
            Trigger=Fired;
            Squeeze=Recovery;
        }
        Hero->UpdateViewModel(State,.30f);
        TestTrue(TEXT("Both hands reseat after cooldown"),Sample(*Rig,Quiet) && Same(Rest,Quiet) &&
            Sample(*Left,Quiet) && Same(Rest,Quiet));
        TestTrue(TEXT("Pair idle indicators agree"),Rig->Trim->K2_GetVectorParameterValue(TEXT("Signal")).Equals(
            Left->Trim->K2_GetVectorParameterValue(TEXT("Signal")),.001f));
    }
    Hero->HasteTime=0.f;
    auto* Fabric=Outfit->CreateDynamicMaterialInstance(0);
    Hero->UpdateViewModel(State,0.f);
    TestTrue(TEXT("Team MID reaches both Duet arms and hands"),Fabric && Matched() &&
        Left->Grip->GetMaterial(7)==Fabric && Rig->Grip->GetMaterial(7)==Fabric &&
        Left->Grip->GetMaterial(8)==Fabric && Rig->Grip->GetMaterial(8)==Fabric);
    auto* Trooper=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Rigs/Roster/SK_Q3F_Trooper"));
    if(!TestNotNull(TEXT("Duet replacement outfit"),Trooper)) return false;
    Outfit->EmptyOverrideMaterials();
    Outfit->SetSkeletalMesh(Trooper);
    Hero->UpdateViewModel(State,0.f);
    TestTrue(TEXT("Equipped pistols follow a roster swap together"),Matched() &&
        Left->Grip->IsVisible() && Rig->Grip->IsVisible() &&
        Left->Grip->GetMaterial(8)!=Fabric && Rig->Grip->GetMaterial(8)!=Fabric);
    Gear->Local.Selected=Gear->Equipped=CircuitPlay::ImpactHammer;
    Hero->UpdateViewModel(State,.01f);
    TestTrue(TEXT("Switch clears pair"),!Left->Body->IsVisible() && !Left->Grip->IsVisible());
    Gear->Local.Selected=Gear->Equipped=CircuitPlay::Duet;
    Hero->UpdateViewModel(State,.01f);
    Rig->CycleFrame=MAX_uint64;
    Hero->Flash=.085f;
    Hero->UpdateViewModel(State,.01f);
    TestTrue(TEXT("Right lamp recovers after left shot and switch"),!Rig->LastLeft &&
        Rig->MuzzleLight.IsValid() && Rig->MuzzleLight->IsVisible() && Rig->MuzzleLight->Intensity>0.f &&
        Rig->MuzzleLight->GetAttachParent()==Rig->Core.Get());
    // Drive the same prediction helper used by the autonomous client. No
    // server-side casts are injected into this camera-only test.
    auto Predict=[&](bool Hidden,bool Fire){
        Hero->bCleanView=Hidden;
        Hero->Flash=Fire?.085f:0.f;
        if(Fire) Gear->PredictDuetShot();
        Rig->CycleFrame=MAX_uint64;
        Hero->UpdateViewModel(State,.01f);
    };
    Predict(false,true);
    TestFalse(TEXT("Predicted pair starts right"),Rig->LastLeft);
    Predict(true,false);
    Predict(false,true);
    TestTrue(TEXT("Hiding camera preserves next left shot"),Rig->LastLeft);
    Predict(true,true);
    Predict(false,true);
    TestTrue(TEXT("Hidden right trigger advances next visible shot"),Rig->LastLeft);
    Hero->Health=0;
    Hero->UpdateViewModel(State,.01f);
    TestTrue(TEXT("Both camera pistols hidden on death"),!Rig->Body->IsVisible() && !Left->Body->IsVisible());
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaRelayPrimeTest,"ModArena.Gear.RelayPrime",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaRelayPrimeTest::RunTest(const FString&)
{
    using K=ERelayGrenadeKind;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<ARelayState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Hero=World->SpawnActor<ARelayRunner>();
    auto* Other=World->SpawnActor<ARelayRunner>(FVector(500.,0.,0.),FRotator::ZeroRotator);
    auto* Card=World->SpawnActor<AArenaPlayer>();
    if(!State || !PC || !Hero || !Other || !Card || !State->Alloy) return false;
    World->SetGameState(State);
    State->GameModeClass=ARelayMode::StaticClass();
    State->Playlist=TEXT("CTF");
    State->bFromLobby=State->Ready=true;
    State->bLobbyOpen=false;
    State->Warmup=0;
    State->Winner=-1;
    World->TimeSeconds=5.;
    PC->SetAsLocalPlayerController();
    PC->Possess(Hero);
    PC->SetViewTarget(Hero);
    Card->Team=0;
    Card->SetPlayerId(1);
    Hero->SetPlayerState(Card);
    Hero->Health=100;
    Hero->RelayRole=Relay::Courier;
    Hero->bReduced=Hero->bStableView=false;
    Hero->EffectsPreset=1;
    auto Step=[&]{Hero->UpdateViewModel(State,.016f);};
    Step();
    auto* Rig=Hero->ViewModel.Get();
    if(!TestTrue(TEXT("Idle Courier supports the fore-end without a prime rig"),
        Rig && !Rig->PrimeProp.IsValid() && Rig->Support.IsValid() && Rig->Support->IsVisible())) return false;
    auto* FieldSignal=Rig->GripSignal.Get();
    Hero->RelayRole=Relay::Spy;
    Hero->RelayWeaponSlot=1;
    Step();
    TestTrue(TEXT("Spy knife keeps field materials and the team wrist"),
        Rig->Form==ArenaCatalog::EForm::Knot && !Rig->bTacticalGrip && FieldSignal && Rig->GripSignal.Get()==FieldSignal);
    Hero->RelayRole=Relay::Courier;
    Hero->RelayWeaponSlot=0;
    Step();
    auto Private=[](const UPrimitiveComponent* Part){
        return Part && Part->IsRegistered() && Part->IsVisible() && Part->bOnlyOwnerSee &&
            !Part->bOwnerNoSee && !Part->IsCollisionEnabled() && !Part->CastShadow &&
            Part->FirstPersonPrimitiveType==EFirstPersonPrimitiveType::FirstPerson;
    };
    auto Hidden=[&]{
        return !Rig->PrimeProp->IsVisible() && !Rig->PrimeHand->IsVisible();
    };
    auto InCamera=[&]{
        return Rig->PrimeProp->GetRelativeTransform()*Rig->PrimeHand->GetRelativeTransform()*Rig->Body->GetRelativeTransform();
    };
    auto Light=[&]{return Rig->PrimeLight->K2_GetVectorParameterValue(TEXT("Signal"));};
    const auto Ammo=Hero->GrenadeStock;
    Hero->PrimeStartedAt=5.f;
    Step();
    if(!TestTrue(TEXT("Confirmed hold replaces the support with one owner-only grasp"),
        Private(Rig->PrimeHand.Get()) && Private(Rig->PrimeProp.Get()) &&
        Rig->PrimeProp->GetAttachParent()==Rig->PrimeHand.Get() && Rig->PrimeHand->GetAttachParent()==Rig->Body.Get() &&
        Rig->PrimeProp->GetStaticMesh() && Rig->PrimeProp->GetStaticMesh()->GetFName()==TEXT("SM_CrewConc158") &&
        Rig->PrimeLight.IsValid() && !Rig->Support->IsVisible() && Rig->Grip->IsVisible())) return false;
    const auto Start=InCamera();
    World->TimeSeconds=5.25;
    Step();
    const auto Seat=InCamera();
    TestTrue(TEXT("Left of aim after the rise with confirmed fuse color"),
        Seat.GetLocation().Y<-10. && Seat.GetLocation().Z>Start.GetLocation().Z+15. &&
        Light().Equals(RelayBlast::PrimeSignal(K::Conc,.25f,false),.001f));
    Hero->Flash=.085f;
    Step();
    TestTrue(TEXT("Primary recoil preserves independent grasp"),
        Rig->Collector->IsVisible() && InCamera().Equals(Seat,.001) && !Rig->Support->IsVisible());
    Hero->Flash=0.f;
    World->TimeSeconds=6.;
    Hero->ReloadEnd=6.4f;
    Step();
    TestTrue(TEXT("Reload cannot add a third hand"),InCamera().Equals(Seat,.001) && !Rig->Support->IsVisible());
    Hero->ReloadEnd=0.f;
    Hero->bMenu=true;
    Step();
    TestTrue(TEXT("Menu conceals both parts"),Hidden());
    Hero->bMenu=false;
    Hero->PrimeStartedAt=-1.f;
    Step();
    TestTrue(TEXT("Release during concealment restores only the support"),Hidden() && Rig->Support->IsVisible());
    Hero->PrimeStartedAt=6.f;
    Hero->RelayRole=Relay::Mender;
    Hero->RelayWeaponSlot=1;
    for(int32 Control=0;Control<3;++Control){
        Hero->bStableView=Control==0;
        Hero->bReduced=Control==1;
        Hero->EffectsPreset=Control==2?0:1;
        Step();
        TestTrue(TEXT("Comfort settings seat the Mender's prop immediately with a steady signal"),
            Rig->PrimeHand->IsVisible() && Rig->PrimeKind==K::Conc && InCamera().GetLocation().Z>-15. &&
            Light().Equals(RelayBlast::PrimeSignal(K::Conc,0.f,true),.001f));
    }
    Hero->EffectsPreset=1;
    Hero->RelayRole=Relay::Engineer;
    Hero->RelayWeaponSlot=0;
    World->TimeSeconds=8.;
    Step();
    if(!TestTrue(TEXT("Engineer equips only the second shell with its own signal"),
        Private(Rig->PrimeProp.Get()) && Rig->PrimeProp->GetStaticMesh() &&
        Rig->PrimeProp->GetStaticMesh()->GetFName()==TEXT("SM_CrewEMP158") && Rig->PrimeLight.IsValid() &&
        Light().Equals(RelayBlast::PrimeSignal(K::EMP,2.f,false),.001f))) return false;
    Hero->bRoleMenu=true;
    Step();
    TestTrue(TEXT("Role menu hides private equipment"),Hidden());
    Hero->bRoleMenu=false;
    Step();
    TestTrue(TEXT("A still-active hold survives the menu"),Rig->PrimeProp->IsVisible());
    PC->SetViewTarget(Other);
    Step();
    Other->PrimeStartedAt=6.f;
    Other->UpdateViewModel(State,.016f);
    TestTrue(TEXT("Leaving the camera hides the owner and never shows a remote prime"),
        Hidden() && (!Other->ViewModel || !Other->ViewModel->PrimeProp.IsValid()));
    PC->SetViewTarget(Hero);
    Step();
    TestTrue(TEXT("Returning to a live hold resumes the owner signal"),Rig->PrimeProp->IsVisible());
    World->TimeSeconds=10.;
    Step();
    TestTrue(TEXT("At four seconds remove the prop before a delayed network reset"),Hidden());
    Hero->PrimeStartedAt=10.f;
    World->TimeSeconds=10.25;
    for(const auto Role:{Relay::Anchor,Relay::Kite,Relay::Spy}){
        Hero->RelayRole=Role;
        Step();
        if(!TestTrue(TEXT("Only the local Frag carrier sees the held amber shell after changing roles"),
            Private(Rig->PrimeHand.Get()) && Private(Rig->PrimeProp.Get()) && !Rig->Support->IsVisible() &&
            Rig->PrimeKind==K::Frag && Rig->PrimeProp->GetStaticMesh() &&
            Rig->PrimeProp->GetStaticMesh()->GetFName()==TEXT("SM_Crew_Frag") &&
            Rig->PrimeLight.IsValid() && Light().Equals(FLinearColor(1.f,.64f,.10f)*2.5f,.001f))) return false;
    }
    struct FPrimeCheck { uint8 Role; K Kind; const TCHAR* Mesh; FVector Seat; };
    const FPrimeCheck Cases[]={
        {Relay::Warden,K::MIRV,TEXT("SM_CrewMIRV158"),{.17,1.26,-13.22}},
        {Relay::Pyro,K::Napalm,TEXT("SM_CrewNapalm158"),{.09,1.215,-10.65}},
        {Relay::Weaver,K::MIRV,TEXT("SM_CrewMIRV158"),{.17,1.26,-13.22}}
    };
    for(const auto& Case:Cases){
        Hero->RelayRole=Case.Role;
        Step();
        const auto Expected=RelayBlast::PrimeSignal(Case.Kind,.25f,false);
        if(!TestTrue(FString::Printf(TEXT("Relay role %d uses the fitted %s and its own live signal"),Case.Role,Case.Mesh),
            Private(Rig->PrimeHand.Get()) && Private(Rig->PrimeProp.Get()) && !Rig->Support->IsVisible() &&
            Rig->PrimeKind==Case.Kind && Rig->PrimeProp->GetStaticMesh() &&
            Rig->PrimeProp->GetStaticMesh()->GetFName()==FName(Case.Mesh) &&
            Rig->PrimeProp->GetRelativeLocation().Equals(Case.Seat,.001) && Rig->PrimeLight.IsValid() &&
            Rig->PrimeProp->GetRelativeRotation().Equals(FRotator(0.,Case.Kind==K::MIRV?76.:39.,0.),.01) &&
            Rig->PrimeProp->GetRelativeScale3D().Equals(FVector(Case.Kind==K::MIRV?.778:1.1),.001) &&
            Expected.R+Expected.G+Expected.B>0.f && Light().Equals(Expected,.001f))) return false;
    }
    Hero->RelayRole=Relay::Courier;
    Step();
    TestTrue(TEXT("Second hold reuses a visible fitted pair"),Private(Rig->PrimeProp.Get()) && Private(Rig->PrimeHand.Get()));
    TestTrue(TEXT("Release consumes the matching pose"),RelayBlast::HandOffPrime(*Hero,K::Conc,10.1));
    TestFalse(TEXT("First shell retires the held prop on the same tick"),Rig->PrimeProp->IsVisible());
    Step();
    TestTrue(TEXT("Late replicated start never revives an already released hold"),Hidden());
    Hero->PrimeStartedAt=10.2f;
    Step();
    TestFalse(TEXT("An older throw cannot sample the new pose"),RelayBlast::HandOffPrime(*Hero,K::Conc,10.15));
    TestTrue(TEXT("Old release cannot hide a newer prime"),Private(Rig->PrimeProp.Get()));
    Hero->Health=0;
    Step();
    TestTrue(TEXT("Death hides the pair without modifying any gameplay state"),
        Hidden() && Hero->GrenadeStock==Ammo && Hero->PrimeStartedAt==10.2f);
    int32 Props=0,Hands=0;
    TInlineComponentArray<UPrimitiveComponent*> Parts(Hero);
    for(auto* Part:Parts){
        Props+=Part->ComponentHasTag(TEXT("ArenaPrimeProp"));
        Hands+=Part->ComponentHasTag(TEXT("ArenaPrimeHand"));
    }
    TestTrue(TEXT("One reusable pair after role changes"),Props==1 && Hands==1);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaKiteDisplayTest,"ModArena.Gear.KiteDisplay",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaKiteDisplayTest::RunTest(const FString&)
{
    using ArenaCatalog::EForm;
    const float Delay=ArenaCatalog::Rows(TEXT("relay"))[Relay::Kite].DelayMS*.001f;
    Relay::FKiteCharge Hold;
    auto Bars=[&](double Now,float Remaining=0.f){
        return ArenaView::KiteSectors(&Hold,Now,Delay,Remaining).R;
    };
    TestEqual(TEXT("Idle is dark"),Bars(1.),0.f);
    Hold.Set(true,1.);
    TestTrue(TEXT("Two sectors during a short tap"),FMath::IsNearlyEqual(Bars(1.+Delay*.2),2.f));
    Hold.Set(false,1.+Delay*.2);
    TestEqual(TEXT("A cancelled tap leaves no glow"),Bars(1.4),0.f);
    Hold.Set(true,2.);
    Hold.Set(true,2.+Delay*.25);
    TestTrue(TEXT("Midpoint follows actual hold"),FMath::IsNearlyEqual(Bars(2.+Delay*.5),5.f));
    TestTrue(TEXT("Trigger reaches ten sectors at first readiness"),
        Hold.Ready(2.+Delay,Delay) && FMath::IsNearlyEqual(Bars(2.+Delay),10.f));
    TestEqual(TEXT("Discharge starts a fresh fill"),Bars(2.+Delay,Delay),0.f);
    TestTrue(TEXT("Continuous hold follows the next pulse"),
        FMath::IsNearlyEqual(Bars(2.+Delay*1.5,Delay*.5f),5.f));
    Hold.Set(false,3.);
    TestEqual(TEXT("Release interrupts recharge"),Bars(3.,Delay*.1f),0.f);
    TestEqual(TEXT("No owner signal for spectators"),ArenaView::KiteSectors(nullptr,3.,Delay,0.f).R,0.f);
    Hold.Set(true,3.);
    TestTrue(TEXT("A new hold cannot inherit a previous fill"),
        FMath::IsNearlyEqual(Bars(3.+Delay*.1,Delay*.1f),1.f));
    ArenaView::FMechanism Shade;
    Shade.Bind(nullptr,EForm::Kite);
    Shade.Part=NewObject<UStaticMeshComponent>();
    for(bool Alt:{false,true}){
        Shade.Fire(Alt?.67f:Delay,true,Alt);
        Shade.Advance(.04f);
        TestTrue(TEXT("Fixed eye during initial recoil"),Shade.Part->GetRelativeLocation().IsNearlyZero());
        Shade.Advance(.18f);
        TestTrue(TEXT("Outer shade travels four cm"),Shade.Part->GetRelativeLocation().Equals(FVector(-4.,0.,0.),.001));
        Shade.Advance(.16f);
        TestTrue(TEXT("Shade parked before next discharge"),!Shade.Active && Shade.Part->GetRelativeLocation().IsNearlyZero());
    }
    Shade.Fire(Delay,false);
    Shade.Advance(.22f,0.,false);
    TestTrue(TEXT("Reduced motion parks the shade"),!Shade.Active && Shade.Part->GetRelativeLocation().IsNearlyZero());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaToolLightTest,"ModArena.Gear.RelayTools",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaToolLightTest::RunTest(const FString&)
{
    TestEqual(TEXT("Barrier just spent"),ArenaView::ShieldSectors(-.1f).R,0.f);
    TestEqual(TEXT("Half barrier cooldown"),ArenaView::ShieldSectors(.5f).R,6.f);
    TestEqual(TEXT("All twelve segments lit"),ArenaView::ShieldSectors(1.1f).R,12.f);
    ArenaView::FMechanism Warden;
    Warden.Tune=ArenaView::FMechanism::Profile(ArenaCatalog::EForm::Warden);
    Warden.Age=1.;
    const FVector Rim(24.,0.,5.62);
    TestTrue(TEXT("One carousel step about the fixed bore"),
        Warden.Pose(0.).TransformPosition(Rim).Equals(FVector(24.,-5.196152,2.62),.001));
    using E=Relay::EToolOutcome;
    for(bool Still:{false,true}){
        const auto Accent=ArenaView::FMechanism::Profile(ArenaCatalog::EForm::RailPistol).Light;
        const auto Base=ArenaView::RailCell(Accent,0.f,0.f,Still);
        const auto Shot=ArenaView::RailCell(Accent,1.f,0.f,Still);
        const auto Full=ArenaView::RailCell(Accent,1.f,1.f,Still);
        const auto Tail=ArenaView::RailCell(Accent,0.f,.25f,Still);
        TestTrue(TEXT("A shot cannot imitate confirmed support"),
            Base.B>Base.G && Shot.G<=Base.G && Full.G>Full.B && Full.G>Base.G);
        TestTrue(TEXT("Still display keeps a steady aid cue"),
            Still?Base.Equals(Shot) && Full.Equals(Tail):Shot.B<Base.B && Tail.G<Full.G);
        const FLinearColor Idle=ArenaView::ToolDisplay(false,E::None,0.f,Still);
        TArray<FLinearColor> Seen{Idle};
        for(auto Result:{E::Repair,E::Resupply,E::Progress,E::LevelUp,E::Barrier}){
            const auto On=ArenaView::ToolDisplay(false,Result,.82f,Still);
            TestFalse(TEXT("Each service outcome has its own color"),Seen.Contains(On));
            Seen.Add(On);
        }
        TestEqual(TEXT("No contact keeps baseline trace"),ArenaView::ToolDisplay(true,E::None,0.f,Still),FLinearColor::Red);
        for(auto Result:{E::Heal,E::Overheal,E::Cure,E::Debuff}){
            const auto On=ArenaView::ToolDisplay(true,Result,.78f,Still);
            const auto Late=ArenaView::ToolDisplay(true,Result,.21f,Still);
            TestTrue(TEXT("Active waveform replaces idle"),On.R==0.f && On.G>=1.f);
            TestTrue(TEXT("Sweep follows result and respects comfort mode"),
                Still ? On.B==Late.B : Result==E::Debuff ? On.B>Late.B : On.B<Late.B);
        }
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaUtilityCueTest,"ModArena.Gear.UtilityCue",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaUtilityCueTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Utility world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<ASaltRunState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<ASaltRunner>();
    auto* Mate=World->SpawnActor<ASaltRunner>(FVector(600,0,200),FRotator::ZeroRotator);
    auto* Local=World->SpawnActor<AArenaPlayer>();
    auto* Other=World->SpawnActor<AArenaPlayer>();
    auto* Gear=Mate?Mate->FindComponentByClass<UArenaGear>():nullptr;
    auto* Pool=State?State->FindComponentByClass<UArenaGearPool>():nullptr;
    if(!TestTrue(TEXT("Salt presentation"),PC && Viewer && Local && Other && Gear && Pool && State->Alloy)) return false;
    World->SetGameState(State);
    State->GameModeClass=ASaltRunMode::StaticClass();
    State->Playlist=TEXT("SALTRUN");
    State->Flow.Phase="Live";
    State->bFromLobby=State->Ready=true;
    State->bLobbyOpen=false;
    State->Warmup=0;
    PC->SetAsLocalPlayerController();
    PC->Possess(Viewer);
    Local->SetPlayerId(1);
    Other->SetPlayerId(2);
    Local->Team=Other->Team=0;
    Viewer->SetPlayerState(Local);
    Mate->SetPlayerState(Other);
    State->AddPlayerState(Local);
    State->AddPlayerState(Other);
    Viewer->Volume=0.f;
    Viewer->EffectsPreset=1;
    auto Tile=[](const FArenaViewModel* Rig,FLinearColor Expected){
        return Rig && Rig->Trim.IsValid() && Rig->Mechanism.Part.IsValid() && !Rig->Mechanism.Emitter.IsValid() &&
            Rig->Trim->K2_GetVectorParameterValue(TEXT("Signal")).Equals(Expected,.001f);
    };
    for(const int32 Kit:{SaltShop::Chime,SaltShop::Veil}){
        Viewer->Health=Mate->Health=100;
        PC->SetViewTarget(Viewer);
        Viewer->Kit=Mate->Kit=Kit;
        Viewer->Ammo.Equip(Kit);
        Mate->Ammo.Equip(Kit);
        Viewer->bUtilitySpent=false;
        Viewer->ShopNotice.Reset();
        Viewer->UpdateViewModel(State,.016f);
        auto* Rig=Viewer->ViewModel.Get();
        if(!TestTrue(TEXT("Mounted tile available"),Tile(Rig,FLinearColor::Red) &&
           Rig->Collector.IsValid() && Rig->Body.IsValid() && Rig->Core.IsValid())) return false;
        Viewer->ShopNotice=Kit==SaltShop::Chime?SaltShop::NoPatient:SaltShop::RecallBlocked;
        Viewer->ShopNoticeUntil=World->GetTimeSeconds()+1.;
        Viewer->UpdateViewModel(State,.016f);
        TestTrue(TEXT("Denied V preserves charge without a muzzle or action cycle"),
            Tile(Rig,FLinearColor::Blue) && Rig->Core->GetRelativeScale3D().IsNearlyZero() &&
            !Rig->Mechanism.Active && !Viewer->bUtilitySpent);
        Viewer->ShopNoticeUntil=World->GetTimeSeconds();
        Viewer->UpdateViewModel(State,.016f);
        TestTrue(TEXT("Expired notice restores availability"),Tile(Rig,FLinearColor::Red));
        Viewer->bUtilitySpent=true;
        // Check both mesh halves use the very same owner material through the swap.
        const double Now=State->GetServerWorldTimeSeconds();
        Viewer->Ammo.ReloadStart=Now-.8;
        Viewer->Ammo.ReloadEnd=Now+1.2;
        Viewer->UpdateViewModel(State,.016f);
        int32 VisibleReceivers=0;
        for(USceneComponent* Child:Rig->Body->GetAttachChildren()){
            auto* Part=Cast<UStaticMeshComponent>(Child);
            if(!Part || !Part->IsVisible() || !Part->ComponentHasTag(TEXT("ArenaReloadPart")) ||
               Part->ComponentHasTag(TEXT("ArenaReloadMag"))) continue;
            const int32 Slot=Part->GetMaterialIndex(TEXT("Ion"));
            if(Slot!=INDEX_NONE && Part->GetMaterial(Slot)==Rig->Trim.Get()) ++VisibleReceivers;
        }
        TestTrue(TEXT("Reload preserves private spent tile"),Tile(Rig,FLinearColor::Green) &&
            !Rig->Collector->IsVisible() && VisibleReceivers==1);
        Viewer->Ammo.Cancel();
        Viewer->LocalShotFrame=GFrameCounter;
        Rig->CycleFrame=MAX_uint64;
        Viewer->UpdateViewModel(State,.016f);
        Viewer->LocalShotFrame=MAX_uint64;
        TestTrue(TEXT("Primary drives mechanism without refilling utility"),
            Tile(Rig,FLinearColor::Green) && Rig->Collector->IsVisible() && Rig->Mechanism.Active);
        Viewer->bStableView=true;
        Viewer->UpdateViewModel(State,.016f);
        TestTrue(TEXT("Stable view still shows spend"),Tile(Rig,FLinearColor::Green));
        Viewer->bStableView=false;
        Viewer->bUtilitySpent=false;
        Viewer->UpdateViewModel(State,.016f);
        TestTrue(TEXT("Round reset restores availability"),Tile(Rig,FLinearColor::Red));

        // Even with the mate's private values populated on a listen host,
        // observing them must not reveal the charge or invent a firearm cue.
        Viewer->Health=0;
        Mate->bUtilitySpent=true;
        PC->SetViewTarget(Mate);
        Gear->UpdatePresentation(Mate,State,.016f);
        auto* Watched=Mate->ViewModel.Get();
        if(!TestTrue(TEXT("Private state stays off the follow camera"),
            Tile(Watched,FLinearColor::Red) && Gear->HeldFor(uint8(Watched->Form)))) return false;
        const uint32 Before=Gear->ShotSequence();
        Pool->PresentAction(Mate->GetActorLocation(),2,uint8(Kit),true);
        Gear->UpdatePresentation(Mate,State,.016f);
        TestTrue(TEXT("Successful utility skips observer shot and flash"),
            Gear->ShotSequence()==Before && !Watched->Mechanism.Active &&
            Gear->RemoteFlashTime()==0.f && Tile(Watched,FLinearColor::Red));
        Watched->CycleFrame=MAX_uint64;
        Pool->PresentAction(Mate->GetActorLocation(),2,uint8(Kit),false);
        Gear->UpdatePresentation(Mate,State,.016f);
        TestTrue(TEXT("Muted observer still receives the next primary once"),
            Gear->ShotSequence()==Before+1 && Watched->Mechanism.Active && Tile(Watched,FLinearColor::Red));
    }
    // Spectating a teammate must follow the shooter's selector. Keep the
    // mechanical clock live even when the flash and sound are attenuated.
    Viewer->Kit=Mate->Kit=SaltShop::M4A1S;
    Viewer->Ammo.Equip(Viewer->Kit);
    Mate->Ammo.Equip(Mate->Kit);
    for(bool Quiet:{true,false,true}){
        Viewer->bSuppressed=!Quiet;
        Mate->bSuppressed=Quiet;
        Gear->UpdatePresentation(Mate,State,.05f);
        auto* Rig=Mate->ViewModel.Get();
        auto* Led=Gear->HeldAction.Emitter.Get();
        if(!TestTrue(TEXT("Carbine world and camera emitters"),Rig && Led && Rig->Trim.IsValid() &&
            Rig->Core.IsValid() && Gear->HeldFlash.Section!=INDEX_NONE)) return false;
        TestTrue(TEXT("Resolve replicated shooter instead of spectator"),
            SaltPresentation::QuietCarbine(State,2)==Quiet && SaltPresentation::QuietCarbine(State,1)!=Quiet);
        Pool->LastCarbineGlint=-1.f;
        const FVector From=Mate->GetActorLocation()+FVector(0.,0.,55.);
        Pool->PresentPulse(Mate,From,From+FVector(3200.,0.,0.),FVector::ZeroVector,false);
        TestTrue(TEXT("Live tracer retains the shooter's selector"),
            FMath::IsNearlyEqual(Pool->LastCarbineGlint,Quiet?.18f:.68f,.001f));
        Rig->CycleFrame=MAX_uint64;
        const uint32 Before=Gear->ShotSequence();
        Pool->PresentAction(Mate->GetActorLocation(),2,uint8(Mate->Kit),false);
        Gear->UpdatePresentation(Mate,State,.008f);
        const auto Target=SaltPresentation::Selector(Quiet);
        TestTrue(TEXT("Public amber selector stays independent of recoil"),
            Led->K2_GetVectorParameterValue(TEXT("Signal")).Equals(Target,.001f) &&
            Rig->Trim->K2_GetVectorParameterValue(TEXT("Signal")).Equals(Target,.001f));
        TestTrue(TEXT("Selector controls watched flash without losing a shot"),
            Gear->ShotSequence()==Before+1 && Gear->RemoteFlashTime()>0.f &&
            Rig->Core->GetRelativeScale3D().IsNearlyZero()==Quiet);
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaWispCueTest,"ModArena.Gear.WispCue",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaWispCueTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<AArenaRunner>();
    auto* Shooter=World->SpawnActor<AArenaRunner>(FVector(600,0,200),FRotator::ZeroRotator);
    auto* Local=World->SpawnActor<AArenaPlayer>();
    auto* Other=World->SpawnActor<AArenaPlayer>();
    auto* Own=Viewer?Viewer->FindComponentByClass<UArenaGear>():nullptr;
    auto* Gear=Shooter?Shooter->FindComponentByClass<UArenaGear>():nullptr;
    if(!State || !PC || !Local || !Other || !Own || !Gear || !State->Alloy) return false;
    World->SetGameState(State);
    State->GameModeClass=ACircuitMode::StaticClass();
    State->bFromLobby=State->Ready=true;
    State->bLobbyOpen=false;
    State->Playlist=TEXT("DM");
    PC->SetAsLocalPlayerController();
    PC->Possess(Viewer);
    PC->SetViewTarget(Viewer);
    Local->SetPlayerId(1);
    Viewer->SetPlayerState(Local);
    Other->SetPlayerId(2);
    Shooter->SetPlayerState(Other);
    State->AddPlayerState(Other);
    Shooter->Health=Viewer->Health=100;
    State->Layout=TEXT("PumpHouse");
    State->Warmup=0;
    Viewer->Volume=0.f;
    Viewer->bReduced=Viewer->bStableView=false;
    Viewer->EffectsPreset=1;
    auto* Pool=State->FindComponentByClass<UArenaGearPool>();
    constexpr uint8 Slot=CircuitPlay::Wisp;
    Own->Inventory.Life=3;
    Own->Inventory.Selected=Own->Equipped=Gear->Equipped=Slot;
    Own->Inventory.Owned|=1<<Slot;
    Own->Inventory.Charge[Slot]=6;
    Own->ReceiveInventory();
    auto Reads=[](UMaterialInstanceDynamic* Meter,int32 Count){
        return Meter && Meter->K2_GetVectorParameterValue(TEXT("Signal")).Equals(FLinearColor(float(Count),0,0));
    };
    Viewer->UpdateViewModel(State,.01f);
    auto* First=Viewer->ViewModel.Get();
    if(!TestTrue(TEXT("Wisp starts idle"),Pool && First && First->Mechanism.MeterSize==6 &&
        First->Mechanism.Part.IsValid() && Reads(First->Trim.Get(),0))) return false;
    Own->ServerCircuitHold_Implementation(CircuitPlay::Vault,1,3);
    Own->ServerCircuitHold_Implementation(Slot,4,3);
    Own->ServerCircuitHold_Implementation(Slot,1,2);
    TestTrue(TEXT("Reject stale, skipped and wrong-slot holds"),Own->LoadState==0);
    Own->ServerCircuitHold_Implementation(Slot,1,3);
    Own->ServerCircuitHold_Implementation(Slot,2,3);
    TestTrue(TEXT("Bound Wisp transitions"),Own->LoadState==(UArenaGear::WispBit|1));
    Own->ServerCircuitHold_Implementation(Slot,0,3);
    Own->NextCircuitHold=0.;
    Own->Inventory.Charge[Slot]=1;
    Own->ServerCircuitHold_Implementation(Slot,1,3);
    TestTrue(TEXT("Single unit must auto-release"),Own->LoadState==0);
    Own->Inventory.Charge[Slot]=6;
    for(int32 N=1;N<=6;++N){
        if(N<6){
            Viewer->CircuitTrigger.LoadedCount=N;
            Own->NextCircuitHold=0.;
            Own->ServerCircuitHold_Implementation(Slot,uint8(N),3);
        }else{
            Viewer->CircuitTrigger.LoadedCount=0;
            Own->ShowLoadRelease(Slot,6);
            Own->ServerCircuitHold_Implementation(Slot,0,3);
        }
        Viewer->UpdateViewModel(State,.05f);
        TestTrue(TEXT("Every loaded unit advances the meter and rotor"),
            (Own->LoadState&7)==N && Reads(First->Trim.Get(),N) && First->Mechanism.Active);
        Viewer->UpdateViewModel(State,.40f);
        TestTrue(TEXT("60 degrees within the 450 ms load interval"),!First->Mechanism.Active &&
            FMath::IsNearlyEqual(First->Mechanism.TurnDegrees(),60.*N,.001));
    }
    Own->LoadExpiry=0.;
    Own->ExpireLoad(Viewer,State);
    Viewer->UpdateViewModel(State,.01f);
    TestTrue(TEXT("Release clears after the final index"),Reads(First->Trim.Get(),0));
    Viewer->Health=0;
    Viewer->RespawnFocus=Shooter;
    PC->SetViewTarget(Shooter);
    Gear->LoadState=UArenaGear::WispBit|2;
    Gear->UpdatePresentation(Shooter,State,.05f);
    auto* Watched=Shooter->ViewModel.Get();
    if(!TestTrue(TEXT("Joining an in-progress load"),Watched && Reads(Watched->Trim.Get(),2) &&
        Reads(Gear->HeldAction.Emitter.Get(),2) && Gear->HeldAction.Active && Watched->Mechanism.Active)) return false;
    Gear->UpdatePresentation(Shooter,State,.40f);
    auto BothAt=[&](double Degrees){
        return FMath::IsNearlyEqual(Gear->HeldAction.TurnDegrees(),Degrees,.001) &&
            FMath::IsNearlyEqual(Watched->Mechanism.TurnDegrees(),Degrees,.001);
    };
    TestTrue(TEXT("Follow catches up with replicated count"),BothAt(120.));
    Pool->PresentAction(Shooter->GetActorLocation(),2,Slot,true);
    Gear->ShowLoadRelease(Slot,2);
    Gear->UpdatePresentation(Shooter,State,.05f);
    TestTrue(TEXT("Tight rocket release is not a grenade or a second index"),BothAt(120.) &&
        !Gear->LoadCue().Grenades && !Gear->HeldAction.Active && !Watched->Mechanism.Active);
    Gear->LoadState=0;
    Gear->UpdatePresentation(Shooter,State,.05f);
    Pool->PresentAction(Shooter->GetActorLocation(),2,Slot,true);
    Gear->ShowLoadRelease(Slot,3,true);
    Gear->UpdatePresentation(Shooter,State,.05f);
    TestTrue(TEXT("Separate grenade volley lights three and starts one index"),Gear->LoadCue().Grenades &&
        Reads(Watched->Trim.Get(),3) && Reads(Gear->HeldAction.Emitter.Get(),3) && Gear->HeldAction.Active);
    Gear->LoadState=0;
    Gear->UpdatePresentation(Shooter,State,.40f);
    TestTrue(TEXT("Clearing release does not interrupt the index"),BothAt(180.));
    Gear->LoadState=UArenaGear::WispBit|1;
    Gear->UpdatePresentation(Shooter,State,.05f);
    const double Partial=Gear->HeldAction.TurnDegrees();
    Gear->LoadState=0;
    Gear->UpdatePresentation(Shooter,State,0.f);
    TestTrue(TEXT("Cancellation preserves initial angle"),Partial>180. && Partial<240. && BothAt(Partial));
    Gear->UpdatePresentation(Shooter,State,.16f);
    TestTrue(TEXT("Cancelled hold returns to prior detent"),BothAt(180.) && Reads(Watched->Trim.Get(),0));
    Viewer->bStableView=true;
    Gear->LoadState=UArenaGear::WispBit|1;
    Gear->UpdatePresentation(Shooter,State,.05f);
    TestTrue(TEXT("Stable hold keeps feedback without motion"),Reads(Watched->Trim.Get(),1) &&
        Reads(Gear->HeldAction.Emitter.Get(),1) && !Watched->Mechanism.Active && !Gear->HeldAction.Active);
    Gear->Equipped=CircuitPlay::Vault;
    TestTrue(TEXT("Wisp cannot light Vault after a switch"),Gear->LoadCue().Count==0);
    Gear->Inventory.Life=5;
    Shooter->CircuitTrigger.LoadedCount=1;
    Shooter->CircuitTrigger.bTightVolley=true;
    Gear->ReceiveInventory();
    TestTrue(TEXT("Fresh life starts clear"),!Gear->LoadState && !Shooter->CircuitTrigger.LoadedCount &&
        !Shooter->CircuitTrigger.bTightVolley);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaMinigunCueTest,"ModArena.Gear.MinigunCue",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaMinigunCueTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<AArenaRunner>();
    auto* Shooter=World->SpawnActor<AArenaRunner>(FVector(600,0,200),FRotator::ZeroRotator);
    auto* Local=World->SpawnActor<AArenaPlayer>();
    auto* Other=World->SpawnActor<AArenaPlayer>();
    auto* Own=Viewer?Viewer->FindComponentByClass<UArenaGear>():nullptr;
    auto* Gear=Shooter?Shooter->FindComponentByClass<UArenaGear>():nullptr;
    if(!State || !PC || !Local || !Other || !Own || !Gear || !State->Alloy) return false;
    World->SetGameState(State);
    State->GameModeClass=ACircuitMode::StaticClass();
    State->bFromLobby=State->Ready=true;
    State->bLobbyOpen=false;
    State->Playlist=TEXT("DM");
    PC->SetAsLocalPlayerController();
    PC->Possess(Viewer);
    PC->SetViewTarget(Viewer);
    Local->SetPlayerId(1);
    Viewer->SetPlayerState(Local);
    Other->SetPlayerId(2);
    Shooter->SetPlayerState(Other);
    State->AddPlayerState(Other);
    Shooter->Health=Viewer->Health=100;
    State->Layout=TEXT("PumpHouse");
    State->Warmup=0;
    Viewer->Volume=0.f;
    Viewer->bReduced=Viewer->bStableView=false;
    Viewer->EffectsPreset=1;
    auto* Pool=State->FindComponentByClass<UArenaGearPool>();
    constexpr uint8 Slot=CircuitPlay::Minigun;
    Own->Inventory.Life=3;
    Own->Inventory.Selected=Own->Equipped=Gear->Equipped=Slot;
    Own->Inventory.Owned|=1<<Slot;
    Own->Inventory.Charge[Slot]=3;
    Own->ReceiveInventory();
    if(!TestNotNull(TEXT("Muted Circuit action pool"),Pool)) return false;
    Viewer->UpdateViewModel(State,.01f);
    auto* First=Viewer->ViewModel.Get();
    if(!TestTrue(TEXT("Private rotary assembly"),First && First->Mechanism.Rotary &&
        First->Mechanism.Part.IsValid() && First->Mechanism.Part->bOnlyOwnerSee)) return false;
    for(bool Fast:{false,true}) for(bool Alt:{false,true}){
        Viewer->HasteTime=Fast?5.f:0.f;
        const float Period=UArenaGear::Delay(Viewer,Alt);
        Viewer->LocalPulsePeriod=Period;
        Viewer->NextPulse=.65f*Period; // cadence remainder must not accelerate the drum
        Viewer->Flash=.085f;
        First->CycleFrame=MAX_uint64;
        Viewer->UpdateViewModel(State,.05f);
        const double Initial=First->Mechanism.Drum.Speed;
        First->CycleFrame=MAX_uint64;
        Viewer->UpdateViewModel(State,.05f);
        TestTrue(TEXT("Consecutive predicted discharges sustain the actual rate"),
            FMath::IsNearlyEqual(First->Mechanism.ShotPeriod,Period,.00001f) && Initial>0. &&
            First->Mechanism.Drum.Speed>Initial && FMath::IsNearlyEqual(First->Mechanism.Drum.Hold,2.*Period,.001));
        Viewer->Flash=0.f;
        Viewer->UpdateViewModel(State,.75f);
        TestTrue(TEXT("Local coast stops"),!First->Mechanism.Active && First->Mechanism.Drum.Speed==0.);
    }
    for(int32 Setting=0;Setting<3;++Setting){
        Viewer->bReduced=Setting==0;
        Viewer->bStableView=Setting==1;
        Viewer->EffectsPreset=Setting==2?0:1;
        First->CycleFrame=MAX_uint64;
        Viewer->Flash=.085f;
        Viewer->UpdateViewModel(State,.05f);
        TestTrue(TEXT("Motion settings lock local rotor"),!First->Mechanism.Active &&
            First->Mechanism.Part->GetRelativeTransform().Equals(FTransform::Identity,.001));
    }
    Viewer->Flash=0.f;
    Viewer->EffectsPreset=1;
    Viewer->bStableView=Viewer->bReduced=false;
    Gear->UpdatePresentation(Shooter,State,.01f);
    auto& Held=Gear->HeldAction;
    if(!TestTrue(TEXT("World rotor available"),Held.Rotary && Held.Part.IsValid())) return false;
    Pool->PresentAction(Shooter->GetActorLocation(),2,Slot,false);
    Gear->UpdatePresentation(Shooter,State,.08f);
    TestTrue(TEXT("Muted third person starts before follow"),Held.Drum.Speed>0.);
    Viewer->Health=0;
    Viewer->RespawnFocus=Shooter;
    PC->SetViewTarget(Shooter);
    Gear->UpdatePresentation(Shooter,State,.05f);
    auto* Seen=Shooter->ViewModel.Get();
    if(!TestTrue(TEXT("Watch joins a spinning rotor"),Seen && Seen->Mechanism.Rotary &&
        Seen->Mechanism.Part.IsValid() && Seen->Mechanism.Drum.Speed>0.)) return false;
    auto Aligned=[&](){
        return Seen->Mechanism.Part->GetRelativeTransform().Equals(Held.Part->GetRelativeTransform(),.001) &&
            FMath::IsNearlyEqual(Seen->Mechanism.Drum.Speed,Held.Drum.Speed,.001);
    };
    TestTrue(TEXT("World and follow phases agree on entry"),Aligned());
    for(bool Fast:{false,true}) for(bool Alt:{false,true}){
        Shooter->HasteTime=Fast?5.f:0.f;
        const uint32 Prior=Gear->ShotSequence();
        Pool->PresentAction(Shooter->GetActorLocation(),2,Slot,Alt);
        Gear->UpdatePresentation(Shooter,State,.05f);
        TestTrue(TEXT("Both triggers reach held and watched even with audio muted"),
            Gear->ShotSequence()==Prior+1 && Held.Active && Aligned() &&
            FMath::IsNearlyEqual(Held.ShotPeriod,(Alt?.055f:.085f)*(Fast?.74f:1.f),.00001f));
    }
    for(int32 Setting=0;Setting<3;++Setting){
        Viewer->bReduced=Viewer->bStableView=false;
        Viewer->EffectsPreset=1;
        Pool->PresentAction(Shooter->GetActorLocation(),2,Slot,true);
        Gear->UpdatePresentation(Shooter,State,.05f);
        TestTrue(TEXT("Restoring motion starts on the next cue"),Held.Active && Aligned());
        Viewer->bReduced=Setting==0;
        Viewer->bStableView=Setting==1;
        Viewer->EffectsPreset=Setting==2?0:1;
        Gear->UpdatePresentation(Shooter,State,.05f);
        Pool->PresentAction(Shooter->GetActorLocation(),2,Slot,false);
        Gear->UpdatePresentation(Shooter,State,.05f);
        TestTrue(TEXT("Motion settings cancel coast and suppress new cues"),!Held.Active &&
            Held.Part->GetRelativeTransform().Equals(FTransform::Identity,.001) && Aligned());
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaHeatCueTest,"ModArena.Gear.HeatCue",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaHeatCueTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<ARelayRunner>();
    auto* Shooter=World->SpawnActor<ARelayRunner>(FVector(600,0,200),FRotator::ZeroRotator);
    auto* Local=World->SpawnActor<AArenaPlayer>();
    auto* Other=World->SpawnActor<AArenaPlayer>();
    auto* Own=Viewer?Viewer->FindComponentByClass<UArenaGear>():nullptr;
    auto* Gear=Shooter?Shooter->FindComponentByClass<UArenaGear>():nullptr;
    if(!State || !PC || !Local || !Other || !Own || !Gear || !State->Alloy) return false;
    World->SetGameState(State);
    State->GameModeClass=ARelayMode::StaticClass();
    State->bFromLobby=State->Ready=true;
    State->bLobbyOpen=false;
    State->Playlist=TEXT("DM");
    PC->SetAsLocalPlayerController();
    PC->Possess(Viewer);
    PC->SetViewTarget(Viewer);
    Local->SetPlayerId(1);
    Viewer->SetPlayerState(Local);
    Other->SetPlayerId(2);
    Shooter->SetPlayerState(Other);
    State->AddPlayerState(Local);
    State->AddPlayerState(Other);
    Shooter->Health=Viewer->Health=100;
    State->Layout=TEXT("PumpHouse");
    State->Warmup=0;
    Viewer->Volume=0.f;
    Viewer->bReduced=Viewer->bStableView=false;
    Viewer->EffectsPreset=1;
    auto* Pool=State->FindComponentByClass<UArenaGearPool>();
    if(!Pool) return false;
    Viewer->RelayRole=Shooter->RelayRole=Relay::Pyro;
    Viewer->RelayWeaponSlot=Shooter->RelayWeaponSlot=0;
    auto Screen=[](const ArenaView::FMechanism& M,int32 Mode){
        if(!M.HeatShield || !M.Emitter.IsValid() || !M.BlastEmitter.IsValid() || !M.Part.IsValid() ||
           M.Emitter==M.BlastEmitter) return false;
        const float Red=M.Emitter->K2_GetVectorParameterValue(TEXT("Signal")).R;
        const float Blue=M.BlastEmitter->K2_GetVectorParameterValue(TEXT("Signal")).B;
        if(Mode==2) return Red<.05f && Blue>1.f;
        return Blue<.05f && (Mode==1?Red>1.75f:FMath::IsNearlyEqual(Red,1.45f,.01f));
    };
    Viewer->UpdateViewModel(State,.01f);
    auto* First=Viewer->ViewModel.Get();
    if(!TestTrue(TEXT("Pilot glyph at rest"),First && Screen(First->Mechanism,0))) return false;
    Pool->PresentAction(Viewer->GetActorLocation(),1,Relay::Pyro,true);
    Viewer->UpdateViewModel(State,.04f);
    TestTrue(TEXT("Muted owner's accepted airblast"),Screen(First->Mechanism,2));
    Viewer->UpdateViewModel(State,.32f);
    TestTrue(TEXT("Pilot returns"),Screen(First->Mechanism,0));
    Viewer->Health=0;
    Viewer->RespawnFocus=Shooter;
    PC->SetViewTarget(Shooter);
    Gear->UpdatePresentation(Shooter,State,.01f);
    auto* Watched=Shooter->ViewModel.Get();
    if(!TestTrue(TEXT("Both held and watched pilots"),Watched && Screen(Watched->Mechanism,0) &&
        Screen(Gear->HeldAction,0))) return false;
    for(int32 I=0;I<6;++I){
        Viewer->bStableView=I==3 || I==4;
        Viewer->bReduced=I==5;
        const bool Gust=I==2 || I>=4;
        const uint32 Before=Gear->HeatSequence();
        const auto X=Gear->HeldAction.Part->GetRelativeLocation().X;
        Pool->PresentAction(Shooter->GetActorLocation(),2,Relay::Pyro,Gust);
        if(I==1) TestTrue(TEXT("Repeat starts from interrupted position"),
            X<-.1 && FMath::IsNearlyEqual(Gear->HeldAction.Pose(0.).GetTranslation().X,X,.001));
        Gear->UpdatePresentation(Shooter,State,.04f);
        TestTrue(TEXT("Both views consume the same accepted trigger without a flash"),
            Gear->HeatSequence()==Before+1 && Screen(Watched->Mechanism,Gust?2:1) &&
            Screen(Gear->HeldAction,Gust?2:1) && Gear->RemoteFlashTime()==0.f);
        const double Travel=-Gear->HeldAction.Part->GetRelativeLocation().X;
        TestTrue(TEXT("Shield travel honors reduced and stable motion"),
            (I>=3?Travel==0.:Travel>1.75) &&
            Gear->HeldAction.Part->GetRelativeTransform().Equals(Watched->Mechanism.Part->GetRelativeTransform(),.001));
        Gear->UpdatePresentation(Shooter,State,I==0?.045f:.32f);
    }
    TestTrue(TEXT("Both return to pilot"),Screen(Watched->Mechanism,0) && Screen(Gear->HeldAction,0));
    const uint32 Last=Gear->HeatSequence();
    Shooter->RelayWeaponSlot=1;
    Pool->PresentAction(FVector::ZeroVector,2,Relay::Pyro,true);
    Pool->PresentAction(FVector::ZeroVector,2,Relay::Count,false);
    TestEqual(TEXT("Stale primary and backup cannot signal airblast"),Gear->HeatSequence(),Last);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaVaultCueTest,"ModArena.Gear.VaultCue",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaVaultCueTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<AArenaRunner>();
    auto* Shooter=World->SpawnActor<AArenaRunner>(FVector(600,0,200),FRotator::ZeroRotator);
    auto* Local=World->SpawnActor<AArenaPlayer>();
    auto* Other=World->SpawnActor<AArenaPlayer>();
    auto* Own=Viewer?Viewer->FindComponentByClass<UArenaGear>():nullptr;
    auto* Gear=Shooter?Shooter->FindComponentByClass<UArenaGear>():nullptr;
    if(!State || !PC || !Local || !Other || !Own || !Gear || !State->Alloy) return false;
    World->SetGameState(State);
    State->GameModeClass=ACircuitMode::StaticClass();
    State->bFromLobby=State->Ready=true;
    State->bLobbyOpen=false;
    State->Playlist=TEXT("DM");
    PC->SetAsLocalPlayerController();
    PC->Possess(Viewer);
    PC->SetViewTarget(Viewer);
    Local->SetPlayerId(1);
    Viewer->SetPlayerState(Local);
    Other->SetPlayerId(2);
    Shooter->SetPlayerState(Other);
    State->AddPlayerState(Other);
    Shooter->Health=Viewer->Health=100;
    State->Layout=TEXT("PumpHouse");
    State->Warmup=0;
    Viewer->Volume=0.f;
    Viewer->bReduced=Viewer->bStableView=false;
    Viewer->EffectsPreset=1;
    auto* Pool=State->FindComponentByClass<UArenaGearPool>();
    constexpr uint8 Slot=CircuitPlay::Vault;
    Own->Inventory.Life=3;
    Own->Inventory.Selected=Own->Equipped=Gear->Equipped=Slot;
    Own->Inventory.Owned|=1<<Slot;
    Own->Inventory.Charge[Slot]=3;
    Own->ReceiveInventory();
    auto Reads=[](UMaterialInstanceDynamic* Meter,int32 Count){
        return Meter && Meter->K2_GetVectorParameterValue(TEXT("Signal")).Equals(FLinearColor(float(Count),0,0));
    };
    Viewer->UpdateViewModel(State,.01f);
    auto* First=Viewer->ViewModel.Get();
    if(!TestTrue(TEXT("Idle Vault meter"),Pool && First && First->Mechanism.MeterSize==5 &&
        First->Mechanism.Part.IsValid() && Reads(First->Trim.Get(),0))) return false;
    // Distal joints measured in the fitted Blender pose, reflected into
    // weapon coordinates. The small envelope allows the recoil squeeze.
    auto CheckVaultHands=[&]{
        if(!TestTrue(TEXT("Both Vault hands visible"),First->Support.IsValid() && First->Support->IsVisible() &&
            First->Grip.IsValid() && First->Grip->IsVisible())) return;
        auto Joint=[&](UPoseableMeshComponent* Hand,const TCHAR* Name,FVector Target){
            const FVector P=Hand->GetRelativeTransform().TransformPosition(
                Hand->GetBoneTransformByName(FName(Name),EBoneSpaces::ComponentSpace).GetLocation());
            TestTrue(FString::Printf(TEXT("Vault %s at %s near %s"),Name,*P.ToString(),*Target.ToString()),
                P.Equals(Target,.20));
        };
        Joint(First->Support.Get(),TEXT("index_03"),{21.86,-1.94,-9.11});
        Joint(First->Support.Get(),TEXT("pinky_03"),{21.11,1.03,-14.28});
        Joint(First->Support.Get(),TEXT("thumb_03"),{16.76,-3.83,-8.20});
        Joint(First->Grip.Get(),TEXT("index_03"),{5.94,-.61,-9.44});
        Joint(First->Grip.Get(),TEXT("pinky_03"),{4.92,-.91,-15.26});
        Joint(First->Grip.Get(),TEXT("thumb_03"),{-5.40,-3.29,-7.11});
    };
    CheckVaultHands();
    Viewer->Flash=.085f;
    Viewer->UpdateViewModel(State,1.f/60);
    const auto* Lamp=First->MuzzleLight.Get();
    TestTrue(TEXT("Vault lights the nozzle without flooding the target"),Lamp &&
        Lamp->Intensity>0.f && Lamp->Intensity<=9.01f && Lamp->AttenuationRadius<=125.f);
    Viewer->Flash=0.f;
    Viewer->UpdateViewModel(State,1.f/60);
    TestTrue(TEXT("Vault lamp clears after launch"),Lamp && Lamp->Intensity==0.f);
    Own->ServerCircuitHold_Implementation(Slot,1,2);
    Own->ServerCircuitHold_Implementation(Slot,5,3);
    TestTrue(TEXT("Old life and manufactured release rejected"),Own->LoadState==0);
    Own->ServerCircuitHold_Implementation(Slot,1,3);
    Own->ServerCircuitHold_Implementation(Slot,2,3);
    TestTrue(TEXT("Rapid transition ignored"),Own->LoadState==1);
    Own->ServerCircuitHold_Implementation(Slot,0,3);
    TestTrue(TEXT("Cancellation clears immediately"),Own->LoadState==0);
    Own->ServerCircuitHold_Implementation(Slot,2,3);
    TestTrue(TEXT("A restart must begin at one"),Own->LoadState==0);
    Own->ServerCircuitHold_Implementation(Slot,1,3);
    TestTrue(TEXT("A quick restart still reaches the observer"),Own->LoadState==1);
    Own->ServerCircuitHold_Implementation(Slot,2,3);
    TestTrue(TEXT("A restart cannot skip the charge interval"),Own->LoadState==1);
    Own->ServerCircuitHold_Implementation(Slot,0,3);
    for(int32 Ammo:{1,2,3}){
        const int32 Cap=FMath::Min(2*Ammo,5);
        Own->Inventory.Charge[Slot]=uint8(Ammo);
        for(int32 N=1;N<Cap;++N){
            Own->NextCircuitHold=0.;
            Own->ServerCircuitHold_Implementation(Slot,uint8(N),3);
            Viewer->CircuitTrigger.BioChargeCount=N;
            Viewer->UpdateViewModel(State,.01f);
            TestTrue(TEXT("Local count and accepted hold match"),Own->LoadState==N && Reads(First->Trim.Get(),N));
        }
        Own->NextCircuitHold=0.;
        Own->ServerCircuitHold_Implementation(Slot,uint8(Cap),3);
        TestTrue(TEXT("Ammo cap cannot be sent as hold"),Own->LoadState==Cap-1);
        Viewer->CircuitTrigger.BioChargeCount=0;
        Own->Inventory.Charge[Slot]=0;
        Own->ShowLoadRelease(Slot,uint8(Cap));
        Own->ServerCircuitHold_Implementation(Slot,0,3);
        Viewer->UpdateViewModel(State,.01f);
        TestTrue(TEXT("Release survives counter reset and final ammo spend"),Reads(First->Trim.Get(),Cap));
        CheckVaultHands();
        Own->LoadExpiry=0.;
        Own->ExpireLoad(Viewer,State);
        TestTrue(TEXT("Release clears on timeout"),Own->LoadState==0);
    }
    // The HUD reports the accepted trigger. A one-cell alternate and a
    // primary both show a single lit sector, but have different captions.
    auto* Mode=World->SpawnActor<AArenaMode>();
    if(!Mode) return false;
    Mode->Match=State;
    Mode->Players.Add(Viewer);
    const FVector Start=Viewer->Eyes->GetComponentLocation(),Aim=FVector::ForwardVector;
    Own->Inventory.Charge[Slot]=9;
    Own->ReceiveInventory();
    TestTrue(TEXT("Vault primary reports PRIMARY"),Mode->PlayCore(Viewer,Slot,false,Start,Aim) &&
        Viewer->Cue==4 && Own->LoadCue().Count==1);
    constexpr int32 Remaining[]={8,7,5,3,0};
    for(uint8 Cells=1;Cells<=5;++Cells){
        Viewer->Cue=0;
        TestTrue(FString::Printf(TEXT("Vault %d-cell release reports ALT with its own payload"),Cells),
            Mode->PlayCircuitVolley(Viewer,Slot,true,Cells,Start,Aim) && Viewer->Cue==5 &&
            Own->LoadCue().Released && Own->LoadCue().Count==Cells && Own->Charges(Slot)==Remaining[Cells-1]);
    }
    Viewer->Cue=0;
    TestTrue(TEXT("Empty Vault cannot announce a release"),
        !Mode->PlayCircuitVolley(Viewer,Slot,true,1,Start,Aim) && Viewer->Cue==0);
    Own->LoadExpiry=0.;
    Own->ExpireLoad(Viewer,State);
    Own->Equipped=CircuitPlay::Duet;
    Own->Inventory.Charge[Slot]=3;
    Own->ServerCircuitHold_Implementation(Slot,1,3);
    TestTrue(TEXT("Inactive slot rejected"),Own->LoadState==0);
    Viewer->Health=0;
    Viewer->RespawnFocus=Shooter;
    PC->SetViewTarget(Shooter);
    Gear->LoadState=3; // replicated state, no private inventory or local input
    Gear->UpdatePresentation(Shooter,State,.01f);
    auto* Watched=Shooter->ViewModel.Get();
    if(!TestTrue(TEXT("Join during hold"),Watched && Gear->HeldAction.Part.IsValid() && Watched->Mechanism.Part.IsValid() &&
        Reads(Watched->Trim.Get(),3) && Reads(Gear->HeldAction.Emitter.Get(),3))) return false;
    for(bool Alt:{false,true}){
        Gear->LoadState=0;
        const uint32 Before=Gear->ShotSequence();
        Watched->CycleFrame=MAX_uint64;
        Pool->PresentAction(Shooter->GetActorLocation(),2,Slot,Alt);
        TestTrue(TEXT("Both Vault triggers show the nozzle cue"),Gear->RemoteFlashTime()>0.f);
        Gear->UpdatePresentation(Shooter,State,.05f);
        TestTrue(TEXT("Both Vault triggers index once without fabricating a charge"),Gear->ShotSequence()==Before+1 &&
            Gear->HeldAction.Active && Watched->Mechanism.Active && Reads(Gear->HeldAction.Emitter.Get(),0) &&
            Reads(Watched->Trim.Get(),0) && Gear->HeldAction.Part->GetRelativeTransform().Equals(
                Watched->Mechanism.Part->GetRelativeTransform(),.001));
        Gear->ShowLoadRelease(Slot,Alt?4:1);
        Gear->UpdatePresentation(Shooter,State,.02f);
        TestTrue(TEXT("Accepted release in both views"),Reads(Watched->Trim.Get(),Alt?4:1) &&
            Reads(Gear->HeldAction.Emitter.Get(),Alt?4:1));
        Gear->UpdatePresentation(Shooter,State,Alt?.4f:.25f);
        TestTrue(TEXT("Completes full 60 degree turn"),!Gear->HeldAction.Active && !Watched->Mechanism.Active &&
            FMath::IsNearlyEqual(Gear->HeldAction.TurnDegrees(),Alt?120.:60.,.001));
    }
    Viewer->bStableView=true;
    Gear->LoadState=2;
    Gear->UpdatePresentation(Shooter,State,.01f);
    TestTrue(TEXT("Stable follow retains meter"),Reads(Watched->Trim.Get(),2) && Reads(Gear->HeldAction.Emitter.Get(),2));
    Pool->PresentAction(Shooter->GetActorLocation(),2,Slot,true);
    TestTrue(TEXT("Stable follow suppresses the Vault flash"),Gear->RemoteFlashTime()==0.f);
    Shooter->Frozen=true;
    Gear->ExpireLoad(Shooter,State);
    TestTrue(TEXT("Freeze interrupts meter"),Gear->LoadState==0);
    // Exercise a real Vault -> Chorus switch in the same muted observer.
    // A stale charge material would couple the two independent banks.
    Shooter->Frozen=false;
    Viewer->bStableView=false;
    Gear->Equipped=CircuitPlay::Chorus;
    Gear->UpdatePresentation(Shooter,State,.05f);
    Watched=Shooter->ViewModel.Get();
    auto Banks=[](const ArenaView::FMechanism& Mech,bool Upper,bool Lower){
        auto Lit=[](const auto& Bank,bool Expected){
            if(!Bank.IsValid()) return false;
            const float L=Bank->K2_GetVectorParameterValue(TEXT("Signal")).G;
            return Expected?L>.7f:FMath::IsNearlyEqual(L,.42f,.01f);
        };
        return Mech.Emitter!=Mech.LowerBank && Lit(Mech.Emitter,Upper) && Lit(Mech.LowerBank,Lower);
    };
    if(!TestTrue(TEXT("Fresh Chorus banks in both views"),Watched && Banks(Watched->Mechanism,false,false) &&
        Banks(Gear->HeldAction,false,false))) return false;
    for(int32 I=0;I<4;++I){
        const bool Beam=I>=2;
        Viewer->bStableView=I==3;
        Watched->CycleFrame=MAX_uint64;
        const uint32 Before=Gear->ShotSequence();
        Pool->PresentAction(Shooter->GetActorLocation(),2,CircuitPlay::Chorus,Beam);
        Gear->UpdatePresentation(Shooter,State,.05f);
        TestTrue(TEXT("Chorus bolt alternation and linked banks"),Gear->ShotSequence()==Before+1 &&
            Banks(Watched->Mechanism,I!=1,I!=0) && Banks(Gear->HeldAction,I!=1,I!=0));
        if(Viewer->bStableView) TestTrue(TEXT("Stable beam lights without rotation"),
            !Watched->Mechanism.Active && !Gear->HeldAction.Active);
        Gear->UpdatePresentation(Shooter,State,Beam?.05f:.06f);
        TestTrue(TEXT("Continuous link holds through next 20Hz tick, bolt banks recover"),
            Banks(Watched->Mechanism,Beam,Beam) && Banks(Gear->HeldAction,Beam,Beam));
        if(!Beam) TestTrue(TEXT("Full quarter turn at stock cadence"),
            FMath::IsNearlyEqual(Gear->HeldAction.TurnDegrees(),90.*(I+1),.001));
    }
    Gear->UpdatePresentation(Shooter,State,.20f);
    TestTrue(TEXT("Chorus idle after release"),Banks(Watched->Mechanism,false,false) &&
        Banks(Gear->HeldAction,false,false));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaTranslocatorCueTest,"ModArena.Gear.TranslocatorCue",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaTranslocatorCueTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!World) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<AArenaRunner>();
    auto* Shooter=World->SpawnActor<AArenaRunner>(FVector(600,0,200),FRotator::ZeroRotator);
    auto* Local=World->SpawnActor<AArenaPlayer>();
    auto* Other=World->SpawnActor<AArenaPlayer>();
    auto* Own=Viewer?Viewer->FindComponentByClass<UArenaGear>():nullptr;
    auto* Gear=Shooter?Shooter->FindComponentByClass<UArenaGear>():nullptr;
    if(!State || !PC || !Local || !Other || !Own || !Gear || !State->Alloy) return false;
    World->SetGameState(State);
    State->GameModeClass=ACircuitMode::StaticClass();
    State->bFromLobby=State->Ready=true;
    State->bLobbyOpen=false;
    State->Playlist=TEXT("DM");
    PC->SetAsLocalPlayerController();
    PC->Possess(Viewer);
    PC->SetViewTarget(Viewer);
    Local->SetPlayerId(1);
    Viewer->SetPlayerState(Local);
    Other->SetPlayerId(2);
    Shooter->SetPlayerState(Other);
    State->AddPlayerState(Other);
    Shooter->Health=Viewer->Health=100;
    constexpr uint8 Slot=CircuitPlay::Translocator;
    Own->Local.Selected=Own->Equipped=Gear->Equipped=Slot;
    auto& Views=State->OrbPositions.Items;
    auto Deploy=[&](uint32 Id,int32 Owner){
        auto& View=Views.AddDefaulted_GetRef();
        View.Kind=Slot;
        View.Id=Id;
        View.BeaconOwner=Owner;
    };
    // Simulate the initial fast-array snapshot arriving before any view
    // exists. No fire, inventory, or audio event may be required.
    Deploy(10,1);
    Deploy(20,AArenaState::BotId(0));
    TestTrue(TEXT("Snapshot bot IDs are distinct"),State->HasDeployedBeacon(AArenaState::BotId(0)) &&
        !State->HasDeployedBeacon(AArenaState::BotId(1)) && !State->HasDeployedBeacon(INDEX_NONE));
    auto Cradle=[](const ArenaView::FMechanism& Action,bool Docked){
        const auto* Disc=Action.Part.Get();
        const auto* Root=Disc?Disc->GetAttachParent():nullptr;
        if(!Root || !Root->IsVisible() || !Disc->IsRegistered() || Disc->IsVisible()!=Docked ||
           !Disc->GetStaticMesh() || Disc->bHiddenInGame) return false;
        for(const USceneComponent* Child:Root->GetAttachChildren()){
            const auto* Stock=Cast<UStaticMeshComponent>(Child);
            if(Stock && Stock->ComponentHasTag(TEXT("ArenaCollector")) && Stock->GetStaticMesh())
                return Stock->IsVisible() && !Stock->bHiddenInGame && Stock->IsRegistered() &&
                    Stock->GetStaticMesh()->GetName()==TEXT("SM_Translocator158") &&
                    Disc->GetStaticMesh()->GetName()==TEXT("SM_Translocator158_Action") &&
                    Stock->bOnlyOwnerSee==Disc->bOnlyOwnerSee && Stock->bOwnerNoSee==Disc->bOwnerNoSee;
        }
        return false;
    };
    Viewer->UpdateViewModel(State,.01f);
    Gear->UpdatePresentation(Shooter,State,.01f);
    auto* First=Viewer->ViewModel.Get();
    if(!TestTrue(TEXT("Only the owner's action is absent"),First && Cradle(First->Mechanism,false) &&
        Cradle(Gear->HeldAction,true))) return false;
    Viewer->Flash=.085f;
    Viewer->UpdateViewModel(State,.01f);
    TestTrue(TEXT("No firearm flare on a teleport cue"),First->Core.IsValid() &&
        First->Core->GetNumSections()==0 && First->Core->GetRelativeScale3D().IsNearlyZero());
    TestTrue(TEXT("Amber cradle, independent cyan beacon"),First->Mechanism.Tune.Light.Equals(FLinearColor(1.f,.24f,.012f)) &&
        First->Mechanism.Part->GetMaterial(First->Mechanism.Part->GetMaterialIndex(TEXT("Ion")))!=First->Trim.Get());
    Viewer->Flash=0.f;
    First->Body->SetVisibility(false,true);
    Viewer->bStableView=true;
    Viewer->UpdateViewModel(State,.01f);
    TestTrue(TEXT("Recursive camera reveal cannot duplicate disc"),Cradle(First->Mechanism,false));
    Own->Local.Selected=CircuitPlay::Duet;
    Viewer->UpdateViewModel(State,.01f);
    TestTrue(TEXT("Switch restores an unrelated action"),First->Mechanism.Part.IsValid() &&
        First->Mechanism.Part->IsVisible());
    Own->Local.Selected=Slot;
    Viewer->UpdateViewModel(State,.01f);
    TestTrue(TEXT("Switch back keeps cradle empty"),Cradle(First->Mechanism,false));
    Views.RemoveAt(0);
    Deploy(30,2);
    Viewer->UpdateViewModel(State,.01f);
    Gear->UpdatePresentation(Shooter,State,.01f);
    TestTrue(TEXT("Independent remote deployment"),Cradle(First->Mechanism,true) && Cradle(Gear->HeldAction,false));
    Viewer->Health=0;
    Viewer->RespawnFocus=Shooter;
    PC->SetViewTarget(Shooter);
    Gear->UpdatePresentation(Shooter,State,.01f);
    auto* Watched=Shooter->ViewModel.Get();
    if(!TestTrue(TEXT("Follow joins with empty cradle"),Watched && Cradle(Watched->Mechanism,false))) return false;
    Views.Reset();
    Deploy(31,2);
    Views[0].Field=true;
    Gear->UpdatePresentation(Shooter,State,.01f);
    TestTrue(TEXT("Replacement stays deployed in both views"),Cradle(Watched->Mechanism,false) &&
        Cradle(Gear->HeldAction,false));
    Views.Reset();
    Gear->UpdatePresentation(Shooter,State,.01f);
    TestTrue(TEXT("Retirement restores both discs without a cue"),Cradle(Watched->Mechanism,true) &&
        Cradle(Gear->HeldAction,true));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaGlacierRevealTest,"ModArena.Gear.GlacierReveal",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaGlacierRevealTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Glacier world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<AArenaRunner>();
    auto* Local=World->SpawnActor<AArenaPlayer>();
    if(!TestTrue(TEXT("Glacier camera"),PC && Viewer && Local && State && State->Alloy)) return false;
    World->SetGameState(State);
    State->bFromLobby=State->Ready=true;
    State->Playlist=TEXT("INSTAFREEZE");
    PC->SetAsLocalPlayerController();
    PC->Possess(Viewer);
    PC->SetViewTarget(Viewer);
    Local->SetPlayerId(1);
    Viewer->SetPlayerState(Local);
    Viewer->Health=100;
    Viewer->bReduced=Viewer->bStableView=false;
    Viewer->EffectsPreset=1;
    Viewer->UpdateViewModel(State,.01f);
    auto* Model=Viewer->ViewModel.Get();
    if(!TestTrue(TEXT("Mounted Glacier"),Model && Model->Mechanism.GlacierWindow.IsValid() &&
        Model->Mechanism.Part.IsValid())) return false;
    auto& Drive=Model->Mechanism;
    auto Frost=[&Drive](){ return Drive.GlacierWindow->K2_GetScalarParameterValue(TEXT("EmissiveScale")); };
    Model->CycleFrame=MAX_uint64;
    Viewer->Flash=.085f;
    Viewer->UpdateViewModel(State,.1f);
    TestTrue(TEXT("Discharge before menu"),Drive.Active && Frost()>.5f);
    Viewer->bMenu=true;
    Viewer->Flash=0.f;
    Viewer->UpdateViewModel(State,.05f);
    TestTrue(TEXT("Hide immediately clears frost"),!Drive.Active && Frost()==0.f && Drive.Charge<1.f);
    Viewer->UpdateViewModel(State,.6f);
    Viewer->bMenu=false;
    Viewer->UpdateViewModel(State,.01f);
    TestTrue(TEXT("Reveal after recovery has no stale Glacier stroke"),Drive.Charge==1.f &&
        !Drive.Active && Frost()==0.f && Drive.Part->GetRelativeLocation().IsNearlyZero());
    Model->CycleFrame=MAX_uint64;
    Viewer->bCleanView=true;
    Viewer->Flash=.085f;
    Viewer->UpdateViewModel(State,.016f);
    Viewer->bCleanView=false;
    Viewer->Flash=.069f;
    Viewer->UpdateViewModel(State,.016f);
    TestTrue(TEXT("A hidden shot cannot replay on reveal"),!Drive.Active && Frost()==0.f);
    Viewer->bCleanView=true;
    Viewer->Flash=0.f;
    Viewer->UpdateViewModel(State,.7f);
    Viewer->bCleanView=false;
    Viewer->Flash=.085f;
    Viewer->UpdateViewModel(State,.016f);
    TestTrue(TEXT("A fresh shot on reveal still discharges"),Drive.Active && Frost()>.5f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaFluxCueTest,"ModArena.Gear.FluxCue",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaFluxCueTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Flux presentation world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Viewer=World->SpawnActor<AArenaRunner>();
    auto* Shooter=World->SpawnActor<AArenaRunner>(FVector(600,0,200),FRotator::ZeroRotator);
    auto* Local=World->SpawnActor<AArenaPlayer>();
    auto* Other=World->SpawnActor<AArenaPlayer>();
    auto* Pool=State?State->FindComponentByClass<UArenaGearPool>():nullptr;
    auto* Gear=Shooter?Shooter->FindComponentByClass<UArenaGear>():nullptr;
    auto* Own=Viewer?Viewer->FindComponentByClass<UArenaGear>():nullptr;
    if(!TestTrue(TEXT("Flux cameras"),Pool && PC && Own && Gear && Local && Other && State->Alloy)) return false;
    World->SetGameState(State);
    State->bFromLobby=State->Ready=true;
    State->Playlist=TEXT("DM");
    PC->SetAsLocalPlayerController();
    PC->Possess(Viewer);
    PC->SetViewTarget(Viewer);
    Local->SetPlayerId(1);
    Viewer->SetPlayerState(Local);
    Viewer->Volume=0.f;
    Viewer->bReduced=Viewer->bStableView=false;
    Viewer->EffectsPreset=1;
    Other->SetPlayerId(2);
    Shooter->SetPlayerState(Other);
    State->AddPlayerState(Other);
    Shooter->Health=Viewer->Health=100;
    constexpr uint8 Slot=3;
    Own->Local.Selected=Gear->Equipped=Slot;
    Viewer->UpdateViewModel(State,.01f);
    auto* First=Viewer->ViewModel.Get();
    if(!TestTrue(TEXT("Predicted Flux wheel"),First && First->Mechanism.FluxWheel &&
        First->Mechanism.Part.IsValid())) return false;
    TArray<FTransform> Expected;
    for(bool Heavy:{true,false}){
        First->CycleFrame=MAX_uint64;
        Viewer->Flash=.085f;
        Viewer->FluxHeavyFrame=Heavy?GFrameCounter:MAX_uint64;
        Viewer->UpdateViewModel(State,.05f);
        TestTrue(TEXT("Predicted Flux trigger"),First->Mechanism.Active && First->Mechanism.HeavyTurn==Heavy);
        Expected.Add(First->Mechanism.Part->GetRelativeTransform());
        Viewer->UpdateViewModel(State,0.f);
        TestTrue(TEXT("One turn per local event"),Expected.Last().Equals(First->Mechanism.Part->GetRelativeTransform(),.001));
    }
    Viewer->Health=0;
    Viewer->RespawnFocus=Shooter;
    PC->SetViewTarget(Shooter);
    Gear->UpdatePresentation(Shooter,State,.01f);
    auto* Watched=Shooter->ViewModel.Get();
    if(!TestTrue(TEXT("Held and watched Flux wheels"),Gear->HeldAction.Part.IsValid() && Watched &&
        Watched->Mechanism.FluxWheel && Watched->Mechanism.Part.IsValid())) return false;
    // Use the existing accepted-event path while muted. The followed pawn
    // has no local trigger input and must use the received alternate bit.
    for(bool Heavy:{true,false}){
        Watched->CycleFrame=MAX_uint64;
        const uint32 Before=Gear->ShotSequence();
        Pool->PresentAction(Shooter->GetActorLocation(),2,Slot,Heavy);
        Gear->UpdatePresentation(Shooter,State,.05f);
        const auto& Pose=Expected[Heavy?0:1];
        TestTrue(TEXT("One matching remote wheel turn without muzzle flash"),
            Gear->ShotSequence()==Before+1 && Gear->RemoteFluxHeavy()==Heavy && Gear->RemoteFlashTime()==0.f &&
            Pose.Equals(Gear->HeldAction.Part->GetRelativeTransform(),.001) &&
            Pose.Equals(Watched->Mechanism.Part->GetRelativeTransform(),.001));
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaPulseFlashTest,"ModArena.Gear.PulseFlash",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaPulseFlashTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("Flash world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    World->InitializeActorsForPlay(FURL());
    auto* State=World->SpawnActor<AArenaState>();
    auto* PC=World->SpawnActor<APlayerController>();
    auto* Hero=World->SpawnActor<AArenaRunner>();
    if(!TestTrue(TEXT("Local camera"),Hero && PC && State && State->Alloy)) return false;
    State->bFromLobby=State->Ready=true;
    PC->SetAsLocalPlayerController();
    PC->Possess(Hero);
    PC->SetViewTarget(Hero);
    Hero->UpdateViewModel(State,.016f);
    auto* Model=Hero->ViewModel.Get();
    if(!TestTrue(TEXT("Mounted carbine"),Model && Model->Form==ArenaCatalog::EForm::Pulse &&
        Model->Collector.IsValid() && Model->Collector->GetStaticMesh() && Model->Core.IsValid())) return false;
    auto* Core=Model->Core.Get();
    const auto* Section=Core->GetProcMeshSection(0);
    if(!TestTrue(TEXT("One short noncolliding flash"),Core->GetNumSections()==1 && Section &&
        !Section->bEnableCollision && Section->SectionLocalBox.Max.X<6. &&
        Section->SectionLocalBox.Min.X<0. && Section->SectionLocalBox.GetExtent().Y<2. &&
        Section->SectionLocalBox.GetExtent().Z<2.)) return false;

    // Compare against the imported lip, independently of the authored pivot.
    UStaticMesh* Mesh=Model->Collector->GetStaticMesh();
    TArray<UStaticMesh*> Pending{Mesh};
    FStaticMeshCompilingManager::Get().FinishCompilation(Pending);
    auto* Data=Mesh->GetRenderData();
    if(!TestTrue(TEXT("Carbine geometry"),Data && !Data->LODResources.IsEmpty())) return false;
    const auto& VB=Data->LODResources[0].VertexBuffers.PositionVertexBuffer;
    if(!TestNotNull(TEXT("Carbine positions"),VB.GetVertexData())) return false;
    FBox Rim(ForceInit);
    const double Lip=Mesh->GetBoundingBox().Max.X;
    for(uint32 I=0;I<VB.GetNumVertices();++I){
        const FVector V(VB.VertexPosition(I));
        if(V.X>=Lip-.1) Rim+=V;
    }
    if(!TestTrue(TEXT("Measured muzzle rim"),Rim.IsValid!=0)) return false;
    if(!TestTrue(TEXT("C3 carbine and cassette installed"),Mesh->GetName()==TEXT("SM_Pulse158") &&
        Model->Trim.IsValid() && Model->Mechanism.Part.IsValid())) return false;
    const auto Meter=[&]{return Model->Trim->K2_GetVectorParameterValue(TEXT("Signal")).R;};
    const float Idle=Meter();
    Hero->LocalPulsePeriod=.1f;
    Rim.Min.X=Rim.Max.X;
    for(int32 Setting:{0,1,2,3}){
        Hero->bReduced=Setting==1;
        Hero->EffectsPreset=Setting==2?0:1;
        Hero->bStableView=Setting==3;
        for(int32 Step=0;Step<24;++Step){
            const float Age=(Step%6)/60.f;
            Hero->Flash=FMath::Max(0.f,.085f-Age);
            Hero->NextPulse=FMath::Max(0.f,Hero->LocalPulsePeriod-Age);
            Hero->GetCharacterMovement()->Velocity=FVector(0,420,0);
            PC->SetControlRotation(FRotator(0,Step*2.,0));
            // The synchronous fixture shares one engine frame. Advance only
            // this view's trigger guard so all four discharges can register.
            Model->CycleFrame=MAX_uint64;
            Hero->UpdateViewModel(State,1.f/60);
            const auto& Gun=Model->Collector->GetComponentTransform();
            const auto* Light=Model->MuzzleLight.Get();
            const bool On=!Setting && Age<.025f;
            if(!Setting && Step%6==0){
                TestTrue(TEXT("Pulse fires all seven rows from idle"),Idle>1.9f && Idle<2.3f &&
                    Meter()>=5.5f && Model->Mechanism.Part->GetRelativeLocation().X<0.);
            }
            if(Setting && Step==0)
                TestTrue(TEXT("Reduced and stable meter stay restrained without stroke"),Meter()<4.f &&
                    Model->Mechanism.Part->GetRelativeTransform().Equals(FTransform::Identity));
            if(!TestTrue(TEXT("One fading flash on the moving bore, off in reduced and stable views"),
                Core->GetComponentLocation().Equals(Gun.TransformPosition(Rim.GetCenter()),.12) &&
                Core->GetForwardVector().Equals(Gun.GetUnitAxis(EAxis::X),.001) &&
                !Core->GetRelativeScale3D().IsNearlyZero()==On && Light && Light->GetAttachParent()==Core &&
                (Light->Intensity>0.f)==On && Light->Intensity<=10.f && Light->AttenuationRadius<=130.f)) return false;
        }
    }
    Hero->bStableView=false;
    Hero->LocalPulsePeriod=.0592f;
    for(int32 Shot=0;Shot<2;++Shot){
        Model->CycleFrame=MAX_uint64;
        Hero->Flash=.085f;
        Hero->NextPulse=Hero->LocalPulsePeriod;
        Hero->UpdateViewModel(State,1.f/30);
        const double Elapsed=Model->Mechanism.CycleElapsed;
        const FTransform Stroke=Model->Mechanism.Part->GetRelativeTransform();
        const float Peak=Meter();
        TestTrue(TEXT("Adjacent fast shots each start a fresh stroke"),Meter()>=5.5f &&
            Elapsed>0. && Elapsed<.034 && Model->Mechanism.Part->GetRelativeLocation().X<0.);
        Hero->UpdateViewModel(State,0.f);
        TestEqual(TEXT("Same-frame resample cannot restart the slide"),Model->Mechanism.CycleElapsed,Elapsed);
        TestTrue(TEXT("Same-frame resample preserves the visible stroke"),
            Stroke.Equals(Model->Mechanism.Part->GetRelativeTransform()));
        TestEqual(TEXT("Same-frame resample preserves the meter"),Meter(),Peak);
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArenaWeaponHandlingTest,"ModArena.Gear.WeaponHandling",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FArenaWeaponHandlingTest::RunTest(const FString&)
{
    using namespace ArenaView;
    auto Sweep=[](EForm Form,int32 Hz){
        FWeaponHandling Handling;
        const auto Tune=FHandlingProfile::For(Form);
        FTransform Body;
        for(int32 I=0;I<=Hz/2;++I){
            Body=FTransform::Identity;
            // Cross 180 degrees without creating an impulse at the wrap.
            const FRotator Aim(30.*I/Hz,FRotator::NormalizeAxis(152.+120.*I/Hz),0.);
            Handling.Advance(Body,Tune,Aim,1./Hz,1.,true,false);
        }
        return Body;
    };
    const auto Heavy=Sweep(EForm::Vortex,60);
    const auto Light=Sweep(EForm::Veil,60);
    TestTrue(TEXT("Heavy barrel trails further in both axes"),Heavy.GetLocation().Y<Light.GetLocation().Y &&
        Heavy.GetLocation().Z<Light.GetLocation().Z && Light.GetLocation().Y<0. && Light.GetLocation().Z<0.);
    for(int32 Hz:{30,60,144,1000}){
        TestTrue(TEXT("Frame-independent pan"),Heavy.Equals(Sweep(EForm::Vortex,Hz),.00001));
        for(int32 I=0;I<int32(EForm::Count);++I){
            const auto Form=EForm(I);
            const auto Tune=FHandlingProfile::For(Form);
            FWeaponHandling Handling;
            FTransform Body=FTransform::Identity;
            const double Dt=1./Hz;
            const FRotator Aim(33.,-169.,0.);
            Handling.Advance(Body,Tune,Aim,Dt,1.,true,false);
            if(!Body.Equals(FTransform::Identity)){ AddError(TEXT("Stale turn on equip"));return false; }
            Handling.Advance(Body,Tune,Aim,Dt,1.,true,true);
            if(Form==EForm::Knot){
                TestTrue(TEXT("Blade bypasses ballistic motion"),Body.Equals(FTransform::Identity) && Handling.Age<0.);
                continue;
            }
            if(Form==EForm::Flux){
                double Extension=0.;
                TestTrue(TEXT("Gauntlet starts without a kick"),Body.Equals(FTransform::Identity));
                for(int32 Frame=1;Frame<=Hz;++Frame){
                    Body=FTransform::Identity;
                    Handling.Advance(Body,Tune,Aim,Dt,1.,true,false);
                    const double X=Body.GetLocation().X;
                    if(X<0. || X>2.801 || !Body.IsValid()){ AddError(TEXT("Invalid gauntlet reach")); return false; }
                    Extension=FMath::Max(Extension,X);
                }
                TestTrue(TEXT("Gauntlet reaches forward and recovers"),
                    Extension>2.5 && Body.Equals(FTransform::Identity,.0001) && Handling.Age<0.);
                continue;
            }
            const double Travel=-Body.GetLocation().X;
            if(!(Travel>0. && Travel<=4.75 && Handling.Pressure==0. && Handling.Age==0.)){
                AddError(FString::Printf(TEXT("Incorrect shot impulse form %d"),I));
                return false;
            }
            double Peak=0.;
            for(int32 Frame=1;Frame<=Hz;++Frame){
                Body=FTransform::Identity;
                Handling.Advance(Body,Tune,Aim,Dt,1.,true,false);
                Peak=FMath::Max(Peak,Handling.Pressure);
                if(!Body.IsValid() || Body.GetLocation().X < -Travel-.001 || Body.GetLocation().X>.001 ||
                   Handling.Pressure<0. || Handling.Pressure>Tune.Weight){
                    AddError(FString::Printf(TEXT("Unbounded recovery %d at %d Hz"),I,Hz));
                    return false;
                }
            }
            if(Peak<.6*Tune.Weight || !Body.Equals(FTransform::Identity,.0001) || Handling.Age>=0.){
                AddError(FString::Printf(TEXT("Regrip or settle %d at %d Hz peak=%.3f"),I,Hz,Peak));
                return false;
            }
            for(int32 Burst=0;Burst<12;++Burst){
                Body=FTransform::Identity;
                Handling.Advance(Body,Tune,FRotator(15.,Burst*25.,0.),Dt,1.,true,true);
                if(!FMath::IsNearlyEqual(-Body.GetLocation().X,Travel,.001)){
                    AddError(TEXT("Burst recoil accumulated"));return false;
                }
            }
            Body=FTransform::Identity;
            Handling.Advance(Body,Tune,Aim,Dt,1.,false,true);
            Handling.Advance(Body,Tune,Aim,Dt,1.,true,false);
            if(!Body.Equals(FTransform::Identity) || Handling.Age>=0. || Handling.Pressure>0.){
                AddError(TEXT("Stored turn or recoil after accessibility or reload reset"));return false;
            }
        }
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltWeaponRecoilTest,"ModArena.Salt.WeaponRecoil",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSaltWeaponRecoilTest::RunTest(const FString&)
{
    using ArenaCatalog::EForm;
    TSet<int32> Travel;
    for(const auto& Row:ArenaCatalog::Rows(TEXT("salt"))){
        const auto Kick=ArenaView::FSaltKick::For(Row.Form);
        if(Row.Form==EForm::Wave || Row.Form==EForm::Knot){
            TestTrue(TEXT("Wave and knife use separate motion"),Kick.Duration==0.);
            continue;
        }
        TestTrue(Row.Action,Kick.Duration>0 && Kick.Duration<=Row.DelayMS*.001);
        FTransform Hip=FTransform::Identity;
        Kick.Apply(Hip,0.,1.,0.);
        Travel.Add(FMath::RoundToInt(-100.*Hip.GetLocation().X));
        TestTrue(TEXT("Bounded backward impulse"),Hip.GetLocation().X<0 && Hip.GetLocation().X>=-5.);
        for(double T:{0.,.2,.5,.8,1.}){
            FTransform ADS=FTransform::Identity;
            Kick.Apply(ADS,Kick.Duration*T,.88,1.);
            TestTrue(TEXT("ADS keeps the sight line"),ADS.GetRotation().IsIdentity() &&
                ADS.GetLocation().Y==0. && ADS.GetLocation().Z==0.);
        }
        FTransform Recovered=FTransform::Identity;
        Kick.Apply(Recovered,Kick.Duration,1.,0.);
        TestTrue(TEXT("Settled before next shot"),Recovered.Equals(FTransform::Identity));
    }
    TestEqual(TEXT("Nine independent profiles alongside Wave"),Travel.Num(),9);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSaltMuzzleTest,"ModArena.Salt.Muzzle",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FSaltMuzzleTest::RunTest(const FString&)
{
    for(const auto& Row:ArenaCatalog::Rows(TEXT("salt"))){
        if(Row.Form==ArenaCatalog::EForm::Knot) continue;
        auto* Mesh=ArenaView::CollectorMesh(Row,TEXT("camera"));
        if(!TestNotNull(Row.Action,Mesh)) continue;
        TArray<UStaticMesh*> Pending{Mesh};
        FStaticMeshCompilingManager::Get().FinishCompilation(Pending);
        const auto* Data=Mesh->GetRenderData();
        if(!Data || Data->LODResources.IsEmpty()){ AddError(Mesh->GetName()+TEXT(" missing LOD0")); continue; }
        const auto& VB=Data->LODResources[0].VertexBuffers.PositionVertexBuffer;
        if(!VB.GetVertexData()){ AddError(Mesh->GetName()+TEXT(" missing CPU vertices")); continue; }
        FBox Rim(ForceInit);
        const double Tip=Mesh->GetBoundingBox().Max.X;
        // Include the full circumference behind a slanted brake. The pistol
        // slide starts immediately behind the lip, so sample only its rim.
        const double Depth=Row.Form==ArenaCatalog::EForm::Spark?.12:1.5;
        for(uint32 I=0;I<VB.GetNumVertices();++I){
            const FVector V(VB.VertexPosition(I));
            if(V.X>=Tip-Depth) Rim+=V;
        }
        Rim.Min.X=Rim.Max.X;
        const FVector Anchor=ArenaView::Muzzle(Row.Form);
        if(!Rim.IsValid || !Anchor.Equals(Rim.GetCenter(),.12))
            AddError(FString::Printf(TEXT("%s anchor %s rim %s extent %s"),Row.Action,*Anchor.ToString(),
                *Rim.GetCenter().ToString(),*Rim.GetExtent().ToString()));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAllMuzzlesTest,"ModArena.Gear.AllMuzzles",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FAllMuzzlesTest::RunTest(const FString&)
{
    using ArenaCatalog::EForm;
    TSet<EForm> Seen;
    auto CheckRow=[&](const ArenaCatalog::FRow& Row){
        if(Seen.Contains(Row.Form)) return;
        Seen.Add(Row.Form);
        if(Row.Form==EForm::Knot || Row.Form==EForm::Wrench ||
           Row.Form==EForm::ImpactHammer || Row.Form==EForm::Flux) return;
        auto* Mesh=ArenaView::CollectorMesh(Row,TEXT("camera"));
        if(!TestNotNull(Row.Action,Mesh)) return;
        TArray<UStaticMesh*> Pending{Mesh};
        FStaticMeshCompilingManager::Get().FinishCompilation(Pending);
        // Rotating barrel packs are completely separate from their stocks.
        const FString MovingPath=ArenaActionPath(Mesh->GetName());
        auto* Moving=LoadObject<UStaticMesh>(nullptr,*MovingPath);
        if(!TestNotNull(*MovingPath,Moving)) return;
        Pending={Moving};
        FStaticMeshCompilingManager::Get().FinishCompilation(Pending);
        const double Tip=FMath::Max(Mesh->GetBoundingBox().Max.X,Moving->GetBoundingBox().Max.X);
        const FVector Anchor=ArenaView::Muzzle(Row.Form);
        if(FMath::Abs(Anchor.X-Tip)>3.5){
            AddError(FString::Printf(TEXT("%s muzzle X %.2f vs mesh Max.X %.2f (diff %.2f cm)"),
                Row.Action,Anchor.X,Tip,Anchor.X-Tip));
        }
    };
    for(const TCHAR* Pack:{TEXT("arena"),TEXT("circuit"),TEXT("relay"),TEXT("salt"),TEXT("beam"),TEXT("instafreeze"),TEXT("freeze"),TEXT("surge")}){
        for(const auto& Row:ArenaCatalog::Rows(Pack)) CheckRow(Row);
    }
    for(const auto& Row:ArenaCatalog::RelaySidearms()) CheckRow(Row);
    TestTrue(TEXT("Checked full multi-mode weapon catalog"),Seen.Num()>=40);
    return !HasAnyErrors();
}
#endif
