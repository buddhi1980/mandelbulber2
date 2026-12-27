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

#ifdef FAKE_LIGHTS
float3 FakeLightsShader(__constant sClInConstants *consts, sShaderInputDataCl *input,
	sClCalcParams *calcParams, float3 surfaceColor, sClGradientsCollection *gradients,
	float3 *specularOut, sRenderData *renderData)
{
	float3 fakeLights = 0.0f;

	int fakeLightMaxLoop = 1;
	if (consts->params.common.fakeLightsColor2Enabled) fakeLightMaxLoop = 2;
	if (consts->params.common.fakeLightsColor3Enabled) fakeLightMaxLoop = 3;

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
		outF = Fractal(consts, lightPoint, calcParams, calcModeOrbitTrap, NULL, -1, renderData, 0,
			input->transformedPoint, input->hasTransformedPoint);
		float rr = outF.orbitTrapR;
		float r = 1.0f / (rr + 1e-20f);

		float fakeLight = consts->params.fakeLightsIntensity / r;

		float3 out;
		calcParams->distThresh = input->distThresh;
		calcParams->detailSize = input->delta;

		outF =
			Fractal(consts, lightPoint + (float3){delta, 0.0f, 0.0f}, calcParams, calcModeOrbitTrap,
				NULL, -1, renderData, 0, input->transformedPoint, input->hasTransformedPoint);
		float rx = 1.0f / (outF.orbitTrapR + 1e-30f);

		outF =
			Fractal(consts, lightPoint + (float3){0.0f, delta, 0.0f}, calcParams, calcModeOrbitTrap,
				NULL, -1, renderData, 0, input->transformedPoint, input->hasTransformedPoint);
		float ry = 1.0f / (outF.orbitTrapR + 1e-30f);

		outF =
			Fractal(consts, lightPoint + (float3){0.0f, 0.0f, delta}, calcParams, calcModeOrbitTrap,
				NULL, -1, renderData, 0, input->transformedPoint, input->hasTransformedPoint);
		float rz = 1.0f / (outF.orbitTrapR + 1e-30f);

		float3 fakeLightNormal;
		fakeLightNormal.x = r - rx;
		fakeLightNormal.y = r - ry;
		fakeLightNormal.z = r - rz;

		// The components can be up to 1e30. Their squares don't fit into a float, so they are scaled
		// first. Without any difference there is no direction and no light.
		float maxComponent =
			max(fabs(fakeLightNormal.x), max(fabs(fakeLightNormal.y), fabs(fakeLightNormal.z)));
		if (maxComponent > 0.0f)
			fakeLightNormal = normalize(fakeLightNormal / maxComponent);
		else
			fakeLight = 0.0f;

		float fakeLight2 = fakeLight * dot(shadingNormal, fakeLightNormal);
		if (fakeLight2 < 0.0f) fakeLight2 = 0.0f;

		float3 color;
		switch (fakeLightLoop)
		{
			case 0: color = consts->params.fakeLightsColor; break;
			case 1: color = consts->params.fakeLightsColor2; break;
			case 2: color = consts->params.fakeLightsColor3; break;
			default: color = consts->params.fakeLightsColor; break;
		}

		fakeLights += fakeLight2 * color;

		//	float3 fakeSpec =
		//		SpecularHighlightCombined(input, calcParams, fakeLightNormal, surfaceColor, gradients);
		//	fakeSpec = fakeSpec * consts->params.fakeLightsColor / r;
	}
	float3 fakeSpec = 0.0f; // TODO to check why in CPU code it's zero
	*specularOut = fakeSpec;
	return fakeLights;
}
#endif // FAKE_LIGTS
