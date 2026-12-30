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
    // The shared block has rounded edges that stretch with its scale. They leave
    // grooves between floors and see-through slits between walls, roofs and doors.
    // Only loose cover and the round buttresses keep them.
    auto* Square=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto Solid=[&](FVector At,FVector Size,FRotator Angle,const TCHAR* Kind,FLinearColor Paint,bool Timber=false){
        if(auto* C=Surface(At,Size,Paint,Timber?0:2,true)){
            const FStringView Part(Kind);
            const bool Rounded=Part==TEXT("FortCrate") || Part==TEXT("FortKeyCrate") || Part==TEXT("FortCart") || Part==TEXT("FortSupport");
            if(Square && !Rounded) C->SetStaticMesh(Square);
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
        Rect(U,V,X,Y,-420,H,TEXT("FortFloor"),Sand);
    };
    auto Wall=[&](double U,double V,double X,double Y,double H=1100.){
        Rect(U,V,X,Y,-430,H,TEXT("FortWall"),Lime);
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
    // Close the space beneath a ramp. Each step stays inside the slab above it
    // and overlaps its neighbours by 1 cm, so no trace slips between them.
    auto Fill=[&](FVector A,FVector B,double Width){
        const FVector Low=A.Z<B.Z?A:B,D=(A.Z<B.Z?B:A)-Low;
        const int32 Steps=FMath::CeilToInt(D.Z/28.);
        const double Along=FVector2D(D.X,D.Y).Size()/Steps*FortScale+1.;
        for(int32 I=0;I<Steps;++I){
            const FVector P=Low+D*((I+.5)/Steps);
            const double Top=Low.Z+D.Z*I/Steps-4.;
            const bool East=FMath::Abs(D.X)>FMath::Abs(D.Y);
            Solid(FortPoint(P.X,P.Y,(Top-430.)*.5),{East?Width*FortScale:Along,East?Along:Width*FortScale,Top+430.},
                FRotator::ZeroRotator,TEXT("FortFill"),Lime);
        }
    };
    // Sink carries a crate down into sloping ground without moving its top.
    auto Crate=[&](double U,double V,double Z,double Size=18.,double H=176.,double Yaw=0.,double Sink=0.){
        Solid(FortPoint(U,V,Z+(H-Sink)*.5),{Size*FortScale,Size*FortScale,H+Sink},{0,Yaw,0},TEXT("FortCrate"),Oak,true);
    };
    // Free-standing wall running from A to B at any angle. Positive thickness
    // extends to the left of travel on the overhead, negative to the right.
    auto Slant=[&](double U,double V,double X,double Y,double Thick,double H){
        const FVector A=FortPoint(U,V,0),D=FortPoint(X,Y,0)-A;
        const FVector Side=FVector(D.Y,-D.X,0).GetSafeNormal()*Thick*FortScale*.5;
        Solid(A+D*.5+Side+FVector(0,0,(H-430.)*.5),{D.Size(),FMath::Abs(Thick)*FortScale,H+430.},
              {0,D.Rotation().Yaw,0},TEXT("FortWall"),Lime);
    };
    // Paired leaves with a walkable gap and a load-bearing stone header.
    // Vertical openings are crossed east-west, the others north-south.
    auto Gate=[&](double U,double V,double Z,bool Vertical,double Width,double Angle){
        const double Half=Width*.25,Grip=4./FortScale;
        const double Rad=FMath::DegreesToRadians(Angle);
        for(double Sign:{-1.,1.}){
            // Seat the hinge edge 8 cm inside the jamb.
            const double Off=Sign*(Width*.5-(Half-Grip)*FMath::Cos(Rad));
            const double Swing=(Half+Grip)*FMath::Sin(Rad);
            Solid(FortPoint(U+(Vertical?Swing:Off),V+(Vertical?Off:Swing),Z+175),
                {20,2.*Half*FortScale+8.,350},{0,(Vertical?90.:0.)+Sign*Angle,0},TEXT("FortGate"),Oak,true);
        }
        // The lintel spans the swing of the leaves and closes the slot above them.
        const double Swept=2.*Half*FMath::Sin(Rad);
        Solid(FortPoint(U+(Vertical?Swept*.5:0),V+(Vertical?0:Swept*.5),Z+370),
            {(FMath::Abs(Swept)+4.)*FortScale,Width*FortScale+8.,50},{0,Vertical?90.:0.,0},TEXT("FortVault"),Lime);
        Solid(FortPoint(U,V,Z+547),{10*FortScale,Width*FortScale+8.,362},{0,Vertical?90.:0.,0},
            TEXT("FortArch"),Lime);
    };

    // Shapes and floor heights follow the CS:GO layout: overhead pixels in plan
    // and 3.068 cm per source unit in height, with Long at 215 cm.

    // T spawn is the high ground. It falls east to top mid and north to the tunnels.
    Floor(57,880,440,985,608); Floor(155,765,345,880,608); Floor(40,845,90,880,608);
    Bank({440,941.5,608},{570,941.5,215},123); Fill({440,941.5,608},{570,941.5,215},123);
    Bank({122.5,880,608},{122.5,765,220},65);
    Wall(40,868,57,985,1240); Slant(57,880,92,847,20,1240); Wall(76,757,90,852,1240);
    Wall(40,973,155,990,1240); Wall(140,980,340,998,1240); Wall(328,976,490,994,1240);
    Wall(474,976,490,1020,1240); Wall(490,1003,620,1020,1240); Wall(605,965,680,1020,1240);
    Wall(665,828,682,980,1200); Wall(648,828,756,846,1200); Wall(648,828,682,880,1200);
    Wall(155,765,162,878,706); Wall(155,763,243,769,706);
    Wall(243,727,300,770,1240); Wall(262,769,300,792,1240); Slant(243,769,264,792,14,1240);
    Wall(300,690,446,770,1240); Wall(345,769,446,880,1240);
    Wall(440,874,500,880,706); Wall(500,874,565,880,500);
    // Low blocks stand where the parked vehicles give cover.
    Wall(100,931,141,946,740); Wall(326,828,343,875,740); Wall(429,156,488,178,-45);
    Crate(311,776,608,12,141); Crate(172,778,608,14,150); Crate(172,797,608,14,150);
    Crate(354,887,608,13,141); Crate(238,751,220,12,135); Crate(249,722,220,13,160);

    // Outside B: a sunken yard, then a porch one step above it at the tunnel mouth.
    Floor(90,618,300,765,220);
    Floor(94,595,275,618,313); Floor(126,575,245,595,313);
    Bank({186,618,313},{186,636,220},58,true); Fill({186,618,313},{186,636,220},58);
    Rail(94,612,157,618,313,98); Rail(215,612,275,618,313,98);
    Wall(76,590,94,765,1150); Wall(60,560,126,595,1150); Wall(245,560,300,595,1150);
    Slant(267,590,280,730,18,1150); Wall(280,590,400,727,1240);
    Crate(145,605,313,8,90);

    // Upper tunnels, with the stair turning north into the lower tunnel.
    Floor(170,516,200,575,313); Floor(141,503,212,516,313); Floor(65,413,268,503,313);
    Floor(268,443,290,470,313);
    Wall(60,516,170,575,1050); Wall(200,516,345,575,1050); Wall(45,503,141,520,1050); Wall(212,503,345,520,1050);
    Wall(45,400,65,520,1050); Wall(45,328,97,413,1050); Wall(128,328,170,413,1050); Wall(128,384,284,413,1050);
    Wall(186,412,284,443,1050); Wall(270,437,301,443,1050); Wall(290,437,301,470,1050);
    Bank({268,486.5,313},{301,486.5,102},33,true); Floor(301,470,331,503,102);
    Bank({316,470,102},{316,434,-129},30,true);
    Wall(331,437,446,577,1190); Slant(331,478,306,503,16,1050);
    Beam(170,516,200,575,690,890); Beam(65,413,186,443,690,780);
    Beam(65,443,150,503,690,780); Beam(166,443,250,503,690,780); Beam(266,437,331,503,690,780);
    Beam(97,331,128,413,690,780);
    Floor(97,335,128,413,313); Bank({112.5,335,313},{112.5,319,220},31,true); Fill({112.5,335,313},{112.5,319,220},31);
    Crate(80,428,313,28,250); Crate(278,452,313,14,150); Crate(153,444,313,12,100);

    // Lower tunnel meets mid just on the T side of the doors.
    Floor(284,386,437,437,-129); Bank({437,411,-129},{449,411,-178},26);
    Wall(268,384,284,440,1050); Beam(284,386,437,437,260,420); Beam(301,437,331,443,260,420);
    Wall(430,360,446,398,1120); Wall(437,424,446,440,1120); Beam(437,398,446,424,260,1120);
    Crate(300,394,-129,14,150); Crate(314,394,-129,14,150); Crate(375,427,-129,15,150);

    // B site with the raised back platform, the window and the CT doors.
    Floor(62,176,256,330,220); Floor(167,80,256,176,220); Floor(170,328,252,370,220);
    Floor(78,18,135,80,307); Floor(78,80,167,176,307); Bank({123.5,176,307},{123.5,193,220},33); Fill({123.5,176,307},{123.5,193,220},33);
    Wall(60,2,150,18,1050); Wall(60,2,78,190,1050); Wall(45,176,62,345,1050); Wall(135,18,152,80,1050);
    Wall(135,64,270,80,1000); Slant(220,80,256,105,14,1000); Wall(256,64,268,117,1000);
    Wall(165,80,171,176,415); Wall(78,176,107,182,415); Wall(140,176,167,182,415);
    Slant(252,300,200,370,16,1050); Wall(170,370,206,386,1050); Wall(252,258,268,330,1050);
    Wall(256,146,268,213,1050); Floor(256,210,268,262,220); Gate(261,235.5,220,true,45,35);
    Floor(256,117,268,146,540); Beam(256,117,268,146,790,1050); Floor(242,117,256,150,432);
    Crate(235,133,220,13,106);
    Crate(150,196,220,23,213); Crate(148,320,220,16,150); Crate(200,347,220,15,150,40);
    Crate(203,110,220,14,150,25); Crate(192,157,220,14,150); Crate(94,87,307,13,150); Crate(123,31,307,17,213);
    Crate(190,315,220,19,170,-28); Crate(207,306,220,19,170,-28);

    // CT side of B: up to the window on the north, down to mid on the east.
    Floor(268,190,308,265,220); Bank({290,190,220},{290,130,440},44); Fill({290,190,220},{290,130,440},44);
    Floor(268,117,312,130,440); Wall(268,100,330,117,1050); Wall(312,117,330,150,1050);
    Bank({308,207.5,220},{408,207.5,-178},115); Fill({308,207.5,220},{408,207.5,-178},115);
    Floor(408,150,490,265,-178); Floor(430,265,490,362,-178); Floor(490,210,619,285,-178);
    Floor(574,155,615,210,-178);
    Wall(328,134,580,150,1050); Wall(490,150,574,210,1050); Wall(568,138,621,155,1050);
    Wall(252,265,430,386,1000); Wall(490,285,619,386,1115);
    Crate(301,261,220,8,130); Crate(315,260,220,8,130,0,52);
    Crate(525,222,-178,15,190); Crate(562,221,-178,16,170,45); Crate(540,276,-178,14,150);

    // Mid. The slope starts beyond the doors; the catwalk stays level with top mid.
    Gate(468,368,-178,false,44,35); Floor(446,362,505,438,-178);
    Bank({475.5,438,-178},{475.5,560,215},59);
    Floor(505,386,619,431,215); Floor(505,431,533,560,215);
    Wall(505,392,511,562,313); Wall(490,362,511,390,1115);
    Crate(493,408,-178,18,307);
    Wall(533,431,671,625,1240); Wall(671,554,680,680,1240);
    Floor(446,560,533,880,215); Floor(533,625,738,828,215); Floor(533,828,648,880,215);
    Floor(570,880,665,1003,215);
    Floor(398,570,446,691,240); Wall(380,560,418,618,1190); Wall(380,618,398,700,1190); Slant(394,618,405,691,-10,1190);
    Wall(398,691,446,770,1190); Wall(418,552,446,570,1190);
    Wall(476,676,590,838,1410);
    Crate(432,578,215,14,150); Crate(454,760,215,15,150,10); Crate(451,776,215,8,110);
    Crate(599,740,215,14,160,-15); Crate(598,757,215,14,160);
    Crate(732,820,215,11,130); Crate(706,735,215,18,190,-12); Crate(712,754,215,18,190,-12);

    // Outside Long and the doors. The passage runs north, then the yard turns east.
    Wall(738,675,756,846,1200);
    Floor(680,554,735,680,215);
    Wall(671,660,687.5,676,1080); Wall(727.5,660,756,676,1080);
    Wall(671,554,687.5,568,1080); Wall(727.5,554,780,568,1080);
    Wall(735,554,775,712,1080); Wall(756,691,850,712,1000);
    Wall(680,674,687.5,683,1080); Wall(727.5,674,735,683,1080);
    Wall(680,546,687.5,556,1080); Wall(727.5,546,735,556,1080);
    Gate(707.5,668,215,false,40,38); Gate(707.5,561,215,false,40,-38);
    Beam(680,568,686,660,727,820); Beam(729,568,735,660,727,820);
    for(int I=0;I<4;++I) Beam(686,570+I*23,729,582+I*23,727,820);
    Solid(FortPoint(721,588,335),{26*FortScale,260,240},
          FRotator::ZeroRotator,TEXT("FortKeyCrate"),Oak,true);
    Floor(673,460,845,554,215); Floor(775,554,849,691,215);
    Wall(655,440,673,560,1084); Wall(673,440,845,460,1084); Wall(677,277,845,440,1200);
    Wall(724,459,766,487,475); Crate(775,469,215,13,123);

    // Long, the pit and the ledge on its far side.
    Floor(845,222,923,560,215); Floor(923,215,968,330,215); Floor(921,498,966,560,215);
    Bank({885,560,215},{885,664,-353},72); Floor(849,664,921,697,-353);
    Wall(843,560,849,662,313); Wall(836,662,849,712,1000); Wall(836,697,985,715,1000);
    Bank({946.5,560,215},{946.5,584,387},39,true); Floor(921,584,966,668,387);
    Wall(921,560,927,662,460); Wall(921,662,927,697,1000); Wall(921,668,985,697,1000); Wall(966,482,985,700,1010);
    Wall(923,330,985,498,1040); Wall(968,196,985,345,995); Wall(932,196,985,215,995);
    Crate(957,504,215,12,125); Crate(934,262,215,18,190,-14); Crate(940,282,215,18,190,-14);

    // A ramp climbs the whole way to the raised ground behind the site.
    Bank({889.5,222,215},{889.5,100,594},85); Floor(795,37,846,98,594); Floor(846,37,932,100,594);
    Wall(932,88,950,215,1193); Wall(921,20,950,100,1193); Wall(777,20,940,37,1166); Wall(777,20,795,103,1120);
    Floor(687,103,847,190,510); Floor(795,190,847,212,510); Floor(619,103,687,155,510);
    Bank({820.5,112,510},{820.5,98,594},51,true); Fill({820.5,112,510},{820.5,98,594},51);
    Wall(610,85,795,103,1110); Wall(601,85,619,155,1110);
    Wall(846,100,853,213,605); Rail(681,184,795,190,510,95); Wall(795,208,847,213,571);
    Crate(801,163,510,15,159,12); Crate(838,162,510,13,154); Crate(703,111,510,14,160); Crate(717,111,510,10,120);

    // CT passes below the bridge to short, then climbs to Long.
    Floor(613,155,690,272,-178); Bank({672,233,-178},{788,233,215},86); Fill({672,233,-178},{788,233,215},86); Floor(788,190,847,277,215);
    Beam(619,155,687,272,412,510);
    Rail(619,155,625,285,510,95); Rail(681,190,687,272,510,95);
    Wall(687,272,847,280,1200);
    Floor(619,270,677,326,510); Bank({635,326,510},{635,372,215},32,true); Fill({635,326,510},{635,372,215},32); Floor(619,326,651,338,380); Floor(619,338,651,350,300); Floor(651,326,677,361,215);
    Floor(619,361,677,431,215); Wall(677,270,690,440,1200); Wall(652,431,677,460,1200);
    Crate(668,281,510,13,110); Crate(668,412,215,12,120); Crate(668,424,215,12,120);
    Crate(690,197,-178,12,150); Crate(716,198,20,12,150,0,76);

    // Facade props sit off the routes. Only the cart bed and scooter body
    // need collision. Keep the spoke gaps, handlebars and awning open.
    Solid(FortPoint(906,434,301),{184,93,32},{0,180,0},TEXT("FortCart"),Oak,true);
    Solid(FortPoint(861,56,680),{184,93,32},{0,90,0},TEXT("FortCart"),Oak,true);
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
    Scooter(FortPoint(750,111,510),83);
    Scooter(FortPoint(70,300,220),5);

    // Rounded buttresses share the same radius and positions as the Blender cladding.
    auto Turret=[&](double U,double V,double Low,double High,double R){
        // Inscribed octagon approximated by intersecting oriented slabs.
        for(int I=0;I<4;++I)
            Solid(FortPoint(U,V,(High+Low)*.5),{1.848*R,.766*R,High-Low},
                  {0,45.*I,0},TEXT("FortSupport"),Lime);
    };
    Turret(476,676,215,1470,104); Turret(590,676,215,1470,104);
    Turret(476,838,215,1470,104); Turret(590,838,215,1470,104);
    Turret(845,460,215,1160,104); Turret(845,280,215,1160,104);
    Turret(671,625,215,1230,104);
    Turret(490,285,-178,1084,104); Turret(490,210,-178,1050,104);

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
    Glow(707,640,593,92); Glow(707,585,600,80);
    // Sunlit paving reflects onto the gate leaves and the lower stonework.
    // Keep the falloff local so it cannot flatten the vault or the upper skyline.
    auto ReflectedSun=[&](double U,double V,double Z,float Cd,float Radius){
        SaltLamp(this,FortPoint(U,V,Z),{1.f,.82f,.63f},Cd,Radius);
    };
    ReflectedSun(707,535,396,85,770);
    ReflectedSun(707,690,384,56,655);
    ReflectedSun(879,450,420,62,825);
    Glow(110,470,640,72); Glow(220,473,640,60); Glow(185,548,570,34);
    Glow(316,486,460,66); Glow(360,411,140,70); Glow(112,372,560,36);
    Glow(590,240,250,95); Glow(650,220,250,80);
    // Local bounce beside the facades. Limit the radius so the lanes retain
    // their daylight contrast.
    auto CourtyardLight=[&](double U,double V,double Z){
        SaltLamp(this,FortPoint(U,V,Z),{1.f,.84f,.64f},24.f,435.f);
    };
    CourtyardLight(895,434,410); CourtyardLight(700,810,450);
    CourtyardLight(760,115,732); CourtyardLight(74,237,449);
    CourtyardLight(203,90,465); CourtyardLight(522,520,456); CourtyardLight(390,965,840);
    SaltSky(this,{-61,-16,0},{1.f,.92f,.82f},8.6f,{.81f,.83f,.84f},.011f);
    DressArena();
}
