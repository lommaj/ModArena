$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'Saved\HumanForge')
Add-Type -ReferencedAssemblies 'System.Drawing.Common','System.Drawing.Primitives','System.Private.Windows.Core','System.Private.Windows.GdiPlus' -TypeDefinition @'
using System;
using System.IO;
using System.Drawing;
using System.Collections.Generic;
public class RookProof {
    static int sat(double x) { return Math.Max(0,Math.Min((int)x,255)); }
    public static void Draw(string src) {
        string[] names={"Skin","Eyes","Hair","Brows","Jacket","Jacket","Boots","Harness","Band","Reflector"};
        Bitmap[] data=new Bitmap[7];
        for(int i=0;i<7;i++)data[i]=new Bitmap(Path.Combine(src,"T_Rook_"+names[i]+".png"));
        using(var f = new StreamReader(Path.Combine(src,"Rook.mesh"))) {
            string[] head=f.ReadLine().Split(' ');
            int nv=int.Parse(head[0]), nf=int.Parse(head[1]);
            for(int i=0;i<10;++i) f.ReadLine();
            double[,] v=new double[nv,8],p=new double[nv,4];
            for(int i=0;i<nv;++i) {
                string[] r=f.ReadLine().Split(' ');
                for(int j=0;j<8;++j)v[i,j]=double.Parse(r[j+1],System.Globalization.CultureInfo.InvariantCulture);
            }
            int[,] tri=new int[nf,4];
            for(int i=0;i<nf;++i) {
                string[] r=f.ReadLine().Split(' ');
                for(int j=0;j<4;++j)tri[i,j]=int.Parse(r[j]);
            }
            const int W=480, H=690;
            var image=new Bitmap(3*W,H);
            using(var g=Graphics.FromImage(image)){g.Clear(Color.FromArgb(49,58,70));}
            for(int frame=0;frame<3;frame++) {
                double scale=frame==1?12:3.55,yaw=frame==0?0:frame==1?-.4:3.4;
                double c=Math.Cos(yaw),s=Math.Sin(yaw);
                for(int i=0;i<nv;++i){
                    p[i,0]=W*.5+(v[i,0]*c-v[i,1]*s)*scale;
                    p[i,1]=H*.5+((frame==1?155:92)-v[i,2])*scale;
                    p[i,2]=(v[i,0]*s+v[i,1]*c);
                    p[i,3]=.48+Math.Max(-.21,.45*v[i,5]-.65*(v[i,3]*s+v[i,4]*c)-.29*(v[i,3]*c-v[i,4]*s));
                }
                double[,] dep=new double[W,H];
                for(int i=0;i<nf;i++) {
                    int a=tri[i,0], b=tri[i,1], e=tri[i,2],m=tri[i,3];
                    double x=p[a,0], y=p[a,1], dx=p[b,0]-x, dy=p[b,1]-y, ex=p[e,0]-x, ey=p[e,1]-y;
                    double det=dx*ey-dy*ex;
                    if(Math.Abs(det)<1e-8)continue;
                    int endx=Math.Min(W,(int)Math.Max(x,Math.Max(x+dx,x+ex))+1), endy=Math.Min(H,(int)Math.Max(y,Math.Max(y+dy,y+ey))+1);
                    for(int q=Math.Max(0,(int)Math.Min(x,Math.Min(x+dx,x+ex)));q<endx;q++){
                        for(int r=Math.Max(0,(int)Math.Min(y,Math.Min(y+dy,y+ey)));r<endy;r++){
                            double u=((q-x)*ey-(r-y)*ex)/det, w=(dx*(r-y)-dy*(q-x))/det,t=1-u-w;
                            if(u<0||w<0||t<0)continue;
                            double depth=p[a,2]*t+p[b,2]*u+p[e,2]*w-100;
                            if(dep[q,r]<depth)continue;
                            double light=p[a,3]*t+p[b,3]*u+p[e,3]*w;
                            Color color=Color.Gray;
                            if(m<7) {
                                var img=data[m];
                                double tx=v[a,6]*t+v[b,6]*u+v[e,6]*w,ty=v[a,7]*t+v[b,7]*u+v[e,7]*w;
                                color=img.GetPixel(Math.Min(img.Width-1,Math.Max(0,(int)(tx*img.Width))),Math.Min(img.Height-1,Math.Max(0,(int)((1-ty)*img.Height))));
                                if(color.A<60)continue;
                                if(m==4) color=Color.FromArgb(sat(color.R*1.98),sat(color.G*1.4),sat(color.B*.66));
                            }else color=m==7?Color.FromArgb(43,51,54):m==8?Color.Orange:Color.AntiqueWhite;
                            dep[q,r]=depth;
                            image.SetPixel(frame*W+q,r,Color.FromArgb(sat(color.R*light),sat(color.G*light),sat(color.B*light)));
                        }
                    }
                }
            }
            image.Save(Path.Combine(src,"Bind.png"),System.Drawing.Imaging.ImageFormat.Png);
            image.Dispose();
            foreach(var d in data)d.Dispose();
        }
    }
}
'@
[RookProof]::Draw($PWD.Path)
