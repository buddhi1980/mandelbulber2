/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-24 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Bump Map displacement by adding effect to existing distance
 */

#include "displacement_map.hpp"

#include <cmath>

#include "compute_fractal.hpp"
#include "fractparams.hpp"
#include "hybrid_fractal_sequences.h"
#include "render_data.hpp"
#include "texture_enums.hpp"
#include "texture_mapping.hpp"

double DisplacementMap(
	double oldDistance, CVector3 point, int objectId, sRenderData *data, double reduce)
{
	double distance = oldDistance;
	if (data)
	{
		if (objectId < 0 || objectId >= static_cast<int>(data->objectData.size())) return distance;
		const int matId = data->objectData[objectId].materialId;
		const cMaterial *mat = (matId >= 0 && matId < static_cast<int>(data->materials.size()))
														 ? &data->materials[matId]
														 : nullptr;
		if (!mat) return distance; // no material: skip displacement

		if (mat->displacementTexture.IsLoaded())
		{
			const float clampLimit = 1e6f;
			double bump = 0.0;
			bool sampled = false;

			if (mat->textureMappingType == texture::mappingCubic)
			{
				// Cubic mapping normally selects the texture face from the surface normal,
				// which is not known inside the distance function; use the position-based
				// triplanar blend instead (issue #824)
				CVector2<float> uvs[3];
				double weights[3];
				if (CubicTriplanarBasis(point, data->objectData[objectId], mat, uvs, weights))
				{
					double weightSum = 0.0;
					for (int i = 0; i < 3; i++)
					{
						const CVector2<float> uv = uvs[i] + CVector2<float>(0.5f, 0.5f);
						if (std::isfinite(uv.x) && std::isfinite(uv.y) && std::fabs(uv.x) < clampLimit
								&& std::fabs(uv.y) < clampLimit)
						{
							bump += weights[i] * double(mat->displacementTexture.Pixel(uv).R);
							weightSum += weights[i];
						}
					}
					if (weightSum > 0.0)
					{
						bump /= weightSum;
						sampled = true;
					}
				}
			}
			else
			{
				CVector2<float> textureCoordinates;
				textureCoordinates =
					TextureMapping(point, CVector3(0.0, 0.0, 1.0), data->objectData[objectId], mat)
					+ CVector2<float>(0.5f, 0.5f);
				// clamp inf/nan to valid range
				if (textureCoordinates.x > -clampLimit && textureCoordinates.x < clampLimit
						&& textureCoordinates.y > -clampLimit && textureCoordinates.y < clampLimit)
				{
					sRGBFloat bump3 = mat->displacementTexture.Pixel(textureCoordinates);
					bump = double(bump3.R);
					sampled = true;
				}
			}

			if (sampled)
			{
				distance -= bump * mat->displacementTextureHeight / reduce;
				if (distance < 0.0) distance = 0.0;
			}
		}
	}
	return distance;
}

CVector3 FractalizeTexture(const CVector3 &point, sRenderData *data, const sParamRender &params,
	int objectId, int seqIndex, double *reduceDisplacement)
{
	int forcedFormulaIndex = objectId;
	if (objectId < 0) objectId = 0;

	CVector3 pointFractalized = point;
	if (data)
	{
		if (objectId < 0 || objectId >= static_cast<int>(data->objectData.size()))
			return pointFractalized;
		const int matId = data->objectData[objectId].materialId;
		const cMaterial *mat = (matId >= 0 && matId < static_cast<int>(data->materials.size()))
														 ? &data->materials[matId]
														 : nullptr;
		if (!mat) return pointFractalized; // no material: skip fractal texture
		// texture fractalize requires a valid fractal sequence; primitives (seqIndex < 0)
		// have no fractal iteration, so the option is silently ignored for them
		const cHybridFractalSequences::sSequence *seq =
			mat->textureFractalize ? data->hybridFractalSequences.GetSequence(seqIndex) : nullptr;
		if (seq != nullptr)
		{
			sFractalIn fractIn(point, 0, -1, 1, 0, &params.common, forcedFormulaIndex, false, mat);
			sFractalOut fractOut;
			Compute<fractal::calcModeCubeOrbitTrap>(seq, fractIn, &fractOut);
			pointFractalized = fractOut.z;
			*reduceDisplacement = pow(2.0, fractOut.iters);
		}
	}
	return pointFractalized;
}
