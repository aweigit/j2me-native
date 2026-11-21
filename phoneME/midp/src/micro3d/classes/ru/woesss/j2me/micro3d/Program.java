/*
 * Copyright 2022 Yury Kharchenko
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

import pm.micro3d.Log;

import com.mascotcapsule.micro3d.v3.Graphics3D;

import pm.micro3d.ByteBuffer;

import pm.micro3d.Shaders;

abstract class Program {
	static Tex tex;
	static Color color;
	static Simple simple;
	static Sprite sprite;
	private static boolean isCreated;

	protected final int id;
	protected int uAmbIntensity;
	protected int uDirIntensity;
	protected int uLightDir;
	protected int uMatrix;
	protected int uNormalMatrix;
	int aPosition;
	int aNormal;
	int aColorData;
	int aMaterial;

	Program(String vertexShader, String fragmentShader) {
		id = createProgram(vertexShader, fragmentShader);
		getLocations();
		Render.checkGlError("getLocations");
	}

	static void create() {
		if (isCreated) return;
		tex = new Tex();
		color = new Color();
		simple = new Simple();
		sprite = new Sprite();
		GLES20.glReleaseShaderCompiler();
        isCreated=true;
	}

	private int createProgram(String vertexShader, String fragmentShader) {
		String vertexShaderCode = Shaders.get(vertexShader);
		String fragmentShaderCode = Shaders.get(fragmentShader);

		int vertexId = loadShader(GLES20.GL_VERTEX_SHADER, vertexShaderCode);
		int fragmentId = loadShader(GLES20.GL_FRAGMENT_SHADER, fragmentShaderCode);

		int program = GLES20.glCreateProgram();             // create empty OpenGL Program
		GLES20.glAttachShader(program, vertexId);   // add the vertex shader to program
		GLES20.glAttachShader(program, fragmentId); // add the fragment shader to program

		GLES20.glLinkProgram(program);                  // create OpenGL program executables
		int[] status = new int[1];
		GLES20.glGetProgramiv(program, GLES20.GL_LINK_STATUS, status, 0);
		if (status[0] == 0) {
			String s = GLES20.glGetProgramInfoLog(program);
			Log.e(Utils.TAG, "createProgram: " + s);
		}
		GLES20.glDeleteShader(vertexId);
		GLES20.glDeleteShader(fragmentId);
		Render.checkGlError("GLES20.glLinkProgram");
		return program;
	}

	/**
	 * Utility method for compiling a OpenGL shader.
	 *
	 * <p><strong>Note:</strong> When developing shaders, use the checkGlError()
	 * method to debug shader coding errors.</p>
	 *
	 *  type       - Vertex or fragment shader type.
	 *  shaderCode - String containing the shader code.
	 *  - Returns an id for the shader.
	 */
	protected int loadShader(int type, String shaderCode) {

		// create a vertex shader type (GLES20.GL_VERTEX_SHADER)
		// or a fragment shader type (GLES20.GL_FRAGMENT_SHADER)
		int shader = GLES20.glCreateShader(type);

		// add the source code to the shader and compile it
		GLES20.glShaderSource(shader, shaderCode);
		GLES20.glCompileShader(shader);
		int[] status = new int[1];
		GLES20.glGetShaderiv(shader, GLES20.GL_COMPILE_STATUS, status, 0);
		if (status[0] == 0) {
			String s = GLES20.glGetShaderInfoLog(shader);
			Log.e(Utils.TAG, "loadShader: " + s);
		}
		Render.checkGlError("GLES20.glCompileShader");
		return shader;
	}

	void use() {
		GLES20.glUseProgram(id);
	}

	protected abstract void getLocations();

	static void release() {
		if (!isCreated) return;
		tex.delete();
		color.delete();
		simple.delete();
		sprite.delete();
		isCreated = false;
	}

	void delete() {
		GLES20.glDeleteProgram(id);
		Render.checkGlError("program delete");
	}

	void setLight(Light light) {
		if (light == null) {
			GLES20.glUniform1f(uAmbIntensity, -1.0f);
			return;
		}
		GLES20.glUniform1f(uAmbIntensity, MathUtil.clamp(light.ambIntensity, 0, 4096) * MathUtil.TO_FLOAT);
		GLES20.glUniform1f(uDirIntensity, MathUtil.clamp(light.dirIntensity, 0, 16384) * MathUtil.TO_FLOAT);
		float x = light.x;
		float y = light.y;
		float z = light.z;
		float rlf = -1.0f / (float) Math.sqrt(x * x + y * y + z * z);
		GLES20.glUniform3f(uLightDir, x * rlf, y * rlf, z * rlf);
	}

	static final class Color extends Program {
		private static final String VERTEX = "shaders/color.vsh";
		private static final String FRAGMENT = "shaders/color.fsh";
		int uSphereSize;
		int uToonThreshold;
		int uToonHigh;
		int uToonLow;

		Color() {
			super(VERTEX, FRAGMENT);
		}

		
		protected void getLocations() {
			aPosition = GLES20.glGetAttribLocation(id, "aPosition");
			aNormal = GLES20.glGetAttribLocation(id, "aNormal");
			aColorData = GLES20.glGetAttribLocation(id, "aColorData");
			aMaterial = GLES20.glGetAttribLocation(id, "aMaterial");
			uMatrix = GLES20.glGetUniformLocation(id, "uMatrix");
			uNormalMatrix = GLES20.glGetUniformLocation(id, "uNormalMatrix");
			uAmbIntensity = GLES20.glGetUniformLocation(id, "uAmbIntensity");
			uDirIntensity = GLES20.glGetUniformLocation(id, "uDirIntensity");
			uLightDir = GLES20.glGetUniformLocation(id, "uLightDir");
			uSphereSize = GLES20.glGetUniformLocation(id, "uSphereSize");
			uToonThreshold = GLES20.glGetUniformLocation(id, "uToonThreshold");
			uToonHigh = GLES20.glGetUniformLocation(id, "uToonHigh");
			uToonLow = GLES20.glGetUniformLocation(id, "uToonLow");
			use();
			GLES20.glUniform1i(GLES20.glGetUniformLocation(id, "uSphereUnit"), 2);
		}

		void setColor(ByteBuffer rgb) {
			rgb.rewind();
			float r = (rgb.get() & 0xff) / 255.0f;
			float g = (rgb.get() & 0xff) / 255.0f;
			float b = (rgb.get() & 0xff) / 255.0f;
			GLES20.glVertexAttrib3f(aColorData, r, g, b);
		}

		void setToonShading(int attrs, int threshold, int high, int low) {
			if ((attrs & Graphics3D.ENV_ATTR_TOON_SHADING) != 0) {
				GLES20.glUniform1f(uToonThreshold, threshold / 255.0f);
				GLES20.glUniform1f(uToonHigh, high / 255.0f);
				GLES20.glUniform1f(uToonLow, low / 255.0f);
			} else {
				GLES20.glUniform1f(uToonThreshold, -1.0f);
			}
		}

		void bindMatrices(float[] mvp, float[] mv) {
			GLES20.glUniformMatrix4fv(uMatrix, 1, false, mvp, 0);
			GLES20.glUniformMatrix3fv(uNormalMatrix, 1, false, mv, 0);
		}

		void setSphere(TextureImpl sphere) {
			if (sphere != null) {
				int id = sphere.getId();
				GLES20.glActiveTexture(GLES20.GL_TEXTURE2);
				GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, id);
				GLES20.glUniform2f(uSphereSize, sphere.getWidth(), sphere.getHeight());
			} else {
				GLES20.glUniform2f(uSphereSize, -1, -1);
			}
		}
	}

	static final class Simple extends Program {
		private static final String VERTEX = "shaders/simple.vsh";
		private static final String FRAGMENT = "shaders/simple.fsh";
		int aTexture;

		Simple() {
			super(VERTEX, FRAGMENT);
		}

		protected void getLocations() {
			aPosition = GLES20.glGetAttribLocation(id, "a_position");
			aTexture = GLES20.glGetAttribLocation(id, "a_texcoord0");
			use();
			GLES20.glUniform1i(GLES20.glGetUniformLocation(id, "sampler0"), 1);
		}
	}

	static final class Tex extends Program {
		private static final String VERTEX = "shaders/tex.vsh";
		private static final String FRAGMENT = "shaders/tex.fsh";
		int uTexSize;
		int uSphereSize;
		int uToonThreshold;
		int uToonHigh;
		int uToonLow;

		Tex() {
			super(VERTEX, FRAGMENT);
		}

		
		protected int loadShader(int type, String shaderCode) {
			if (pm.micro3d.Resources.flag("micro3d.v3.texture.filter")) {
				shaderCode = "#define FILTER\n" + shaderCode;
			}
			return super.loadShader(type, shaderCode);
		}

		protected void getLocations() {
			aPosition = GLES20.glGetAttribLocation(id, "aPosition");
			aNormal = GLES20.glGetAttribLocation(id, "aNormal");
			aColorData = GLES20.glGetAttribLocation(id, "aColorData");
			aMaterial = GLES20.glGetAttribLocation(id, "aMaterial");
			uTexSize = GLES20.glGetUniformLocation(id, "uTexSize");
			uSphereSize = GLES20.glGetUniformLocation(id, "uSphereSize");
			uMatrix = GLES20.glGetUniformLocation(id, "uMatrix");
			uNormalMatrix = GLES20.glGetUniformLocation(id, "uNormalMatrix");
			uAmbIntensity = GLES20.glGetUniformLocation(id, "uAmbIntensity");
			uDirIntensity = GLES20.glGetUniformLocation(id, "uDirIntensity");
			uLightDir = GLES20.glGetUniformLocation(id, "uLightDir");
			uToonThreshold = GLES20.glGetUniformLocation(id, "uToonThreshold");
			uToonHigh = GLES20.glGetUniformLocation(id, "uToonHigh");
			uToonLow = GLES20.glGetUniformLocation(id, "uToonLow");
			use();
			GLES20.glUniform1i(GLES20.glGetUniformLocation(id, "uTextureUnit"), 0);
			GLES20.glUniform1i(GLES20.glGetUniformLocation(id, "uSphereUnit"), 2);
		}

		void setTex(TextureImpl tex) {
			if (tex != null) {
				int id = tex.getId();
				GLES20.glActiveTexture(GLES20.GL_TEXTURE0);
				GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, id);
				GLES20.glUniform2f(uTexSize, tex.getWidth(), tex.getHeight());
			} else {
				GLES20.glUniform2f(uTexSize, 256, 256);
				GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, 0);
			}
		}

		void setToonShading(int attrs, int threshold, int high, int low) {
			if ((attrs & Graphics3D.ENV_ATTR_TOON_SHADING) != 0) {
				GLES20.glUniform1f(uToonThreshold, threshold / 255.0f);
				GLES20.glUniform1f(uToonHigh, high / 255.0f);
				GLES20.glUniform1f(uToonLow, low / 255.0f);
			} else {
				GLES20.glUniform1f(uToonThreshold, -1.0f);
			}
		}

		void bindMatrices(float[] mvp, float[] mv) {
			GLES20.glUniformMatrix4fv(uMatrix, 1, false, mvp, 0);
			GLES20.glUniformMatrix3fv(uNormalMatrix, 1, false, mv, 0);
		}

		void setSphere(TextureImpl sphere) {
			if (sphere != null) {
				int id = sphere.getId();
				GLES20.glActiveTexture(GLES20.GL_TEXTURE2);
				GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, id);
				GLES20.glUniform2f(uSphereSize, sphere.getWidth(), sphere.getHeight());
			} else {
				GLES20.glUniform2f(uSphereSize, -1, -1);
			}
		}
	}

	static class Sprite extends Program {
		private static final String VERTEX = "shaders/sprite.vsh";
		private static final String FRAGMENT = "shaders/sprite.fsh";
		int uTexSize;
		int uIsTransparency;

		Sprite() {
			super(VERTEX, FRAGMENT);
		}

		
		protected int loadShader(int type, String shaderCode) {
			if (pm.micro3d.Resources.flag("micro3d.v3.texture.filter")) {
				shaderCode = "#define FILTER\n" + shaderCode;
			}
			return super.loadShader(type, shaderCode);
		}

		protected void getLocations() {
			aPosition = GLES20.glGetAttribLocation(id, "aPosition");
			aColorData = GLES20.glGetAttribLocation(id, "aColorData");
			uTexSize = GLES20.glGetUniformLocation(id, "uTexSize");
			uIsTransparency = GLES20.glGetUniformLocation(id, "uIsTransparency");
			use();
			GLES20.glUniform1i(GLES20.glGetUniformLocation(id, "uTextureUnit"), 0);
		}

		void setTexture(TextureImpl texture) {
			int id = texture.getId();
			GLES20.glActiveTexture(GLES20.GL_TEXTURE0);
			GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, id);
			GLES20.glUniform2f(uTexSize, texture.getWidth(), texture.getHeight());
		}
	}
}
