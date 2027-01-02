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

REAL DisplacementMap(
	REAL oldDistance, REAL3 point, int objectId, sRenderData *renderData, REAL reduce)
{
	REAL distance = oldDistance;

	__global sObjectDataCl *objectData = &renderData->objectsData[objectId];
	__global sMaterialCl *mat = renderData->materials[objectData->materialId];
	int textureIndex = mat->displacementTextureIndex;

	if (textureIndex >= 0)
	{
		int2 texSize = renderData->textureSizes[textureIndex];
		__global uchar4 *texture = renderData->textures[textureIndex];

		REAL bump = REALC(0.0);
		bool sampled = false;

#ifdef USE_CUBIC_MAPPING
		if (mat->textureMappingType == mappingCubic)
		{
			// The surface normal is not known inside the distance function, so the
			// cubic face cannot be selected from it; use the position-based triplanar
			// blend instead (issue #824)
			REAL2 uvs[3];
			REAL weights[3];
			if (CubicTriplanarBasis(point, objectData, mat, uvs, weights))
			{
				REAL weightSum = REALC(0.0);
				for (int i = 0; i < 3; i++)
				{
					REAL2 tp = uvs[i] + (REAL2){REALC(0.5), REALC(0.5)};
					if (isfinite(tp.x) && isfinite(tp.y))
					{
						bump += weights[i]
										* (REAL)BicubicInterpolationGrey16(
											(float)tp.x, (float)tp.y, texture, texSize.x, texSize.y);
						weightSum += weights[i];
					}
				}
				if (weightSum > REALC(0.0))
				{
					bump /= weightSum;
					sampled = true;
				}
			}
		}
#endif // USE_CUBIC_MAPPING

		if (!sampled && mat->textureMappingType != mappingCubic)
		{
			REAL2 texturePoint =
				TextureMapping(point, (REAL3){REALC(0.0), REALC(0.0), REALC(1.0)}, objectData, mat, 0, 0);
			texturePoint += (REAL2){REALC(0.5), REALC(0.5)};
			if (isfinite(texturePoint.x) && isfinite(texturePoint.y))
			{
				bump = (REAL)BicubicInterpolationGrey16(
					(float)texturePoint.x, (float)texturePoint.y, texture, texSize.x, texSize.y);
				sampled = true;
			}
		}

		if (sampled)
		{
			distance -= bump * mat->displacementTextureHeight / reduce;
			if (distance < REALC(0.0)) distance = REALC(0.0);
		}
	}

	return distance;
}
#endif // USE_DISPLACEMENT_TEXTURE
#endif // USE_TEXTURES

#ifdef FRACTALIZE_TEXTURE
REAL3 FractalizeTexture(REAL3 point, __constant sClInConstants *consts, sClCalcParams *calcParams,
	sRenderData *renderData, int objectId, int sequenceIndex, REAL *reduceDisplacement)
{
	int forcedFormulaIndex = objectId;
	if (objectId < 0) objectId = 0;

	__global sObjectDataCl *objectData = &renderData->objectsData[objectId];
	__global sMaterialCl *mat = renderData->materials[objectData->materialId];

	REAL3 pointFractalized = point;

	// texture fractalize requires a valid fractal sequence; primitives (sequenceIndex < 0)
	// have no fractal iteration, so the option is silently ignored for them
	if (mat->textureFractalize && sequenceIndex >= 0)
	{
		formulaOut outF;
		outF = Fractal(consts, point, calcParams, calcModeCubeOrbitTrap, mat, -1, renderData,
			sequenceIndex, point, false);
		pointFractalized = outF.z.xyz;
		*reduceDisplacement = pow(REALC(2.0), outF.iters);
	}

	return pointFractalized;
}
#endif // FRACTALIZE_TEXTURE
