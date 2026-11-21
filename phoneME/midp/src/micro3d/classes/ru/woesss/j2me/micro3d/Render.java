/*
 * Copyright 2022-2023 Yury Kharchenko
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

package ru.woesss.j2me.micro3d;

import pm.micro3d.GLES20;

import pm.micro3d.Rect;


import pm.micro3d.Log;

import com.mascotcapsule.micro3d.v3.Graphics3D;

import pm.micro3d.ByteBuffer;
import pm.micro3d.FloatBuffer;
import pm.micro3d.IntBuffer;
import pm.micro3d.NodeList;

import javax.microedition.lcdui.Graphics;

import ru.woesss.j2me.micro3d.RenderNode.FigureNode;

public class Render {
	private static final FloatBuffer BG_VBO = BufferUtils.createFloatBuffer(8 * 2)
			.put(new float[]{
					-1.0f, -1.0f, 0.0f, 0.0f,
					1.0f, -1.0f, 1.0f, 0.0f,
					-1.0f, 1.0f, 0.0f, 1.0f,
					1.0f, 1.0f, 1.0f, 1.0f
			});

	private static final int PDATA_COLOR_MASK = (Graphics3D.PDATA_COLOR_PER_COMMAND | Graphics3D.PDATA_COLOR_PER_FACE);
	private static final int PDATA_COLOR_PER_VERTEX = PDATA_COLOR_MASK;
	private static final int PDATA_NORMAL_MASK = Graphics3D.PDATA_NORMAL_PER_VERTEX;
	private static final int PDATA_TEXCOORD_MASK = Graphics3D.PDATA_TEXURE_COORD;
	private static final int[] PRIMITIVE_SIZES = {0, 1, 2, 3, 4, 1};

	final Environment env = new Environment();
	private final IntBuffer bgTextureId = BufferUtils.createIntBuffer(1).put(-1);
	private final float[] MVP_TMP = new float[16];

	private volatile Graphics targetGraphics;
    public volatile boolean gpuDirty;
	private final Rect gClip = new Rect();
	private final Rect clip = new Rect();
	private boolean backCopied;
	private final NodeList stack = new NodeList();
	private int flushStep;
	private final boolean postCopy2D = !pm.micro3d.Resources.flag("micro3d.v3.render.no-mix2D3D");
	private final boolean preCopy2D = !pm.micro3d.Resources.flag("micro3d.v3.render.background.ignore");
	private IntBuffer bufHandles;
	private int clearColor;
	private TextureImpl targetTexture;

	/**
	 * Utility method for debugging OpenGL calls.
	 * <p>
	 * If the operation is not successful, the check throws an error.
	 *
	 *  glOperation - Name of the OpenGL call to check.
	 */
	static void checkGlError(String glOperation) {
		int error = GLES20.glGetError();
		if (error != GLES20.GL_NO_ERROR) {
			String s = Integer.toHexString(error);
			Log.e(Utils.TAG, glOperation + ": GLES20.glError " + s);
			throw new RuntimeException(glOperation + ": GLES20.glError " + s);
		}
	}

	public static Render getRender() {
		return InstanceHolder.instance;
	}

    private int[] backdrop,currentPixels;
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
	private static void applyBlending(int blendMode) {
		switch (blendMode) {
			case Model.Polygon.BLEND_HALF:
				GLES20.glEnable(GLES20.GL_BLEND);
				GLES20.glBlendColor(0.5f, 0.5f, 0.5f, 1.0f);
				GLES20.glBlendEquation(GLES20.GL_FUNC_ADD);
				GLES20.glBlendFunc(GLES20.GL_CONSTANT_COLOR, GLES20.GL_CONSTANT_COLOR);
				break;
			case Model.Polygon.BLEND_ADD:
				GLES20.glEnable(GLES20.GL_BLEND);
				GLES20.glBlendEquation(GLES20.GL_FUNC_ADD);
				GLES20.glBlendFunc(GLES20.GL_ONE, GLES20.GL_ONE);
				break;
			case Model.Polygon.BLEND_SUB:
				GLES20.glEnable(GLES20.GL_BLEND);
				GLES20.glBlendEquation(GLES20.GL_FUNC_REVERSE_SUBTRACT);
				GLES20.glBlendFuncSeparate(GLES20.GL_ONE, GLES20.GL_ONE, GLES20.GL_ZERO, GLES20.GL_ONE);
				break;
			default:
				GLES20.glDisable(GLES20.GL_BLEND);
		}
	}

	private void copy2d(boolean preProcess) {
		if (targetTexture != null) {// render to texture
			return;
		}
		if (bgTextureId.get(0)<=0) {
			bgTextureId.rewind();
			GLES20.glGenTextures(1, bgTextureId);
			GLES20.glActiveTexture(GLES20.GL_TEXTURE1);
			GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, bgTextureId.get(0));
			boolean filter = pm.micro3d.Resources.flag("micro3d.v3.background.filter");
			GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_MIN_FILTER, filter ? GLES20.GL_LINEAR : GLES20.GL_NEAREST);
			GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_MAG_FILTER, filter ? GLES20.GL_LINEAR : GLES20.GL_NEAREST);
			GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_WRAP_S, GLES20.GL_CLAMP_TO_EDGE);
			GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_WRAP_T, GLES20.GL_CLAMP_TO_EDGE);
		} else {
			GLES20.glActiveTexture(GLES20.GL_TEXTURE1);
			GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, bgTextureId.get(0));
		}
		int[] current = currentPixels=targetGraphics.getM3GPixels(currentPixels);
        if(!GLES20.uploadPixels(current,backdrop,env.width,env.height,!preProcess))return;
        if(preProcess){if(backdrop==null || backdrop.length!=current.length)backdrop=new int[current.length];System.arraycopy(current,0,backdrop,0,current.length);}
		checkGlError("texImage2D");

		final Program.Simple program = Program.simple;
		program.use();

		BG_VBO.rewind();
		GLES20.glVertexAttribPointer(program.aPosition, 2, GLES20.GL_FLOAT, false, 4 * 4, BG_VBO);
		GLES20.glEnableVertexAttribArray(program.aPosition);

		// координаты текстур
		BG_VBO.position(2);
		GLES20.glVertexAttribPointer(program.aTexture, 2, GLES20.GL_FLOAT, false, 4 * 4, BG_VBO);
		GLES20.glEnableVertexAttribArray(program.aTexture);

		if (preProcess) {
			GLES20.glDisable(GLES20.GL_BLEND);
		} else {
			GLES20.glEnable(GLES20.GL_BLEND);
			GLES20.glBlendEquation(GLES20.GL_FUNC_ADD);
			GLES20.glBlendFunc(GLES20.GL_SRC_ALPHA, GLES20.GL_ONE_MINUS_SRC_ALPHA);
		}
		GLES20.glDisable(GLES20.GL_DEPTH_TEST);
		GLES20.glDepthMask(false);
		GLES20.glDrawArrays(GLES20.GL_TRIANGLE_STRIP, 0, 4);
		GLES20.glDisableVertexAttribArray(program.aPosition);
		GLES20.glDisableVertexAttribArray(program.aTexture);
		checkGlError("copy2d");
		if (!preProcess) {
			return;
		}

		backCopied = true;
	}

	
	protected void finalize() {}

	void renderFigure(Model model,
					  TextureImpl[] textures,
					  int attrs,
					  float[] projMatrix,
					  float[] viewMatrix,
					  FloatBuffer vertices,
					  FloatBuffer normals,
					  Light light,
					  TextureImpl specular,
					  int toonThreshold,
					  int toonHigh,
					  int toonLow) {
		boolean isTransparency = (attrs & Graphics3D.ENV_ATTR_SEMI_TRANSPARENT) != 0;
		if (flushStep == 2 && (!isTransparency || !model.hasBlendedPolygons)) {
			return;
		} else if (!model.hasPolyT && !model.hasPolyC) {
			return;
		}

		GLES20.glEnable(GLES20.GL_DEPTH_TEST);
		GLES20.glDepthMask(flushStep == 1);
		MathUtil.multiplyMM(MVP_TMP, projMatrix, viewMatrix);
		if (bufHandles == null) {
			bufHandles = BufferUtils.createIntBuffer(3);
			GLES20.glGenBuffers(3, bufHandles);
		}
		try {
			GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, bufHandles.get(0));
			GLES20.glBufferData(GLES20.GL_ARRAY_BUFFER, vertices.capacity() * 4, vertices.rewind(), GLES20.GL_STREAM_DRAW);

			ByteBuffer texCoords = model.texCoordArray;
			GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, bufHandles.get(1));
			GLES20.glBufferData(GLES20.GL_ARRAY_BUFFER, texCoords.capacity(), texCoords.rewind(), GLES20.GL_STREAM_DRAW);

			boolean isLight = (attrs & Graphics3D.ENV_ATTR_LIGHTING) != 0 && normals != null;
			if (isLight) {
				GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, bufHandles.get(2));
				GLES20.glBufferData(GLES20.GL_ARRAY_BUFFER, normals.capacity() * 4, normals.rewind(), GLES20.GL_STREAM_DRAW);
			}
			if (model.hasPolyT) {
				final Program.Tex program = Program.tex;
				program.use();

				GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, bufHandles.get(0));
				GLES20.glEnableVertexAttribArray(program.aPosition);
				GLES20.glVertexAttribPointer(program.aPosition, 3, GLES20.GL_FLOAT, false, 3 * 4, 0);

				GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, bufHandles.get(1));
				GLES20.glEnableVertexAttribArray(program.aColorData);
				GLES20.glVertexAttribPointer(program.aColorData, 2, GLES20.GL_UNSIGNED_BYTE, false, 5, 0);
				GLES20.glEnableVertexAttribArray(program.aMaterial);
				GLES20.glVertexAttribPointer(program.aMaterial, 3, GLES20.GL_UNSIGNED_BYTE, false, 5, 2);

				if (isLight) {
					GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, bufHandles.get(2));
					GLES20.glEnableVertexAttribArray(program.aNormal);
					GLES20.glVertexAttribPointer(program.aNormal, 3, GLES20.GL_FLOAT, false, 3 * 4, 0);
					program.setToonShading(attrs, toonThreshold, toonHigh, toonLow);
					program.setLight(light);
					program.setSphere((attrs & Graphics3D.ENV_ATTR_SPHERE_MAP) == 0 ? null : specular);
				} else {
					GLES20.glDisableVertexAttribArray(program.aNormal);
					program.setLight(null);
				}

				program.bindMatrices(MVP_TMP, viewMatrix);
				// Draw triangles
				renderModel(textures, model, isTransparency);
				GLES20.glDisableVertexAttribArray(program.aPosition);
				GLES20.glDisableVertexAttribArray(program.aColorData);
				GLES20.glDisableVertexAttribArray(program.aMaterial);
				GLES20.glDisableVertexAttribArray(program.aNormal);
				GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, 0);
			}

			if (model.hasPolyC) {
				final Program.Color program = Program.color;
				program.use();

				int offset = model.numVerticesPolyT;
				GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, bufHandles.get(0));
				GLES20.glEnableVertexAttribArray(program.aPosition);
				GLES20.glVertexAttribPointer(program.aPosition, 3, GLES20.GL_FLOAT, false, 3 * 4, 3 * 4 * offset);

				GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, bufHandles.get(1));
				GLES20.glVertexAttribPointer(program.aColorData, 3, GLES20.GL_UNSIGNED_BYTE, true, 5, 5 * offset);
				GLES20.glEnableVertexAttribArray(program.aColorData);
				GLES20.glEnableVertexAttribArray(program.aMaterial);
				GLES20.glVertexAttribPointer(program.aMaterial, 2, GLES20.GL_UNSIGNED_BYTE, false, 5, 5 * offset + 3);

				if (isLight) {
					GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, bufHandles.get(2));
					GLES20.glVertexAttribPointer(program.aNormal, 3, GLES20.GL_FLOAT, false, 3 * 4, 3 * 4 * offset);
					GLES20.glEnableVertexAttribArray(program.aNormal);
					program.setLight(light);
					program.setSphere((attrs & Graphics3D.ENV_ATTR_SPHERE_MAP) == 0 ? null : specular);
					program.setToonShading(attrs, toonThreshold, toonHigh, toonLow);
				} else {
					GLES20.glDisableVertexAttribArray(program.aNormal);
					program.setLight(null);
				}
				program.bindMatrices(MVP_TMP, viewMatrix);
				renderModel(model, isTransparency);
				GLES20.glDisableVertexAttribArray(program.aPosition);
				GLES20.glDisableVertexAttribArray(program.aColorData);
				GLES20.glDisableVertexAttribArray(program.aMaterial);
				GLES20.glDisableVertexAttribArray(program.aNormal);
			}
		} finally {
			GLES20.glBindBuffer(GLES20.GL_ARRAY_BUFFER, 0);
		}
	}

	private void renderModel(TextureImpl[] textures, Model model, boolean enableBlending) {
		if (textures == null || textures.length == 0) return;
		Program.Tex program = Program.tex;
		int[][][] meshes = model.subMeshesLengthsT;
		int length = meshes.length;
		int blendMode = 0;
		int pos = 0;
		if (flushStep == 1) {
			if (enableBlending) length = 1;
			GLES20.glDisable(GLES20.GL_BLEND);
		} else {
			int[][] mesh = meshes[blendMode++];
			int cnt = 0;
			for (int pmIndex1=0;pmIndex1<mesh.length;pmIndex1++){ int[] lens = mesh[pmIndex1];
				for (int pmIndex2=0;pmIndex2<lens.length;pmIndex2++){ int len = lens[pmIndex2];
					cnt += len;
				}
			}
			pos += cnt;
		}
		while (blendMode < length) {
			int[][] texMesh = meshes[blendMode];
			if (flushStep == 2) {
				applyBlending(blendMode << 1);
			}
			for (int face = 0; face < texMesh.length; face++) {
				int[] lens = texMesh[face];
				if (face >= textures.length) {
					program.setTex(null);
				} else {
					TextureImpl tex = textures[face];
					program.setTex(tex);
				}
				int cnt = lens[0];
				if (cnt > 0) {
					GLES20.glEnable(GLES20.GL_CULL_FACE);
					GLES20.glDrawArrays(GLES20.GL_TRIANGLES, pos, cnt);
					pos += cnt;
				}
				cnt = lens[1];
				if (cnt > 0) {
					GLES20.glDisable(GLES20.GL_CULL_FACE);
					GLES20.glDrawArrays(GLES20.GL_TRIANGLES, pos, cnt);
					pos += cnt;
				}
			}
			blendMode++;
		}
		checkGlError("GLES20.glDrawArrays");
	}

	private void renderModel(Model model, boolean enableBlending) {
		int[][] meshes = model.subMeshesLengthsC;
		int length = meshes.length;
		int pos = 0;
		int blendMode = 0;
		if (flushStep == 1) {
			if (enableBlending) length = 1;
			GLES20.glDisable(GLES20.GL_BLEND);
		} else {
			int[] mesh = meshes[blendMode++];
			int cnt = 0;
			for (int pmIndex3=0;pmIndex3<mesh.length;pmIndex3++){ int len = mesh[pmIndex3];
				cnt += len;
			}
			pos += cnt;
		}
		while (blendMode < length) {
			int[] mesh = meshes[blendMode];
			if (flushStep == 2) {
				applyBlending(blendMode << 1);
			}
			int cnt = mesh[0];
			if (cnt > 0) {
				GLES20.glEnable(GLES20.GL_CULL_FACE);
				GLES20.glDrawArrays(GLES20.GL_TRIANGLES, pos, cnt);
				pos += cnt;
			}
			cnt = mesh[1];
			if (cnt > 0) {
				GLES20.glDisable(GLES20.GL_CULL_FACE);
				GLES20.glDrawArrays(GLES20.GL_TRIANGLES, pos, cnt);
				pos += cnt;
			}
			blendMode++;
		}
		checkGlError("GLES20.glDrawArrays");
	}

	public synchronized void release() {
        stack.clear();
        if(targetTexture!=null){GLES20.glReadPixels(0,0,targetTexture.getWidth(),targetTexture.getHeight(),GLES20.GL_RGBA,GLES20.GL_UNSIGNED_BYTE,targetTexture.image.getRaster());targetTexture=null;}
        else if(targetGraphics!=null){syncTo2D();pm.micro3d.Sync.active=null;if(!postCopy2D && backCopied)Utils.glReadPixels(gClip.left,gClip.top,gClip.width(),gClip.height(),targetGraphics);targetGraphics=null;}
    }

	public synchronized void flush() {
		if (stack.isEmpty()) {
			return;
		}
		bindEglContext();
		try {
			if (!backCopied && preCopy2D) { copy2d(true); } else if(backCopied && !gpuDirty && postCopy2D) { copy2d(false); }
			flushStep = 1;
			for (int pmIndex4=0;pmIndex4<stack.size();pmIndex4++){ RenderNode r = (RenderNode)stack.elementAt(pmIndex4);
				r.render(this);
			}
			flushStep = 2;
			for (int pmIndex5=0;pmIndex5<stack.size();pmIndex5++){ RenderNode r = (RenderNode)stack.elementAt(pmIndex5);
				r.render(this);
				r.recycle();
			}
			GLES20.glDisable(GLES20.GL_BLEND);
			GLES20.glDepthMask(true);
			GLES20.glClear(GLES20.GL_DEPTH_BUFFER_BIT);
			GLES20.glFlush();
            gpuDirty=true;
		} finally {
			stack.clear();
			releaseEglContext();
		}
	}

	private void renderMeshC(RenderNode.PrimitiveNode node) {
		int command = node.command;
		Program.Color program = Program.color;
		program.use();
		if ((node.attrs & Graphics3D.ENV_ATTR_LIGHTING) != 0 && (command & Graphics3D.PATTR_LIGHTING) != 0 && node.normals != null) {
			TextureImpl sphere = node.specular;
			if ((node.attrs & Graphics3D.ENV_ATTR_SPHERE_MAP) != 0 && (command & Graphics3D.PATTR_SPHERE_MAP) != 0 && sphere != null) {
				GLES20.glVertexAttrib2f(program.aMaterial, 1, 1);
				program.setSphere(sphere);
			} else {
				GLES20.glVertexAttrib2f(program.aMaterial, 1, 0);
				program.setSphere(null);
			}
			program.setLight(node.light);
			program.setToonShading(node.attrs, node.toonThreshold, node.toonHigh, node.toonLow);

			GLES20.glVertexAttribPointer(program.aNormal, 3, GLES20.GL_FLOAT, false, 3 * 4, node.normals.rewind());
			GLES20.glEnableVertexAttribArray(program.aNormal);
		} else {
			GLES20.glVertexAttrib2f(program.aMaterial, 0, 0);
			program.setLight(null);
			GLES20.glDisableVertexAttribArray(program.aNormal);
		}

		program.bindMatrices(MVP_TMP, node.viewMatrix);

		GLES20.glVertexAttribPointer(program.aPosition, 3, GLES20.GL_FLOAT, false, 3 * 4, node.vertices.rewind());
		GLES20.glEnableVertexAttribArray(program.aPosition);

		if ((command & PDATA_COLOR_MASK) == Graphics3D.PDATA_COLOR_PER_COMMAND) {
			program.setColor(node.colors);
		} else {
			GLES20.glVertexAttribPointer(program.aColorData, 3, GLES20.GL_UNSIGNED_BYTE, true, 3, node.colors.rewind());
			GLES20.glEnableVertexAttribArray(program.aColorData);
		}

		GLES20.glDrawArrays(GLES20.GL_TRIANGLES, 0, node.vertices.capacity() / 3);
		GLES20.glDisableVertexAttribArray(program.aPosition);
		GLES20.glDisableVertexAttribArray(program.aColorData);
		GLES20.glDisableVertexAttribArray(program.aNormal);
		checkGlError("renderMeshC");
	}

	private void renderMeshT(RenderNode.PrimitiveNode node) {
		int command = node.command;
		Program.Tex program = Program.tex;
		program.use();
		if ((node.attrs & Graphics3D.ENV_ATTR_LIGHTING) != 0 && (command & Graphics3D.PATTR_LIGHTING) != 0 && node.normals != null) {
			TextureImpl sphere = node.specular;
			if ((node.attrs & Graphics3D.ENV_ATTR_SPHERE_MAP) != 0 && (command & Graphics3D.PATTR_SPHERE_MAP) != 0 && sphere != null) {
				GLES20.glVertexAttrib3f(program.aMaterial, 1, 1, command & Graphics3D.PATTR_COLORKEY);
				program.setSphere(sphere);
			} else {
				GLES20.glVertexAttrib3f(program.aMaterial, 1, 0, command & Graphics3D.PATTR_COLORKEY);
				program.setSphere(null);
			}
			program.setLight(node.light);
			program.setToonShading(node.attrs, node.toonThreshold, node.toonHigh, node.toonLow);

			GLES20.glVertexAttribPointer(program.aNormal, 3, GLES20.GL_FLOAT, false, 3 * 4, node.normals.rewind());
			GLES20.glEnableVertexAttribArray(program.aNormal);
		} else {
			GLES20.glVertexAttrib3f(program.aMaterial, 0, 0, command & Graphics3D.PATTR_COLORKEY);
			program.setLight(null);
			GLES20.glDisableVertexAttribArray(program.aNormal);
		}

		program.bindMatrices(MVP_TMP, node.viewMatrix);

		GLES20.glVertexAttribPointer(program.aPosition, 3, GLES20.GL_FLOAT, false, 3 * 4, node.vertices.rewind());
		GLES20.glEnableVertexAttribArray(program.aPosition);

		GLES20.glVertexAttribPointer(program.aColorData, 2, GLES20.GL_UNSIGNED_BYTE, false, 2, node.texCoords.rewind());
		GLES20.glEnableVertexAttribArray(program.aColorData);

		program.setTex(node.texture);

		GLES20.glDrawArrays(GLES20.GL_TRIANGLES, 0, node.vertices.capacity() / 3);

		GLES20.glDisableVertexAttribArray(program.aPosition);
		GLES20.glDisableVertexAttribArray(program.aColorData);
		GLES20.glDisableVertexAttribArray(program.aNormal);
		checkGlError("renderMeshT");
	}

	public void drawCommandList(int[] cmds) {
		if (Graphics3D.COMMAND_LIST_VERSION_1_0 != cmds[0]) {
			throw new IllegalArgumentException("Unsupported command list version: " + cmds[0]);
		}
		for (int i = 1; i < cmds.length; ) {
			int cmd = cmds[i++];
			switch (cmd & 0xFF000000) {
				case Graphics3D.COMMAND_AFFINE_INDEX:
					selectAffineTrans(cmd & 0xFFFFFF);
					break;
				case Graphics3D.COMMAND_AMBIENT_LIGHT: {
					env.light.ambIntensity = cmds[i++];
					break;
				}
				case Graphics3D.COMMAND_ATTRIBUTE:
					env.attrs = cmd & 0xFFFFFF;
					break;
				case Graphics3D.COMMAND_CENTER:
					setCenter(cmds[i++], cmds[i++]);
					break;
				case Graphics3D.COMMAND_CLIP:
					clip.intersect(cmds[i++], cmds[i++], cmds[i++], cmds[i++]);
					updateClip();
					break;
				case Graphics3D.COMMAND_DIRECTION_LIGHT: {
					env.light.x = cmds[i++];
					env.light.y = cmds[i++];
					env.light.z = cmds[i++];
					env.light.dirIntensity = cmds[i++];
					break;
				}
				case Graphics3D.COMMAND_FLUSH:
					flush();
					break;
				case Graphics3D.COMMAND_NOP:
					i += cmd & 0xFFFFFF;
					break;
				case Graphics3D.COMMAND_PARALLEL_SCALE:
					setOrthographicScale(cmds[i++], cmds[i++]);
					break;
				case Graphics3D.COMMAND_PARALLEL_SIZE:
					setOrthographicWH(cmds[i++], cmds[i++]);
					break;
				case Graphics3D.COMMAND_PERSPECTIVE_FOV:
					setPerspectiveFov(cmds[i++], cmds[i++], cmds[i++]);
					break;
				case Graphics3D.COMMAND_PERSPECTIVE_WH:
					setPerspectiveWH(cmds[i++], cmds[i++], cmds[i++], cmds[i++]);
					break;
				case Graphics3D.COMMAND_TEXTURE_INDEX:
					int tid = cmd & 0xFFFFFF;
					if (tid >= 0 && tid < 16) {
						env.textureIdx = tid;
					}
					break;
				case Graphics3D.COMMAND_THRESHOLD:
					setToonParam(cmds[i++], cmds[i++], cmds[i++]);
					break;
				case Graphics3D.COMMAND_END:
					return;
				default:
					int type = cmd & 0x7000000;
					if (type == 0 || cmd < 0) {
						throw new IllegalArgumentException();
					}
					int num = cmd >> 16 & 0xFF;
					int sizeOf = PRIMITIVE_SIZES[type >> 24];
					int len = num * 3 * sizeOf;
					int vo = i;
					i += len;
					int no = i;
					if ((cmd & PDATA_NORMAL_MASK) == Graphics3D.PDATA_NORMAL_PER_FACE) {
						i += num * 3;
					} else if ((cmd & PDATA_NORMAL_MASK) == Graphics3D.PDATA_NORMAL_PER_VERTEX) {
						i += len;
					}
					int to = i;
					if (type == Graphics3D.PRIMITVE_POINT_SPRITES) {
						if ((cmd & PDATA_TEXCOORD_MASK) == Graphics3D.PDATA_POINT_SPRITE_PARAMS_PER_CMD) {
							i += 8;
						} else if ((cmd & PDATA_TEXCOORD_MASK) != Graphics3D.PDATA_TEXURE_COORD_NONE) {
							i += num * 8;
						}
					} else if ((cmd & PDATA_TEXCOORD_MASK) == Graphics3D.PDATA_TEXURE_COORD) {
						i += num * 2 * sizeOf;
					}

					int co = i;
					if ((cmd & PDATA_COLOR_MASK) == Graphics3D.PDATA_COLOR_PER_COMMAND) {
						i++;
					} else if ((cmd & PDATA_COLOR_MASK) == Graphics3D.PDATA_COLOR_PER_FACE) {
						i += num;
					} else if ((cmd & PDATA_COLOR_MASK) == PDATA_COLOR_PER_VERTEX) {
						i += num * sizeOf;
					}
					if (i > cmds.length) {
						throw new IllegalArgumentException();
					}
					postPrimitives(cmd, cmds, vo, cmds, no, cmds, to, cmds, co);
					break;
			}
		}
	}

	private void updateClip() {
		bindEglContext();
		Rect clip = this.clip;
		int l = clip.left;
		int t = clip.top;
		int r = clip.right;
		int b = clip.bottom;
		if (l == 0 && t == 0 && r == env.width && b == env.height) {
			GLES20.glDisable(GLES20.GL_SCISSOR_TEST);
		} else {
			GLES20.glEnable(GLES20.GL_SCISSOR_TEST);
			GLES20.glScissor(l, t, r - l, b - t);
		}
		releaseEglContext();
	}

	public synchronized void postFigure(FigureImpl figure) {
		FigureNode rn;
		if (figure.stack.empty()) {
			rn = new FigureNode(this, figure);
		} else {
			rn = (FigureNode)figure.stack.pop();
			rn.setData(this);
		}
		stack.add(rn);
	}

	public synchronized void postPrimitives(int command,
											int[] vertices, int vo,
											int[] normals, int no,
											int[] textureCoords, int to,
											int[] colors, int co) {
		if (command < 0) {
			throw new IllegalArgumentException();
		}
		int numPrimitives = command >> 16 & 0xff;
		FloatBuffer vcBuf;
		FloatBuffer ncBuf = null;
		ByteBuffer tcBuf = null;
		ByteBuffer colorBuf = null;
		switch ((command & 0x7000000)) {
			case Graphics3D.PRIMITVE_POINTS: {
				int vcLen = numPrimitives * 3;
				vcBuf = BufferUtils.createFloatBuffer(vcLen);
				for (int i = 0; i < vcLen; i++) {
					vcBuf.put(vertices[vo++]);
				}

				if ((command & PDATA_COLOR_MASK) == Graphics3D.PDATA_COLOR_PER_COMMAND) {
					colorBuf = BufferUtils.createByteBuffer(3);
					int color = colors[co];
					colorBuf.put((byte) (color >> 16 & 0xFF));
					colorBuf.put((byte) (color >> 8 & 0xFF));
					colorBuf.put((byte) (color & 0xFF));
				} else if ((command & PDATA_COLOR_MASK) != Graphics3D.PDATA_COLOR_NONE) {
					colorBuf = BufferUtils.createByteBuffer(vcLen);
					for (int i = 0; i < numPrimitives; i++) {
						int color = colors[co++];
						colorBuf.put((byte) (color >> 16 & 0xFF));
						colorBuf.put((byte) (color >> 8 & 0xFF));
						colorBuf.put((byte) (color & 0xFF));
					}
				} else {
					return;
				}
				break;
			}
			case Graphics3D.PRIMITVE_LINES: {
				int vcLen = numPrimitives * 2 * 3;
				vcBuf = BufferUtils.createFloatBuffer(vcLen);
				for (int i = 0; i < vcLen; i++) {
					vcBuf.put(vertices[vo++]);
				}

				if ((command & PDATA_COLOR_MASK) == Graphics3D.PDATA_COLOR_PER_COMMAND) {
					colorBuf = BufferUtils.createByteBuffer(3);
					int color = colors[co];
					colorBuf.put((byte) (color >> 16 & 0xFF));
					colorBuf.put((byte) (color >> 8 & 0xFF));
					colorBuf.put((byte) (color & 0xFF));
				} else if ((command & PDATA_COLOR_MASK) != Graphics3D.PDATA_COLOR_NONE) {
					colorBuf = BufferUtils.createByteBuffer(vcLen);
					for (int i = 0; i < numPrimitives; i++) {
						int color = colors[co++];
						byte r = (byte) (color >> 16 & 0xFF);
						byte g = (byte) (color >> 8 & 0xFF);
						byte b = (byte) (color & 0xFF);
						colorBuf.put(r).put(g).put(b);
						colorBuf.put(r).put(g).put(b);
					}
				} else {
					return;
				}
				break;
			}
			case Graphics3D.PRIMITVE_TRIANGLES: {
				int vcLen = numPrimitives * 3 * 3;
				vcBuf = BufferUtils.createFloatBuffer(vcLen);
				for (int i = 0; i < vcLen; i++) {
					vcBuf.put(vertices[vo++]);
				}
				if ((command & PDATA_NORMAL_MASK) == Graphics3D.PDATA_NORMAL_PER_FACE) {
					ncBuf = BufferUtils.createFloatBuffer(vcLen);
					for (int end = no + numPrimitives * 3; no < end; ) {
						float x = normals[no++];
						float y = normals[no++];
						float z = normals[no++];
						ncBuf.put(x).put(y).put(z);
						ncBuf.put(x).put(y).put(z);
						ncBuf.put(x).put(y).put(z);
					}
				} else if ((command & PDATA_NORMAL_MASK) == Graphics3D.PDATA_NORMAL_PER_VERTEX) {
					ncBuf = BufferUtils.createFloatBuffer(vcLen);
					for (int end = no + vcLen; no < end; ) {
						ncBuf.put(normals[no++]);
					}
				}
				if ((command & PDATA_TEXCOORD_MASK) == Graphics3D.PDATA_TEXURE_COORD) {
					if (env.getTexture() == null) {
						return;
					}
					int tcLen = numPrimitives * 3 * 2;
					tcBuf = BufferUtils.createByteBuffer(tcLen);
					for (int i = 0; i < tcLen; i++) {
						tcBuf.put((byte) textureCoords[to++]);
					}
				} else if ((command & PDATA_COLOR_MASK) == Graphics3D.PDATA_COLOR_PER_COMMAND) {
					colorBuf = BufferUtils.createByteBuffer(3);
					int color = colors[co];
					colorBuf.put((byte) (color >> 16 & 0xFF));
					colorBuf.put((byte) (color >> 8 & 0xFF));
					colorBuf.put((byte) (color & 0xFF));
				} else if ((command & PDATA_COLOR_MASK) != Graphics3D.PDATA_COLOR_NONE) {
					colorBuf = BufferUtils.createByteBuffer(vcLen);
					for (int i = 0; i < numPrimitives; i++) {
						int color = colors[co++];
						byte r = (byte) (color >> 16 & 0xFF);
						byte g = (byte) (color >> 8 & 0xFF);
						byte b = (byte) (color & 0xFF);
						colorBuf.put(r).put(g).put(b);
						colorBuf.put(r).put(g).put(b);
						colorBuf.put(r).put(g).put(b);
					}
				} else {
					return;
				}
				break;
			}
			case Graphics3D.PRIMITVE_QUADS: {
				vcBuf = BufferUtils.createFloatBuffer(numPrimitives * 6 * 3);
				for (int i = 0; i < numPrimitives; i++) {
					int offset = vo + i * 4 * 3;
					int pos = offset;
					vcBuf.put(vertices[pos++]).put(vertices[pos++]).put(vertices[pos++]); // A
					vcBuf.put(vertices[pos++]).put(vertices[pos++]).put(vertices[pos++]); // B
					vcBuf.put(vertices[pos++]).put(vertices[pos++]).put(vertices[pos++]); // C
					vcBuf.put(vertices[pos++]).put(vertices[pos++]).put(vertices[pos]);   // D
					pos = offset;
					vcBuf.put(vertices[pos++]).put(vertices[pos++]).put(vertices[pos]);   // A
					pos = offset + 2 * 3;
					vcBuf.put(vertices[pos++]).put(vertices[pos++]).put(vertices[pos]);   // C
				}
				if ((command & PDATA_NORMAL_MASK) == Graphics3D.PDATA_NORMAL_PER_FACE) {
					ncBuf = BufferUtils.createFloatBuffer(numPrimitives * 6 * 3);
					for (int end = no + numPrimitives * 3; no < end; ) {
						float x = normals[no++];
						float y = normals[no++];
						float z = normals[no++];
						ncBuf.put(x).put(y).put(z);
						ncBuf.put(x).put(y).put(z);
						ncBuf.put(x).put(y).put(z);
						ncBuf.put(x).put(y).put(z);
						ncBuf.put(x).put(y).put(z);
						ncBuf.put(x).put(y).put(z);
					}
				} else if ((command & PDATA_NORMAL_MASK) == Graphics3D.PDATA_NORMAL_PER_VERTEX) {
					ncBuf = BufferUtils.createFloatBuffer(numPrimitives * 6 * 3);
					for (int i = 0; i < numPrimitives; i++) {
						int offset = no + i * 4 * 3;
						int pos = offset;
						ncBuf.put(normals[pos++]).put(normals[pos++]).put(normals[pos++]); // A
						ncBuf.put(normals[pos++]).put(normals[pos++]).put(normals[pos++]); // B
						ncBuf.put(normals[pos++]).put(normals[pos++]).put(normals[pos++]); // C
						ncBuf.put(normals[pos++]).put(normals[pos++]).put(normals[pos]);   // D
						pos = offset;
						ncBuf.put(normals[pos++]).put(normals[pos++]).put(normals[pos]);   // A
						pos = offset + 2 * 3;
						ncBuf.put(normals[pos++]).put(normals[pos++]).put(normals[pos]);   // C
					}
				}
				if ((command & PDATA_TEXCOORD_MASK) == Graphics3D.PDATA_TEXURE_COORD) {
					if (env.getTexture() == null) {
						return;
					}
					tcBuf = BufferUtils.createByteBuffer(numPrimitives * 6 * 2);
					for (int i = 0; i < numPrimitives; i++) {
						int offset = to + i * 4 * 2;
						int pos = offset;
						tcBuf.put((byte) textureCoords[pos++]).put((byte) textureCoords[pos++]); // A
						tcBuf.put((byte) textureCoords[pos++]).put((byte) textureCoords[pos++]); // B
						tcBuf.put((byte) textureCoords[pos++]).put((byte) textureCoords[pos++]); // C
						tcBuf.put((byte) textureCoords[pos++]).put((byte) textureCoords[pos]);   // D
						pos = offset;
						tcBuf.put((byte) textureCoords[pos++]).put((byte) textureCoords[pos]);   // A
						pos = offset + 2 * 2;
						tcBuf.put((byte) textureCoords[pos++]).put((byte) textureCoords[pos]);   // C
					}
				} else if ((command & PDATA_COLOR_MASK) == Graphics3D.PDATA_COLOR_PER_COMMAND) {
					colorBuf = BufferUtils.createByteBuffer(3);
					int color = colors[co];
					colorBuf.put((byte) (color >> 16 & 0xFF));
					colorBuf.put((byte) (color >> 8 & 0xFF));
					colorBuf.put((byte) (color & 0xFF));
				} else if ((command & PDATA_COLOR_MASK) != Graphics3D.PDATA_COLOR_NONE) {
					colorBuf = BufferUtils.createByteBuffer(numPrimitives * 6 * 3);
					for (int i = 0; i < numPrimitives; i++) {
						int color = colors[co++];
						byte r = (byte) (color >> 16 & 0xFF);
						byte g = (byte) (color >> 8 & 0xFF);
						byte b = (byte) (color & 0xFF);
						colorBuf.put(r).put(g).put(b);
						colorBuf.put(r).put(g).put(b);
						colorBuf.put(r).put(g).put(b);
						colorBuf.put(r).put(g).put(b);
						colorBuf.put(r).put(g).put(b);
						colorBuf.put(r).put(g).put(b);
					}
				} else {
					return;
				}
				break;
			}
			case Graphics3D.PRIMITVE_POINT_SPRITES: {
				if (env.getTexture() == null) {
					return;
				}
				int psParams = command & PDATA_TEXCOORD_MASK;
				if (psParams == 0) {
					return;
				}

				float[] vertex = new float[6 * 4];

				vcBuf = BufferUtils.createFloatBuffer(numPrimitives * 6 * 4);
				tcBuf = BufferUtils.createByteBuffer(numPrimitives * 6 * 2);
				int angle = 0;
				float halfWidth = 0;
				float halfHeight = 0;
				byte tx0 = 0;
				byte ty0 = 0;
				byte tx1 = 0;
				byte ty1 = 0;
				MathUtil.multiplyMM(MVP_TMP, env.projMatrix, env.viewMatrix);
				for (int i = 0; i < numPrimitives; i++) {
					vertex[4] = vertices[vo++];
					vertex[5] = vertices[vo++];
					vertex[6] = vertices[vo++];
					vertex[7] = 1.0f;
					Utils.multiplyMV(vertex, MVP_TMP);

					if (psParams != Graphics3D.PDATA_POINT_SPRITE_PARAMS_PER_CMD || i == 0) {
						float width = textureCoords[to++];
						float height = textureCoords[to++];
						angle = textureCoords[to++];
						tx0 = (byte) textureCoords[to++];
						ty0 = (byte) textureCoords[to++];
						tx1 = (byte) (textureCoords[to++] - 1);
						ty1 = (byte) (textureCoords[to++] - 1);
						switch (textureCoords[to++]) {
							case Graphics3D.POINT_SPRITE_LOCAL_SIZE | Graphics3D.POINT_SPRITE_PERSPECTIVE:
								halfWidth = width * env.projMatrix[0] * 0.5f;
								halfHeight = height * env.projMatrix[5] * 0.5f;
								break;
							case Graphics3D.POINT_SPRITE_PIXEL_SIZE | Graphics3D.POINT_SPRITE_PERSPECTIVE:
								if (env.projection <= Graphics3D.COMMAND_PARALLEL_SIZE) {
									halfWidth = width / env.width;
									halfHeight = height / env.height;
								} else {
									halfWidth = width / env.width * env.near;
									halfHeight = height / env.height * env.near;
								}
								break;
							case Graphics3D.POINT_SPRITE_LOCAL_SIZE | Graphics3D.POINT_SPRITE_NO_PERS:
								if (env.projection <= Graphics3D.COMMAND_PARALLEL_SIZE) {
									halfWidth = width * env.projMatrix[0] * 0.5f;
									halfHeight = height * env.projMatrix[5] * 0.5f;
								} else {
									float near = env.near;
									halfWidth = width * env.projMatrix[0] / near * 0.5f * vertex[3];
									halfHeight = height * env.projMatrix[5] / near * 0.5f * vertex[3];
								}
								break;
							case Graphics3D.POINT_SPRITE_PIXEL_SIZE | Graphics3D.POINT_SPRITE_NO_PERS:
								halfWidth = width / env.width * vertex[3];
								halfHeight = height / env.height * vertex[3];
								break;
							default:
								throw new IllegalArgumentException();
						}
					}

					Utils.getSpriteVertex(vertex, angle, halfWidth, halfHeight);
					vcBuf.put(vertex);

					tcBuf.put(tx0).put(ty1);
					tcBuf.put(tx0).put(ty0);
					tcBuf.put(tx1).put(ty1);
					tcBuf.put(tx1).put(ty1);
					tcBuf.put(tx0).put(ty0);
					tcBuf.put(tx1).put(ty0);
				}
				break;
			}
			default:
				throw new IllegalArgumentException();
		}
		stack.add(new RenderNode.PrimitiveNode(this, command, vcBuf, ncBuf, tcBuf, colorBuf));
	}

	public synchronized void drawFigure(FigureImpl figure) {
		bindEglContext();
		if (!backCopied && preCopy2D) { copy2d(true); } else if(backCopied && !gpuDirty && postCopy2D) { copy2d(false); }
		try {
			Model model = figure.model;
			figure.prepareBuffers();

			flushStep = 1;
			for (int pmIndex6=0;pmIndex6<stack.size();pmIndex6++){ RenderNode r = (RenderNode)stack.elementAt(pmIndex6);
				r.render(this);
			}
			renderFigure(model,
					env.textures,
					env.attrs,
					env.projMatrix,
					env.viewMatrix,
					model.vertexArray,
					model.normalsArray,
					env.light,
					env.specular,
					env.toonThreshold,
					env.toonHigh,
					env.toonLow);

			flushStep = 2;
			for (int pmIndex7=0;pmIndex7<stack.size();pmIndex7++){ RenderNode r = (RenderNode)stack.elementAt(pmIndex7);
				r.render(this);
				r.recycle();
			}
			renderFigure(model,
					env.textures,
					env.attrs,
					env.projMatrix,
					env.viewMatrix,
					model.vertexArray,
					model.normalsArray,
					env.light,
					env.specular,
					env.toonThreshold,
					env.toonHigh,
					env.toonLow);

			GLES20.glDisable(GLES20.GL_BLEND);
			GLES20.glDepthMask(true);
			GLES20.glClear(GLES20.GL_DEPTH_BUFFER_BIT);
            gpuDirty=true;
		} finally {
			releaseEglContext();
		}
	}

    public boolean isTarget(Graphics g) { return targetGraphics==g; }
    public boolean isTargetImage(javax.microedition.lcdui.Image image) { return targetGraphics!=null && targetGraphics.isMicro3DImage(image); }
    public synchronized void syncTo2D() {
        if(gpuDirty && targetGraphics!=null){gpuDirty=false;try{mirror2d();}catch(RuntimeException e){gpuDirty=true;throw e;}}
    }
    private void mirror2d() {
        if(targetGraphics!=null){Utils.glReadPixels(gClip.left,gClip.top,gClip.width(),gClip.height(),targetGraphics);backdrop=targetGraphics.getM3GPixels(backdrop);}
    }
	private void bindEglContext() {}

	private void releaseEglContext() {}

	public void reset() {
		stack.clear();
	}

	public void setTexture(TextureImpl tex) {
		if (tex == null) {
			return;
		}
		env.textures[0] = tex;
		env.textureIdx = 0;
		env.texturesLen = 1;
	}

	public void setTextureArray(TextureImpl[] tex) {
		if (tex == null) {
			return;
		}
		int len = tex.length;
		System.arraycopy(tex, 0, env.textures, 0, len);
		env.texturesLen = len;
	}

	public float[] getViewMatrix() {
		return env.viewMatrix;
	}

	public void setLight(int ambIntensity, int dirIntensity, int x, int y, int z) {
		env.light.set(ambIntensity, dirIntensity, x, y, z);
	}

	public int getAttributes() {
		return env.attrs;
	}

	public void setToonParam(int tress, int high, int low) {
		env.toonThreshold = tress;
		env.toonHigh = high;
		env.toonLow = low;
	}

	public void setSphereTexture(TextureImpl tex) {
		if (tex != null) {
			env.specular = tex;
		}
	}

	public void setAttribute(int attrs) {
		env.attrs = attrs;
	}

	void renderPrimitive(RenderNode.PrimitiveNode node) {
		int command = node.command;
		int blend = (node.attrs & Graphics3D.ENV_ATTR_SEMI_TRANSPARENT) != 0 ? (command & Graphics3D.PATTR_BLEND_SUB) >> 4 : 0;
		if (blend != 0) {
			if (flushStep == 1) {
				return;
			}
		} else if (flushStep == 2) {
			return;
		}
		MathUtil.multiplyMM(MVP_TMP, node.projMatrix, node.viewMatrix);
		GLES20.glEnable(GLES20.GL_DEPTH_TEST);
		GLES20.glDepthFunc(GLES20.GL_LESS);
		GLES20.glDepthMask(flushStep == 1);
		GLES20.glDisable(GLES20.GL_CULL_FACE);
		applyBlending(blend);
		int numPrimitives = command >> 16 & 0xff;
		switch ((command & 0x7000000)) {
			case Graphics3D.PRIMITVE_POINTS: {
				renderMesh(node, GLES20.GL_POINTS);
				checkGlError("renderPrimitive[PRIMITIVE_POINTS]");
				break;
			}
			case Graphics3D.PRIMITVE_LINES: {
				renderMesh(node, GLES20.GL_LINES);
				checkGlError("renderPrimitive[PRIMITIVE_LINES]");
				break;
			}
			case Graphics3D.PRIMITVE_TRIANGLES:
			case Graphics3D.PRIMITVE_QUADS: {
				if ((command & PDATA_TEXCOORD_MASK) == Graphics3D.PDATA_TEXURE_COORD) {
					renderMeshT(node);
				} else if ((command & PDATA_COLOR_MASK) != Graphics3D.PDATA_COLOR_NONE) {
					renderMeshC(node);
				}
				break;
			}
			case Graphics3D.PRIMITVE_POINT_SPRITES: {
				Program.Sprite program = Program.sprite;
				program.use();

				GLES20.glVertexAttribPointer(program.aPosition, 4, GLES20.GL_FLOAT, false, 4 * 4, node.vertices.rewind());
				GLES20.glEnableVertexAttribArray(program.aPosition);

				GLES20.glVertexAttribPointer(program.aColorData, 2, GLES20.GL_UNSIGNED_BYTE, false, 2, node.texCoords.rewind());
				GLES20.glEnableVertexAttribArray(program.aColorData);

				program.setTexture(node.texture);

				GLES20.glUniform1i(program.uIsTransparency, (command & Graphics3D.PATTR_COLORKEY));
				GLES20.glDrawArrays(GLES20.GL_TRIANGLES, 0, numPrimitives * 6);
				GLES20.glDisableVertexAttribArray(program.aPosition);
				GLES20.glDisableVertexAttribArray(program.aColorData);
				checkGlError("renderPrimitive[PRIMITIVE_POINT_SPRITES]");
			}
		}

	}

	private void renderMesh(RenderNode.PrimitiveNode node, int type) {
		Program.Color program = Program.color;
		program.use();
		GLES20.glVertexAttrib2f(program.aMaterial, 0, 0);
		program.bindMatrices(MVP_TMP, node.viewMatrix);

		GLES20.glVertexAttribPointer(program.aPosition, 3, GLES20.GL_FLOAT, false, 3 * 4, node.vertices.rewind());
		GLES20.glEnableVertexAttribArray(program.aPosition);

		if ((node.command & PDATA_COLOR_MASK) == Graphics3D.PDATA_COLOR_PER_COMMAND) {
			program.setColor(node.colors);
		} else {
			GLES20.glVertexAttribPointer(program.aColorData, 3, GLES20.GL_UNSIGNED_BYTE, true, 3, node.colors.rewind());
			GLES20.glEnableVertexAttribArray(program.aColorData);
		}

		GLES20.glDrawArrays(type, 0, node.vertices.capacity() / 3);

		GLES20.glDisableVertexAttribArray(program.aPosition);
		GLES20.glDisableVertexAttribArray(program.aColorData);
	}

	public void setOrthographicScale(int scaleX, int scaleY) {
		env.projection = Graphics3D.COMMAND_PARALLEL_SCALE;
		float vw = env.width;
		float vh = env.height;
		float w = vw * (4096.0f / scaleX);
		float h = vh * (4096.0f / scaleY);

		float sx = 2.0f / w;
		float sy = 2.0f / h;
		float sz = 1.0f / 65536.0f;
		float tx = 2.0f * env.centerX / vw - 1.0f;
		float ty = 2.0f * env.centerY / vh - 1.0f;
		float tz = 0.0f;

		float[] pm = env.projMatrix;
		pm[0] =   sx; pm[4] = 0.0f; pm[ 8] = 0.0f; pm[12] =   tx;
		pm[1] = 0.0f; pm[5] =   sy; pm[ 9] = 0.0f; pm[13] =   ty;
		pm[2] = 0.0f; pm[6] = 0.0f; pm[10] =   sz; pm[14] =   tz;
		pm[3] = 0.0f; pm[7] = 0.0f; pm[11] = 0.0f; pm[15] = 1.0f;
	}

	public void setOrthographicW(int w) {
		if (w <= 0) {
			return;
		}
		env.projection = Graphics3D.COMMAND_PARALLEL_SIZE;
		float vw = env.width;
		float vh = env.height;
		float sx = 2.0f / w;
		float sy = sx * (vw / vh);
		float sz = 1.0f / 65536.0f;
		float tx = 2.0f * env.centerX / vw - 1.0f;
		float ty = 2.0f * env.centerY / vh - 1.0f;
		float tz = 0.0f;

		float[] pm = env.projMatrix;
		pm[0] =   sx; pm[4] = 0.0f; pm[ 8] = 0.0f; pm[12] =   tx;
		pm[1] = 0.0f; pm[5] =   sy; pm[ 9] = 0.0f; pm[13] =   ty;
		pm[2] = 0.0f; pm[6] = 0.0f; pm[10] =   sz; pm[14] =   tz;
		pm[3] = 0.0f; pm[7] = 0.0f; pm[11] = 0.0f; pm[15] = 1.0f;
	}

	public void setOrthographicWH(int w, int h) {
		if (w <= 0 || h <= 0) {
			return;
		}
		env.projection = Graphics3D.COMMAND_PARALLEL_SIZE;
		float sx = 2.0f / w;
		float sy = 2.0f / h;
		float sz = 1.0f / 65536.0f;
		float tx = 2.0f * env.centerX / env.width - 1.0f;
		float ty = 2.0f * env.centerY / env.height - 1.0f;
		float tz = 0.0f;

		float[] pm = env.projMatrix;
		pm[0] =   sx; pm[4] = 0.0f; pm[ 8] = 0.0f; pm[12] =   tx;
		pm[1] = 0.0f; pm[5] =   sy; pm[ 9] = 0.0f; pm[13] =   ty;
		pm[2] = 0.0f; pm[6] = 0.0f; pm[10] =   sz; pm[14] =   tz;
		pm[3] = 0.0f; pm[7] = 0.0f; pm[11] = 0.0f; pm[15] = 1.0f;
	}

	public void setPerspectiveFov(int near, int far, int angle) {
		if (near <= 0 || far <= 0 || near >= far) {
			return;
		}
		angle = MathUtil.clamp(angle, 2, 2046);
		env.projection = Graphics3D.COMMAND_PERSPECTIVE_FOV;
		env.near = near;
		float rd = 1.0f / (near - far);
		float sx = 1.0f / (float) Math.tan(angle * MathUtil.TO_FLOAT * Math.PI);
		float vw = env.width;
		float vh = env.height;
		float sy = sx * (vw / vh);
		float sz = -(far + near) * rd;
		float tx = 2.0f * env.centerX / vw - 1.0f;
		float ty = 2.0f * env.centerY / vh - 1.0f;
		float tz = 2.0f * far * near * rd;

		float[] pm = env.projMatrix;
		pm[0] =   sx; pm[4] = 0.0f; pm[ 8] =   tx; pm[12] = 0.0f;
		pm[1] = 0.0f; pm[5] =   sy; pm[ 9] =   ty; pm[13] = 0.0f;
		pm[2] = 0.0f; pm[6] = 0.0f; pm[10] =   sz; pm[14] =   tz;
		pm[3] = 0.0f; pm[7] = 0.0f; pm[11] = 1.0f; pm[15] = 0.0f;
	}

	public void setPerspectiveW(int near, int far, int w) {
		if (near <= 0 || far <= 0 || near >= far || w <= 0) {
			return;
		}
		env.projection = Graphics3D.COMMAND_PERSPECTIVE_WH;
		env.near = near;
		float vw = env.width;
		float vh = env.height;

		float rd = 1.0f / (near - far);
		float sx = 2.0f * near / (w * MathUtil.TO_FLOAT);
		float sy = sx * (vw / vh);
		float sz = -(near + far) * rd;
		float tx = 2.0f * env.centerX / vw - 1.0f;
		float ty = 2.0f * env.centerY / vh - 1.0f;
		float tz = 2.0f * far * near * rd;

		float[] pm = env.projMatrix;
		pm[0] =   sx; pm[4] = 0.0f; pm[ 8] =   tx; pm[12] = 0.0f;
		pm[1] = 0.0f; pm[5] =   sy; pm[ 9] =   ty; pm[13] = 0.0f;
		pm[2] = 0.0f; pm[6] = 0.0f; pm[10] =   sz; pm[14] =   tz;
		pm[3] = 0.0f; pm[7] = 0.0f; pm[11] = 1.0f; pm[15] = 0.0f;
	}

	public void setPerspectiveWH(float near, float far, int w, int h) {
		if (near <= 0 || far <= 0 || near >= far || w == 0 || h == 0) {
			return;
		}
		env.projection = Graphics3D.COMMAND_PERSPECTIVE_WH;
		env.near = near;
		float width = w * MathUtil.TO_FLOAT;
		float height = h * MathUtil.TO_FLOAT;

		float rd = 1.0f / (near - far);
		float sx = 2.0f * near / width;
		float sy = 2.0f * near / height;
		float sz = -(near + far) * rd;
		float tx = 2.0f * env.centerX / env.width - 1.0f;
		float ty = 2.0f * env.centerY / env.height - 1.0f;
		float tz = 2.0f * far * near * rd;

		float[] pm = env.projMatrix;
		pm[0] =   sx; pm[4] = 0.0f; pm[ 8] =   tx; pm[12] = 0.0f;
		pm[1] = 0.0f; pm[5] =   sy; pm[ 9] =   ty; pm[13] = 0.0f;
		pm[2] = 0.0f; pm[6] = 0.0f; pm[10] =   sz; pm[14] =   tz;
		pm[3] = 0.0f; pm[7] = 0.0f; pm[11] = 1.0f; pm[15] = 0.0f;
	}

	public void setViewTransArray(float[] matrices) {
		env.matrices = matrices;
	}

	private void selectAffineTrans(int n) {
		float[] matrices = env.matrices;
		if (matrices != null && matrices.length >= (n + 1) * 12) {
			System.arraycopy(matrices, n * 12, env.viewMatrix, 0, 12);
		}
	}

	public void setCenter(int cx, int cy) {
		env.centerX = cx;
		env.centerY = cy;
	}

	public void setClearColor(int color) {
		clearColor = color;
	}

	public synchronized void flushToBuffer() {
		if (stack.isEmpty()) {
			return;
		}
		bindEglContext();
		try {
			copy2d(true);
			flushStep = 1;
			for (int pmIndex8=0;pmIndex8<stack.size();pmIndex8++){ RenderNode r = (RenderNode)stack.elementAt(pmIndex8);
				r.render(this);
			}
			flushStep = 2;
			for (int pmIndex9=0;pmIndex9<stack.size();pmIndex9++){ RenderNode r = (RenderNode)stack.elementAt(pmIndex9);
				r.render(this);
				r.recycle();
			}
			GLES20.glDisable(GLES20.GL_BLEND);
			GLES20.glDepthMask(true);
			GLES20.glClear(GLES20.GL_DEPTH_BUFFER_BIT);
			GLES20.glFlush();
            gpuDirty=true;
			if (targetTexture != null) {
				GLES20.glReadPixels(0, 0, 256, 256, GLES20.GL_RGBA, GLES20.GL_UNSIGNED_BYTE, targetTexture.image.getRaster());
			} else if (targetGraphics != null) {
				Rect clip = this.gClip;
				Utils.glReadPixels(clip.left, clip.top, clip.width(), clip.height(), targetGraphics);
			}
		} finally {
			stack.clear();
			releaseEglContext();
		}
	}

	static class Environment {
		final TextureImpl[] textures = new TextureImpl[16];
		final Light light = new Light();
		final float[] viewMatrix = new float[12];
		final float[] projMatrix = new float[16];

		int projection;
		float near;
		float[] matrices;
		int centerX;
		int centerY;
		int width;
		int height;
		int toonThreshold;
		int toonHigh;
		int toonLow;
		int attrs;
		int textureIdx;
		int texturesLen;
		TextureImpl specular;

		Environment() {}

		TextureImpl getTexture() {
			if (textureIdx < 0 || textureIdx >= texturesLen) {
				return null;
			}
			return textures[textureIdx];
		}
	}

	private static final class InstanceHolder {
		static final Render instance = new Render();
	}
}
