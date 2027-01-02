/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2025 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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
 * OpenCL representation of node data for objects tree rendering
 * Corresponds to CPU-side cObjectsTree::sNodeDataForRendering
 */

#ifndef MANDELBULBER2_OPENCL_NODE_DATA_CL_H_
#define MANDELBULBER2_OPENCL_NODE_DATA_CL_H_

#ifndef OPENCL_KERNEL_CODE
#include "opencl_algebra.h"
#endif

typedef enum
{
	nodeTypeFractal = 1,
	nodeTypePrimitive = 2,
	// Light source leaf node: no geometry, skipped by distance estimation;
	// mirrors CPU enumNodeType::light (value 3)
	nodeTypeLight = 3,
	nodeTypeHybrid = 10,
	nodeTypeBooleanAdd = 11,
	nodeTypeBooleanMul = 12,
	nodeTypeBooleanSub = 13,
} enumNodeTypeCl;

// Node data for rendering - corresponds to CPU cObjectsTree::sNodeDataForRendering
typedef struct ALIGN16
{
	matrix33 rotationMatrix;
	matrix44 worldToLocalMatrix;

	cl_float3 repeat;
	cl_float3 julia_c;
	cl_float3 fractal_constant_factor;

	cl_float scale;
	cl_float absScale;
	cl_float detailLevelMultiplier;
	cl_float initial_waxis;
	cl_float smooth_de_combine_distance;
	cl_float smooth_de_combine_weight;

	cl_int id;
	cl_int parentId;
	cl_int userObjectId;
	cl_int internalObjectId;
	cl_int primitiveIdx;
	cl_int level;
	cl_int hybridSequenceIndex;
	cl_int material;
	cl_int enabled;

	// Common fractal parameters shared by all node types (including boolean groups)
	cl_int julia_mode;
	cl_int smooth_de_combine_enable;
	cl_int smooth_de_combine_type; // 0 polynomial smin, 1 weight morph (power-3 smooth min)

	cl_int formula_maxiter;

	enumNodeTypeCl type;
} sNodeDataForRenderingCl;

#endif /* MANDELBULBER2_OPENCL_NODE_DATA_CL_H_ */
