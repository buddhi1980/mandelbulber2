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
 * global method TextureMapping() - coordinate transformer for textures
 *
 * For the given parameters TextureMapping(...) determines the point x-y
 * on the texture to use for processing
 */

#include "texture_mapping.hpp"

#include <cmath>

#include "material.h"
#include "object_data.hpp"
#include "texture_enums.hpp"

CVector2<float> TextureMapping(CVector3 inPoint, CVector3 normalVector,
	const cObjectData &objectData, const cMaterial *material, CVector3 *textureVectorX,
	CVector3 *textureVectorY, bool colorTexture)
{
	const bool ownMapping = colorTexture && material->colorTextureOwnMapping;
	const CVector3 textureCenter =
		ownMapping ? material->colorTextureCenter : material->textureCenter;
	const CVector3 textureScale = ownMapping ? material->colorTextureScale : material->textureScale;
	const CRotationMatrix &rotMatrixTexture =
		ownMapping ? material->rotMatrixColorTexture : material->rotMatrixTexture;

	CVector2<float> textureCoordinates;
	CVector3 point = inPoint;
	if (!material->textureFractalize)
	{
		// Transform to object local space (same as calculate_distance)
		point = objectData.worldToLocalMatrix.TransformPoint(point);
		// Apply repeat in local space (scale repeat by absScale for correct world-space repeat
		// distance)
		point = point.repeatMod(objectData.repeat / objectData.absScale);
		point /= objectData.size;
	}
	point = rotMatrixTexture.RotateVector(point);

	// Rotate the normal vector from world space into object-local space so that cubic
	// (and other orientation-dependent) mapping selects the correct face.
	normalVector = objectData.rotationMatrix.Transpose().RotateVector(normalVector);

	switch (material->textureMappingType)
	{
		case texture::mappingPlanar:
		{
			textureCoordinates = CVector2<float>(point.x, point.y);
			textureCoordinates.x /= -textureScale.x;
			textureCoordinates.y /= textureScale.y;
			textureCoordinates.x -= textureCenter.x;
			textureCoordinates.y -= textureCenter.y;

			if (textureVectorX && textureVectorY)
			{
				CVector3 texX(1.0, 0.0, 0.0);
				texX = objectData.rotationMatrix.Transpose().RotateVector(texX);
				texX = rotMatrixTexture.Transpose().RotateVector(texX);
				*textureVectorX = texX;

				CVector3 texY(0.0, -1.0, 0.0);
				texY = objectData.rotationMatrix.Transpose().RotateVector(texY);
				texY = rotMatrixTexture.Transpose().RotateVector(texY);
				*textureVectorY = texY;
			}
			break;
		}
		case texture::mappingCylindrical:
		{
			double alphaTexture = fmod(point.GetAlpha() + 2.0 * M_PI, 2.0 * M_PI);
			textureCoordinates.x = alphaTexture / (2.0 * M_PI);
			textureCoordinates.y = -point.z;
			textureCoordinates.x /= textureScale.x;
			textureCoordinates.y /= textureScale.y;
			textureCoordinates.x -= textureCenter.x;
			textureCoordinates.y -= textureCenter.y;

			if (textureVectorX && textureVectorY)
			{
				CVector3 texY(0.0, 0.0, 1.0);
				CVector3 texX = point.Cross(texY);
				texX = objectData.rotationMatrix.Transpose().RotateVector(texX);
				texX = rotMatrixTexture.Transpose().RotateVector(texX);
				*textureVectorX = texX;
				texY = objectData.rotationMatrix.Transpose().RotateVector(texY);
				texY = rotMatrixTexture.Transpose().RotateVector(texY);
				*textureVectorY = texY;
			}

			break;
		}
		case texture::mappingSpherical:
		{
			double alphaTexture = fmod(point.GetAlpha() + 2.0 * M_PI, 2.0 * M_PI);
			double betaTexture = -point.GetBeta();
			textureCoordinates.x = alphaTexture / (2.0 * M_PI);
			textureCoordinates.y = betaTexture / M_PI;
			textureCoordinates.x /= textureScale.x;
			textureCoordinates.y /= textureScale.y;
			textureCoordinates.x -= textureCenter.x;
			textureCoordinates.y -= textureCenter.y;

			if (textureVectorX && textureVectorY)
			{
				CVector3 texY(0.0, 0.0, -1.0);
				CVector3 texX = texY.Cross(point);
				texX.Normalize();
				texY = texX.Cross(point);
				texX = objectData.rotationMatrix.Transpose().RotateVector(texX);
				texX = rotMatrixTexture.Transpose().RotateVector(texX);
				*textureVectorX = texX;
				texY = objectData.rotationMatrix.Transpose().RotateVector(texY);
				texY = rotMatrixTexture.Transpose().RotateVector(texY);
				*textureVectorY = texY;
			}

			break;
		}
		case texture::mappingCubic:
		{
			point /= textureScale;
			point -= textureCenter;

			CVector3 texX;
			CVector3 texY;

			if (fabs(normalVector.x) > fabs(normalVector.y))
			{
				if (fabs(normalVector.x) > fabs(normalVector.z))
				{
					// x
					if (normalVector.x > 0)
						textureCoordinates = CVector2<float>(point.y, -point.z);
					else
						textureCoordinates = CVector2<float>(-point.y, -point.z);

					if (textureVectorX && textureVectorY)
					{
						if (normalVector.x > 0)
						{
							texX = CVector3(0.0, -1.0, 0.0);
							texY = CVector3(0.0, 0.0, 1.0);
						}
						else
						{
							texX = CVector3(0.0, 1.0, 0.0);
							texY = CVector3(0.0, 0.0, 1.0);
						}
					}
				}
				else
				{
					// z
					if (normalVector.z > 0)
						textureCoordinates = CVector2<float>(-point.x, point.y);
					else
						textureCoordinates = CVector2<float>(point.x, point.y);

					if (textureVectorX && textureVectorY)
					{
						if (normalVector.z > 0)
						{
							texX = CVector3(1.0, 0.0, 0.0);
							texY = CVector3(0.0, -1.0, 0.0);
						}
						else
						{
							texX = CVector3(-1.0, 0.0, 0.0);
							texY = CVector3(0.0, -1.0, 0.0);
						}
					}
				}
			}
			else
			{
				if (fabs(normalVector.y) > fabs(normalVector.z))
				{
					// y
					if (normalVector.y > 0)
						textureCoordinates = CVector2<float>(-point.x, -point.z);
					else
						textureCoordinates = CVector2<float>(point.x, -point.z);

					if (textureVectorX && textureVectorY)
					{
						if (normalVector.y > 0)
						{
							texX = CVector3(1.0, 0.0, 0.0);
							texY = CVector3(0.0, 0.0, 1.0);
						}
						else
						{
							texX = CVector3(-1.0, 0.0, 0.0);
							texY = CVector3(0.0, 0.0, 1.0);
						}
					}
				}
				else
				{
					// z
					if (normalVector.z > 0)
						textureCoordinates = CVector2<float>(-point.x, point.y);
					else
						textureCoordinates = CVector2<float>(point.x, point.y);

					if (textureVectorX && textureVectorY)
					{
						if (normalVector.z > 0)
						{
							texX = CVector3(1.0, 0.0, 0.0);
							texY = CVector3(0.0, -1.0, 0.0);
						}
						else
						{
							texX = CVector3(-1.0, 0.0, 0.0);
							texY = CVector3(0.0, -1.0, 0.0);
						}
					}
				}
			}

			if (textureVectorX && textureVectorY)
			{
				texX = objectData.rotationMatrix.Transpose().RotateVector(texX);
				texX = rotMatrixTexture.Transpose().RotateVector(texX);
				*textureVectorX = texX;
				texY = objectData.rotationMatrix.Transpose().RotateVector(texY);
				texY = rotMatrixTexture.Transpose().RotateVector(texY);
				*textureVectorY = texY;
			}

			break;
		}
	}
	return textureCoordinates;
}

bool CubicTriplanarBasis(const CVector3 &inPoint, const cObjectData &objectData,
	const cMaterial *material, CVector2<float> uvs[3], double weights[3])
{
	CVector3 point = inPoint;
	if (!material->textureFractalize)
	{
		// Same preprocessing as TextureMapping(): object local space, repeat, size
		point = objectData.worldToLocalMatrix.TransformPoint(point);
		point = point.repeatMod(objectData.repeat / objectData.absScale);
		point /= objectData.size;
	}
	point = material->rotMatrixTexture.RotateVector(point);

	// Face selection direction: the surface normal is not available inside the distance
	// function (computing it would require the displacement first - circular dependency),
	// so the normalized local position is used. It is continuous without any prior
	// knowledge of the shape, and matches the normal for convex, centered objects.
	const double len = point.Length();
	if (!std::isfinite(len) || len < 1e-9) return false;
	const CVector3 dir = point / len;

	// Texture coordinates use the same conventions as the mappingCubic case above,
	// so the displacement pattern stays consistent in scale with the color mapping
	const CVector3 q = point / material->textureScale - material->textureCenter;
	uvs[0] = dir.x > 0.0 ? CVector2<float>(q.y, -q.z) : CVector2<float>(-q.y, -q.z);
	uvs[1] = dir.y > 0.0 ? CVector2<float>(-q.x, -q.z) : CVector2<float>(q.x, -q.z);
	uvs[2] = dir.z > 0.0 ? CVector2<float>(-q.x, q.y) : CVector2<float>(q.x, q.y);

	// 4th-power axis weights: smooth (continuous distance field, no ray-marching cracks)
	// yet sharp enough to keep the look of distinct cube faces. Where a component crosses
	// zero the weight vanishes, so the +/- face switch stays invisible
	double ax = dir.x * dir.x;
	ax *= ax;
	double ay = dir.y * dir.y;
	ay *= ay;
	double az = dir.z * dir.z;
	az *= az;
	const double sum = ax + ay + az;
	weights[0] = ax / sum;
	weights[1] = ay / sum;
	weights[2] = az / sum;
	return true;
}
