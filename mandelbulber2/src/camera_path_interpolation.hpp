/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2026 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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
 * camera path with a constant apparent speed of the image, also for extreme zooms
 *
 * The path follows the metric of "OptFlowCam: A 3D-Image-Flow-Based Metric in Camera Space for
 * Camera Paths in Scenes with Extreme Scale Variations" (https://livelyliz.github.io/OptFlowCam/,
 * issue #961). The target and the distance to it are a point in the hyperbolic half-space, where
 * the shortest paths are known (van Wijk and Nuij, "Smooth and efficient zooming and panning").
 */

#ifndef MANDELBULBER2_SRC_CAMERA_PATH_INTERPOLATION_HPP_
#define MANDELBULBER2_SRC_CAMERA_PATH_INTERPOLATION_HPP_

#include "algebra.hpp"

struct sCameraKey
{
	double time = 0.0;
	CVector3 camera;
	CVector3 target;
	CVector3 top;
};

// There is no direction and no zoom without a distance from the camera to the target
bool HasOpticalFlowView(const sCameraKey &key);

// Camera between the keys k1 and k2. The keys "before" and "after" are the neighbours of this
// segment, which are needed for a smooth movement through the keys. They can be nullptr at the
// first and last key. Both k1 and k2 need HasOpticalFlowView().
sCameraKey InterpolateCameraOpticalFlow(const sCameraKey *before, const sCameraKey &k1,
	const sCameraKey &k2, const sCameraKey *after, double time);

#endif /* MANDELBULBER2_SRC_CAMERA_PATH_INTERPOLATION_HPP_ */
