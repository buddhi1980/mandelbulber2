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
 * main fractal function for opencl
 */

#ifndef MANDELBULBER2_OPENCL_ENGINES_COMPUTE_FRACTAL_CL_
#define MANDELBULBER2_OPENCL_ENGINES_COMPUTE_FRACTAL_CL_

typedef struct
{
	float4 z;
	float iters;
	float distance;
	float colorIndex;
	float orbitTrapR;
	int objectId;
	int sequenceIndex;
	bool maxiter;
	float3 transformedPoint;
	bool hasTransformedPoint;
	float detailLevelMultiplier;
} formulaOut;

typedef enum
{
	calcModeNormal = 0,
	calcModeColouring = 1,
	calcModeFake_AO = 2,
	calcModeDeltaDE1 = 3,
	calcModeDeltaDE2 = 4,
	calcModeOrbitTrap = 5,
	calcModeCubeOrbitTrap = 6
} enumCalculationModeCl;

float4 DummyIteration(float4 z, __global sFractalCl *fractal, sExtendedAuxCl *aux)
{
	aux->r = -1.0f; // signal for main loop to break;
	return 0.0f;
}

formulaOut Fractal(__constant sClInConstants *consts, float3 point, sClCalcParams *calcParam,
	enumCalculationModeCl mode, __global sMaterialCl *material, int forcedFormulaIndex,
	sRenderData *renderData, int hybridSequenceIndex, float3 pointTransformed,
	bool hasTransformedPoint)
{
	// begin
	float dist = 0.0f;

	// get hybrid sequence data from renderData
	int seqIdx = (hybridSequenceIndex >= 0) ? hybridSequenceIndex : 0;
	if (seqIdx < 0 || seqIdx >= renderData->numberOfHybridSequences)
	{
		seqIdx = 0;
	}
	__global sHybridSequenceCl *seq = &renderData->hybridSequences[seqIdx];
	__global int *seqArray = (__global int *)&renderData->dynamicData[seq->sequenceArrayOffset];
	__global sHybridFractalDataCl *fractDataArray =
		(__global sHybridFractalDataCl *)&renderData->dynamicData[seq->fractDataArrayOffset];

	// the sequence table covers formulaMaxiter * 5 iterations (see sHybridSequenceCl),
	// the clamp is only a safety net; tail entries repeat the last active formula
	int seqTableLength = seq->tableLength;
	if (seqTableLength <= 0)
	{
		seqTableLength = 1;
	}

	float4 point4D = (float4){point.x, point.y, point.z, 0.0f};

	float4 z;
	z.x = point.x;
	z.y = point.y;
	z.z = point.z;

	z.w = seq->initialWAxis;

	int maxN = seq->formulaMaxiter;

	if (calcParam->normalCalculationMode && calcParam->iterThreshMode) maxN *= 5;
	if (mode == calcModeColouring) maxN *= 4;

	float initialWAxisColor = z.w;

	float4 c = z;
	int i;

	formulaOut out;
	out.maxiter = true;
	out.orbitTrapR = 0.0f;
	out.colorIndex = 0.0f;

	float colorMin = 1000.0;
	float orbitTrapTotal = 0.0f;

	// fractalIndex is the local index of the first formula in this sequence
	// - used only for defaultFractal and initialScale, not updated per iteration
	int fractalIndex = seqArray[0];
	// A table may legitimately start with the legacy 'none' marker (-1): the main loop
	// terminates the orbit on it, but the default-fractal lookup below must not read outside
	// of the sequence data (same protection as the CPU Compute() has).
	if (fractalIndex < 0 || fractalIndex >= seq->numberOfFractalsInTheSequence)
	{
		fractalIndex = 0;
	}
	// globalFractalIndex is used to index fractalsArray (global across all sequences)
	int globalFractalIndex = fractalIndex + seq->formulaBaseIndex;

	// formula init
	sExtendedAuxCl aux;

	aux.c = c;
	aux.const_c = c;
	aux.old_z = z;
	aux.pos_neg = 1.0f;
	aux.r = length(z);
	aux.DE = 1.0f;
	aux.DE0 = 0.0;
	aux.dist = 1000.0f;
	aux.pseudoKleinianDE = 1.0f;
	aux.actualScale = fractDataArray[fractalIndex].fractalParameters.mandelbox.scale;
	aux.actualScaleA = 0.0f;
	aux.color = 1.0f;
	aux.colorHybrid = 0.0f;
	aux.temp1000 = 1000.0f;

	int sequence = 0;
	int globalSequence = 0;
	__global sFractalCl *fractal;

	__global sFractalCl *defaultFractal = &renderData->fractals[globalFractalIndex];

	__global sFractalColoringCl *fractalColoring = (material) ? &material->fractalColoring : NULL;

	float4 lastZ = 0.0f;
	float4 lastLastZ = 0.0f;

#ifdef ORBIT_TRAP_LIGHTS
	// orbit trap lights initialization
	int trapMinIter = consts->params.common.fakeLightsMinIter;
	int trapMaxIter = consts->params.common.fakeLightsMaxIter;
	bool trapColor2Enabled = consts->params.common.fakeLightsColor2Enabled;
	bool trapColor3Enabled = consts->params.common.fakeLightsColor3Enabled;

#ifdef FAKE_LIGHTS_PER_MATERIAL
	// the material is given only when its own orbit trap lights are calculated
	bool materialTrap = (mode == calcModeOrbitTrap && material != NULL);
	if (materialTrap)
	{
		trapMinIter = material->fakeLights.minIter;
		trapMaxIter = material->fakeLights.maxIter;
		trapColor2Enabled = material->fakeLights.color2Enabled;
		trapColor3Enabled = material->fakeLights.color3Enabled;
	}
#endif

	int fakeLightsMinIter = trapMinIter;
	int fakeLightsMaxIter = trapMaxIter;

	if (mode == calcModeOrbitTrap)
	{
		if (calcParam->orbitTrapIndex == 0)
		{
			if (trapColor2Enabled) fakeLightsMaxIter = fakeLightsMinIter;
		}
		else if (calcParam->orbitTrapIndex == 1)
		{
			fakeLightsMinIter = trapMinIter + 1;
			fakeLightsMaxIter = max(fakeLightsMinIter, trapMaxIter);
			if (trapColor3Enabled) fakeLightsMaxIter = fakeLightsMinIter;
		}
		else if (calcParam->orbitTrapIndex == 2)
		{
			fakeLightsMinIter = trapMinIter + 2;
			fakeLightsMaxIter = max(fakeLightsMinIter, trapMaxIter);
		}
	}
#endif // ORBIT_TRAP_LIGHTS

	// loop
	for (i = 0; i < maxN; i++)
	{
#if defined(IS_HYBRID) || defined(BOOLEAN_OPERATORS)
		sequence = seqArray[min(i, seqTableLength - 1)];
		if (sequence < 0)
		{
			// old cNineFractals 'none' slot in the sequence table: terminate the orbit
			// like the DummyIteration fallback (maxiter stays true -> ray marcher
			// treats the point as a hit, identical to the old CPU and OpenCL behavior)
			float high = fractDataArray[0].bailout * 10.0f;
			z = high;
			out.distance = 10.0f;
			out.iters = 1;
			out.z = z;
			out.colorIndex = 0.0f;
			return out;
		}
		globalSequence = sequence + seq->formulaBaseIndex;
#else
		sequence = 0;
		globalSequence = seq->formulaBaseIndex;
#endif

		fractal = &renderData->fractals[globalSequence];

		aux.i = i;

		lastLastZ = lastZ;
		lastZ = z;

#ifdef BOX_FOLDING
		z = BoxFolding(z, &consts->params.common.foldings, &aux);
		aux.r = length(z);
#endif

#ifdef SPHERICAL_FOLDING
		z = SphericalFolding(z, &consts->params.common.foldings, &aux);
		aux.r = length(z);
#endif

		// temporary vector for weight function
		float4 tempZ = z;
		float tempAuxDE = aux.DE;
		float tempAuxColor = aux.color;

#ifdef ITERATION_WEIGHT
		if (fractDataArray[sequence].formulaWeight > 0)
		{
#endif

			// PLACEHOLDER_FOR_FORMULA_ITER

#ifdef ITERATION_WEIGHT
		}
#endif

		if (aux.r < 0.0f) // if was run DummyIteration
		{
			float high = fractDataArray[sequence].bailout * 10.0f;
			z = high;
			aux.r = length(z);
			out.distance = 10.0f;
			out.iters = 1;
			out.z = z;
			out.colorIndex = 0.0f;
			return out;
		}

		if (fractDataArray[sequence].addCConstant)
		{
			switch (fractal->formula)
			{
				case 64: // aboxMod1
				case 73: // amazingSurf
				{
					if (seq->juliaEnabled)
					{
						float4 juliaC =
							(float4){seq->juliaConstant.x, seq->juliaConstant.y, seq->juliaConstant.z, 0.0f}
							* (float4){seq->constantMultiplier.x, seq->constantMultiplier.y,
								seq->constantMultiplier.z, 0.0f};
						z += (float4){juliaC.y, juliaC.x, juliaC.z, juliaC.w};
					}
					else
					{
						z += (float4){aux.const_c.y, aux.const_c.x, aux.const_c.z, aux.const_c.w}
								 * (float4){seq->constantMultiplier.x, seq->constantMultiplier.y,
									 seq->constantMultiplier.z, 0.0f};
					}
					break;
				}

				default:
				{
					if (seq->juliaEnabled)
					{
						z += (float4){seq->juliaConstant.x, seq->juliaConstant.y, seq->juliaConstant.z, 0.0f}
								 * (float4){seq->constantMultiplier.x, seq->constantMultiplier.y,
									 seq->constantMultiplier.z, 0.0f};
					}
					else
					{
						z += aux.const_c
								 * (float4){seq->constantMultiplier.x, seq->constantMultiplier.y,
									 seq->constantMultiplier.z, 1.0f};
					}
				}
			}
		}

#ifdef ITERATION_WEIGHT
		if (seq->isHybrid)
		{
			float k = fractDataArray[sequence].formulaWeight;
			if (k < 1.0f)
			{
				z = SmoothCVector(tempZ, z, k);
				float kn = 1.0f - k;
				aux.DE = aux.DE * k + tempAuxDE * kn;
				aux.color = aux.color * k + tempAuxColor * kn;
			}
		}
#endif

		// calculate r

		aux.r = length(z);

		// An orbit without the C constant can shrink to zero. In single precision length() is wrong
		// below 1e-19, because the squares underflow. Then z / aux.r in the next iteration would be
		// out of range or 0 / 0, and NaN would spread to the calculated distance (issue #1051).
		// The new radius isn't too small for formulas which divide by its square. z isn't changed,
		// because the next formula can enlarge it again.
		if (aux.r < 1.1e-19f) aux.r = 1e-18f;

		// escape conditions
		if (fractDataArray[sequence].checkForBailout)
		{
			// mode normal or deltaDE center point
			if (mode == calcModeNormal || mode == calcModeDeltaDE1)
			{
				if (aux.r > fractDataArray[sequence].bailout)
				{
					out.maxiter = false;
					break;
				}

				if (fractDataArray[sequence].useAdditionalBailoutCond)
				{
					out.maxiter = false;
					if (length(z - lastZ) / aux.r < 0.1f / fractDataArray[sequence].bailout) break;
					// lastLastZ has no value of the orbit before the second iteration
					if (i > 0 && length(z - lastLastZ) / aux.r < 0.1f / fractDataArray[sequence].bailout)
						break;
				}
			}
			else if (mode == calcModeDeltaDE2)
			{
				if (i == calcParam->deltaDEMaxN) break;
			}
			else if (mode == calcModeColouring)
			{
				float len = 0.0f;
				float4 colorZ = z;
				if (!fractalColoring->color4dEnabledFalse) colorZ.w = 0.0f;
#ifdef USE_COLORING_MODES
				switch (fractalColoring->coloringAlgorithm)
				{
					case fractalColoringCl_Standard:
					{
						len = length(colorZ);
						break;
					}
					case fractalColoringCl_ZDotPoint:
					{
						len = fabs(dot((float4){point4D.x, point4D.y, point4D.z, initialWAxisColor}, colorZ));
						break;
					}
					case fractalColoringCl_Sphere:
					{
						len = fabs(length(colorZ - (float4){point4D.x, point4D.y, point4D.z, initialWAxisColor})
											 - fractalColoring->sphereRadius);
						break;
					}
					case fractalColoringCl_Cross:
					{
						len = min(min(fabs(colorZ.x), fabs(colorZ.y)), fabs(colorZ.z));
						if (fractalColoring->color4dEnabledFalse) len = min(len, fabs(colorZ.w));
						break;
					}
					case fractalColoringCl_Line:
					{
						len = fabs(dot(fractalColoring->lineDirection, colorZ));
						break;
					}
					case fractalColoringCl_None:
					{
						len = aux.r;
						break;
					}
				}
#else
				len = length(colorZ);
#endif // USE_COLORING_MODES
				if (!fractalColoring->colorPreV215False)
				{
					if (fractal->formula != 8)
					{
						if (len < colorMin) colorMin = len;
						if (aux.r > fractDataArray[sequence].bailout) break;
						if (fractDataArray[sequence].useAdditionalBailoutCond
								&& length(z - lastZ) / aux.r < 1e-15f)
							break;
					}
					else // for Mandelbox. Note in Normal Mode (abox_color) colorMin = 0, else has a value
					{
						if (fractalColoring->coloringAlgorithm == fractalColoringCl_Standard)
						{
							if (aux.r > 1e15f || length(z - lastZ) / aux.r < 1e-15f) break;
						}
						else
						{
							if (len < colorMin) colorMin = len; // colorMin for hybrid mode ??
							if (aux.r > fractDataArray[sequence].bailout || length(z - lastZ) / aux.r < 1e-15f)
								break;
						}
					}
				}
				else // pre-2.15
				{
					if (fractal->formula != 8) // if not mandelbox
					{
						if (len < colorMin) colorMin = len;
						if (aux.r > 1e15f || length(z - lastZ) / aux.r < 1e-15f) break;
					}
					else
					{
						if (aux.r > 1e15f || length(z - lastZ) / aux.r < 1e-15f) break;
					}
					// if (aux.r > 1e15f) break; // old
				}
			}
#ifdef ORBIT_TRAP_LIGHTS
			else if (mode == calcModeOrbitTrap)
			{
				float distance = 1e10f;
#ifdef FAKE_LIGHTS_PER_MATERIAL
				if (materialTrap)
				{
					float4 trapZ = (material->fakeLights.relativeCenter) ? z - aux.const_c : z;
					distance = OrbitTrapShapeDistance(trapZ, material->fakeLights.shape,
						material->fakeLights.orbitTrap, material->fakeLights.mRotRotation,
						material->fakeLights.size, material->fakeLights.lineLength,
						material->fakeLights.thickness);
				}
				else
#endif
				{
#ifdef FAKE_LIGHTS
					float4 trapZ = (consts->params.common.fakeLightsRelativeCenter) ? z - aux.const_c : z;
					distance = OrbitTrapShapeDistance(trapZ, FAKE_LIGHTS_SHAPE,
						consts->params.common.fakeLightsOrbitTrap, consts->params.common.mRotFakeLightsRotation,
						consts->params.common.fakeLightsOrbitTrapSize,
						consts->params.common.fakeLightsOrbitTrapLineLength,
						consts->params.common.fakeLightsThickness);
#endif
				}

				if (i >= fakeLightsMinIter && i <= fakeLightsMaxIter)
					orbitTrapTotal += (1.0f / (distance * distance));
				if (distance > fractDataArray[sequence].bailout)
				{
					out.orbitTrapR = orbitTrapTotal;
					break;
				}
			}
#endif // ORBIT_TRAP_LIGHTS
#ifdef FRACTALIZE_TEXTURE
			else if (mode == calcModeCubeOrbitTrap)
			{
				if (i >= material->textureFractalizeStartIteration)
				{
					float size = material->textureFractalizeCubeSize;
					float3 zz = z.xyz - (hasTransformedPoint ? pointTransformed : point);
					if (zz.x > -size && zz.x < size && zz.y > -size && zz.y < size && zz.z > -size
							&& zz.z < size)
					{
						out.colorIndex = (fabs(z.x - size) + fabs(z.y - size) + fabs(z.z - size)) * 100.0f;
						out.iters = i + 1;
						out.z = z;
						return out;
					}
				}
				if (aux.r > material->textureFractalizeCubeSize * 100.0f)
				{
					out.colorIndex = 0.0f;
					out.iters = i + 1;
					out.z = z / length(z);
					return out;
				}
			}
#endif // FRACTALIZE_TEXTURE
		}
	}

	// calculate estimated distance

	if (mode == calcModeNormal)
	{
		if (aux.DE > 0.0)
		{
			if (seq->isHybrid)
			{
#ifdef HYBRID_NODES
				if (seq->DEFunctionType == logarithmicDEFunction)
				{
					if (aux.r > 1.0f)
						dist = 0.5f * aux.r * native_log(aux.r) / fabs(aux.DE);
					else
						dist = 0.0f;
				}
				else if (seq->DEFunctionType == linearDEFunction)
				{
					dist = (aux.r - consts->params.common.linearDEOffset) / fabs(aux.DE);
				}
				else if (seq->DEFunctionType == pseudoKleinianDEFunction)
				{
					float rxy = length(z.xy);
					dist = max(rxy - aux.pseudoKleinianDE, fabs(rxy * z.z) / aux.r) / fabs(aux.DE);
				}
				else if (seq->DEFunctionType == josKleinianDEFunction)
				{
					if (fractDataArray[sequence].fractalParameters.transformCommon.spheresEnabled)
						z.y = min(
							z.y, fractDataArray[sequence].fractalParameters.transformCommon.foldingValue - z.y);
					dist = min(z.y, fractDataArray[sequence].fractalParameters.analyticDE.tweak005)
								 / max(fabs(aux.DE), fractDataArray[sequence].fractalParameters.analyticDE.offset1);
				}
				else if (seq->DEFunctionType == customDEFunction)
				{
					dist = aux.dist;
				}
				else if (seq->DEFunctionType == maxAxisDEFunction)
				{
					float4 absZ = fabs(z);
					float rd = max(absZ.x, max(absZ.y, absZ.z));
					dist = rd / fabs(aux.DE);
				}
#endif // HYBRID_NODES
			}
			else
			{
				switch (seq->DEAnalyticFunction)
				{
					case clAnalyticFunctionLogarithmic:
					{
						if (aux.r > 1.0f)
							dist = 0.5f * aux.r * native_log(aux.r) / aux.DE;
						else
							dist = 0.0f;
						break;
					}
					case clAnalyticFunctionLinear:
					{
						dist = aux.r / aux.DE;
						break;
					}
					case clAnalyticFunctionIFS:
					{
						dist = (aux.r - 2.0) / aux.DE;
						break;
					}
					case clAnalyticFunctionPseudoKleinian:
					{
						float rxy = length(z.xy);
						dist = max(rxy - aux.pseudoKleinianDE, fabs(rxy * z.z) / aux.r) / aux.DE;
						break;
					}
					case clAnalyticFunctionJosKleinian:
					{
						if (fractDataArray[sequence].fractalParameters.transformCommon.spheresEnabled)
							z.y = min(
								z.y, fractDataArray[sequence].fractalParameters.transformCommon.foldingValue - z.y);
						dist = min(z.y, fractDataArray[sequence].fractalParameters.analyticDE.tweak005)
									 / max(aux.DE, fractDataArray[sequence].fractalParameters.analyticDE.offset1);
						break;
					}
					case clAnalyticFunctionCustomDE:
					{
						dist = aux.dist;
						break;
					}
					case clAnalyticFunctionMaxAxis:
					{
						float4 absZ = fabs(z);
						float rd = max(absZ.x, max(absZ.y, absZ.z));
						dist = rd / aux.DE;
						break;
					}
					case clAnalyticFunctionNone: dist = -1.0; break;
					case clAnalyticFunctionUndefined: dist = aux.r; break;
				}
			}
		}
		else
			dist = aux.r;
	}

#ifdef USE_FRACTAL_COLORING
	else if (mode == calcModeColouring)
	{
		enumColoringFunctionCl coloringFunction = seq->coloringFunction;
		out.colorIndex = CalculateColorIndex(
			seq->isHybrid, aux.r, z, colorMin, &aux, fractalColoring, coloringFunction, defaultFractal);
	}
#endif
	else
	{
		dist = 0.0f;

		// needed for JosKleinian fractal to calculate spheres in deltaDE mode
		if (seq->DEFunctionType == josKleinianDEFunction)
		{
			if (fractDataArray[sequence].fractalParameters.transformCommon.spheresEnabled)
				z.y =
					min(z.y, fractDataArray[sequence].fractalParameters.transformCommon.foldingValue - z.y);
		}
	}

	// end
	if (dist < 0.0f) dist = 0.0f;
	out.distance = dist;
	out.iters = i + 1;
	out.z = z;

	return out;
}

#endif /* MANDELBULBER2_OPENCL_ENGINES_COMPUTE_FRACTAL_CL_ */
