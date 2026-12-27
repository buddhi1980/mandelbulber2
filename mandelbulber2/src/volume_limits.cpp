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
 * check of the limits for the export of a mesh or of voxel slices
 */

#include "volume_limits.hpp"

#include <algorithm>

#include <QObject>

#include "parameters.hpp"

QString VolumeLimitsError(std::shared_ptr<const cParameterContainer> params, bool mesh)
{
	const bool customLimits = params->Get<bool>("voxel_custom_limit_enabled");
	const CVector3 size = params->Get<CVector3>(customLimits ? "voxel_limit_max" : "limit_max")
												- params->Get<CVector3>(customLimits ? "voxel_limit_min" : "limit_min");
	const double smallest = std::min({size.x, size.y, size.z});
	const double largest = std::max({size.x, size.y, size.z});

	// slices of a flat volume are cross-sections, but a flat volume has no mesh
	if (smallest < 0.0 || largest <= 0.0 || (mesh && smallest <= 0.0))
	{
		return QObject::tr(
			"Nothing to export: the upper limits have to be greater than the lower limits");
	}

	if (mesh)
	{
		// the same steps as in cMeshExport::ProcessVolume(), the first layer along x has no polygons
		const double step = largest / params->Get<int>("voxel_samples_x");
		if (int(size.x / step) < 2 || int(size.y / step) < 1 || int(size.z / step) < 1)
		{
			return QObject::tr(
				"Nothing to export: the volume is too thin for a mesh with a step of %1. Increase the "
				"number of samples or the distance between the limits.")
				.arg(step);
		}
	}
	return QString();
}
