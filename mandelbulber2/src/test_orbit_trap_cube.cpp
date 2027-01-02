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
 * test of the distance to the orbit trap shape cube
 */

#include "test.hpp"

#include "common_params.hpp"
#include "orbit_trap_shape.hpp"

void Test::orbitTrapCube() const
{
	if (IsBenchmarking()) return;
	sCommonParams par;
	par.fakeLightsOrbitTrapShape = params::fakeLightsShapeCube;
	par.fakeLightsOrbitTrapSize = 1.0;
	par.fakeLightsThickness = 1.0;

	// the distance to the cube doesn't change when the point is moved and rotated with it
	for (const CVector3 &rotation : {CVector3(0.0, 0.0, 0.0), CVector3(0.5, 0.3, -0.7)})
	{
		par.mRotFakeLightsRotation.SetRotation2(rotation);
		for (const CVector3 &point : {CVector3(0.2, 0.3, 1.5), CVector3(1.3, -0.4, 0.6),
					 CVector3(-0.5, 1.2, -0.9), CVector3(0.0, 0.0, 0.0)})
		{
			sCommonParams parCentered = par;
			parCentered.fakeLightsOrbitTrap = CVector3(0.0, 0.0, 0.0);
			parCentered.mRotFakeLightsRotation.Null();
			const double expected = OrbitTrapShapeDistance(CVector4(point, 0.0), &parCentered);

			par.fakeLightsOrbitTrap = CVector3(0.4, -1.1, 0.7);
			const CVector3 moved =
				par.fakeLightsOrbitTrap + par.mRotFakeLightsRotation.Transpose().RotateVector(point);
			const double distance = OrbitTrapShapeDistance(CVector4(moved, 0.0), &par);
			QVERIFY2(fabs(distance - expected) < 1e-9,
				qPrintable(QString("distance %1 instead of %2").arg(distance).arg(expected)));
		}
	}
}
