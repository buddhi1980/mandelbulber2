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
 * Bump Map displacement by adding effect to existing distance
 */

#ifdef USE_TEXTURES
#ifdef USE_DISPLACEMENT_TEXTURE

float DisplacementMap(
	float oldDistance, float3 point, int objectId, sRenderData *renderData, float reduce)
{
	float distance = oldDistance;

	__global sObjectDataCl *objectData = &renderData->objectsData[objectId];
	__global sMaterialCl *mat = renderData->materials[objectData->materialId];
	int textureIndex = mat->displacementTextureIndex;

	if (textureIndex >= 0)
	{
		int2 texSize = renderData->textureSizes[textureIndex];
		__global uchar4 *texture = renderData->textures[textureIndex];

		float bump = 0.0f;
		bool sampled = false;

#ifdef USE_CUBIC_MAPPING
		if (mat->textureMappingType == mappingCubic)
		{
			// The surface normal is not known inside the distance function, so the
			// cubic face cannot be selected from it; use the position-based triplanar
			// blend instead (issue #824)
			float2 uvs[3];
			float weights[3];
			if (CubicTriplanarBasis(point, objectData, mat, uvs, weights))
			{
				float weightSum = 0.0f;
				for (int i = 0; i < 3; i++)
				{
					float2 tp = uvs[i] + (float2){0.5f, 0.5f};
					if (isfinite(tp.x) && isfinite(tp.y))
					{
						bump +=
							weights[i] * BicubicInterpolationGrey16(tp.x, tp.y, texture, texSize.x, texSize.y);
						weightSum += weights[i];
					}
				}
				if (weightSum > 0.0f)
				{
					bump /= weightSum;
					sampled = true;
				}
			}
		}
#endif // USE_CUBIC_MAPPING

		if (!sampled && mat->textureMappingType != mappingCubic)
		{
			float2 texturePoint =
				TextureMapping(point, (float3){0.0f, 0.0f, 1.0f}, objectData, mat, 0, 0, false);
			texturePoint += (float2){0.5f, 0.5f};
			if (isfinite(texturePoint.x) && isfinite(texturePoint.y))
			{
				bump =
					BicubicInterpolationGrey16(texturePoint.x, texturePoint.y, texture, texSize.x, texSize.y);
				sampled = true;
			}
		}

		if (sampled)
		{
			distance -= bump * mat->displacementTextureHeight / reduce;
			if (distance < 0.0f) distance = 0.0f;
		}
	}

	return distance;
}
#endif // USE_DISPLACEMENT_TEXTURE
#endif // USE_TEXTURES

#ifdef FRACTALIZE_TEXTURE
float3 FractalizeTexture(float3 point, __constant sClInConstants *consts, sClCalcParams *calcParams,
	sRenderData *renderData, int objectId, int sequenceIndex, float *reduceDisplacement)
{
	int forcedFormulaIndex = objectId;
	if (objectId < 0) objectId = 0;

	__global sObjectDataCl *objectData = &renderData->objectsData[objectId];
	__global sMaterialCl *mat = renderData->materials[objectData->materialId];

	float3 pointFractalized = point;

	// texture fractalize requires a valid fractal sequence; primitives (sequenceIndex < 0)
	// have no fractal iteration, so the option is silently ignored for them
	if (mat->textureFractalize && sequenceIndex >= 0)
	{
		formulaOut outF;
		outF = Fractal(consts, point, calcParams, calcModeCubeOrbitTrap, mat, -1, renderData,
			sequenceIndex, point, false);
		pointFractalized = outF.z.xyz;
		*reduceDisplacement = pow(2.0f, outF.iters);
	}

	return pointFractalized;
}
#endif // FRACTALIZE_TEXTURE
