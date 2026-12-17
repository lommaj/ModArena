// Included in the standalone Rook arena fixture. The patch position is
// supplied by the rig. Neither the team nor its triangle data enters scoring.
struct FShape
{
    static constexpr int32 N=17,Center=N*N/2;
    FVector2D Grid[N*N];
    int32 WidthPx=0,HeightPx=0,Area=0,Range=0,Spread=0,Score[2]={};

    bool Project(APlayerController& PC,USkeletalMeshComponent& Body,ArenaCrest::EPanel Panel)
    {
        TArray<FVector> Points;
        if(!ArenaCrest::Surface(Body,Panel,N,Points) || Points.Num()!=N*N) return false;
        FVector Eye;
        FRotator Look;
        PC.GetPlayerViewPoint(Eye,Look);
        Range=FMath::RoundToInt(FVector::Dist(Points[Center],Eye));
        for(int32 I=0;I<N*N;++I){
            if(!PC.ProjectWorldLocationToScreen(Points[I],Grid[I]) || Grid[I].X<3 || Grid[I].Y<3 ||
               Grid[I].X>=Width-3 || Grid[I].Y>=Height-3) return false;
        }
        const FVector2D Across=Grid[Center+N/2]-Grid[Center-N/2];
        const FVector2D Up=Grid[N*N-N/2-1]-Grid[N/2];
        WidthPx=FMath::RoundToInt(Across.Size());
        HeightPx=FMath::RoundToInt(Up.Size());
        Area=FMath::RoundToInt(FMath::Abs(Across.X*Up.Y-Across.Y*Up.X));
        return true;
    }

    static double Gray(const FColor& P)
    {
        // Rec. 709 luma in display code values. No hue or opponent channels.
        return .2126*P.R+.7152*P.G+.0722*P.B;
    }

    void Measure(const TArray<FColor>& Pixels)
    {
        auto Read=[&](const FVector2D& P){
            const int32 X=int32(P.X-.5),Y=int32(P.Y-.5),I=Y*Width+X;
            const double U=P.X-.5-X,V=P.Y-.5-Y;
            return FMath::Lerp(FMath::Lerp(Gray(Pixels[I]),Gray(Pixels[I+1]),U),
                                FMath::Lerp(Gray(Pixels[I+Width]),Gray(Pixels[I+Width+1]),U),V);
        };
        // Give each independent template the same subpixel registration
        // tolerance for temporal AA. Reject a flat patch even if it is bright.
        Score[0]=Score[1]=-1000;
        for(double Dy:{-.5,0.,.5}) for(double Dx:{-.5,0.,.5}){
            double Sum=0,Energy=0,On[2]={},Mass[2]={};
            constexpr int32 Count=(N-2)*(N-2);
            for(int32 J=1;J<N-1;++J) for(int32 I=1;I<N-1;++I){
                const double X=2.*I/(N-1)-1.,Y=2.*J/(N-1)-1.;
                const double V=Read(Grid[J*N+I]+FVector2D(Dx,Dy));
                Sum+=V;
                Energy+=V*V;
                // Canonical two ascending bars vs an annulus with a dot.
                // Evaluate both even if a kit has the wrong glyph attached.
                const double YBar=Y+.51*FMath::Abs(X),R2=X*X+Y*Y;
                if(FMath::Abs(X)<.82 && ((YBar>.44 && YBar<.84) || (YBar>-.35 && YBar<.05))){
                    On[0]+=V; ++Mass[0];
                }
                if(R2<.19*.19 || (R2>.52*.52 && R2<.86*.86)){
                    On[1]+=V; ++Mass[1];
                }
            }
            // Pearson correlation removes both mean brightness and gain.
            const double Variance=FMath::Max(0.,Energy-Sum*Sum/Count);
            if(Dx==0 && Dy==0) Spread=FMath::RoundToInt(FMath::Sqrt(Variance/Count));
            for(int32 K=0;K<2;++K){
                const double Denom=FMath::Sqrt(Variance*Mass[K]*(1.-Mass[K]/Count));
                const double R=Denom>.001?(On[K]-Sum*Mass[K]/Count)/Denom:0.;
                Score[K]=FMath::Max(Score[K],FMath::RoundToInt(1000.*R));
            }
        }
    }
};

struct FShapeSeries
{
    FShape Patch[2];
    FVector2D Start[2],Previous[2][3];
    int32 Wins[2]={},Margins[2]={};

    // Optional miniature contact sheet from the measured frames. Never save
    // the viewport or generate preview data during normal automation.
    TArray<uint8> Reel;
    static constexpr int32 TileW=160,TileH=90;
    void Crop(const TArray<FColor>& Pixels)
    {
        const int32 Base=Reel.AddUninitialized(TileW*TileH*4*4);
        for(int32 Lane=0;Lane<2;++Lane){
            const auto& Position=Patch[Lane].Grid[FShape::Center];
            const int32 X0=FMath::Clamp(FMath::RoundToInt(Position.X)-TileW/2,0,Width-TileW);
            const int32 Y0=FMath::Clamp(FMath::RoundToInt(Position.Y)-TileH/2,0,Height-TileH);
            for(int32 Y=0;Y<TileH;++Y) for(int32 X=0;X<TileW;++X){
                const FColor C=Pixels[(Y0+Y)*Width+X0+X];
                const uint8 G=uint8(FMath::RoundToInt(FShape::Gray(C)));
                const int32 I=Base+4*((2*Y+Lane)*TileW+X);
                const int32 J=I+2*TileW*TileH*4;
                Reel[I]=C.B; Reel[I+1]=C.G; Reel[I+2]=C.R; Reel[I+3]=255;
                Reel[J]=Reel[J+1]=Reel[J+2]=G; Reel[J+3]=255;
            }
        }
    }

    bool Save() const
    {
        FString User;
        if(Reel.Num()!=18*TileW*TileH*16 || !FParse::Value(FCommandLine::Get(),TEXT("UserDir="),User)) return false;
        User=FPaths::ConvertRelativePathToFull(User);
        const FString Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Saved/RookArena"));
        if(!FPaths::IsUnderDirectory(User,Root)) return false;
        return FFileHelper::SaveArrayToFile(Reel,*(User/TEXT("Rook.bgra")));
    }

    bool Compare(const FString& Map,int32 Pass,int32 Sample,int32 Frame)
    {
        const int32 Angle=(Pass/2)%3;
        const TCHAR* View=Angle==0?TEXT("front"):Angle==1?TEXT("rear"):Pass<6?TEXT("left"):TEXT("right");
        bool Valid=true;
        for(int32 Lane=0;Lane<2;++Lane){
            const auto& P=Patch[Lane];
            const auto& Position=P.Grid[FShape::Center];
            if(!Sample){
                Start[Lane]=Position;
                Wins[Lane]=Margins[Lane]=0;
            }
            if(!(Pass&1)) Previous[Lane][Sample]=Position;
            const int32 Drift=FMath::RoundToInt(100.*(Previous[Lane][Sample]-Position).Size());
            const int32 Move=FMath::RoundToInt((Position-Start[Lane]).Size());
            const int32 Team=Lane^(Pass&1);
            const int32 Margin=P.Score[Team]-P.Score[1-Team];
            const bool Win=P.Spread>=7 && P.Score[Team]>=200 && Margin>=50;
            Wins[Lane]+=int32(Win);
            Margins[Lane]+=Margin;
            const bool Ok=P.Area>=35 && P.WidthPx>=5 && P.HeightPx>=6 && P.Range>=650 && P.Range<=1100 &&
                Drift<=10 && (Sample<2 || (Move>=7 && Wins[Lane]>=2 && Margins[Lane]>=240));
            UE_LOG(LogTemp,Display,TEXT("ROOK_SHAPE map=%s run=%d view=%s lane=%d team=%d frame=%d cm=%d w=%d h=%d area=%d drift=%d move=%d sd=%d bars=%d ring=%d win=%d pass=%d"),
                *Map,Pass,View,Lane,Team,Frame,P.Range,P.WidthPx,P.HeightPx,P.Area,Drift,Move,P.Spread,
                P.Score[0],P.Score[1],int32(Win),int32(Ok));
            Valid&=Ok;
        }
        return Valid;
    }
};
