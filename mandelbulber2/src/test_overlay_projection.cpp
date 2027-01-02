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
 * test of the projection of lights, primitives and paths to the image
 */

#include <QtTest/QtTest>

#include "projection_3d.hpp"

// called by Test::exportCameraPath()
void TestOverlayProjection();

void TestOverlayProjection()
{
	// a point which the renderer shows in a pixel has to be projected back to this pixel
	const double width = 640.0;
	const double height = 480.0;
	const CVector3 camera(1.0, 2.0, 3.0);
	const CVector3 rotation(0.7, -0.4, 0.2);
	const params::enumPerspectiveType types[] = {params::perspThreePoint, params::perspFishEye,
		params::perspEquirectangular, params::perspFishEyeCut};
	for (params::enumPerspectiveType type : types)
	{
		const double fov = CalcFOV(type == params::perspThreePoint ? 70.0 : 170.0, type);
		const double aspectRatio = type == params::perspEquirectangular ? 2.0 : width / height;
		for (int variant = 0; variant < 4; variant++)
		{
			const bool legacy = variant & 1;
			const double hAngle = (variant & 2) ? 0.3 : 0.0;
			const double vAngle = (variant & 2) ? -0.2 : 0.0;
			CRotationMatrix mRot;
			mRot.SetRotation(rotation);
			mRot.RotateZ(-hAngle);
			mRot.RotateX(vAngle);
			const CRotationMatrix mRotInv = CalcInvViewMatrix(rotation, hAngle, vAngle, legacy);
			for (double x = 160.0; x <= 480.0; x += 80.0)
			{
				for (double y = 80.0; y <= 400.0; y += 80.0)
				{
					const CVector2<double> normalized(
						(x / width - 0.5) * aspectRatio, (y / height - 0.5) * (legacy ? 1.0 : -1.0));
					const CVector3 viewVector = CalculateViewVector(normalized, fov, type, mRot);
					const CVector3 screen =
						InvProjection3D(camera + viewVector * 5.0, camera, mRotInv, type, fov, width, height);
					QVERIFY2(
						fabs(screen.x - x) < 1e-6 && fabs(screen.y - y) < 1e-6 && fabs(screen.z - 5.0) < 1e-9,
						qPrintable(QString("perspective %1, variant %2: pixel %3 %4 is projected to %5 %6")
								.arg(int(type))
								.arg(variant)
								.arg(x)
								.arg(y)
								.arg(screen.x)
								.arg(screen.y)));
				}
			}
		}
	}

	// behind the camera
	const CRotationMatrix mRotInv = CalcInvViewMatrix(CVector3(0.0, 0.0, 0.0), 0.0, 0.0, false);
	const CVector3 behind = camera - CVector3(0.0, 4.0, 0.0);
	const double fov = CalcFOV(70.0, params::perspThreePoint);
	QVERIFY(
		InvProjection3D(behind, camera, mRotInv, params::perspThreePoint, fov, width, height).z < 0.0);
}
