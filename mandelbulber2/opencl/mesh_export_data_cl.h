/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2018-19 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * TODO: data structure for mesh export kernel
 */

#ifndef MANDELBULBER2_OPENCL_MESH_EXPORT_DATA_CL_H_
#define MANDELBULBER2_OPENCL_MESH_EXPORT_DATA_CL_H_

typedef struct
{
	REAL3 limitMin;
	REAL3 limitMax;
	REAL distThresh;
	cl_int3 size;
	cl_int maxiter;
	cl_int sliceWidth;	// must be size.x + 1
	cl_int sliceHeight; // must be size.y + 1
	cl_int sliceIndex;
	cl_int coloredMesh;

} sClMeshExport;

#ifndef OPENCL_KERNEL_CODE
// BEGIN OPENCL_D_STRUCTS
typedef struct ALIGN_DOUBLE
{
	cl_double3 limitMin;
	cl_double3 limitMax;
	cl_double distThresh;
	cl_int3 size;
	cl_int maxiter;
	cl_int sliceWidth;
	cl_int sliceHeight;
	cl_int sliceIndex;
	cl_int coloredMesh;
} sClMeshExportD;

inline sClMeshExportD clPromoteSClMeshExportD(const sClMeshExport &source)
{
	sClMeshExportD target;
	target.limitMin = toClDouble3(source.limitMin);
	target.limitMax = toClDouble3(source.limitMax);
	target.distThresh = source.distThresh;
	target.size = source.size;
	target.maxiter = source.maxiter;
	target.sliceWidth = source.sliceWidth;
	target.sliceHeight = source.sliceHeight;
	target.sliceIndex = source.sliceIndex;
	target.coloredMesh = source.coloredMesh;
	return target;
}
// END OPENCL_D_STRUCTS
#endif /* OPENCL_KERNEL_CODE */

#endif /* MANDELBULBER2_OPENCL_MESH_EXPORT_DATA_CL_H_ */
