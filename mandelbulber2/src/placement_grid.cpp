/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-17 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * 3D grid shown over the image, which helps to place objects
 */

#include "placement_grid.h"

#include <cmath>

namespace
{
// number of lines on each side of the middle line
const int linesPerSide = 10;

void AddPlane(std::vector<sPlacementGridLine> &lines, const CVector3 &origin,
	const CVector3 &target, double spacing, int axis1, int axis2)
{
	const CVector3 unit[3] = {
		CVector3(1.0, 0.0, 0.0), CVector3(0.0, 1.0, 0.0), CVector3(0.0, 0.0, 1.0)};
	const CVector3 relative = (target - origin) / spacing;
	const int axes[2] = {axis1, axis2};

	for (int i = 0; i < 2; i++)
	{
		const CVector3 along = unit[axes[i]] * spacing;
		const CVector3 across = unit[axes[1 - i]] * spacing;
		const double middleAlong = floor(relative.Dot(unit[axes[i]]) + 0.5);
		const double middleAcross = floor(relative.Dot(unit[axes[1 - i]]) + 0.5);
		for (int j = -linesPerSide; j <= linesPerSide; j++)
		{
			const double number = middleAcross + j;
			sPlacementGridLine line;
			line.point1 = origin + across * number + along * (middleAlong - linesPerSide);
			line.point2 = origin + across * number + along * (middleAlong + linesPerSide);
			line.axis = axes[i];
			line.throughOrigin = number == 0.0;
			lines.push_back(line);
		}
	}
}
} // namespace

double PlacementGridSpacing(
	const sPlacementGridSettings &settings, const CVector3 &camera, const CVector3 &target)
{
	if (settings.spacing > 0.0) return settings.spacing;

	const double distance = (target - camera).Length();
	if (!(distance > 0.0)) return 1.0;

	// about 1/5 of the distance to the target, rounded down to 1, 2 or 5 times a power of 10
	const double wanted = distance / 5.0;
	const double power = pow(10.0, floor(log10(wanted) + 1e-9));
	const double factor = wanted / power * (1.0 + 1e-9);
	return power * (factor >= 5.0 ? 5.0 : (factor >= 2.0 ? 2.0 : 1.0));
}

std::vector<sPlacementGridLine> PlacementGridLines(
	const sPlacementGridSettings &settings, const CVector3 &camera, const CVector3 &target)
{
	std::vector<sPlacementGridLine> lines;
	const double spacing = PlacementGridSpacing(settings, camera, target);
	if (settings.planeXY) AddPlane(lines, settings.origin, target, spacing, 0, 1);
	if (settings.planeXZ) AddPlane(lines, settings.origin, target, spacing, 0, 2);
	if (settings.planeYZ) AddPlane(lines, settings.origin, target, spacing, 1, 2);
	return lines;
}
