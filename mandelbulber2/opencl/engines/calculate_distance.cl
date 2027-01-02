/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2017-24 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
 *                                        ,=mm=§M ]=4 yJKA"/-Nsaj  "Bw,==,,
 * This file is part of Mandelbulber.    §R.r= jw",M  Km .mM  FW ",§=ß., ,TN
 *                                     ,4R =%["w[N=7]J '"5=],""]]M,w,-; T=]M
 * Mandelbulber is free software:     §R.ß~-Q/M=,=5"v"]=Qf,'§"M= =,M.§ Rz]M"Kw
 * you can redistribute it and/or     §w "xDY.J ' -"m=====WeC=\ ""%""y=%"]"" §
 * modify it under the terms of the    "§M=M =D=4"N #"%==A%p M§ M6  R' #"=~.4M
 * GNU General Public License as        §W =, ][T"]C  §  § '§ e===~ U  !§[Z ]N
 * published by the                    4M",,Jm=,"=e~  §  §  j]]""N  BmM"py=ßM
 * Free Software Foundation,          ]§ T,M=& 'YmMMpM9MMM%=w=,,=MT]M m§;'§,
 * either version 3 of the License,    TWw [.j"5=~N[=§%=%W,T ]R,"=="Y[LFT ]N
 * or (at your option)                   TW=,-#"%=;[  =Q:["V""  ],,M.m == ]N
 * any later version.                      J§"mr"] ,=,," =="""J]= M"M"]==ß"
 *                                          §= "=C=4 §"eM "=B:m|4"]#F,§~
 * Mandelbulber is distributed in            "9w=,,]w em%wJ '"~" ,=,,ß"
 * the hope that it will be useful,                 . "K=  ,=RMMMßM"""
 * but WITHOUT ANY WARRANTY;                            .'''
 * without even the implied warranty
 * of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 * You should have received a copy of the GNU General Public License
 * along with Mandelbulber. If not, see <http://www.gnu.org/licenses/>.
 *
 * ###########################################################################
 *
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com)
 *
 * distance calculation function for opencl
 */

#ifndef MANDELBULBER2_OPENCL_ENGINES_CALCULATE_DISTANCE_CL_
#define MANDELBULBER2_OPENCL_ENGINES_CALCULATE_DISTANCE_CL_

// Set to 1 to enable debug printf output from boolean/tree processing
// WARNING: printf in OpenCL kernels is platform-dependent and slow
#define BOOLEAN_DEBUG 0

#if BOOLEAN_DEBUG
#define DEBUG_PRINT(...) printf(__VA_ARGS__)
#else
#define DEBUG_PRINT(...)
#endif

// Displacement effects (bump textures, perlin noise) must be applied independently
// of each other. They are compiled in only when the corresponding functions are
// actually available in the kernel: displacement_map.cl and the perlin noise
// shaders are loaded just for the limited and full engines, and the perlin noise
// seed buffer is not provided in distance calculation mode.
#if !defined(DISTANCE_CALCULATION_MODE) \
	&& (defined(USE_DISPLACEMENT_TEXTURE) \
			|| (defined(USE_PERLIN_NOISE) && defined(USE_PERLIN_NOISE_DISPLACEMENT)))
#define APPLY_DISPLACEMENT
#endif

// calculation of distance where ray-marching stops
float CalcDistThresh(float3 point, __constant sClInConstants *consts)
{
	float distThresh;
	if (consts->params.common.iterThreshMode)
	{
		distThresh =
			length(consts->params.camera - point) * consts->params.resolution * consts->params.fov;
	}
	else
	{
		if (consts->params.constantDEThreshold)
			distThresh = consts->params.DEThresh;
		else
			distThresh = length(consts->params.camera - point) * consts->params.resolution
									 * consts->params.fov / consts->params.detailLevel;
	}

#if defined(PERSP_EQUIRECTANGULAR)
	distThresh *= 0.5f;
#endif

#ifdef ADVANCED_QUALITY
	distThresh = clamp(distThresh, consts->params.detailSizeMin, consts->params.detailSizeMax);
#else
	distThresh = max(distThresh, 1e-6f);
#endif

	return distThresh;
}

// When the camera lies exactly on the surface, all rays would stop at the camera and the image
// would have only one color. The default minimum view distance (1e-15) should prevent this, but it
// is too small for float, so the ray leaves the camera with a step which float can represent. The
// step is 100 times the smallest distance threshold (1e-6). With a shorter one, rays at a flat angle
// to the surface would still be closer to it than the threshold.
float SkipCameraPoint(
	float distance, float3 point, float distThresh, __constant sClInConstants *consts)
{
	const float minimum = max(1e-4f, length(consts->params.camera) * 2e-5f);
	if (distance < distThresh && length(point - consts->params.camera) < 0.001f * minimum)
		return max(distance, minimum);
	return distance;
}

// calculation of "voxel" size
float CalcDelta(float3 point, __constant sClInConstants *consts)
{
	float delta;
	delta = length(consts->params.camera - point) * consts->params.resolution * consts->params.fov;

#if defined(PERSP_EQUIRECTANGULAR)
	delta *= 0.5f;
#endif

	delta = max(delta, 1e-6f);
	return delta;
}

formulaOut CalculateDistanceSimple(__constant sClInConstants *consts, float3 point,
	sClCalcParams *calcParam, sRenderData *renderData, int hybridSequenceIndex, int internalObjectId)
{
	formulaOut out;
	out.z = (float4)(0.0f, 0.0f, 0.0f, 0.0f);
	out.iters = 0;
	out.distance = 0.0f;
	out.colorIndex = 0.0f;
	out.orbitTrapR = 0.0f;
	out.maxiter = false;
	out.objectId = 0;

	int seqIdx = (hybridSequenceIndex >= 0) ? hybridSequenceIndex : 0;
	if (seqIdx < 0 || seqIdx >= renderData->numberOfHybridSequences)
	{
		seqIdx = 0;
	}
	__global sHybridSequenceCl *seq = &renderData->hybridSequences[seqIdx];

#ifdef ANALYTIC_DE
#ifdef BOOLEAN_OPERATORS
	if (seq->DEType == analyticDEType)
#endif
	{
		out = Fractal(consts, point, calcParam, calcModeNormal, NULL, internalObjectId, renderData,
			hybridSequenceIndex, point, false);
		bool maxiter = out.maxiter;

		// don't use maxiter when limits are disabled and iterThresh mode is not used
		if (!consts->params.iterThreshMode) maxiter = false;

		// never use maxiter if normal vectors are calculated
		if (calcParam->normalCalculationMode) maxiter = false;

		if (maxiter) out.distance = 0.0f;

		if (out.iters < consts->params.minN && out.distance < calcParam->detailSize)
			out.distance = calcParam->detailSize;

#ifdef INTERIOR_MODE
		if (!calcParam->normalCalculationMode)
		{
			if (out.distance < 0.5f * calcParam->detailSize || maxiter)
			{
				out.distance = calcParam->detailSize;
				out.maxiter = false;
			}
		}
		else
		{
			if (out.distance < 0.9f * calcParam->detailSize)
			{
				out.distance = calcParam->detailSize - out.distance;
				out.maxiter = false;
			}
		}
#endif

		if (consts->params.common.iterThreshMode && !calcParam->normalCalculationMode && !maxiter)
		{
			if (out.distance < calcParam->detailSize)
			{
				out.distance = calcParam->detailSize * 1.01f;
			}
		}

		if (isnan(out.distance)) out.distance = 0.0f;
		if (isinf(out.distance)) out.distance = 0.0f;
		if (out.distance < 0.0f) out.distance = 0.0f;
		if (out.distance > 5.0f) out.distance = 5.0f;
	}
#endif // ANALYTIC_DE

#ifdef DELTA_DE
#if defined(BOOLEAN_OPERATORS) && defined(ANALYTIC_DE)
	else if (seq->DEType == deltaDEType)
#elif defined(BOOLEAN_OPERATORS)
	if (seq->DEType == deltaDEType)
#endif
	{

#ifdef ADVANCED_QUALITY
		float delta =
			max(length(point) * 1.0e-6f, calcParam->detailSize * consts->params.deltaDERelativeDelta);
#else
		float delta = max(length(point) * 1.0e-6f, calcParam->detailSize * 0.1f);
#endif
		float3 dr = 0.0f;

		out = Fractal(consts, point, calcParam, calcModeDeltaDE1, NULL, internalObjectId, renderData,
			hybridSequenceIndex, point, false);
		calcParam->deltaDEMaxN = out.iters - 1;
		float r = length(out.z);
		float4 zFromIters = out.z;

		bool maxiter = out.maxiter;

// don't use maxiter when limits are disabled and iterThresh mode is not used
#ifndef LIMITS_ENABLED
		if (!consts->params.iterThreshMode) maxiter = false;
#else
		// never use maxiter if normal vectors are calculated
		if (calcParam->normalCalculationMode) maxiter = false;
#endif

		float3 deltas[6];
		deltas[0] = (float3){delta, 0.0f, 0.0f};
		deltas[1] = (float3){-delta, 0.0f, 0.0f};
		deltas[2] = (float3){0.0f, delta, 0.0f};
		deltas[3] = (float3){0.0f, -delta, 0.0f};
		deltas[4] = (float3){0.0f, 0.0f, delta};
		deltas[5] = (float3){0.0f, 0.0f, -delta};

		float rDelta[6];
		for (int i = 0; i < 6; i++)
		{
			rDelta[i] = length(Fractal(consts, point + deltas[i], calcParam, calcModeDeltaDE2, NULL,
				internalObjectId, renderData, hybridSequenceIndex, point, false)
					.z);
			if (isnan(rDelta[i]) || isinf(rDelta[i]))
			{
				rDelta[i] = 0.0f;
			}
		}
		dr.x = min(fabs(rDelta[0] - r), fabs(rDelta[1] - r)) / delta;
		dr.y = min(fabs(rDelta[2] - r), fabs(rDelta[3] - r)) / delta;
		dr.z = min(fabs(rDelta[4] - r), fabs(rDelta[5] - r)) / delta;

		float d = length(dr);

		if (isinf(r) || isinf(d) || isnan(r) || isnan(d) || d < 1e-10f)
		{
			out.distance = calcParam->detailSize;
		}
		else
		{
#ifdef DELTA_LINEAR_DE
			out.distance = 0.5f * r / d;
#elif DELTA_LOG_DE
			out.distance = 0.5f * r * native_log(r) / d;
#elif DELTA_PSEUDO_KLEINIAN_DE
			float rxy = native_sqrt(out.z.x * out.z.x + out.z.y * out.z.y);
			out.distance = max(rxy - 0.92784f, fabs(rxy * out.z.z) / r) / d;
#elif DELTA_JOS_KLEINIAN_DE
			float4 z = out.z;
			float rxy = native_sqrt(z.x * z.x + z.z * z.z);
			out.distance = (fabs(rxy * z.y) / r) / d;
			out.maxiter = false;
#elif DELTA_MAXAXIS_DE
			float4 absZ = fabs(zFromIters);
			float maxZ = max(max(absZ.x, absZ.y), absZ.z);
			float maxDr = max(max(fabs(dr.x), fabs(dr.y)), fabs(dr.z));
			out.distance = 0.5f * maxZ / maxDr;
#endif
		}

		// don't use maxiter when limits are disabled and iterThresh mode is not used
		if (!consts->params.iterThreshMode) maxiter = false;

		// never use maxiter if normal vectors are calculated
		if (calcParam->normalCalculationMode) maxiter = false;

		if (maxiter) out.distance = 0.0f;

		if (out.iters < consts->params.minN && out.distance < calcParam->detailSize)
			out.distance = calcParam->detailSize;

#ifdef INTERIOR_MODE
		if (!calcParam->normalCalculationMode)
		{
			if (out.distance < 0.5f * calcParam->detailSize || maxiter)
			{
				out.distance = calcParam->detailSize;
				out.maxiter = false;
			}
		}
		else
		{
			if (out.distance < 0.9f * calcParam->detailSize)
			{
				out.distance = calcParam->detailSize - out.distance;
				out.maxiter = false;
			}
		}
#endif

		if (consts->params.common.iterThreshMode && !calcParam->normalCalculationMode && !maxiter)
		{
			if (out.distance < calcParam->detailSize)
			{
				out.distance = calcParam->detailSize * 1.01f;
			}
		}

		if (out.distance < 0.0f) out.distance = 0.0f;
		if (out.distance > 5.0f) out.distance = 5.0f;
	}
#endif // DELTA_DE

	return out;
}

//------------------------- Tree-based distance calculation -------------------

typedef struct
{
	int level;
	int closestObjectId;
	int closestObjectSequence;
	float cumulativeDistance;
	float detailSize;
	enumNodeTypeCl nodeType;
	float3 transformedPoint;
	bool hasTransformedPoint;
	cl_int smoothCombineEnable;
	cl_float smoothCombineDistance;
	cl_float smoothCombineWeight;
	cl_int smoothCombineType;	 // 0 polynomial smin, 1 weight morph (power-3 smooth min)
	cl_float cumulativeWeight; // weights merged into this frame so far (mode 1)
} ObjectTreeStackFrameCl;

// Degree-3 (cbrt) smooth min in the root form of the morphs custom formula:
// returns the largest s >= 0 with cbrt((dP-s)/denomP) + cbrt((dC-s)/denomC) > 1.
// The denominators carry the per-object weight asymmetry (reach ratio from
// morphs.txt); 24 bisection steps match the original formula's precision.
// Compiled only when some node selects the weight morph mode (-DSMOOTH_MORPH_UNION),
// see SetDefines() in src/opencl_engine_render_fractal.cpp.
#ifdef SMOOTH_MORPH_UNION
static float smoothMorphUnion(float dP, float dC, float denomP, float denomC)
{
	if (cbrt(dP / denomP) + cbrt(dC / denomC) <= 1.0f) return 0.0f; // inside the fused body
	float low = 0.0f;
	float high = max(dP, dC);
	for (int n = 0; n < 24 && high > 0.0f; n++)
	{
		const float mid = 0.5f * (low + high);
		if (cbrt(fmax(dP - mid, 0.0f)) / cbrt(denomP) + cbrt(fmax(dC - mid, 0.0f)) / cbrt(denomC)
				> 1.0f)
			low = mid;
		else
			high = mid;
	}
	return low;
}
#endif // SMOOTH_MORPH_UNION

void mergeChildIntoParentCl(const ObjectTreeStackFrameCl *child, ObjectTreeStackFrameCl *parent,
	__global sObjectDataCl *objectsData, int numberOfObjects, float detailSize,
	bool normalCalculationMode)
{
	const float childDistance = child->cumulativeDistance;

	switch (parent->nodeType)
	{
#ifdef BOOLEAN_MUL
		case nodeTypeBooleanMul:
		{
			if (childDistance > parent->cumulativeDistance)
			{
				parent->cumulativeDistance = childDistance;
				parent->closestObjectId = child->closestObjectId;
				parent->closestObjectSequence = child->closestObjectSequence;
				parent->transformedPoint = child->transformedPoint;
				parent->hasTransformedPoint = child->hasTransformedPoint;
			}
			break;
		}
#endif // BOOLEAN_MUL

#ifdef BOOLEAN_SUB
		case nodeTypeBooleanSub:
		{
			// to preserve rendering of correct material (without noise)
			if (childDistance < parent->detailSize * 1.5 * 1.5)
			{
				parent->closestObjectId = child->closestObjectId;
				parent->closestObjectSequence = child->closestObjectSequence;
				parent->transformedPoint = child->transformedPoint;
				parent->hasTransformedPoint = child->hasTransformedPoint;
			}

			if (parent->cumulativeDistance >= 1e19f)
			{
				parent->cumulativeDistance = childDistance;
				parent->closestObjectId = child->closestObjectId;
				parent->closestObjectSequence = child->closestObjectSequence;
				parent->transformedPoint = child->transformedPoint;
				parent->hasTransformedPoint = child->hasTransformedPoint;
			}
			else if (parent->detailSize > 0.0f && childDistance < parent->detailSize * 1.5)
			{
				const float limitDist = parent->detailSize * 1.5f;

				if (childDistance < limitDist)
				{
					if (normalCalculationMode)
					{
						// During normal vector calculation a flat clamp would create a
						// constant plateau around the cutter surface, so the DE gradient
						// (and thus the normal) would be wrong. Use the sloped distance
						// instead (same as the legacy 2.34 boolean code).
						parent->cumulativeDistance = max(limitDist - childDistance, parent->cumulativeDistance);
					}
					else
					{
						// Within the smooth transition zone: clamp to limitDist.
						parent->cumulativeDistance = limitDist;
					}
					parent->closestObjectId = child->closestObjectId;
					parent->closestObjectSequence = child->closestObjectSequence;
					parent->transformedPoint = child->transformedPoint;
					parent->hasTransformedPoint = child->hasTransformedPoint;
				}
				else
				{
					const float adjustedDistance = max(limitDist - childDistance, parent->cumulativeDistance);
					parent->cumulativeDistance = (adjustedDistance < 0.0f) ? 0.0f : adjustedDistance;
					parent->closestObjectId = child->closestObjectId;
					parent->closestObjectSequence = child->closestObjectSequence;
					parent->transformedPoint = child->transformedPoint;
					parent->hasTransformedPoint = child->hasTransformedPoint;
				}
			}
			break;
		}
#endif // BOOLEAN_SUB

		case nodeTypeBooleanAdd:
		default:
		{
			const bool smoothEnabled = child->smoothCombineEnable;
			const float smoothDistance = child->smoothCombineDistance;
			const float childWeight = child->smoothCombineWeight;

#ifdef SMOOTH_MORPH_UNION
			if (smoothEnabled && child->smoothCombineType == 1)
			{
				// weight morph union (mirrors mergeChildIntoParent() on CPU):
				// zero-weight or empty objects take no part in the union
				if (childWeight <= 0.0f || childDistance >= 1e19f)
				{
					break;
				}
				const float parentDistanceBefore = parent->cumulativeDistance;
				const float parentWeight = parent->cumulativeWeight;
				if (parentDistanceBefore < 1e19f && parentWeight > 0.0f && smoothDistance > 0.0f)
				{
					const float denomP = smoothDistance * childWeight / parentWeight;
					const float denomC = smoothDistance * parentWeight / childWeight;
					parent->cumulativeDistance = smoothMorphUnion(
						fmax(parentDistanceBefore, 0.0f), fmax(childDistance, 0.0f), denomP, denomC);
				}
				else if (childDistance < parent->cumulativeDistance)
				{
					// first real child (or no blend radius): plain min
					parent->cumulativeDistance = childDistance;
				}
				// shading identity: nearest object in the weight-normalized metric
				const float cmpParent = parentDistanceBefore * childWeight;
				const float cmpChild = childDistance * fmax(parent->cumulativeWeight, 0.0f);
				if (childDistance < 1e19f && cmpChild < cmpParent)
				{
					parent->closestObjectId = child->closestObjectId;
					parent->closestObjectSequence = child->closestObjectSequence;
					parent->transformedPoint = child->transformedPoint;
					parent->hasTransformedPoint = child->hasTransformedPoint;
				}
				parent->cumulativeWeight += childWeight;
			}
			else
#endif // SMOOTH_MORPH_UNION
				if (smoothEnabled && parent->cumulativeDistance < 1e19f)
				{
					const float parentDistanceBefore = parent->cumulativeDistance;
					parent->cumulativeDistance =
						opSmoothUnion(childDistance, parent->cumulativeDistance, smoothDistance);
					if (childDistance < parentDistanceBefore)
					{
						parent->closestObjectId = child->closestObjectId;
						parent->closestObjectSequence = child->closestObjectSequence;
						parent->transformedPoint = child->transformedPoint;
						parent->hasTransformedPoint = child->hasTransformedPoint;
					}
					parent->cumulativeWeight += childWeight;
				}
				else if (childDistance < parent->cumulativeDistance)
				{
					parent->cumulativeDistance = childDistance;
					parent->closestObjectId = child->closestObjectId;
					parent->closestObjectSequence = child->closestObjectSequence;
					parent->transformedPoint = child->transformedPoint;
					parent->hasTransformedPoint = child->hasTransformedPoint;
					parent->cumulativeWeight += childWeight;
				}
				else
				{
					// non-winning child: still counts as merged mass for the morph weights
					parent->cumulativeWeight += childWeight;
				}
			break;
		}
	}
}

formulaOut CalculateDistance(__constant sClInConstants *consts, float3 point,
	sClCalcParams *calcParam, sRenderData *renderData)
{
	formulaOut out;
	out.z = (float4)(0.0f, 0.0f, 0.0f, 0.0f);
	out.iters = 0;
	out.distance = 0.0f;
	out.colorIndex = 0.0f;
	out.orbitTrapR = 0.0f;
	out.maxiter = false;
	out.objectId = 0;

	float limitBoxDist = 0.0f;
	int totalIters = 0;

#ifdef LIMITS_ENABLED
	float3 boxDistance = max(point - consts->params.limitMax, -(point - consts->params.limitMin));
	limitBoxDist = max(max(boxDistance.x, boxDistance.y), boxDistance.z);

	if (limitBoxDist > calcParam->detailSize)
	{
		out.maxiter = false;
		out.distance = limitBoxDist;
		out.iters = 0;
		return out;
	}
#endif

// Tree-based distance calculation
// MAX_TREE_LEVELS: size of the object tree traversal stack. The host sets it
// dynamically per scene via -D (cOpenClEngineRenderFractal::SetParameters,
// GetObjectTreeRequiredStackDepth). The fallback keeps the old hard-coded
// behavior when the define is not provided (e.g. standalone kernel testing).
#ifndef MAX_TREE_LEVELS
#define MAX_TREE_LEVELS 10
#endif
	ObjectTreeStackFrameCl stack[MAX_TREE_LEVELS];

	__global sNodeDataForRenderingCl *nodesData = renderData->nodesData;
	const int nodeCount = renderData->numberOfNodes;
	const int numberOfObjects = renderData->numberOfObjects;

	stack[0].cumulativeDistance = 1e20f;
	stack[0].level = 0;
	stack[0].closestObjectId = -1;
	stack[0].closestObjectSequence = -1;
	stack[0].detailSize = calcParam->detailSize;
	stack[0].nodeType = nodeTypeBooleanAdd;
	stack[0].transformedPoint = point;
	stack[0].hasTransformedPoint = false;
	stack[0].smoothCombineEnable = 0;
	stack[0].smoothCombineDistance = 0.0f;
	stack[0].smoothCombineType = 0;
	stack[0].smoothCombineWeight = 1.0f;
	stack[0].cumulativeWeight = 0.0f;

	int stackLevel = 0;
	int numberOfFractalsToSkip = 0;

	for (int i = 0; i < nodeCount; ++i)
	{
		__global sNodeDataForRenderingCl *node = &nodesData[i];
		if (node->enabled == 0)
		{
			continue;
		}
		// Light leaf nodes carry no geometry (see CPU calculate_distance.cpp);
		// their transform is baked into the light parameters before upload.
		if (node->type == nodeTypeLight)
		{
			continue;
		}
		float distance = 1e20f;
		int objectId = -1;
		int sequenceIndex = -1;
		int leafIters = 0;

		// Apply combined inverse transform (world -> local space)
		float3 pointLocal = Matrix44TransformPoint(node->worldToLocalMatrix, point);

		// Apply repeat in LOCAL space (leaf only)
		// Scale repeat by absScale so that repeat distance is in world space (independent of scale)
		const float absNodeScale = node->absScale;
		float3 repeatForLocalSpace = node->repeat / absNodeScale;
		float3 pointWithRepeat = modRepeat(pointLocal, repeatForLocalSpace);

		float3 pointTransformed = pointWithRepeat;
		const float detailMult = node->detailLevelMultiplier;
		float savedDetailSize = calcParam->detailSize;

		if (absNodeScale > 0.0f && detailMult > 0.0f)
		{
			calcParam->detailSize = savedDetailSize / absNodeScale / detailMult;
		}
		else if (absNodeScale > 0.0f)
		{
			calcParam->detailSize = savedDetailSize / absNodeScale;
		}
		else if (detailMult > 0.0f)
		{
			calcParam->detailSize = savedDetailSize / detailMult;
		}
		else
		{
			calcParam->detailSize = savedDetailSize;
		}

		if (node->level < stackLevel)
		{
			// pop stack levels
			while (stackLevel > node->level)
			{
				ObjectTreeStackFrameCl child = stack[stackLevel];
				stackLevel--;
				mergeChildIntoParentCl(&child, &stack[stackLevel], renderData->objectsData, numberOfObjects,
					stack[stackLevel].detailSize, calcParam->normalCalculationMode);
			}
		}

		switch (node->type)
		{
			case nodeTypeFractal:
			{
				if (numberOfFractalsToSkip == 0)
				{
					formulaOut nodeOut = CalculateDistanceSimple(consts, pointTransformed, calcParam,
						renderData, node->hybridSequenceIndex, node->internalObjectId);
					distance = nodeOut.distance * absNodeScale;
					objectId = node->internalObjectId;
					sequenceIndex = node->hybridSequenceIndex;
					leafIters = nodeOut.iters;
				}
				else
				{
					numberOfFractalsToSkip--;
					calcParam->detailSize = savedDetailSize;
					continue;
				}
#ifdef APPLY_DISPLACEMENT
				if (objectId >= 0)
				{
#ifdef FRACTALIZE_TEXTURE
					float reduceDisplacement = 1.0f;
					float3 pointForDisplacement = FractalizeTexture(
						point, consts, calcParam, renderData, objectId, sequenceIndex, &reduceDisplacement);
#else
#ifdef USE_DISPLACEMENT_TEXTURE
					const float reduceDisplacement = 1.0f;
#endif
					const float3 pointForDisplacement = point;
#endif
#ifdef USE_DISPLACEMENT_TEXTURE
					distance = DisplacementMap(
						distance, pointForDisplacement, objectId, renderData, reduceDisplacement);
#endif
#if defined(USE_PERLIN_NOISE) && defined(USE_PERLIN_NOISE_DISPLACEMENT)
					distance = PerlinNoiseDisplacement(distance, pointForDisplacement, renderData, objectId);
#endif
				}
#endif
				break;
			}
			case nodeTypePrimitive:
			{
#ifdef USE_PRIMITIVES
				int primIdx = node->primitiveIdx;
				if (primIdx >= 0 && primIdx < renderData->numberOfPrimitives)
				{
					__global sPrimitiveCl *primitive = &renderData->primitives[primIdx];
					distance = PrimitiveDistanceByType(primitive, pointTransformed, 1e20f);
					distance *= absNodeScale;
					objectId = node->internalObjectId;
				}
#endif
#ifdef APPLY_DISPLACEMENT
				if (objectId >= 0)
				{
#ifdef USE_DISPLACEMENT_TEXTURE
					distance = DisplacementMap(distance, point, objectId, renderData, 1.0f);
#endif
#if defined(USE_PERLIN_NOISE) && defined(USE_PERLIN_NOISE_DISPLACEMENT)
					distance = PerlinNoiseDisplacement(distance, point, renderData, objectId);
#endif
				}
#endif
				break;
			}
			case nodeTypeHybrid:
			{
#ifdef HYBRID_NODES
				formulaOut nodeOut = CalculateDistanceSimple(consts, pointTransformed, calcParam,
					renderData, node->hybridSequenceIndex, node->internalObjectId);
				distance = nodeOut.distance * absNodeScale;
				objectId = node->internalObjectId;
				sequenceIndex = node->hybridSequenceIndex;
				leafIters = nodeOut.iters;
				// skip next fractals because they are part of this hybrid sequence
				numberOfFractalsToSkip =
					renderData->hybridSequences[node->hybridSequenceIndex].numberOfFractalsInTheSequence;
#ifdef APPLY_DISPLACEMENT
				if (objectId >= 0)
				{
#ifdef FRACTALIZE_TEXTURE
					float reduceDisplacement = 1.0f;
					float3 pointForDisplacement = FractalizeTexture(
						point, consts, calcParam, renderData, objectId, sequenceIndex, &reduceDisplacement);
#else
#ifdef USE_DISPLACEMENT_TEXTURE
					const float reduceDisplacement = 1.0f;
#endif
					const float3 pointForDisplacement = point;
#endif
#ifdef USE_DISPLACEMENT_TEXTURE
					distance = DisplacementMap(
						distance, pointForDisplacement, objectId, renderData, reduceDisplacement);
#endif
#if defined(USE_PERLIN_NOISE) && defined(USE_PERLIN_NOISE_DISPLACEMENT)
					distance = PerlinNoiseDisplacement(distance, pointForDisplacement, renderData, objectId);
#endif
				}
#endif // APPLY_DISPLACEMENT
#endif // HYBRID_NODES
				break;
			}
			case nodeTypeBooleanAdd:
			case nodeTypeBooleanMul:
			case nodeTypeBooleanSub:
			{
#ifdef BOOLEAN_OPERATORS
				stackLevel++;
				if (stackLevel < MAX_TREE_LEVELS)
				{
					stack[stackLevel].cumulativeDistance =
						(node->type == nodeTypeBooleanMul) ? -1e20f : 1e20f;
					stack[stackLevel].level = node->level;
					stack[stackLevel].nodeType = node->type;
					stack[stackLevel].closestObjectId = -1;
					stack[stackLevel].closestObjectSequence = -1;
					stack[stackLevel].detailSize = calcParam->detailSize;
					stack[stackLevel].transformedPoint = point;
					stack[stackLevel].hasTransformedPoint = false;
					stack[stackLevel].smoothCombineEnable = node->smooth_de_combine_enable;
					stack[stackLevel].smoothCombineDistance = node->smooth_de_combine_distance;
					stack[stackLevel].smoothCombineType = node->smooth_de_combine_type;
					stack[stackLevel].smoothCombineWeight = node->smooth_de_combine_weight;
					stack[stackLevel].cumulativeWeight = 0.0f;
				}
				calcParam->detailSize = savedDetailSize;
#endif // BOOLEAN_OPERATORS
				continue;
			}
			default: break;
		}

		calcParam->detailSize = savedDetailSize;

		ObjectTreeStackFrameCl leaf;
		leaf.cumulativeDistance = distance;
		leaf.closestObjectId = objectId;

		leaf.closestObjectSequence = sequenceIndex;
		leaf.detailSize = savedDetailSize / absNodeScale;
		leaf.transformedPoint = pointTransformed;
		leaf.hasTransformedPoint = (objectId >= 0);
		leaf.smoothCombineEnable = node->smooth_de_combine_enable;
		leaf.smoothCombineDistance = node->smooth_de_combine_distance;
		leaf.smoothCombineType = node->smooth_de_combine_type;
		leaf.smoothCombineWeight = node->smooth_de_combine_weight;
		leaf.cumulativeWeight = 0.0f;
		mergeChildIntoParentCl(&leaf, &stack[stackLevel], renderData->objectsData, numberOfObjects,
			stack[stackLevel].detailSize, calcParam->normalCalculationMode);
		totalIters += leafIters;
	}

#ifdef BOOLEAN_OPERATORS
	// final node summation - pop remaining stack levels
	while (stackLevel > 0)
	{
		ObjectTreeStackFrameCl child = stack[stackLevel];
		stackLevel--;
		mergeChildIntoParentCl(&child, &stack[stackLevel], renderData->objectsData, numberOfObjects,
			stack[stackLevel].detailSize, calcParam->normalCalculationMode);
	}
#endif

	out.distance = stack[0].cumulativeDistance;
	out.objectId = stack[0].closestObjectId;
	out.iters = totalIters;

	// Safety fallback: if no object was found during distance calculation,
	// default to object 0 to prevent out-of-bounds access in shaders.
	// This can happen when the point is far from all fractals or in empty space.
	if (out.objectId < 0)
	{
		out.objectId = 0;
	}

#ifdef LIMITS_ENABLED
	if (limitBoxDist < calcParam->detailSize)
	{
		out.distance = max(out.distance, limitBoxDist);
	}
#endif

	float distFromCamera = length(point - consts->params.camera);
	float distanceLimitMin = consts->params.viewDistanceMin - distFromCamera;
	out.distance = max(out.distance, distanceLimitMin);

	if (distanceLimitMin > calcParam->detailSize)
	{
		out.maxiter = false;
		out.iters = 0;
		totalIters = 0;
	}

	out.transformedPoint = stack[0].transformedPoint;
	out.hasTransformedPoint = stack[0].hasTransformedPoint;
	out.sequenceIndex = stack[0].closestObjectSequence;

	// When no leaf was resolved at this point (all nodes disabled, a hybrid without a
	// sequence, or the point outside of every object), objectId above is only clamped to 0
	// so the shaders can index objectsData safely. The rest of the identification has to
	// describe the same "no object" state, otherwise a real objectId would be paired with a
	// sequence index that does not belong to it (mirrors the CPU traversal).
	if (stack[0].closestObjectId < 0)
	{
		out.sequenceIndex = -1;
		out.hasTransformedPoint = false;
		out.transformedPoint = point;
	}

	out.detailLevelMultiplier = 1.0f;
	if (stack[0].closestObjectId >= 0 && stack[0].closestObjectId < numberOfObjects)
	{
		out.detailLevelMultiplier =
			renderData->objectsData[stack[0].closestObjectId].detailLevelMultiplier;
	}

	return out;
}

#endif // MANDELBULBER2_OPENCL_ENGINES_CALCULATE_DISTANCE_CL_
