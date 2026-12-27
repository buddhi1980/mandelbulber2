/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2018-23 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * opencl representation of objects data
 */

#ifndef MANDELBULBER2_OPENCL_OBJECT_DATA_CL_H_
#define MANDELBULBER2_OPENCL_OBJECT_DATA_CL_H_

#ifndef OPENCL_KERNEL_CODE
#include "object_type_cl.h"
#include "opencl_algebra.h"
#endif

// object data
typedef struct ALIGN_REAL
{
	matrix33 rotationMatrix;
	matrix44 worldToLocalMatrix;
	REAL3 position;
	REAL3 size;
	REAL3 repeat;
	REAL absScale;
	REAL detailLevelMultiplier;
	REAL wallThickness;
	
	cl_int usedForVolumetric;
	cl_int materialId;
	cl_int objectId;
	cl_int enable;
	enumObjectTypeCl objectType;
} sObjectDataCl;

#ifndef OPENCL_KERNEL_CODE
// BEGIN OPENCL_D_STRUCTS
typedef struct ALIGN_DOUBLE
{
	matrix33D rotationMatrix;
	matrix44D worldToLocalMatrix;
	cl_double3 position;
	cl_double3 size;
	cl_double3 repeat;
	cl_double absScale;
	cl_double detailLevelMultiplier;
	cl_double wallThickness;
	cl_int usedForVolumetric;
	cl_int materialId;
	cl_int objectId;
	cl_int enable;
	enumObjectTypeCl objectType;
} sObjectDataClD;

inline sObjectDataClD clPromoteSObjectDataClD(const sObjectDataCl &source)
{
	sObjectDataClD target;
	target.rotationMatrix = toClMatrix33D(source.rotationMatrix);
	target.worldToLocalMatrix = toClMatrix44D(source.worldToLocalMatrix);
	target.position = toClDouble3(source.position);
	target.size = toClDouble3(source.size);
	target.repeat = toClDouble3(source.repeat);
	target.absScale = source.absScale;
	target.detailLevelMultiplier = source.detailLevelMultiplier;
	target.wallThickness = source.wallThickness;
	target.usedForVolumetric = source.usedForVolumetric;
	target.materialId = source.materialId;
	target.objectId = source.objectId;
	target.enable = source.enable;
	target.objectType = static_cast<enumObjectTypeCl>(source.objectType);
	return target;
}
// END OPENCL_D_STRUCTS
#endif /* OPENCL_KERNEL_CODE */

#endif /* MANDELBULBER2_OPENCL_OBJECT_DATA_CL_H_ */
