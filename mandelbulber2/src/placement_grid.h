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
 * Authors: Robert Pancoast (rpancoast77@gmail.com)
 *
 * 3D grid shown over the image, which helps to place objects
 */

#ifndef MANDELBULBER2_SRC_PLACEMENT_GRID_H_
#define MANDELBULBER2_SRC_PLACEMENT_GRID_H_

#include <functional>
#include <memory>
#include <vector>

#include "algebra.hpp"
#include "projection_3d.hpp"

class cParameterContainer;

struct sPlacementGridSettings
{
	bool visible = false;
	bool planeXY = true;
	bool planeXZ = false;
	bool planeYZ = false;
	double spacing = 0.0; // 0 - calculated from the distance between camera and target
	CVector3 origin;
};

struct sPlacementGridLine
{
	CVector3 point1;
	CVector3 point2;
	int axis;						// axis the line is parallel to: 0 - x, 1 - y, 2 - z
	bool throughOrigin; // the line goes through the origin of the grid
};

double PlacementGridSpacing(
	const sPlacementGridSettings &settings, const CVector3 &camera, const CVector3 &target);

// The planes go through the origin of the grid, and the lines are at multiples of the spacing from
// it. Only the part of the planes near the camera target is covered.
std::vector<sPlacementGridLine> PlacementGridLines(
	const sPlacementGridSettings &settings, const CVector3 &camera, const CVector3 &target);

// projection of the grid to the image, the same as the renderer uses for its pixels
class cPlacementGridView
{
public:
	struct sSegment
	{
		CVector3 point1;
		CVector3 point2;
		// x and y in pixels, z is the distance from the camera
		CVector3 screen1;
		CVector3 screen2;
	};

	cPlacementGridView(
		std::shared_ptr<const cParameterContainer> params, double width, double height);

	// both eyes of a stereoscopic image have a projection of their own, so there is no grid
	static bool IsPossible(std::shared_ptr<const cParameterContainer> params);

	// returns false when the point can't be in the image
	bool Project(const CVector3 &point, CVector3 *screenPoint) const;

	// the parts of the line which are in front of the camera
	std::vector<sSegment> Segments(const sPlacementGridLine &line) const;

	// Finds the point of the lines which is the nearest one to the position in the image.
	// getDepth gives the distance of the surface for a pixel. Points behind it are not accepted.
	bool FindNearestPoint(const std::vector<sPlacementGridLine> &lines,
		const CVector2<double> &position, double maxDistance,
		const std::function<double(int x, int y)> &getDepth, CVector3 *nearestPoint) const;

private:
	void AddSegment(
		const CVector3 &point1, const CVector3 &point2, std::vector<sSegment> *segments) const;

	CVector3 camera;
	CRotationMatrix mRotInv;
	params::enumPerspectiveType perspectiveType;
	double fov;
	double reverse;
	double aspectRatio;
	double width;
	double height;
	double nearestDepth;
};

#endif /* MANDELBULBER2_SRC_PLACEMENT_GRID_H_ */
