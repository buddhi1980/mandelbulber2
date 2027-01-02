/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2021 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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
 * calculate environment mapping effecr
 */

#ifdef USE_ENV_MAPPING
REAL3 EnvMappingShader(
	__constant sClInConstants *consts, sRenderData *renderData, sShaderInputDataCl *input)
{
	REAL3 envReflect;

	REAL dotp = -dot(input->viewVector, input->normal);
	REAL3 reflect = input->normal * REALC(2.0) * dotp + input->viewVector;
	reflect = Matrix33MulFloat3(consts->params.mRotEnvMappingRotation, reflect);

	REAL alphaTexture = -GetAlpha(reflect) + M_PI_F;
	REAL betaTexture = -GetBeta(reflect);
	int texWidth = renderData->textureSizes[0].x;
	int texHeight = renderData->textureSizes[0].y;

	if (betaTexture > REALC(0.5) * M_PI_F) betaTexture = REALC(0.5) * M_PI_F - betaTexture;

	if (betaTexture < -REALC(0.5) * M_PI_F) betaTexture = -REALC(0.5) * M_PI_F + betaTexture;

	REAL dtx = alphaTexture / (REALC(2.0) * M_PI_F) * texWidth + texWidth * REALC(8.25);
	REAL dty = (betaTexture / M_PI_F + REALC(0.5)) * texHeight + texHeight * REALC(8.0);
	dtx = fmod(dtx, texWidth);
	dty = fmod(dty, texHeight);
	if (dtx < REALC(0.0)) dtx = REALC(0.0);
	if (dty < REALC(0.0)) dty = REALC(0.0);

	REAL reflectance = REALC(1.0);
	if (input->material->fresnelReflectance)
	{
		REAL n1 = REALC(1.0);
		REAL n2 = input->material->transparencyIndexOfRefraction;
		reflectance = Reflectance(input->normal, input->viewVector, n1, n2);
		if (reflectance < REALC(0.0)) reflectance = REALC(0.0);
		if (reflectance > REALC(1.0)) reflectance = REALC(1.0);
	}

	__global uchar4 *texture = renderData->textures[0];

	envReflect =
		TO_REAL3(BicubicInterpolation(dtx / texWidth, dty / texHeight, texture, texWidth, texHeight))
		* reflectance;

	return envReflect;
}
#endif