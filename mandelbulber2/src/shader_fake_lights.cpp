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
 * cRenderWorker::FakeLights method - calculates lights based on fractal orbit traps
 */
#include "compute_fractal.hpp"
#include "fractparams.hpp"
#include "hybrid_fractal_sequences.h"
#include "material.h"
#include "object_data.hpp"
#include "render_data.hpp"
#include "render_worker.hpp"

sRGBAFloat cRenderWorker::FakeLights(
	const sShaderInputData &input, sRGBAFloat surfaceColor, sRGBAFloat *fakeSpec) const
{
	// fake lights add their own contribution; the surface color itself is not modified here
	Q_UNUSED(surfaceColor);
	sRGBAFloat fakeLights(0.0, 0.0, 0.0, 0.0);

	// a material can have its own orbit trap lights, they are used instead of the common ones
	const sMaterialFakeLights *ownLights =
		(input.material && input.material->fakeLights.enabled) ? &input.material->fakeLights : nullptr;
	*fakeSpec = sRGBAFloat();
	if (!ownLights && !params->fakeLightsEnabled) return fakeLights;

	sCommonParams common = params->common;
	if (ownLights) ownLights->ApplyTo(&common);
	const double intensity = ownLights ? ownLights->intensity : params->fakeLightsIntensity;
	const sRGBFloat colors[3] = {ownLights ? ownLights->color : params->fakeLightsColor,
		ownLights ? ownLights->color2 : params->fakeLightsColor2,
		ownLights ? ownLights->color3 : params->fakeLightsColor3};

	// own lights of a material follow only the fractal which was hit
	int firstSequence = 0;
	int lastSequence = data->hybridFractalSequences.GetNumberOfSequences() - 1;
	if (ownLights)
	{
		// a primitive has no orbit
		if (input.seqIndex < 0 || input.seqIndex > lastSequence) return fakeLights;
		firstSequence = input.seqIndex;
		lastSequence = input.seqIndex;
	}

	int fakeLightMaxLoop = 1;
	if (common.fakeLightsColor2Enabled) fakeLightMaxLoop = 2;
	if (common.fakeLightsColor3Enabled) fakeLightMaxLoop = 3;

	// The orbit trap is evaluated in the object local space (the space in which the
	// distance calculation iterates the fractal orbit). Passing the world space point
	// instead makes the light ignore the object tree transform: the light stays in
	// place when the object is moved or rotated, and only the primary copy of a
	// repeated object gets lit (every repeated copy is rendered from the same local
	// point, so the light now tiles together with the fractal).
	const CVector3 lightPoint = input.GetFractalPoint();

	// Finite differences for the light normal are taken along the local axes, so the
	// shading normal has to be rotated into the same space (same convention as texture
	// mapping). The step is also converted to local units by the object scale.
	const cObjectData *hitObjectData = nullptr;
	if (input.objectId >= 0 && input.objectId < static_cast<int>(data->objectData.size()))
	{
		hitObjectData = &data->objectData[input.objectId];
	}
	double delta = input.distThresh * params->smoothness;
	CVector3 shadingNormal = input.normal;
	if (input.hasTransformedPoint && hitObjectData != nullptr)
	{
		if (hitObjectData->absScale > 0.0) delta /= hitObjectData->absScale;
		shadingNormal = hitObjectData->rotationMatrix.Transpose().RotateVector(input.normal);
	}

	for (int fakeLightLoop = 0; fakeLightLoop < fakeLightMaxLoop; fakeLightLoop++)
	{
		sRGBAFloat fakeLightAccum(0.0, 0.0, 0.0, 0.0);

		for (int s = firstSequence; s <= lastSequence; s++)
		{
			const auto *seq = data->hybridFractalSequences.GetSequence(s);
			if (!seq) continue;

			sFractalIn fractIn(lightPoint, params->minN, -1, 1, fakeLightLoop, &common, -1, false);
			sFractalOut fractOut;
			Compute<fractal::calcModeOrbitTrap>(seq, fractIn, &fractOut);
			double rr = fractOut.orbitTrapR;
			double r = 1.0 / (rr + 1e-30);

			double fakeLight = intensity / r;

			CVector3 deltaX(delta, 0.0, 0.0);
			CVector3 deltaY(0.0, delta, 0.0);
			CVector3 deltaZ(0.0, 0.0, delta);

			fractIn.point = lightPoint + deltaX;
			Compute<fractal::calcModeOrbitTrap>(seq, fractIn, &fractOut);
			double rx = 1.0 / (fractOut.orbitTrapR + 1e-30);

			fractIn.point = lightPoint + deltaY;
			Compute<fractal::calcModeOrbitTrap>(seq, fractIn, &fractOut);
			double ry = 1.0 / (fractOut.orbitTrapR + 1e-30);

			fractIn.point = lightPoint + deltaZ;
			Compute<fractal::calcModeOrbitTrap>(seq, fractIn, &fractOut);
			double rz = 1.0 / (fractOut.orbitTrapR + 1e-30);

			CVector3 fakeLightNormal;
			fakeLightNormal.x = r - rx;
			fakeLightNormal.y = r - ry;
			fakeLightNormal.z = r - rz;

			if (qFuzzyIsNull(fakeLightNormal.x) && qFuzzyIsNull(fakeLightNormal.y)
					&& qFuzzyIsNull(fakeLightNormal.z))
			{
				fakeLightNormal.x = 0.0;
			}
			else
			{
				fakeLightNormal.Normalize();
			}
			float fakeLight2 = fakeLight * shadingNormal.Dot(fakeLightNormal);
			if (fakeLight2 < 0) fakeLight2 = 0;

			const sRGBFloat &color = colors[fakeLightLoop];

			fakeLightAccum.R += fakeLight2 * color.R;
			fakeLightAccum.G += fakeLight2 * color.G;
			fakeLightAccum.B += fakeLight2 * color.B;
		}

		// The colors of a material are added like in OpenCL. For the common lights only the last color
		// is used, this is kept to not change existing settings.
		if (ownLights)
		{
			fakeLights.R += fakeLightAccum.R;
			fakeLights.G += fakeLightAccum.G;
			fakeLights.B += fakeLightAccum.B;
		}
		else
		{
			fakeLights = fakeLightAccum;
		}

		//		sRGBAfloat fakeSpecular =
		//			SpecularHighlightCombined(input, fakeLightNormal, surfaceColor,
		// sRGBFloat(1.0, 1.0, 1.0));
		//
		//		fakeSpec->R = fakeSpecular.R / r * params->fakeLightsColor.R;
		//		fakeSpec->G = fakeSpecular.G / r * params->fakeLightsColor.G;
		//		fakeSpec->B = fakeSpecular.B / r * params->fakeLightsColor.B;

		*fakeSpec = sRGBAFloat();
	}
	return fakeLights;
}
