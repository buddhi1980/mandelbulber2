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

#include "placement_grid.h"

#include <algorithm>
#include <cmath>

#include "parameters.hpp"

namespace
{
// number of lines on each side of the middle line
const int linesPerSide = 10;

const int segmentsPerLine = 20;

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

cPlacementGridView::cPlacementGridView(
	std::shared_ptr<const cParameterContainer> params, double _width, double _height)
{
	width = _width;
	height = _height;
	camera = params->Get<CVector3>("camera");
	perspectiveType = params::enumPerspectiveType(params->Get<int>("perspective_type"));
	fov = CalcFOV(params->Get<double>("fov"), perspectiveType);
	reverse = params->Get<bool>("legacy_coordinate_system") ? -1.0 : 1.0;
	aspectRatio = perspectiveType == params::perspEquirectangular ? 2.0 : width / height;

	const CVector3 rotation = params->Get<CVector3>("camera_rotation") / 180.0 * M_PI;
	CRotationMatrix mRot;
	mRot.RotateZ(rotation.x);
	mRot.RotateX(rotation.y);
	mRot.RotateY(rotation.z);
	mRot.RotateZ(-params->Get<double>("sweet_spot_horizontal_angle") / 180.0 * M_PI);
	mRot.RotateX(params->Get<double>("sweet_spot_vertical_angle") / 180.0 * M_PI);
	mRotInv = mRot.Transpose();

	// relative to the size of the scene, so that it works in deep zooms too
	const double distance = (params->Get<CVector3>("target") - camera).Length();
	nearestDepth = 1e-6 * (distance > 0.0 ? distance : 1.0);
}

bool cPlacementGridView::IsPossible(std::shared_ptr<const cParameterContainer> params)
{
	return !params->Get<bool>("stereo_enabled");
}

// inversion of CalculateViewVector()
bool cPlacementGridView::Project(const CVector3 &point, CVector3 *screenPoint) const
{
	CVector3 view = mRotInv.RotateVector(point - camera);
	const double distance = view.Length();
	if (!(distance > 0.0)) return false;

	double x = 0.0;
	double y = 0.0;
	switch (perspectiveType)
	{
		case params::perspThreePoint:
		{
			if (!(view.y > 0.0)) return false;
			x = view.x / view.y / fov;
			y = view.z / view.y / fov;
			break;
		}
		case params::perspFishEye:
		case params::perspFishEyeCut:
		{
			const double r = std::hypot(view.x, view.z);
			const double angle = atan2(r, view.y);
			if (perspectiveType == params::perspFishEyeCut && angle > 0.5 * M_PI) return false;
			// the direction exactly to the front is the center of the image
			if (r > 0.0)
			{
				x = view.x / r * angle / fov;
				y = view.z / r * angle / fov;
			}
			else if (view.y < 0.0)
				return false;
			break;
		}
		case params::perspEquirectangular:
		{
			x = 2.0 * atan2(view.x, view.y) / fov;
			y = 2.0 * asin(std::max(-1.0, std::min(1.0, view.z / distance))) / fov;
			break;
		}
	}

	*screenPoint = CVector3((x / aspectRatio + 0.5) * width, (0.5 - y * reverse) * height, distance);
	return true;
}

void cPlacementGridView::AddSegment(
	const CVector3 &point1, const CVector3 &point2, std::vector<sSegment> *segments) const
{
	const CVector3 middle = (point1 + point2) * 0.5;
	const CVector3 view1 = point1 - camera;
	const CVector3 view2 = point2 - camera;
	const double distance1 = view1.Length();
	const double distance2 = view2.Length();

	// The line is drawn straight and with a linear depth, which is only right for a short segment.
	const bool isShort = std::max(distance1, distance2) < 1.25 * std::min(distance1, distance2)
											 && view1.Dot(view2) > 0.98 * distance1 * distance2;
	if (!isShort)
	{
		if ((point2 - point1).Length() < nearestDepth) return;
		AddSegment(point1, middle, segments);
		AddSegment(middle, point2, segments);
		return;
	}

	sSegment segment;
	segment.point1 = point1;
	segment.point2 = point2;
	CVector3 screenMiddle;
	if (!Project(point1, &segment.screen1) || !Project(point2, &segment.screen2)
			|| !Project(middle, &screenMiddle))
		return;

	// a segment behind the camera of a panorama starts at one edge of the image and ends at another
	const CVector3 difference = screenMiddle - (segment.screen1 + segment.screen2) * 0.5;
	const CVector3 length = segment.screen2 - segment.screen1;
	if (perspectiveType != params::perspThreePoint
			&& std::hypot(difference.x, difference.y) > 0.25 * std::hypot(length.x, length.y) + 1.0)
		return;

	segments->push_back(segment);
}

std::vector<cPlacementGridView::sSegment> cPlacementGridView::Segments(
	const sPlacementGridLine &line) const
{
	std::vector<sSegment> segments;
	const CVector3 step = (line.point2 - line.point1) / segmentsPerLine;
	for (int i = 0; i < segmentsPerLine; i++)
	{
		sSegment segment;
		segment.point1 = line.point1 + step * i;
		segment.point2 = line.point1 + step * (i + 1);

		if (perspectiveType == params::perspThreePoint)
		{
			// cut off the part which is behind the camera
			const double depth1 = mRotInv.RotateVector(segment.point1 - camera).y;
			const double depth2 = mRotInv.RotateVector(segment.point2 - camera).y;
			if (depth1 < nearestDepth && depth2 < nearestDepth) continue;
			const CVector3 cut =
				segment.point1
				+ (segment.point2 - segment.point1) * ((nearestDepth - depth1) / (depth2 - depth1));
			if (depth1 < nearestDepth) segment.point1 = cut;
			if (depth2 < nearestDepth) segment.point2 = cut;
		}

		AddSegment(segment.point1, segment.point2, &segments);
	}
	return segments;
}

bool cPlacementGridView::FindNearestPoint(const std::vector<sPlacementGridLine> &lines,
	const CVector2<double> &position, double maxDistance,
	const std::function<double(int x, int y)> &getDepth, CVector3 *nearestPoint) const
{
	auto distanceTo = [&position](const CVector3 &a, const CVector3 &b)
	{
		const double dx = b.x - a.x;
		const double dy = b.y - a.y;
		const double length2 = dx * dx + dy * dy;
		double t = 0.0;
		if (length2 > 0.0) t = ((position.x - a.x) * dx + (position.y - a.y) * dy) / length2;
		t = std::max(0.0, std::min(1.0, t));
		return std::hypot(a.x + dx * t - position.x, a.y + dy * t - position.y);
	};

	bool found = false;
	double nearest = maxDistance;
	for (const sPlacementGridLine &line : lines)
	{
		for (sSegment segment : Segments(line))
		{
			if (distanceTo(segment.screen1, segment.screen2) >= nearest) continue;

			// The middle of the visible part isn't the middle in space because of the perspective, so
			// the segment is cut in halves until it is short on the screen.
			for (int i = 0; i < 30; i++)
			{
				const CVector3 middle = (segment.point1 + segment.point2) * 0.5;
				CVector3 screenMiddle;
				if (!Project(middle, &screenMiddle)) break;
				if (distanceTo(segment.screen1, screenMiddle) < distanceTo(screenMiddle, segment.screen2))
				{
					segment.point2 = middle;
					segment.screen2 = screenMiddle;
				}
				else
				{
					segment.point1 = middle;
					segment.screen1 = screenMiddle;
				}
			}

			const CVector3 &screen = segment.screen1;
			const double distance = distanceTo(screen, segment.screen2);
			if (distance >= nearest) continue;
			if (screen.x < 0.0 || screen.y < 0.0 || screen.x >= width || screen.y >= height) continue;

			// The surface can hide the line although it doesn't cover the mouse pointer, so the depth is
			// taken at the line.
			if (float(screen.z) > float(getDepth(int(screen.x), int(screen.y)))) continue;

			nearest = distance;
			*nearestPoint = segment.point1;
			found = true;
		}
	}
	return found;
}
