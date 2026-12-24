/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2020-22 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * TODO: description
 */

#ifndef MANDELBULBER2_SRC_LIGHT_H_
#define MANDELBULBER2_SRC_LIGHT_H_

#include <memory>

#include <QString>
#include <QStringList>

#include "algebra.hpp"
#include "color_structures.hpp"
#include "texture.hpp"

// forward declarations
class cParameterContainer;

class cLight
{
public:
	cLight();
	cLight(int _id, const std::shared_ptr<cParameterContainer> lightParam, bool loadTextures,
		bool quiet, bool useNetRender);
	//	~cLight();
	//	cLight(cLight &&) = default;
	//	cLight(const cLight &) = default;
	//	cLight

	void setParameters(int _id, const std::shared_ptr<cParameterContainer> lightParam,
		bool loadTextures, bool quiet, bool useNetRender);

	// Applies the accumulated objects-tree transform of the light node to the light
	// geometry. Must be called right after setParameters(). In the default (absolute)
	// mode the node position IS the light position: lightN_position is ignored (it
	// only edits the camera-frame offset of the relative mode), lightN_target stays an
	// absolute world-space point and the rotation-derived direction vectors are mapped
	// through the node world rotation (scale stripped) and re-normalized. Two switches
	// refine this: with lightN_relative_position the node transform is ignored at all
	// (the light stays camera-relative, resolved to world space by setParameters());
	// with lightN_use_target_point the aim is recomputed from the baked world position
	// and the absolute target point instead of from the rotation angles. This bake is
	// the only place where the tree touches lights; all shaders and the OpenCL upload
	// consume the already-transformed values, so no shader changes are needed.
	void ApplyNodeTransform(
		const CMatrix44 &nodeWorldMatrix, const CRotationMatrix &nodeWorldRotation);

	static QString Name(const QString &name, int lightId)
	{
		return QString("light%1_").arg(lightId) + name;
	}

	inline float Decay(float distance) const { return pow(distance, float(decayFunction + 1)); }
	float CalculateCone(CVector3 point, const CVector3 &lightVector, sRGBFloat &outColor) const;
	CVector3 CalculateLightVector(const CVector3 &point, double delta, double resolution,
		double viewDistanceMax, double &outDistance) const;
	CVector3 CalculateBeam(const CVector3 &point1, const CVector3 &point2) const;

	static const QStringList paramsList;

	enum enumLightType
	{
		lightDirectional = 0,
		lightPoint = 1,
		lightConical = 2,
		lightProjection = 3,
		lightBeam = 4
	};

	enum enumLightDecayFunction
	{
		lightDecay1R = 0,
		lightDecay1R2 = 1,
		lightDecay1R3 = 2,
	};

	// Color (as in OpenCL)
	sRGBFloat color;

	// Vectors (as in OpenCL)
	CVector3 position;
	CVector3 rotation;
	CVector3 target;
	CVector3 lightDirection;
	CVector3 lightTopVector;
	CVector3 lightRightVector;

	// Matrix (as in OpenCL)
	CRotationMatrix rotMatrix;

	// Floats (as in OpenCL)
	float coneSoftAngle = 0.0f;
	float intensity = 0.0f;
	float visibility = 0.0f;
	float volumetricVisibility = 0.0f;
	float size = 0.0f;
	float softShadowCone = 0.0f;
	float contourSharpness = 0.0f;

	float coneRatio = 0.0;
	float coneSoftRatio = 0.0;

	float projectionHorizontalRatio = 0.0;
	float projectionVerticalRatio = 0.0;

	float coneAngle = 0.0f;

	// Bools (as in OpenCL)
	bool enabled = false;
	bool castShadows = false;
	bool penetrating = false;
	bool relativePosition = false;
	bool repeatTexture = false;
	bool volumetric = false;

	// Int (as in OpenCL)
	int colorTextureIndex;

	// Enums (last, as in OpenCL)
	enumLightType type = lightDirectional;
	enumLightDecayFunction decayFunction = lightDecay1R;

	// Non-OpenCL types (CPU-only)
	int id = -1;
	bool useTargetPoint = false;

	cTexture colorTexture;
};

#endif /* MANDELBULBER2_SRC_LIGHT_H_ */
