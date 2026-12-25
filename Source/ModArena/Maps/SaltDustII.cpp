#include "ArenaMode.h"
#include "SaltClassicMaps.h"
#include "Maps/SaltMapCommon.h"

void AArenaState::BuildDustII()
{
    using namespace SaltMapCommon;
    Pads.Reset(); PadLaunches.Reset(); Teleporters.Reset(); HazardZones.Reset();
    bHasHealthItem=false;
    Spawn=SaltMap::Start(Layout,0,0);
    const FLinearColor Sand(.78f,.61f,.41f),Lime(.82f,.72f,.53f),Ochre(.63f,.36f,.19f),Oak(.34f,.19f,.08f);
    auto Solid=[&](FVector At,FVector Size,FRotator Angle,const TCHAR* Kind,FLinearColor Paint,bool Timber=false){
        if(auto* C=Surface(At,Size,Paint,Timber?0:2,true)){
            C->SetWorldRotation(Angle);
            TagSaltSurface(C,Timber?ESaltMat::Wood:ESaltMat::Brick);
            C->ComponentTags.Add(FName(Kind));
            if(Timber) C->ComponentTags.Add(FCString::Strcmp(Kind,TEXT("FortGate"))==0?
                SaltBallistics::GateBoard:SaltBallistics::CrateShell);
        }
    };
    auto Rect=[&](double U,double V,double X,double Y,double Low,double High,const TCHAR* Kind,FLinearColor Paint){
        Solid(FortPoint((U+X)*.5,(V+Y)*.5,(Low+High)*.5),{(Y-V)*FortScale,(X-U)*FortScale,High-Low},
              FRotator::ZeroRotator,Kind,Paint);
    };
    auto Floor=[&](double U,double V,double X,double Y,double H){
        Rect(U,V,X,Y,-200,H,TEXT("FortFloor"),Sand);
    };
    auto Wall=[&](double U,double V,double X,double Y,double H=1100.){
        Rect(U,V,X,Y,-210,H,TEXT("FortWall"),Lime);
    };
    auto Rail=[&](double U,double V,double X,double Y,double Z,double H=87.){
        Rect(U,V,X,Y,Z,Z+H,TEXT("FortRail"),Ochre);
    };
    auto Beam=[&](double U,double V,double X,double Y,double Low,double High){
        Rect(U,V,X,Y,Low,High,TEXT("FortVault"),Lime);
    };
    auto Bank=[&](FVector A,FVector B,double Width,bool Steps=false){
        const FVector P=FortPoint(A.X,A.Y,A.Z),D=FortPoint(B.X,B.Y,B.Z)-P;
        const FRotator Tilt=D.Rotation();
        // Players travel on a continuous surface under the visible treads.
        Solid(P+D*.5-Tilt.RotateVector({0,0,20}),{D.Size()+5.,Width*FortScale,40},Tilt,
            Steps?TEXT("FortSteps"):TEXT("FortBank"),Sand);
    };
    auto Crate=[&](double U,double V,double Z,double Size=18.,double H=176.,double Yaw=0.){
        Solid(FortPoint(U,V,Z+H*.5),{Size*FortScale,Size*FortScale,H},{0,Yaw,0},TEXT("FortCrate"),Oak,true);
    };
    // Paired leaves with a walkable gap and a load-bearing stone header.
    auto Gate=[&](double U,double V,double Z,bool Vertical=false){
        for(double Sign:{-1.,1.}){
            const double Angle=U==706?39.:U==840?-37.:0.;
            const double Half=Angle!=0.?17.:10.;
            const double Off=Sign*(32.-Half*FMath::Cos(FMath::DegreesToRadians(Angle)));
            const double Swing=Half*FMath::Sin(FMath::DegreesToRadians(Angle));
            Solid(FortPoint(U+(Vertical?Swing:Off),V+(Vertical?Off:0),Z+175),
                {20,2.*Half*FortScale,350},{0,Vertical?90.+Sign*Angle:0.,0},TEXT("FortGate"),Oak,true);
        }
        Solid(FortPoint(U,V,Z+547),{10*FortScale,64*FortScale,362},{0,Vertical?90.:0.,0},
            TEXT("FortArch"),Lime);
    };

    // Attackers stand on the south ridge. Both forks descend away from it.
    Floor(420,713,648,988,435);
    Bank({338,948,220},{420,948,435},80);
    Wall(337,805,420,908,1340); Wall(335,780,389,810,1170);
    Wall(41,987,338,1014,987); Wall(338,984,663,1016,1110);
    Wall(646,860,668,1000); Wall(640,713,752,863);
    Wall(387,727,420,909,1240); Wall(378,642,387,730);
    Wall(382,720,437,745,1170);
    Wall(482,731,579,817,1410);
    Wall(469,749,591,800,1380);
    Wall(478,852,546,866,521);
    Crate(432,838,435,17,125); Crate(609,818,435,17,169);

    // Outside B, upper and lower tunnels. A two-flight stair drops 270 cm.
    Floor(53,802,338,987,220); Floor(68,597,268,802,220);
    Wall(42,801,68,991,954); Wall(54,590,68,805,1050);
    Wall(65,586,161,607); Wall(195,586,272,607);
    Wall(258,601,381,800,1235); Wall(258,795,338,815,1120);
    Wall(320,799,338,908,1015);
    Floor(161,530,195,607,220);
    Wall(119,530,161,599,942); Wall(195,530,263,599,942);
    Beam(161,533,195,602,590,890);
    Floor(49,473,286,532,220); Floor(104,360,148,473,220);
    Wall(33,458,53,548,974); Wall(47,436,104,473,958);
    Wall(47,530,161,552,932); Wall(193,530,302,551,932);
    Wall(88,359,104,473,921); Wall(148,406,272,473,994);
    Beam(48,473,149,530,700,774); Beam(166,473,247,530,700,774);
    Beam(263,473,287,530,700,774); Beam(104,408,148,473,635,765);
    Floor(286,510,324,532,220);
    Bank({305,510,220},{305,452,-50},38,true);
    Floor(286,411,437,452,-50); Floor(324,452,437,466,-50);
    Wall(257,315,412,411,1020); Wall(264,398,286,473,900);
    Wall(324,466,419,630,1190); Wall(303,531,333,649,1175);
    Beam(286,411,419,466,365,492); Beam(286,466,324,531,703,765);
    Wall(148,357,185,376,823); Wall(145,402,257,416,950);
    Wall(245,305,260,410,916);
    Floor(148,360,250,408,220);
    Crate(94,894,220,21,212); Crate(118,894,220,21,144); Crate(225,779,220);
    Crate(79,498,220,21,240); Crate(213,484,220,18,141); Crate(347,421,-50,17,173);

    // Western site, rear platform and window looking out over the climb from CT.
    Floor(42,214,252,360,220); Floor(144,95,252,214,220);
    Floor(57,24,144,182,302); Bank({100.5,214,220},{100.5,182,302},87);
    Wall(44,10,155,24,915); Wall(44,20,57,216,1030);
    Wall(144,22,161,95,900); Wall(146,84,255,96,1000);
    Wall(30,210,48,368,1050); Wall(44,353,91,371,970);
    Wall(246,93,264,137,1060); Wall(246,178,264,228,960);
    Wall(246,292,264,354,1050);
    Wall(246,137,264,178,303); Beam(246,137,264,178,565,960);
    Gate(253,260,220,true);
    Crate(143,228,220,19,152); Crate(108,61,302,22,213);
    Crate(108,61,515,18,135); Crate(228,183,220,17,160);
    Crate(81,172,302,16,164); Crate(229,321,220,18,128,-14);
    Rail(53,28,60,174,302); Rail(149,108,155,206,220,58);
    // The cut through the rock drops to the defender arcade.
    Floor(252,105,267,310,220);
    Bank({267,209,220},{407,209,-50},202);
    Wall(254,85,322,108,1150); Wall(322,95,368,129,970);
    Wall(366,104,459,149,859); Wall(445,108,621,135,840);
    Wall(255,303,410,331,860);
    Floor(407,129,613,307,-50); Floor(613,199,677,303,-50); Floor(410,307,500,440,-50);
    Wall(403,300,423,409,936); Wall(497,295,613,398,1115);
    Wall(500,126,613,199,1150);
    Beam(502,199,613,295,389,1125);
    Wall(407,394,429,406,805); Wall(493,394,506,406,807);
    Gate(461,400,-50); Wall(493,404,500,440,342);
    Crate(485,435,-50,20,208); Crate(275,198,206,16,151);
    Crate(522,214,-50,19,167); Crate(568,285,-50,17,143);
    // Lower mid falls away immediately beside the raised catwalk.
    Wall(416,466,437,590,1040);
    Bank({468.5,440,-50},{468.5,596,345},63);
    Floor(437,596,500,632,345);
    Bank({468.5,632,345},{468.5,713,435},63);
    Wall(408,466,437,598,1135); Wall(382,590,437,639,1120);
    Wall(375,632,437,675,1090); Wall(375,670,387,735,1170); Wall(376,648,435,675,1158);
    Floor(385,675,437,723,435);
    Wall(415,404,437,411,823);
    Floor(500,398,548,640,345); Floor(548,398,677,470,345);
    Rail(500,410,504,565,345,42); Rail(505,395,610,401,345,58);
    Wall(548,470,661,641,1245); Wall(670,307,689,481,1200);
    Floor(500,640,520,713,345);
    Bank({520,676.5,345},{616,676.5,435},73);
    Floor(616,640,640,713,435);
    Crate(570,700,392,15,126); Crate(535,487,345,14,150);
    // Short bridge. There are two traversable floors over the same crossing.
    Floor(613,132,677,199,495);
    Beam(613,199,677,303,397,495);
    Floor(613,303,677,340,495);
    Bank({641.5,402,345},{641.5,340,495},57,true);
    Wall(607,304,614,398,1010);
    Rail(613,199,617,301,495,69); Rail(672,231,677,303,495,65);
    Wall(613,116,777,135,1110); Wall(676,301,836,320,1070);
    Crate(662,326,495,14,181);
    // Raised A, low cross under short, sloping road and a separate uphill
    // entry. Thin perimeter stones leave the full lower street playable.
    Floor(677,135,846,225,495); Floor(776,57,846,135,495);
    Floor(677,225,700,301,-50);
    Bank({700,263,-50},{846,263,215},76);
    Rail(678,219,794,225,495,61); Rail(840,147,846,225,495,55);
    Wall(761,47,776,135,1120); Wall(771,45,948,57,1166);
    Wall(932,55,946,248,1193);
    Floor(846,57,932,136,495);
    Bank({889,136,495},{889,232,215},86);
    Floor(846,232,936,370,215); Wall(917,361,942,498,1000);
    Wall(928,235,982,249,995); Wall(967,246,984,376,978);
    Floor(936,246,968,371,215);
    Wall(923,360,978,377,1089);
    Crate(703,207,495,20,159); Crate(703,207,654,19,142);
    Crate(724,207,495,20,138); Crate(746,207,495,16,158);
    Crate(772,236,81,16,164,-5); Crate(792,104,495,17,112);
    Crate(921,338,215,18,140);
    // Long street terminates in a recessed pit. Its inner face can be held
    // from the raised lip of the door court.
    Wall(825,301,846,494,1120); Wall(919,365,934,530,1040);
    Floor(846,370,919,492,215); Floor(846,492,949,566,215);
    Wall(929,472,966,492,970); Wall(949,484,968,701,1010);
    Wall(918,469,932,492,1063); Wall(834,490,846,494,1100);
    Bank({902,566,215},{902,640,-32},94);
    Floor(855,640,949,700,-32);
    Wall(847,694,965,713,920);
    Floor(709,558,855,719,215);
    Rail(847,578,855,696,215,48);
    Wall(744,714,861,747,974); Wall(844,698,865,724,1018);
    Crate(810,690,215,19,135); Crate(939,515,215,17,203);
    // Long Doors. The north wall sets the back of the slatted crate.
    // Keep a clear southern lane and offset the two thresholds.
    Bank({640,676.5,435},{708,676.5,215},73);
    Floor(708,640,709,713,215); Floor(658,489,709,640,215);
    Floor(709,490,846,558,215);
    Wall(651,461,843,490,1084); Wall(636,471,661,639,1080); Wall(646,477,661,640,1080);
    Wall(700,486,712,506,1060); Wall(700,570,712,597,1000);
    Wall(710,558,834,600,1000);
    Wall(834,461,846,494,1081); Wall(834,558,846,585,1030);
    Gate(706,538,215,true); Gate(840,526,215,true);
    Beam(712,490,834,505,727,820); Beam(712,548,834,558,727,820);
    for(int I=0;I<4;++I) Beam(712+I*34,505,728+I*34,548,727,820);
    Solid(FortPoint(744,506,335),{26*FortScale,260,240},
          FRotator::ZeroRotator,TEXT("FortKeyCrate"),Oak,true);
    Crate(670,568,215,16,138);
    Crate(763,611,215,18,174); Crate(763,629,215,18,120);
    Crate(763,611,389,18,117);

    // Facade props sit off the routes. Only the cart bed and scooter body
    // need collision. Keep the spoke gaps, handlebars and awning open.
    Solid(FortPoint(906,434,301),{184,93,32},{0,180,0},TEXT("FortCart"),Oak,true);
    Solid(FortPoint(861,67,581),{184,93,32},{0,90,0},TEXT("FortCart"),Oak,true);
    auto Scooter=[&](FVector At,double Yaw){
        const FRotator Rotation(0,Yaw,0);
        auto Panel=[&](FVector Offset,FVector Size,const TCHAR* Name){
            if(auto* C=Surface(At+Rotation.RotateVector(Offset),Size,{.22f,.29f,.27f},1,true)){
                C->SetWorldRotation(Rotation);
                TagSaltSurface(C,ESaltMat::Metal);
                C->ComponentTags.Add(FName(Name));
            }
        };
        Panel({-48,0,48},{68,38,48},TEXT("FortScooter"));
        Panel({40,0,59},{10,34,58},TEXT("FortShield"));
    };
    Scooter(FortPoint(710,141,495),83);
    Scooter(FortPoint(54,307,220),5);

    // Rounded buttresses share the same radius and positions as the Blender cladding.
    auto Turret=[&](double U,double V,double Low,double High,double R){
        // Inscribed octagon approximated by intersecting oriented slabs.
        for(int I=0;I<4;++I)
            Solid(FortPoint(U,V,(High+Low)*.5),{1.848*R,.766*R,High-Low},
                  {0,45.*I,0},TEXT("FortSupport"),Lime);
    };
    Turret(613,397,345,1230,132); Turret(502,394,-50,1084,119);
    Turret(676,303,-50,1044,103); Turret(418,304,-50,895,128);
    Turret(844,311,215,1124,116); Turret(847,471,215,1160,104);
    Turret(144,588,220,1094,133); Turret(257,315,220,974,123);
    Turret(670,471,345,1230,113); Turret(490,753,435,1470,141);
    Turret(570,752,435,1470,141); Turret(476,805,435,1448,95);
    Turret(920,369,215,1216,105); Turret(614,148,495,1260,117);

    // Broken painted perimeter follows the actual plant radius. Read the
    // letters from the two approaches, even with the tactical display off.
    for(int I=0;I<2;++I){
        const FVector P=SaltMap::Site(Layout,I)+FVector(0,0,1);
        const FLinearColor Paint=I?FLinearColor(.035f,.35f,.53f):FLinearColor(.85f,.16f,.045f);
        auto Mark=[&](FVector A,FVector B,double W){
            BatchStatic((A+B)*.5,{(B-A).Size(),W,1.2},Paint,.04f,(B-A).Rotation());
        };
        const FVector R(SaltMap::SiteRadius(Layout),0,0);
        for(int J=0;J<40;++J)
            Mark(P+R.RotateAngleAxis(J*9.,FVector::UpVector),P+R.RotateAngleAxis(J*9.+7.6,FVector::UpVector),17);
        auto Stroke=[&](double A,double B,double C,double D){
            Mark(P+FVector(A,B,0),P+FVector(C,D,0),32);
        };
        if(!I){
            Stroke(-120,-96,120,0); Stroke(120,0,-120,96); Stroke(-32,-64,-32,64);
        }else{
            Stroke(-120,-74,120,-74);
            for(double X:{-120.,0.}){
                Stroke(X,-74,X,54); Stroke(X,54,X+32,88); Stroke(X+32,88,X+88,88);
                Stroke(X+88,88,X+120,54); Stroke(X+120,54,X+120,-74);
            }
        }
    }
    auto Glow=[&](double U,double V,double Z,float Cd){
        SaltLamp(this,FortPoint(U,V,Z),{1.f,.79f,.57f},Cd,1100.f);
    };
    Glow(740,528,593,163); Glow(812,526,600,141);
    // Sunlit paving reflects onto the gate leaves and the lower stonework.
    // Keep the falloff local so it cannot flatten the vault or the upper skyline.
    auto ReflectedSun=[&](double U,double V,double Z,float Cd,float Radius){
        SaltLamp(this,FortPoint(U,V,Z),{1.f,.82f,.63f},Cd,Radius);
    };
    ReflectedSun(870,525,396,85,770);
    ReflectedSun(684,538,384,56,655);
    ReflectedSun(733,535,467,41,530);
    ReflectedSun(879,450,420,62,825);
    Glow(128,489,564,215); Glow(217,501,555,172); Glow(172,562,479,125);
    Glow(304,475,411,177); Glow(366,440,234,147);
    Glow(552,251,279,215); Glow(638,245,260,162);
    // Local bounce beneath the garden awnings and beside the tiled fountain.
    // Limit the radius to the facade so the lanes retain their daylight contrast.
    auto CourtyardLight=[&](double U,double V,double Z){
        SaltLamp(this,FortPoint(U,V,Z),{1.f,.84f,.64f},24.f,435.f);
    };
    CourtyardLight(895,434,410); CourtyardLight(786,702,450);
    CourtyardLight(702,147,718); CourtyardLight(747,146,732);
    CourtyardLight(61,237,449); CourtyardLight(203,108,465);
    CourtyardLight(536,554,586); CourtyardLight(482,972,668);
    SaltSky(this,{-61,-16,0},{1.f,.92f,.82f},8.6f,{.81f,.83f,.84f},.011f);
    DressArena();
}
