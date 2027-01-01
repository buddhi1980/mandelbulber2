/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2018-23 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * surface color calculation
 */

REAL3 GradientInterpolate(
	int paletteIndex, REAL pos, bool smooth, int gradientSize, __global float4 *palette)
{
	REAL3 color = REALC(0.0);
	// if last element then just copy color value (no interpolation)
	if (paletteIndex == gradientSize - 1)
	{
		color = TO_REAL3(palette[paletteIndex - 1].xyz);
	}
	else
	{
		// interpolation
		REAL3 color1 = TO_REAL3(palette[paletteIndex].xyz);
		REAL pos1 = palette[paletteIndex].w;
		REAL3 color2 = TO_REAL3(palette[paletteIndex + 1].xyz);
		REAL pos2 = palette[paletteIndex + 1].w;

		// relative delta
		if (pos2 - pos1 > REALC(0.0))
		{
			REAL delta = (pos - pos1) / (pos2 - pos1);

			if (smooth) delta = REALC(0.5) * (REALC(1.0) - cos(delta * M_PI_F));

			REAL nDelta = REALC(1.0) - delta;
			color.s0 = color1.s0 * nDelta + color2.s0 * delta;
			color.s1 = color1.s1 * nDelta + color2.s1 * delta;
			color.s2 = color1.s2 * nDelta + color2.s2 * delta;
		}
		else
		{
			color = color1;
		}
	}
	return color;
}

int GradientIterator(
	int paletteIndex, REAL colorPosition, int gradientSize, __global float4 *palette)
{
	int newIndex = paletteIndex;
	while (newIndex < gradientSize - 1 && colorPosition > palette[newIndex + 1].s3)
	{
		newIndex++;
	}
	return newIndex;
}

REAL3 GetColorFromGradient(REAL position, bool smooth, int gradientSize, __global float4 *palette)
{
	int paletteIndex = GradientIterator(0, position, gradientSize, palette);
	return GradientInterpolate(paletteIndex, position, smooth, gradientSize, palette);
}

REAL3 SurfaceColor(__constant sClInConstants *consts, sRenderData *renderData,
	sShaderInputDataCl *input, sClCalcParams *calcParams, sClGradientsCollection *gradients)
{
	REAL3 out;
	calcParams->distThresh = input->distThresh;
	calcParams->detailSize = input->delta;

	formulaOut fout;
	fout.z = REALC(0.0);
	fout.iters = 0;
	fout.distance = REALC(0.0);
	fout.colorIndex = REALC(0.0);
	fout.maxiter = false;

#ifdef USE_SURFACE_GRADIENT
	gradients->surface = REALC(1.0);
#endif
#ifdef USE_SPECULAR_GRADIENT
	gradients->specular = REALC(1.0);
#endif
#ifdef USE_DIFFUSE_GRADIENT
	gradients->diffuse = REALC(1.0);
#endif
#ifdef USE_LUMINOSITY_GRADIENT
	gradients->luminosity = REALC(0.0);
#endif
#ifdef USE_ROUGHNESS_GRADIENT
	gradients->roughness = REALC(1.0);
#endif
#ifdef USE_REFLECTANCE_GRADIENT
	gradients->reflectance = REALC(1.0);
#endif
#ifdef USE_TRANSPARENCY_GRADIENT
	gradients->transparency = REALC(1.0);
#endif

	REAL3 pointTemp = input->point;
	REAL3 color = (REAL3){REALC(1.0), REALC(1.0), REALC(1.0)};

#if (defined(BOOLEAN_OPERATORS) || defined(USE_PRIMITIVES)) && defined(FULL_ENGINE)
	enumObjectTypeCl objectType = renderData->objectsData[input->objectId].objectType;
	switch (objectType)
	{
		case objFractal:
		{
#endif // defined(BOOLEAN_OPERATORS) || defined(USE_PRIMITIVES)

#ifdef USE_FRACTAL_COLORING
			if (input->material->useColorsFromPalette)
			{
				int formulaIndex = input->objectId;

				REAL3 pointForFractal =
					input->hasTransformedPoint ? input->transformedPoint : input->point;

				fout = Fractal(consts, pointForFractal, calcParams, calcModeColouring, input->material,
					formulaIndex, renderData, input->sequenceIndex, input->transformedPoint, input->hasTransformedPoint);
				REAL nCol = fmod(fabs(fout.colorIndex), REALC(248.0) * REALC(256.0));

				REAL colorPosition = fmod(
					nCol / REALC(256.0) / REALC(10.0) * input->material->coloring_speed + input->material->paletteOffset,
					REALC(1.0));

#ifdef USE_SURFACE_GRADIENT
				if (input->material->surfaceGradientEnable)
				{
					color = GetColorFromGradient(colorPosition, false, input->paletteSurfaceLength,
						input->palette + input->paletteSurfaceOffset);
					gradients->surface = color;
				}
				else
#endif
				{
					color = input->material->color;
				}

#ifdef USE_SPECULAR_GRADIENT
				if (input->material->specularGradientEnable)
				{
					gradients->specular = GetColorFromGradient(colorPosition, false,
						input->paletteSpecularLength, input->palette + input->paletteSpecularOffset);
				}
#endif
#ifdef USE_DIFFUSE_GRADIENT
				if (input->material->diffuseGradientEnable)
				{
					gradients->diffuse = GetColorFromGradient(colorPosition, false,
						input->paletteDiffuseLength, input->palette + input->paletteDiffuseOffset);
				}
#endif
#ifdef USE_LUMINOSITY_GRADIENT
				if (input->material->luminosityGradientEnable)
				{
					gradients->luminosity = GetColorFromGradient(colorPosition, false,
						input->paletteLuminosityLength, input->palette + input->paletteLuminosityOffset);
				}
#endif
#ifdef USE_ROUGHNESS_GRADIENT
				if (input->material->roughnessGradientEnable)
				{
					gradients->roughness = GetColorFromGradient(colorPosition, false,
						input->paletteRoughnessLength, input->palette + input->paletteRoughnessOffset);
				}
#endif
#ifdef USE_REFLECTANCE_GRADIENT
				if (input->material->reflectanceGradientEnable)
				{
					gradients->reflectance = GetColorFromGradient(colorPosition, false,
						input->paletteReflectanceLength, input->palette + input->paletteReflectanceOffset);
				}
#endif
#ifdef USE_TRANSPARENCY_GRADIENT
				if (input->material->transparencyGradientEnable)
				{
					gradients->transparency = GetColorFromGradient(colorPosition, false,
						input->paletteTransparencyLength, input->palette + input->paletteTransparencyOffset);
				}
#endif
			}
			else
#endif // USE_FRACTAL_COLORING
			{
				color = input->material->color;
			}
#if (defined(BOOLEAN_OPERATORS) || defined(USE_PRIMITIVES)) && defined(FULL_ENGINE)
			break;
		}
		case objPlane:
		case objWater:
		case objSphere:
		case objBox:
		case objRectangle:
		case objCircle:
		case objCone:
		case objTorus:
		case objCylinder:
		case objPrism:
		case objEllipsoid:
		{
			color = input->material->color;
			break;
		}
		case objNone:
		{
			color = REALC(0.0);
		}
	}
#endif

	out = (REAL3){color.x, color.y, color.z};

	return out;
}
