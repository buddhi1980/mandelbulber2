/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2026 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * test of the limits for the export of a mesh or of voxel slices
 */

#include <memory>

#include <QtTest/QtTest>

#include "initparameters.hpp"
#include "parameters.hpp"
#include "volume_limits.hpp"

// called by Test::animatedFileName()
void TestVolumeLimits()
{
	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	InitParams(par);
	par->Set("voxel_samples_x", 20);

	const auto isValid = [&par](const CVector3 &limitMin, const CVector3 &limitMax, bool mesh)
	{
		par->Set("voxel_custom_limit_enabled", true);
		par->Set("voxel_limit_min", limitMin);
		par->Set("voxel_limit_max", limitMax);
		return VolumeLimitsError(par, mesh).isEmpty();
	};

	const CVector3 low(-1.0, -1.0, -1.0);
	const CVector3 high(1.0, 1.0, 1.0);
	for (const bool mesh : {true, false})
	{
		QVERIFY(isValid(low, high, mesh));
		QVERIFY(!isValid(high, low, mesh));
		QVERIFY(!isValid(low, CVector3(1.0, -2.0, 1.0), mesh));
		QVERIFY(!isValid(high, high, mesh));
	}

	// a flat volume has slices, but no mesh
	QVERIFY(isValid(CVector3(-1.0, -1.0, 0.0), CVector3(1.0, 1.0, 0.0), false));
	QVERIFY(!isValid(CVector3(-1.0, -1.0, 0.0), CVector3(1.0, 1.0, 0.0), true));

	// one step of the mesh is 0.1
	QVERIFY(!isValid(low, CVector3(1.0, 1.0, -0.95), true));
	QVERIFY(isValid(low, CVector3(1.0, 1.0, -0.85), true));
	QVERIFY(!isValid(low, CVector3(-0.85, 1.0, 1.0), true));
	QVERIFY(isValid(low, CVector3(-0.75, 1.0, 1.0), true));

	// without custom limits the limits of the scene are used
	QVERIFY(!isValid(high, low, true));
	par->Set("voxel_custom_limit_enabled", false);
	par->Set("limit_min", low);
	par->Set("limit_max", high);
	QVERIFY(VolumeLimitsError(par, true).isEmpty());
	par->Set("limit_max", low);
	QVERIFY(!VolumeLimitsError(par, true).isEmpty());
}
