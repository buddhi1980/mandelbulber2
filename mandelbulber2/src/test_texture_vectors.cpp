/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-23 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Robert Pancoast (rpancoast77@gmail.com)
 *
 * test of the texture vectors which are used for normal maps
 */

#include "test.hpp"

#include "initparameters.hpp"
#include "material.h"
#include "object_data.hpp"
#include "objects_tree.h"
#include "parameters.hpp"
#include "texture_enums.hpp"
#include "texture_mapping.hpp"

void Test::textureVectors() const
{
	if (IsBenchmarking()) return;
	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	par->SetContainerName("main");
	InitMaterialParams(1, par);

	const CVector3 rotations[] = {CVector3(0.0, 0.0, 0.0), CVector3(0.0, 0.0, 90.0),
		CVector3(30.0, 40.0, 50.0), CVector3(-75.0, 20.0, 110.0)};
	const CVector3 localPoint(0.48, -0.6, 0.64);
	const CVector3 localNormal(0.36, 0.48, 0.8);

	for (int type : {texture::mappingSpherical, texture::mappingCubic, texture::mappingCylindrical,
				 texture::mappingPlanar})
	{
		par->Set("mat1_texture_mapping_type", type);
		CVector2<double> reference[2];
		for (const CVector3 &objectRotation : rotations)
		{
			for (const CVector3 &textureRotation : rotations)
			{
				par->Set("mat1_texture_rotation", textureRotation);
				const cMaterial material(1, par, false, true, false);

				cObjectsTree::sNodeData node;
				node.rotation = objectRotation;
				node.scale = 1.0;
				const CMatrix44 toWorld = cObjectsTree::NodeLocalToWorldMatrix(node);
				CMatrix33 rotation;
				rotation.m11 = toWorld.m11;
				rotation.m12 = toWorld.m12;
				rotation.m13 = toWorld.m13;
				rotation.m21 = toWorld.m21;
				rotation.m22 = toWorld.m22;
				rotation.m23 = toWorld.m23;
				rotation.m31 = toWorld.m31;
				rotation.m32 = toWorld.m32;
				rotation.m33 = toWorld.m33;
				cObjectData object;
				object.worldToLocalMatrix = toWorld.InverseAffine();
				object.rotationMatrix = CRotationMatrix(rotation);

				// the same place of the texture for all rotations
				const CVector3 point =
					rotation * material.rotMatrixTexture.Transpose().RotateVector(localPoint);
				const CVector3 normal = rotation * localNormal;

				// the texture has to change along the texture vectors as without any rotation
				CVector3 vectors[2];
				TextureMapping(point, normal, object, &material, &vectors[0], &vectors[1]);
				for (int i = 0; i < 2; i++)
				{
					const double step = 0.01;
					const CVector2<float> a =
						TextureMapping(point - vectors[i] * step, normal, object, &material);
					const CVector2<float> b =
						TextureMapping(point + vectors[i] * step, normal, object, &material);
					const CVector2<double> change((b.x - a.x) / (2.0 * step), (b.y - a.y) / (2.0 * step));
					if (&objectRotation == &rotations[0] && &textureRotation == &rotations[0])
						reference[i] = change;
					QVERIFY2(fabs(change.x - reference[i].x) < 1e-3 && fabs(change.y - reference[i].y) < 1e-3,
						qPrintable(
							QString("mapping %1, object %2, texture %3, vector %4: %5 %6 instead of %7 %8")
								.arg(type)
								.arg(QString::fromStdString(objectRotation.Debug()))
								.arg(QString::fromStdString(textureRotation.Debug()))
								.arg(i)
								.arg(change.x)
								.arg(change.y)
								.arg(reference[i].x)
								.arg(reference[i].y)));
				}
			}
		}
	}
}
