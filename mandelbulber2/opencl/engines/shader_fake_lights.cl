/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2018-24 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * calculation light sources based on fractal orbit traps
 */

#ifdef ORBIT_TRAP_LIGHTS
float3 FakeLightsShader(__constant sClInConstants *consts, sShaderInputDataCl *input,
	sClCalcParams *calcParams, float3 surfaceColor, sClGradientsCollection *gradients,
	float3 *specularOut, sRenderData *renderData)
{
	float3 fakeLights = 0.0f;

	*specularOut = 0.0f; // TODO to check why in CPU code it's zero

	bool color2Enabled = consts->params.common.fakeLightsColor2Enabled;
	bool color3Enabled = consts->params.common.fakeLightsColor3Enabled;
	float intensity = consts->params.fakeLightsIntensity;
	float3 color1 = consts->params.fakeLightsColor;
	float3 color2 = consts->params.fakeLightsColor2;
	float3 color3 = consts->params.fakeLightsColor3;
	__global sMaterialCl *trapMaterial = NULL;
	int sequenceIndex = 0;

#ifdef FAKE_LIGHTS_PER_MATERIAL
	// a material can have its own orbit trap lights, they are used instead of the common ones
	// and follow only the fractal which was hit
	if (input->material->fakeLights.enabled)
	{
		// a primitive has no orbit
		if (input->sequenceIndex < 0 || input->sequenceIndex >= renderData->numberOfHybridSequences)
			return fakeLights;

		trapMaterial = input->material;
		sequenceIndex = input->sequenceIndex;
		color2Enabled = trapMaterial->fakeLights.color2Enabled;
		color3Enabled = trapMaterial->fakeLights.color3Enabled;
		intensity = trapMaterial->fakeLights.intensity;
		color1 = trapMaterial->fakeLights.color;
		color2 = trapMaterial->fakeLights.color2;
		color3 = trapMaterial->fakeLights.color3;
	}
#ifndef FAKE_LIGHTS
	else
	{
		return fakeLights;
	}
#endif
#endif

	int fakeLightMaxLoop = 1;
	if (color2Enabled) fakeLightMaxLoop = 2;
	if (color3Enabled) fakeLightMaxLoop = 3;

	// The orbit trap is evaluated in the object local space (the space in which the
	// distance calculation iterates the fractal orbit). Using the world space point
	// makes the light ignore the object tree transform: the light stays in place when
	// the object is moved or rotated and only the primary copy of a repeated object
	// gets lit.
	float3 lightPoint = GetFractalPoint(input);

	// Finite differences for the light normal are taken along the local axes, so the
	// shading normal has to be rotated into the same space (same convention as texture
	// mapping). The step is also converted to local units by the object scale.
	float delta = input->distThresh * consts->params.smoothness;
	float3 shadingNormal = input->normal;
	if (input->hasTransformedPoint && input->objectId >= 0
			&& input->objectId < renderData->numberOfObjects)
	{
		__global sObjectDataCl *objectData = &renderData->objectsData[input->objectId];
		if (objectData->absScale > 0.0f) delta /= objectData->absScale;
		shadingNormal = Matrix33MulFloat3(TransposeMatrix(objectData->rotationMatrix), input->normal);
	}

	for (int fakeLightLoop = 0; fakeLightLoop < fakeLightMaxLoop; fakeLightLoop++)
	{
		calcParams->orbitTrapIndex = fakeLightLoop;
		formulaOut outF;
		outF = Fractal(consts, lightPoint, calcParams, calcModeOrbitTrap, trapMaterial, -1, renderData,
			sequenceIndex, input->transformedPoint, input->hasTransformedPoint);
		float rr = outF.orbitTrapR;
		float r = 1.0f / (rr + 1e-20f);

		float fakeLight = intensity / r;

		float3 out;
		calcParams->distThresh = input->distThresh;
		calcParams->detailSize = input->delta;

		outF = Fractal(consts, lightPoint + (float3){delta, 0.0f, 0.0f}, calcParams, calcModeOrbitTrap,
			trapMaterial, -1, renderData, sequenceIndex, input->transformedPoint,
			input->hasTransformedPoint);
		float rx = 1.0f / (outF.orbitTrapR + 1e-30f);

		outF = Fractal(consts, lightPoint + (float3){0.0f, delta, 0.0f}, calcParams, calcModeOrbitTrap,
			trapMaterial, -1, renderData, sequenceIndex, input->transformedPoint,
			input->hasTransformedPoint);
		float ry = 1.0f / (outF.orbitTrapR + 1e-30f);

		outF = Fractal(consts, lightPoint + (float3){0.0f, 0.0f, delta}, calcParams, calcModeOrbitTrap,
			trapMaterial, -1, renderData, sequenceIndex, input->transformedPoint,
			input->hasTransformedPoint);
		float rz = 1.0f / (outF.orbitTrapR + 1e-30f);

		float3 fakeLightNormal;
		fakeLightNormal.x = r - rx;
		fakeLightNormal.y = r - ry;
		fakeLightNormal.z = r - rz;

		fakeLightNormal = normalize(fakeLightNormal);

		float fakeLight2 = fakeLight * dot(shadingNormal, fakeLightNormal);
		if (fakeLight2 < 0.0f) fakeLight2 = 0.0f;

		float3 color = (fakeLightLoop == 0) ? color1 : ((fakeLightLoop == 1) ? color2 : color3);

		fakeLights += fakeLight2 * color;

		//	float3 fakeSpec =
		//		SpecularHighlightCombined(input, calcParams, fakeLightNormal, surfaceColor, gradients);
		//	fakeSpec = fakeSpec * consts->params.fakeLightsColor / r;
	}
	return fakeLights;
}
#endif // ORBIT_TRAP_LIGHTS
