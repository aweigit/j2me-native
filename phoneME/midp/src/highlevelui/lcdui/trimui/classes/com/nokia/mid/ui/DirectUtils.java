/* TrimUI Nokia UI compatibility subset. SPDX-License-Identifier: GPL-2.0-only */
package com.nokia.mid.ui;
import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.Image;
import javax.microedition.lcdui.game.Sprite;
public class DirectUtils {
    private DirectUtils() {}
    public static DirectGraphics getDirectGraphics(Graphics graphics) {
        if(graphics==null)throw new NullPointerException();return new NokiaGraphics(graphics);
    }
    public static Image createImage(int width,int height,int argbColor) {
        Image image=Image.createImage(width,height);Graphics g=image.getGraphics();
        int[] row=new int[width];for(int i=0;i<width;i++)row[i]=argbColor;
        for(int y=0;y<height;y++)g.drawRGB(row,0,width,0,y,width,1,true);
        return image;
    }
    public static Image createImage(byte[] data,int offset,int length) {return Image.createImage(data,offset,length);}
}
final class NokiaGraphics implements DirectGraphics {
    private final Graphics g;
    private int alpha=255;
    NokiaGraphics(Graphics graphics){g=graphics;}
    private Image transform(Image img,int manipulation) {
        int angle=manipulation&~(FLIP_HORIZONTAL|FLIP_VERTICAL),rotation;
        switch(angle){case 0:rotation=Sprite.TRANS_NONE;break;case 90:rotation=Sprite.TRANS_ROT270;break;case 180:rotation=Sprite.TRANS_ROT180;break;case 270:rotation=Sprite.TRANS_ROT90;break;default:throw new IllegalArgumentException("rotation");}
        if(rotation!=Sprite.TRANS_NONE)img=Image.createImage(img,0,0,img.getWidth(),img.getHeight(),rotation);
        if((manipulation&FLIP_VERTICAL)!=0)img=Image.createImage(img,0,0,img.getWidth(),img.getHeight(),Sprite.TRANS_MIRROR_ROT180);
        if((manipulation&FLIP_HORIZONTAL)!=0)img=Image.createImage(img,0,0,img.getWidth(),img.getHeight(),Sprite.TRANS_MIRROR);
        return img;
    }
    public void drawImage(Image image,int x,int y,int anchor,int manipulation){g.drawImage(transform(image,manipulation),x,y,anchor);}
    private void dimensions(int width,int height) {if(width<0||height<0||(long)width*height>640L*640L)throw new IllegalArgumentException("pixel dimensions");}
    public void drawPixels(short[] pixels,boolean transparency,int offset,int stride,int x,int y,int width,int height,int manipulation,int format) {
        dimensions(width,height);if(width==0||height==0)return;int[] rgb=new int[width*height];
        for(int row=0;row<height;row++)for(int col=0;col<width;col++){
            int p=pixels[offset+row*stride+col]&65535,r,b,v,a=255;
            switch(format){
            case TYPE_USHORT_444_RGB:r=((p>>8)&15)*17;v=((p>>4)&15)*17;b=(p&15)*17;break;
            case TYPE_USHORT_4444_ARGB:a=(p>>>12)*17;r=((p>>8)&15)*17;v=((p>>4)&15)*17;b=(p&15)*17;break;
            case TYPE_USHORT_555_RGB:case TYPE_USHORT_1555_ARGB:a=format==TYPE_USHORT_1555_ARGB&&((p&32768)==0)?0:255;r=((p>>10)&31)*255/31;v=((p>>5)&31)*255/31;b=(p&31)*255/31;break;
            case TYPE_USHORT_565_RGB:r=((p>>11)&31)*255/31;v=((p>>5)&63)*255/63;b=(p&31)*255/31;break;
            default:throw new IllegalArgumentException("pixel format");}
            rgb[row*width+col]=(transparency?a:255)<<24|r<<16|v<<8|b;
        }
        drawPixels(rgb,transparency,0,width,x,y,width,height,manipulation,TYPE_INT_8888_ARGB);
    }
    public void drawPixels(int[] pixels,boolean transparency,int offset,int stride,int x,int y,int width,int height,int manipulation,int format) {
        dimensions(width,height);if(width==0||height==0)return;
        if(format!=TYPE_INT_888_RGB&&format!=TYPE_INT_8888_ARGB)throw new IllegalArgumentException("pixel format");
        boolean alpha=transparency&&format==TYPE_INT_8888_ARGB;
        if(manipulation==0){g.drawRGB(pixels,offset,stride,x,y,width,height,alpha);return;}
        int[] rgb=new int[width*height];for(int row=0;row<height;row++)System.arraycopy(pixels,offset+row*stride,rgb,row*width,width);
        drawImage(Image.createRGBImage(rgb,width,height,alpha),x,y,Graphics.TOP|Graphics.LEFT,manipulation);
    }
    public void fillTriangle(int x1,int y1,int x2,int y2,int x3,int y3,int color){int old=g.getColor();g.setColor(color&0xffffff);g.fillTriangle(x1,y1,x2,y2,x3,y3);g.setColor(old);}
    public void drawTriangle(int x1,int y1,int x2,int y2,int x3,int y3,int color){int old=g.getColor();g.setColor(color&0xffffff);g.drawLine(x1,y1,x2,y2);g.drawLine(x2,y2,x3,y3);g.drawLine(x3,y3,x1,y1);g.setColor(old);}
    public void drawPolygon(int[] xs,int xo,int[] ys,int yo,int n,int color){if(n<0)throw new IllegalArgumentException();int old=g.getColor();g.setColor(color&0xffffff);for(int i=0;i<n;i++)g.drawLine(xs[xo+i],ys[yo+i],xs[xo+(i+1)%n],ys[yo+(i+1)%n]);g.setColor(old);}
    public void fillPolygon(int[] xs,int xo,int[] ys,int yo,int n,int color){
        if(n<0)throw new IllegalArgumentException();if(n<3)return;
        int min=ys[yo],max=min;for(int i=1;i<n;i++){if(ys[yo+i]<min)min=ys[yo+i];if(ys[yo+i]>max)max=ys[yo+i];}
        int top=g.getClipY(),bottom=top+g.getClipHeight();if(min<top)min=top;if(max>bottom)max=bottom;
        int[] intersections=new int[n];int old=g.getColor();g.setColor(color&0xffffff);
        for(int y=min;y<max;y++){int count=0;for(int i=0,j=n-1;i<n;j=i++){
            int y1=ys[yo+i],y2=ys[yo+j];if((y1<=y&&y2>y)||(y2<=y&&y1>y))intersections[count++]=xs[xo+i]+(int)((long)(y-y1)*(xs[xo+j]-xs[xo+i])/(y2-y1));
        }
        for(int i=1;i<count;i++){int value=intersections[i],j=i-1;while(j>=0&&intersections[j]>value){intersections[j+1]=intersections[j];j--;}intersections[j+1]=value;}
        for(int i=0;i+1<count;i+=2)g.drawLine(intersections[i],y,intersections[i+1],y);}
        g.setColor(old);
    }
    public void setARGBColor(int color){alpha=color>>>24;g.setColor(color&0xffffff);}
    public int getAlphaComponent(){return alpha;}
    public int getNativePixelFormat(){return TYPE_USHORT_565_RGB;}
}
