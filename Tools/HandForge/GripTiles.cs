// Deterministic UV0 tiles for the original 6 cm HandForge mapping.
// No image or engine dependencies. Input and output order is 24-bit BGR.
using System;

public static class GripTiles158
{
    const int Size = 256;
    static int At(int x, int y) => (x & 255) + Size * (y & 255);
    static double Lerp(double a, double b, double t) => a + t * (b - a);
    static double Smooth(double x) => x >= 1 ? 1 : x*x*(3-2*x);
    static byte Pack(double value) => (byte)Math.Round(Math.Clamp(value,0,1)*255);

    // Cross-fade an overlapping border, including the corners. Use a sample
    // inside one quilt cell so stitches come from actual Binding geometry.
    public static byte[][] Make(string kind, byte[] image, int width, int height, int stride)
    {
        bool woven = kind == "Twill", soft = kind == "Leather";
        if (!woven && !soft && kind != "Rubber") throw new ArgumentException(kind);
        if (width != 1254 || height != 1254 || stride < width*3 || image.Length != stride*height)
            throw new ArgumentException("Expected original 1254 px square weave or hide plate");
        int x0 = woven ? 174 : soft ? 350 : 139;
        int y0 = woven ? 154 : soft ? 295 : 541;
        int span = woven ? 180 : soft ? 292 : 476;
        int border = woven ? 24 : 47;
        double Luma(int x,int y)
        {
            int i = (x+x0)*3+(y+y0)*stride;
            return .2126*image[i+2]+.7152*image[i+1]+.0722*image[i];
        }
        double Sample(double u, double v)
        {
            int x=(int)u, y=(int)v;
            double s=u-x,t=v-y;
            return Lerp(Lerp(Luma(x,y),Luma(x+1,y),s),
                        Lerp(Luma(x,y+1),Luma(x+1,y+1),s),t);
        }
        double Weft(double u, double v) =>
            u>=border ? Sample(u,v) : Lerp(Sample(u+span,v),Sample(u,v),Smooth(u/border));
        double Periodic(double u, double v) =>
            v>=border ? Weft(u,v) : Lerp(Weft(u,v+span),Weft(u,v),Smooth(v/border));

        var relief=new double[Size*Size];
        double sum=0, squares=0;
        for(int y=0;y<Size;y++) for(int x=0;x<Size;x++){
            double h=0;
            for(int j=0;j<2;j++) for(int i=0;i<2;i++)
                h+=Periodic((x+.25+.5*i)*span/Size,(y+.25+.5*j)*span/Size)*.25;
            sum+=h;
            squares+=h*h;
            relief[At(x,y)]=h;
        }
        double mean=sum/relief.Length;
        double sigma=Math.Sqrt(squares/relief.Length-mean*mean);
        if (!(sigma>3)) throw new ArgumentException("Missing surface contrast: "+kind);
        double H(int x,int y) => Math.Tanh((relief[At(x,y)]-mean)/(sigma*1.65));

        // R = albedo modulation around 0.5. G = inverse relief for roughness.
        // B = shallow occlusion in thread valleys. Use smaller, flatter grain
        // from a different hide patch as the matte molded rubber texture.
        var mask=new byte[Size*Size*3];
        var normal=new byte[mask.Length];
        double contrast=woven ? .23 : soft ? .32 : .18;
        double rise=woven ? .26 : soft ? .31 : .14;
        for(int y=0;y<Size;y++) for(int x=0;x<Size;x++){
            int i=3*At(x,y);
            double h=H(x,y);
            mask[i+2]=Pack(.5+h*contrast);
            mask[i+1]=Pack(.5-h*.43);
            mask[i]=Pack(1+Math.Min(0,h)*.22);
            // Central differences in Unreal's +U right, +V down tile frame.
            // Read opposite borders to keep the bump continuous at all seams.
            double nx=rise*(H(x-1,y)-H(x+1,y)),ny=rise*(H(x,y-1)-H(x,y+1));
            double nz=1/Math.Sqrt(1+nx*nx+ny*ny);
            normal[i+2]=Pack(.5+.5*nx*nz);
            normal[i+1]=Pack(.5+.5*ny*nz);
            normal[i]=Pack(.5+.5*nz);
        }
        return new[]{mask,normal};
    }
}
