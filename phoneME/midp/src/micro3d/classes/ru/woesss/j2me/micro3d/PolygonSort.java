package ru.woesss.j2me.micro3d;
final class PolygonSort {
 static int cmp(Model.Polygon a,Model.Polygon b,boolean textured){if(a.blendMode!=b.blendMode)return a.blendMode-b.blendMode;if(textured&&a.face!=b.face)return a.face-b.face;return a.doubleFace-b.doubleFace;}
 static void sort(Model.Polygon[] a,boolean t){quick(a,0,a.length-1,t);}
 static void quick(Model.Polygon[] a,int lo,int hi,boolean t){if(lo>=hi)return;int i=lo,j=hi;Model.Polygon p=a[(lo+hi)>>>1];while(i<=j){while(cmp(a[i],p,t)<0)i++;while(cmp(a[j],p,t)>0)j--;if(i<=j){Model.Polygon v=a[i];a[i++]=a[j];a[j--]=v;}}if(lo<j)quick(a,lo,j,t);if(i<hi)quick(a,i,hi,t);}
}
