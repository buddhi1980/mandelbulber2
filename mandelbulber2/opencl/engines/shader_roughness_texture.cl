/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2019 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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
 * calculation of roughness intensity texture
 */

#ifdef USE_TEXTURES
#ifdef USE_ROUGHNESS_TEXTURE
REAL RoughnessTexture(sShaderInputDataCl *input, sRenderData *renderData,
	__global sObjectDataCl *objectData, int textureIndex)
{
	if (textureIndex >= 0)
	{
		REAL3 textureVectorX = REALC(0.0);
		REAL3 textureVectorY = REALC(0.0);
		REAL3 shaderPoint = input->point;
		REAL2 texturePoint = TextureMapping(
			shaderPoint, input->normal, objectData, input->material, &textureVectorX, &textureVectorY);

		texturePoint += (REAL2){REALC(0.5), REALC(0.5)};

		int2 textureSize = renderData->textureSizes[textureIndex];
		__global uchar4 *texture = renderData->textures[textureIndex];

		REAL3 pixel = TO_REAL3(
			BicubicInterpolation(texturePoint.x, texturePoint.y, texture, textureSize.x, textureSize.y));

		return (pixel.s0 + pixel.s1 + pixel.s2) / REALC(3.0);
	}
	else
	{
		return REALC(1.0);
	}
}
#endif // USE_ROUGHNESS_TEXTURE
#endif // USE_TEXTURES
