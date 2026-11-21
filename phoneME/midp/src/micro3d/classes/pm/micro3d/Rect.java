package pm.micro3d;
public final class Rect {
 public int left,top,right,bottom;
 public void set(int l,int t,int r,int b){left=l;top=t;right=r;bottom=b;}
 public void set(Rect r){set(r.left,r.top,r.right,r.bottom);}
 public int width(){return right-left;} public int height(){return bottom-top;}
 public boolean intersect(int l,int t,int r,int b){if(left>=r||l>=right||top>=b||t>=bottom)return false;left=Math.max(left,l);top=Math.max(top,t);right=Math.min(right,r);bottom=Math.min(bottom,b);return true;}
}
