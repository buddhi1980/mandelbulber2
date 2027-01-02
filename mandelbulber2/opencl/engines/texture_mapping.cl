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
 * contains texture mapping fuction
 * used in the full_engine_cl
 */

#ifdef USE_TEXTURES
REAL2 TextureMapping(REAL3 inPoint, REAL3 normalVector, __global sObjectDataCl *objectData,
	__global sMaterialCl *material, REAL3 *textureVectorX, REAL3 *textureVectorY)
{
	REAL2 textureCoordinates;
	REAL3 point = inPoint;
	if (!material->textureFractalize)
	{
		// Transform to object local space (same as calculate_distance)
		point = Matrix44TransformPoint(objectData->worldToLocalMatrix, point);
		// Apply repeat in local space (scale repeat by absScale for correct world-space repeat
		// distance)
		point = modRepeat(point, objectData->repeat / objectData->absScale);
		point /= objectData->size;
	}

	point = Matrix33MulFloat3(material->rotMatrixTexture, point);
	normalVector = Matrix33MulFloat3(TransposeMatrix(objectData->rotationMatrix), normalVector);

	switch (material->textureMappingType)
	{

		case mappingPlanar:
		{
#ifdef USE_PLANAR_MAPPING
			textureCoordinates = (REAL2){point.x, point.y};
			textureCoordinates.x /= -material->textureScale.x;
			textureCoordinates.y /= material->textureScale.y;
			textureCoordinates.x -= material->textureCenter.x;
			textureCoordinates.y -= material->textureCenter.y;

#ifdef USE_NORMAL_MAP_TEXTURE
			if (textureVectorX && textureVectorY)
			{
				REAL3 texX = (REAL3){REALC(1.0), REALC(0.0), REALC(0.0)};
				texX = Matrix33MulFloat3(TransposeMatrix(objectData->rotationMatrix), texX);
				texX = Matrix33MulFloat3(TransposeMatrix(material->rotMatrixTexture), texX);
				*textureVectorX = texX;

				REAL3 texY = (REAL3){REALC(0.0), -REALC(1.0), REALC(0.0)};
				texY = Matrix33MulFloat3(TransposeMatrix(objectData->rotationMatrix), texY);
				texY = Matrix33MulFloat3(TransposeMatrix(material->rotMatrixTexture), texY);
				*textureVectorY = texY;
			}
#endif
#endif
			break;
		}

		case mappingCylindrical:
		{
#ifdef USE_CYLINDRICAL_MAPPING
			REAL alphaTexture = fmod(GetAlpha(point) + REALC(2.0) * M_PI_F, REALC(2.0) * M_PI_F);
			textureCoordinates.x = alphaTexture / (REALC(2.0) * M_PI_F);
			textureCoordinates.y = -point.z;
			textureCoordinates.x /= material->textureScale.x;
			textureCoordinates.y /= material->textureScale.y;
			textureCoordinates.x -= material->textureCenter.x;
			textureCoordinates.y -= material->textureCenter.y;

#ifdef USE_NORMAL_MAP_TEXTURE
			if (textureVectorX && textureVectorY)
			{
				REAL3 texY = (REAL3){REALC(0.0), REALC(0.0), REALC(1.0)};
				REAL3 texX = cross(point, texY);
				texX = Matrix33MulFloat3(TransposeMatrix(objectData->rotationMatrix), texX);
				texX = Matrix33MulFloat3(TransposeMatrix(material->rotMatrixTexture), texX);
				*textureVectorX = texX;
				texY = Matrix33MulFloat3(TransposeMatrix(objectData->rotationMatrix), texY);
				texY = Matrix33MulFloat3(TransposeMatrix(material->rotMatrixTexture), texY);
				*textureVectorY = texY;
			}
#endif
#endif
			break;
		}

		case mappingSpherical:
		{
#ifdef USE_SPHERICAL_MAPPING
			REAL alphaTexture = fmod(GetAlpha(point) + REALC(2.0) * M_PI_F, REALC(2.0) * M_PI_F);
			REAL betaTexture = -GetBeta(point);
			textureCoordinates.x = alphaTexture / (REALC(2.0) * M_PI_F);
			textureCoordinates.y = betaTexture / M_PI_F;
			textureCoordinates.x /= material->textureScale.x;
			textureCoordinates.y /= material->textureScale.y;
			textureCoordinates.x -= material->textureCenter.x;
			textureCoordinates.y -= material->textureCenter.y;

#ifdef USE_NORMAL_MAP_TEXTURE
			if (textureVectorX && textureVectorY)
			{
				REAL3 texY = (REAL3){REALC(0.0), REALC(0.0), -REALC(1.0)};
				REAL3 texX = cross(texY, point);
				texX = normalize(texX);
				texY = cross(texX, point);

				texX = Matrix33MulFloat3(TransposeMatrix(objectData->rotationMatrix), texX);
				texX = Matrix33MulFloat3(TransposeMatrix(material->rotMatrixTexture), texX);
				*textureVectorX = texX;
				texY = Matrix33MulFloat3(TransposeMatrix(objectData->rotationMatrix), texY);
				texY = Matrix33MulFloat3(TransposeMatrix(material->rotMatrixTexture), texY);
				*textureVectorY = texY;
			}
#endif
#endif
			break;
		}

		case mappingCubic:
		{
#ifdef USE_CUBIC_MAPPING
			point /= material->textureScale;
			point -= material->textureCenter;

			REAL3 texX, texY;
			if (fabs(normalVector.x) > fabs(normalVector.y))
			{
				if (fabs(normalVector.x) > fabs(normalVector.z))
				{
					// x
					if (normalVector.x > REALC(0.0))
						textureCoordinates = (REAL2){point.y, -point.z};
					else
						textureCoordinates = (REAL2){-point.y, -point.z};

#ifdef USE_NORMAL_MAP_TEXTURE
					if (textureVectorX && textureVectorY)
					{
						if (normalVector.x > REALC(0.0))
						{
							texX = (REAL3){REALC(0.0), -REALC(1.0), REALC(0.0)};
							texY = (REAL3){REALC(0.0), REALC(0.0), REALC(1.0)};
						}
						else
						{
							texX = (REAL3)(REALC(0.0), REALC(1.0), REALC(0.0));
							texY = (REAL3)(REALC(0.0), REALC(0.0), REALC(1.0));
						}
					}
#endif
				}
				else
				{
					// z
					if (normalVector.z > REALC(0.0))
						textureCoordinates = (REAL2){-point.x, point.y};
					else
						textureCoordinates = (REAL2){point.x, point.y};

#ifdef USE_NORMAL_MAP_TEXTURE
					if (textureVectorX && textureVectorY)
					{
						if (normalVector.z > REALC(0.0))
						{
							texX = (REAL3){REALC(1.0), REALC(0.0), REALC(0.0)};
							texY = (REAL3){REALC(0.0), -REALC(1.0), REALC(0.0)};
						}
						else
						{
							texX = (REAL3){-REALC(1.0), REALC(0.0), REALC(0.0)};
							texY = (REAL3){REALC(0.0), -REALC(1.0), REALC(0.0)};
						}
					}
#endif
				}
			}
			else
			{
				if (fabs(normalVector.y) > fabs(normalVector.z))
				{
					// y
					if (normalVector.y > REALC(0.0))
						textureCoordinates = (REAL2){-point.x, -point.z};
					else
						textureCoordinates = (REAL2){point.x, -point.z};

#ifdef USE_NORMAL_MAP_TEXTURE
					if (textureVectorX && textureVectorY)
					{
						if (normalVector.y > REALC(0.0))
						{
							texX = (REAL3){REALC(1.0), REALC(0.0), REALC(0.0)};
							texY = (REAL3){REALC(0.0), REALC(0.0), REALC(1.0)};
						}
						else
						{
							texX = (REAL3){-REALC(1.0), REALC(0.0), REALC(0.0)};
							texY = (REAL3){REALC(0.0), REALC(0.0), REALC(1.0)};
						}
					}
#endif
				}
				else
				{
					// z
					if (normalVector.z > REALC(0.0))
						textureCoordinates = (REAL2){-point.x, point.y};
					else
						textureCoordinates = (REAL2){point.x, point.y};

#ifdef USE_NORMAL_MAP_TEXTURE
					if (textureVectorX && textureVectorY)
					{
						if (normalVector.z > REALC(0.0))
						{
							texX = (REAL3){REALC(1.0), REALC(0.0), REALC(0.0)};
							texY = (REAL3){REALC(0.0), -REALC(1.0), REALC(0.0)};
						}
						else
						{
							texX = (REAL3){-REALC(1.0), REALC(0.0), REALC(0.0)};
							texY = (REAL3){REALC(0.0), -REALC(1.0), REALC(0.0)};
						}
					}
#endif
				}
			}

#ifdef USE_NORMAL_MAP_TEXTURE
			if (textureVectorX && textureVectorY)
			{
				texX = Matrix33MulFloat3(TransposeMatrix(objectData->rotationMatrix), texX);
				texX = Matrix33MulFloat3(TransposeMatrix(material->rotMatrixTexture), texX);
				*textureVectorX = texX;
				texY = Matrix33MulFloat3(TransposeMatrix(objectData->rotationMatrix), texY);
				texY = Matrix33MulFloat3(TransposeMatrix(material->rotMatrixTexture), texY);
				*textureVectorY = texY;
			}
#endif
#endif
			break;
		}
	}
	return textureCoordinates;
}

#ifdef USE_CUBIC_MAPPING
// Triplanar basis for cubic mapping when the surface normal is not known (displacement
// inside the distance function). Uses the normalized object-local position as the face
// selection direction and returns the 3 axis-planar texture coordinates plus smooth
// blend weights (sum to 1). Returns false for degenerate points at the projection origin.
// Mirrors CubicTriplanarBasis() in src/texture_mapping.cpp
bool CubicTriplanarBasis(REAL3 inPoint, __global sObjectDataCl *objectData,
	__global sMaterialCl *material, REAL2 uvs[3], REAL weights[3])
{
	REAL3 point = inPoint;
	if (!material->textureFractalize)
	{
		// Same preprocessing as TextureMapping(): object local space, repeat, size
		point = Matrix44TransformPoint(objectData->worldToLocalMatrix, point);
		point = modRepeat(point, objectData->repeat / objectData->absScale);
		point /= objectData->size;
	}
	point = Matrix33MulFloat3(material->rotMatrixTexture, point);

	// Direction from position: continuous, needs no normal (which would require the
	// displacement to be evaluated first - circular dependency, issue #824)
	REAL len = length(point);
	if (!isfinite(len) || len < REAL_EPS_TINY) return false;
	REAL3 dir = point / len;

	// Same uv conventions as the mappingCubic case of TextureMapping()
	REAL3 q = point / material->textureScale;
	q -= material->textureCenter;
	if (dir.x > REALC(0.0))
		uvs[0] = (REAL2){q.y, -q.z};
	else
		uvs[0] = (REAL2){-q.y, -q.z};
	if (dir.y > REALC(0.0))
		uvs[1] = (REAL2){-q.x, -q.z};
	else
		uvs[1] = (REAL2){q.x, -q.z};
	if (dir.z > REALC(0.0))
		uvs[2] = (REAL2){-q.x, q.y};
	else
		uvs[2] = (REAL2){q.x, q.y};

	// 4th-power axis weights: smooth blend (continuous distance field), the +/- face
	// switch is hidden under a vanishing weight at zero crossing
	REAL ax = dir.x * dir.x;
	ax *= ax;
	REAL ay = dir.y * dir.y;
	ay *= ay;
	REAL az = dir.z * dir.z;
	az *= az;
	REAL sum = ax + ay + az;
	weights[0] = ax / sum;
	weights[1] = ay / sum;
	weights[2] = az / sum;
	return true;
}
#endif // USE_CUBIC_MAPPING

#endif // USE_TEXTURES
