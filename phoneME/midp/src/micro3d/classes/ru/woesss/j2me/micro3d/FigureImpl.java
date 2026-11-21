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

import pm.micro3d.Log;
import pm.micro3d.SparseIntArray;

import java.io.IOException;
import pm.micro3d.ByteBuffer;
import pm.micro3d.FloatBuffer;
import pm.micro3d.Arrays;
import java.util.Stack;

import pm.micro3d.Resources;

public class FigureImpl {
	final Stack stack = new Stack();
	Model model;
	private int pattern;

	public FigureImpl(byte[] b) {
		if (b == null) {
			throw new NullPointerException();
		}
		try {
			init(b, 0, b.length);
		} catch (Exception e) {
			Log.e(Utils.TAG, "Error loading data", e);
			throw new RuntimeException(e.toString());
		}
	}

	public FigureImpl(byte[] b, int offset, int length) throws IOException {
		if (b == null) {
			throw new NullPointerException();
		}
		if (offset < 0 || offset + length > b.length) {
			throw new ArrayIndexOutOfBoundsException();
		}
		try {
			init(b, offset, length);
		} catch (Exception e) {
			Log.e(Utils.TAG, "Error loading data", e);
			throw new IOException(e.toString());
		}
	}

	public FigureImpl(String name) throws IOException {
		byte[] bytes = Resources.bytes(name);
		if (bytes == null) {
			throw new IOException("Error reading resource: " + name);
		}
		try {
			init(bytes, 0, bytes.length);
		} catch (Exception e) {
			Log.e(Utils.TAG, "Error loading data from [" + name + "]", e);
			throw new RuntimeException(e.toString());
		}
	}

	private synchronized void init(byte[] bytes, int offset, int length) throws IOException {
		model = Loader.loadMbacData(bytes, offset, length);
		Utils.transform(model.originalVertices, model.vertices,
				model.originalNormals, model.normals, model.bones, null);
		sortPolygons();
		fillTexCoordBuffer();
	}

	private void sortPolygons() {
		Model.Polygon[] polygonsT = model.polygonsT;
		PolygonSort.sort(polygonsT, true);
		int[][][] subMeshesLengthsT = model.subMeshesLengthsT;
		int[] indexArray = model.indices;
		int pos = 0;
		for (int pmIndex1=0;pmIndex1<polygonsT.length;pmIndex1++){ Model.Polygon p = polygonsT[pmIndex1];
			int[] indices = p.indices; if(p.blendMode!=0)model.hasBlendedPolygons=true;
			int length = indices.length;
			subMeshesLengthsT[p.blendMode >> 1][p.face][p.doubleFace] += length;
			System.arraycopy(indices, 0, indexArray, pos, length);
			pos += length;
		}

		Model.Polygon[] polygonsC = model.polygonsC;
		PolygonSort.sort(polygonsC, false);
		int[][] subMeshesLengthsC = model.subMeshesLengthsC;
		for (int pmIndex2=0;pmIndex2<polygonsC.length;pmIndex2++){ Model.Polygon p = polygonsC[pmIndex2];
			int[] indices = p.indices; if(p.blendMode!=0)model.hasBlendedPolygons=true;
			int length = indices.length;
			subMeshesLengthsC[p.blendMode >> 1][p.doubleFace] += length;
			System.arraycopy(indices, 0, indexArray, pos, length);
			pos += length;
		}
	}

	private void fillTexCoordBuffer() {
		ByteBuffer buffer = model.texCoordArray;
		buffer.rewind();
		for (int pmIndex3=0;pmIndex3<model.polygonsT.length;pmIndex3++){ Model.Polygon poly = model.polygonsT[pmIndex3];
			buffer.put(poly.texCoords);
			poly.texCoords = null;
		}
		for (int pmIndex4=0;pmIndex4<model.polygonsC.length;pmIndex4++){ Model.Polygon poly = model.polygonsC[pmIndex4];
			buffer.put(poly.texCoords);
			poly.texCoords = null;
		}
		buffer.rewind();
	}

	public final void dispose() {
		model = null;
	}

	public synchronized final void setPosture(ActTableImpl actTable, int action, int frame) {
		if (action < 0 || action >= actTable.getNumActions()) {
			throw new IllegalArgumentException();
		}
		Action act = actTable.actions[action];
		final SparseIntArray dynamic = act.dynamic;
		if (dynamic != null) {
			int iFrame = frame < 0 ? 0 : frame >> 16;
			for (int i = dynamic.size() - 1; i >= 0; i--) {
				if (dynamic.keyAt(i) <= iFrame) {
					pattern = dynamic.valueAt(i);
					applyPattern();
					break;
				}
			}
		}
		//noinspection ManualMinMaxCalculation
		applyBoneAction(act, frame < 0 ? 0 : frame);
	}

	private void applyBoneAction(Action act, int frame) {
		Action.Bone[] actionBones = act.boneActions;
		if (actionBones.length == 0) return;
		synchronized (act.matrices) {
			for (int pmIndex5=0;pmIndex5<actionBones.length;pmIndex5++){ final Action.Bone actionBone = actionBones[pmIndex5];
				actionBone.setFrame(frame);
			}
			Utils.transform(model.originalVertices, model.vertices,
					model.originalNormals, model.normals, model.bones, act.matrices);
		}
	}

	private void applyPattern() {
		int[] indexArray = model.indices;
		int pos = 0;
		int invalid = model.vertices.capacity() / 3 - 1;
		for (int pmIndex6=0;pmIndex6<model.polygonsT.length;pmIndex6++){ Model.Polygon p = model.polygonsT[pmIndex6];
			int[] indices = p.indices;
			int length = indices.length;
			int pp = p.pattern;
			if ((pp & pattern) == pp) {
				for (int i = 0; i < length; i++) {
					indexArray[pos++] = indices[i];
				}
			} else {
				while (length > 0) {
					indexArray[pos++] = invalid;
					length--;
				}
			}
		}

		for (int pmIndex7=0;pmIndex7<model.polygonsC.length;pmIndex7++){ Model.Polygon p = model.polygonsC[pmIndex7];
			int[] indices = p.indices;
			int length = indices.length;
			int pp = p.pattern;
			if ((pp & pattern) == pp) {
				for (int i = 0; i < length; i++) {
					indexArray[pos++] = indices[i];
				}
			} else {
				while (length > 0) {
					indexArray[pos++] = invalid;
					length--;
				}
			}
		}
	}

	public final int getNumPattern() {
		return model.numPatterns;
	}

	public synchronized final void setPattern(int idx) {
		pattern = idx;
		applyPattern();
	}

	synchronized void prepareBuffers() {
		if (model.vertexArray == null) {
			model.vertexArray = BufferUtils.createFloatBuffer(model.vertexArrayCapacity);
		}
		Utils.fillBuffer(model.vertexArray, model.vertices, model.indices);

		if (model.originalNormals == null) {
			return;
		}
		if (model.normalsArray == null) {
			model.normalsArray = BufferUtils.createFloatBuffer(model.vertexArrayCapacity);
		}
		Utils.fillBuffer(model.normalsArray, model.normals, model.indices);
	}

	public synchronized void setPosture(ActTableImpl actTable, int action, int frame, int pattern) {
		if (action < 0 || action >= actTable.getNumActions()) {
			throw new IllegalArgumentException();
		}
		this.pattern = pattern;
		applyPattern();
		//noinspection ManualMinMaxCalculation
		applyBoneAction(actTable.actions[action], frame < 0 ? 0 : frame);
	}

	synchronized void fillBuffers(FloatBuffer vertices, FloatBuffer normals) {
		Utils.fillBuffer(vertices, model.vertices, model.indices);
		if (normals != null) {
			Utils.fillBuffer(normals, model.normals, model.indices);
		}
	}
}
