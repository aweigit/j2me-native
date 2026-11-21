#!/usr/bin/env python3
"""CLDC source adaptations of the pinned Apache-2.0 Micro3D implementation."""
from pathlib import Path
import re,json
root=Path(__file__).resolve().parents[2]
up=root/'third_party/micro3d-upstream/app/src/main'
out=root/'phoneME/midp/src/micro3d/classes'
def method(s,signature,new):
 start=s.index(signature); brace=s.index('{',start);depth=1;i=brace+1
 while depth:
  depth+=(s[i]=='{')-(s[i]=='}');i+=1
 return s[:start]+new+s[i:]
for package in ['com/mascotcapsule/micro3d/v3','ru/woesss/j2me/micro3d']:
 for p in (up/'java'/package).glob('*.java'):
  s=p.read_text()
  s=re.sub(r'@\w+(?:\([^\n]*\))?','',s)
  if 'import static android.opengl.GLES20.*;' in s:
   s=s.replace('import static android.opengl.GLES20.*;','import pm.micro3d.GLES20;')
   s=re.sub(r'(?<![.\w])(gl[A-Z]\w*|GL_[A-Z_0-9]+)\b',r'GLES20.\1',s)
  s=s.replace('import static ru.woesss.j2me.micro3d.MathUtil.TO_FLOAT;','import ru.woesss.j2me.micro3d.MathUtil;')
  if p.name=='RenderProxy.java':s=re.sub(r'(?<!\.)\bTO_FLOAT\b','MathUtil.TO_FLOAT',s)
  s=s.replace('import java.nio.','import pm.micro3d.').replace('import android.util.','import pm.micro3d.').replace('import java.util.Arrays;','import pm.micro3d.Arrays;').replace('import java.util.LinkedList;','import pm.micro3d.NodeList;').replace('import javax.microedition.shell.AppClassLoader;','import pm.micro3d.Resources;').replace('AppClassLoader.getResourceAsBytes','Resources.bytes')
  s=s.replace('new RuntimeException(e)','new RuntimeException(e.toString())').replace('throw e;','throw new IOException(e.toString());').replace('super.finalize();','')
  s=re.sub(r'<(?:RenderNode(?:\.FigureNode)?)>|<>','',s)
  s=s.replace('LinkedList','NodeList').replace('rn = figure.stack.pop();','rn = (FigureNode)figure.stack.pop();')
  # Convert enhanced loops; all collection loops here are the render queue.
  serial=0
  def each(m):
   global serial
   serial+=1;ty,name,expr=m.groups();i='pmIndex'+str(serial)
   if expr=='stack':return 'for (int '+i+'=0;'+i+'<stack.size();'+i+'++){ '+ty+' '+name+' = (RenderNode)stack.elementAt('+i+');'
   return 'for (int '+i+'=0;'+i+'<'+expr+'.length;'+i+'++){ '+ty+' '+name+' = '+expr+'['+i+'];'
  s=re.sub(r'for \(((?:final )?[\w.]+(?:\[\])?) (\w+) : ([\w.]+)\) \{',each,s)
  s=s.replace('GLES20.glOperation','glOperation')
  s=s.replace('Boolean.getBoolean(', 'pm.micro3d.Resources.flag(').replace('Integer.numberOfLeadingZeros(', 'pm.micro3d.Resources.leadingZeros(').replace('Math.round(', 'pm.micro3d.Resources.round(')
  if p.name=='Action.java':s=s.replace('float[] arr = translate.values[0].clone();','float[] arr = new float[translate.values[0].length]; System.arraycopy(translate.values[0],0,arr,0,arr.length);')
  if p.name=='Model.java':s=s.replace('int... indices','int[] indices').replace('final boolean hasPolyT;', 'final boolean hasPolyT;\n    boolean hasBlendedPolygons;')
  if p.name=='Loader.java':
   s=re.sub(r'throw new RuntimeException\(String.format\(.*?numVertices, numTextures, numPatterns, numColors\)\);','throw new RuntimeException("MBAC format limits: " + numVertices + "/" + numTextures + "/" + numPatterns + "/" + numColors);',s,flags=re.S)
   s=s.replace('new RuntimeException("Normals loading error", e)','new RuntimeException("Normals loading error: " + e)')
   s=re.sub(r'new Model.Polygon\((\w+), (\w+), ([^;]+)\);',r'new Model.Polygon(\1, \2, new int[]{\3});',s)
  if p.name=='FigureImpl.java':
   s=s.replace('int[] indices = p.indices;', 'int[] indices = p.indices; if(p.blendMode!=0)model.hasBlendedPolygons=true;',2)
   s=re.sub(r'Arrays.sort\(polygonsT, \(a, b\) -> \{.*?\n\t\t\}\);','PolygonSort.sort(polygonsT, true);',s,flags=re.S)
   s=re.sub(r'Arrays.sort\(polygonsC, \(a, b\) -> \{.*?\n\t\t\}\);','PolygonSort.sort(polygonsC, false);',s,flags=re.S)
  if p.name=='RenderNode.java':
   s=s.replace('render.renderFigure(figure.model,','// Disposal may run on the MIDlet lifecycle thread before flush.\n            Model queuedModel = figure.model;\n            if (queuedModel == null) return;\n            render.renderFigure(queuedModel,')
  if p.name=='TextureImpl.java':
   s=s.replace('private final boolean isMutable;','private final boolean isMutable;\n    private boolean disposed;')
   s=s.replace('public void dispose() {\n\t}', 'public void dispose() { if(!disposed && mTexId>0)GLES20.deleteTexture(mTexId); mTexId=-1;disposed=true; }')
   s=s.replace('!GLES20.glIsTexture(mTexId)','mTexId <= 0')
   s=s.replace('int getId() {','int getId() {\n        if(disposed)throw new IllegalStateException("Texture disposed");')
   s=method(s,'\tprivate void generateId()', '\tprivate void generateId() { IntBuffer ids=BufferUtils.createIntBuffer(1); GLES20.glGenTextures(1,ids);mTexId=ids.get(0);Render.checkGlError("glGenTextures"); }')
  if p.name=='Graphics3D.java':
   s=s.replace('// TODO: 27.01.2020 not implemented method','if(render!=null){render.release();render=null;} graphics=null;')
  if p.name=='Program.java':
   s=s.replace('import javax.microedition.util.ContextHolder;','import pm.micro3d.Shaders;').replace('ContextHolder.getAssetAsString','Shaders.get')
   # Shader programs remain valid when resizing the same EGL context.
   s=s.replace('GLES20.glReleaseShaderCompiler();','GLES20.glReleaseShaderCompiler();\n        isCreated=true;')
  if p.name=='Utils.java':
   a=s.index('import android.content.');b=s.index('public class Utils');s=s[:a]+'import pm.micro3d.*;\n'+s[b:]
   s=method(s,'public static String getVersion()', 'public static String getVersion() { return "phoneME GLES2"; }')
   a=s.index('\tstatic native void fillBuffer');s=s[:a]+'''    static void fillBuffer(FloatBuffer buffer, FloatBuffer vertices, int[] indices) {
        GLES20.call(200,new int[0],buffer.data,vertices.data,pm.micro3d.GLES20.ints(indices),null,null,null);
    }
    static void transform(FloatBuffer sv,FloatBuffer dv,FloatBuffer sn,FloatBuffer dn,ByteBuffer bones,float[] matrices) {
        GLES20.call(201,new int[0],sv.data,dv.data,sn==null?null:sn.data,dn==null?null:dn.data,bones.data,matrices==null?null:GLES20.floats(matrices,0,matrices.length));
    }
    static void glReadPixels(int x,int y,int width,int height,javax.microedition.lcdui.Graphics g) {
        int w=g.getM3GWidth(),h=g.getM3GHeight();
        int[] pixels=GLES20.pixels(w,h);
        int cx=g.getClipX(),cy=g.getClipY(),cw=g.getClipWidth(),ch=g.getClipHeight();
        g.setClip(x-g.getTranslateX(),y-g.getTranslateY(),width,height);
        g.drawRGB(pixels,0,w,-g.getTranslateX(),-g.getTranslateY(),w,h,false);
        g.setClip(cx,cy,cw,ch);
    }
}
'''
  if p.name=='Render.java':
   s=s.replace('!GLES20.glIsTexture(bgTextureId.get(0))','bgTextureId.get(0)<=0')
   s=s.replace('if (!isTransparency && flushStep == 2)', 'if (flushStep == 2 && (!isTransparency || !model.hasBlendedPolygons))')
   for field in ['ambIntensity','x','y','z','dirIntensity']:s=s.replace('env.light.'+field+' = i++;','env.light.'+field+' = cmds[i++];')
   s=s.replace('if (tid > 0 && tid < 16)', 'if (tid >= 0 && tid < 16)')
   s=re.sub(r'import android.graphics.(Bitmap|Canvas|PorterDuff);\n','',s).replace('import android.graphics.Rect;','import pm.micro3d.Rect;')
   s=s.replace('import android.opengl.GLU;','').replace('import android.opengl.GLUtils;','')
   s=re.sub(r'import javax.microedition.khronos.egl.\w+;\n','',s)
   s=s.replace('private Graphics targetGraphics;','private volatile Graphics targetGraphics;\n    public volatile boolean gpuDirty;')
   s=re.sub(r'\tprivate EGL\w+ \w+;\n','',s)
   s=s.replace('GLU.gluErrorString(error)','Integer.toHexString(error)')
   a=s.index('\tprivate void init()');b=s.index('\tprivate static void applyBlending',a)
   s=s[:a]+'''    private int[] backdrop,currentPixels;
    private void ensureSize(int width,int height) {
        GLES20.context(width,height);
        if(env.width!=width || env.height!=height){
            env.width=width;env.height=height;
            GLES20.glViewport(0,0,width,height);Program.create();
        }
    }
    public synchronized void bind(Graphics graphics) {
        syncTo2D();
        targetGraphics=graphics;targetTexture=null;ensureSize(graphics.getM3GWidth(),graphics.getM3GHeight());
        int x=graphics.getClipX()+graphics.getTranslateX(),y=graphics.getClipY()+graphics.getTranslateY();
        clip.set(x,y,x+graphics.getClipWidth(),y+graphics.getClipHeight());gClip.set(clip);
        updateClip();GLES20.glDepthMask(true);GLES20.glClear(GLES20.GL_DEPTH_BUFFER_BIT);backCopied=false;gpuDirty=false;pm.micro3d.Sync.active=this;
    }
    public synchronized void bind(TextureImpl tex) {
        syncTo2D();pm.micro3d.Sync.active=null;gpuDirty=false;
        targetTexture=tex;targetGraphics=null;ensureSize(tex.getWidth(),tex.getHeight());
        clip.set(0,0,env.width,env.height);gClip.set(clip);updateClip();
        GLES20.glClearColor(((clearColor>>16)&255)/255.0f,((clearColor>>8)&255)/255.0f,(clearColor&255)/255.0f,1);
        GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT|GLES20.GL_DEPTH_BUFFER_BIT);backCopied=false;
    }
''' +s[b:]
   s=s.replace('Bitmap targetImage = targetGraphics.getBitmap();\n\t\tGLUtils.texImage2D(GLES20.GL_TEXTURE_2D, 0, targetImage, 0);', '''int[] current = currentPixels=targetGraphics.getM3GPixels(currentPixels);
        if(!GLES20.uploadPixels(current,backdrop,env.width,env.height,!preProcess))return;
        if(preProcess){if(backdrop==null || backdrop.length!=current.length)backdrop=new int[current.length];System.arraycopy(current,0,backdrop,0,current.length);}''')
   s=re.sub(r'if \(!backCopied && preCopy2D\) \{\s*copy2d\(true\);\s*\}', 'if (!backCopied && preCopy2D) { copy2d(true); } else if(backCopied && !gpuDirty && postCopy2D) { copy2d(false); }',s)
   s=s.replace('GLES20.glFlush();', 'GLES20.glFlush();\n            gpuDirty=true;')
   s=s.replace('GLES20.glClear(GLES20.GL_DEPTH_BUFFER_BIT);\n\t\t} finally {', 'GLES20.glClear(GLES20.GL_DEPTH_BUFFER_BIT);\n            gpuDirty=true;\n\t\t} finally {')
   s=s.replace('\tprivate void bindEglContext()', '''    public boolean isTarget(Graphics g) { return targetGraphics==g; }
    public boolean isTargetImage(javax.microedition.lcdui.Image image) { return targetGraphics!=null && targetGraphics.isMicro3DImage(image); }
    public synchronized void syncTo2D() {
        if(gpuDirty && targetGraphics!=null){gpuDirty=false;try{mirror2d();}catch(RuntimeException e){gpuDirty=true;throw e;}}
    }
    private void mirror2d() {
        if(targetGraphics!=null){Utils.glReadPixels(gClip.left,gClip.top,gClip.width(),gClip.height(),targetGraphics);backdrop=targetGraphics.getM3GPixels(backdrop);}
    }
\tprivate void bindEglContext()''')
   a=s.index('\t\tif (postCopy2D) {',s.index('private void copy2d'));b=s.index('\n\t\tbackCopied = true;',a);s=s[:a]+s[b:]
   s=method(s,'\tprotected void finalize()', '\tprotected void finalize() {}')
   s=s.replace('targetGraphics.getBitmap()', 'targetGraphics')
   s=method(s,'\tpublic synchronized void release()', '''\tpublic synchronized void release() {
        stack.clear();
        if(targetTexture!=null){GLES20.glReadPixels(0,0,targetTexture.getWidth(),targetTexture.getHeight(),GLES20.GL_RGBA,GLES20.GL_UNSIGNED_BYTE,targetTexture.image.getRaster());targetTexture=null;}
        else if(targetGraphics!=null){syncTo2D();pm.micro3d.Sync.active=null;if(!postCopy2D && backCopied)Utils.glReadPixels(gClip.left,gClip.top,gClip.width(),gClip.height(),targetGraphics);targetGraphics=null;}
    }''')
   s=method(s,'\tprivate void bindEglContext()', '\tprivate void bindEglContext() {}')
   s=method(s,'\tprivate void releaseEglContext()', '\tprivate void releaseEglContext() {}')
  dest=out/package/p.name;dest.parent.mkdir(parents=True,exist_ok=True);
  if not dest.exists() or dest.read_text()!=s:dest.write_text(s)
# Embed the fixed shaders in the ROM, independent of per-game resource lookups.
parts=['package pm.micro3d; public final class Shaders { public static String get(String name) {']
for p in sorted((up/'assets/shaders').glob('*')):
 parts+=['if(name.equals("shaders/'+p.name+'"))return '+json.dumps(p.read_text())+';']
parts+=['throw new IllegalArgumentException(name);}}']
(out/'pm/micro3d/Shaders.java').write_text('\n'.join(parts))
