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
 *
 * With the target alone the camera flies back first when it goes forward and the next target is much
 * further away, also in the program of the authors. Such a flight is a zoom seen in the opposite
 * direction, so the point behind the camera is used for it instead of the target.
 */

#include "camera_path_interpolation.hpp"

#include <algorithm>
#include <cmath>

#include "camera_target.hpp"

namespace
{
//------------- target and distance (hyperbolic half-space) -------------

// The view moves by the same amount for a shift of the target by its size and for a zoom by e. This
// ratio (rho = sqrt(2) in the papers) makes the space hyperbolic with a curvature of -1.
const double targetScale = 2.0;

// The camera looks along the y axis when it isn't rotated
const CVector3 forward(0.0, 1.0, 0.0);

// point which describes the position of the view, as distances in front of the camera
enum enumViewPoint
{
	viewPointTarget = 1,
	viewPointBehind = -1, // as far behind the camera as the target is in front of it
};

struct sView
{
	CVector3 position; // target (or the point behind the camera) * targetScale
	double size;			 // distance from the camera to the target
};

// direction and length of a movement, relative to the size of the view
struct sViewVelocity
{
	CVector3 shift;
	double zoom = 0.0;
};

sView MoveView(const sView &view, const sViewVelocity &velocity)
{
	const double shiftLength = velocity.shift.Length();
	const double length = std::hypot(shiftLength, velocity.zoom);
	if (length == 0.0) return view;
	if (shiftLength < 1e-150) return {view.position, view.size * exp(velocity.zoom)};

	const double start = asinh(-velocity.zoom / shiftLength);
	const double end = start + length;
	return {view.position + velocity.shift * (view.size * sinh(length) / cosh(end) / shiftLength),
		view.size * cosh(start) / cosh(end)};
}

// movement along the shortest path from view1 to view2
sViewVelocity ViewDifference(const sView &view1, const sView &view2)
{
	const CVector3 shift = view2.position - view1.position;
	const double shiftLength = shift.Length();
	const double zoom = log(view2.size / view1.size);
	if (shiftLength < 1e-100 * std::min(view1.size, view2.size)) return {CVector3(), zoom};

	const double sizeRatio = view2.size / view1.size;
	const double shift1 = shiftLength / view1.size;
	const double shift2 = shiftLength / view2.size;
	const double start = -asinh(0.5 * ((sizeRatio - 1.0) * (sizeRatio + 1.0) / shift1 + shift1));
	const double end =
		-asinh(0.5 * ((1.0 - 1.0 / sizeRatio) * (1.0 + 1.0 / sizeRatio) / shift2 - shift2));
	const double length = end - start;
	return {shift * (length / cosh(start) / shiftLength), -length * tanh(start)};
}

sViewVelocity Combine(
	const sViewVelocity &a, double weightA, const sViewVelocity &b, double weightB)
{
	return {a.shift * weightA + b.shift * weightB, a.zoom * weightA + b.zoom * weightB};
}

double Dot(const sViewVelocity &a, const sViewVelocity &b)
{
	return a.shift.Dot(b.shift) + a.zoom * b.zoom;
}

sView Interpolate(const sView &view1, const sView &view2, double factor)
{
	// start from the closer end, because the smaller view needs the higher accuracy of the target
	if (view1.size > view2.size)
		return MoveView(view2, Combine(ViewDifference(view2, view1), 1.0 - factor, {}, 0.0));
	return MoveView(view1, Combine(ViewDifference(view1, view2), factor, {}, 0.0));
}

//------------- rotation -------------

struct sRotation // unit quaternion
{
	double w;
	CVector3 v;
};

sRotation Multiply(const sRotation &a, const sRotation &b)
{
	return {a.w * b.w - a.v.Dot(b.v), b.v * a.w + a.v * b.w + a.v.Cross(b.v)};
}

CVector3 Rotate(const sRotation &rotation, const CVector3 &vector)
{
	const CVector3 t = rotation.v.Cross(vector) * 2.0;
	return vector + t * rotation.w + rotation.v.Cross(t);
}

// The camera with the rotation (1, 0, 0, 0) looks along the y axis and has its top along the z axis
sRotation RotationFromCamera(const sCameraKey &key)
{
	const cCameraTarget cameraTarget(key.camera, key.target, key.top);
	const CVector3 x = cameraTarget.GetRightVector();
	const CVector3 y = cameraTarget.GetForwardVector();
	const CVector3 z = cameraTarget.GetTopVector();

	sRotation q;
	const double trace = x.x + y.y + z.z;
	if (trace > 0.0)
		q = {1.0 + trace, CVector3(y.z - z.y, z.x - x.z, x.y - y.x)};
	else if (x.x >= y.y && x.x >= z.z)
		q = {y.z - z.y, CVector3(1.0 + x.x - y.y - z.z, y.x + x.y, z.x + x.z)};
	else if (y.y >= z.z)
		q = {z.x - x.z, CVector3(y.x + x.y, 1.0 + y.y - x.x - z.z, z.y + y.z)};
	else
		q = {x.y - y.x, CVector3(z.x + x.z, z.y + y.z, 1.0 + z.z - x.x - y.y)};

	const double length = sqrt(q.w * q.w + q.v.Dot(q.v));
	return {q.w / length, q.v * (1.0 / length)};
}

sRotation Turn(const sRotation &rotation, const CVector3 &velocity)
{
	const double angle = velocity.Length();
	if (angle < 1e-100) return rotation;
	return Multiply(rotation, {cos(0.5 * angle), velocity * (sin(0.5 * angle) / angle)});
}

// shortest turn from rotation1 to rotation2
CVector3 RotationDifference(const sRotation &rotation1, const sRotation &rotation2)
{
	sRotation q = Multiply({rotation1.w, rotation1.v * -1.0}, rotation2);
	if (q.w < 0.0) q = {-q.w, q.v * -1.0};
	const double length = q.v.Length();
	if (length < 1e-100) return CVector3();
	return q.v * (2.0 * atan2(length, q.w) / length);
}

sRotation Interpolate(const sRotation &rotation1, const sRotation &rotation2, double factor)
{
	return Turn(rotation1, RotationDifference(rotation1, rotation2) * factor);
}

//------------- curve -------------

// Bezier curve, where the straight lines are the shortest paths between two points
template <class T>
T BezierCurve(const T &p0, const T &p1, const T &p2, const T &p3, double factor)
{
	const T a = Interpolate(p0, p1, factor);
	const T b = Interpolate(p1, p2, factor);
	const T c = Interpolate(p2, p3, factor);
	return Interpolate(Interpolate(a, b, factor), Interpolate(b, c, factor), factor);
}

sView ViewFromKey(const sCameraKey &key, enumViewPoint viewPoint)
{
	const CVector3 position =
		viewPoint == viewPointTarget ? key.target : key.camera * 2.0 - key.target;
	return {position * targetScale, (key.target - key.camera).Length()};
}

// The point with the shorter path between the two keys. It is the target, unless the other one is
// clearly better.
enumViewPoint ChooseViewPoint(const sCameraKey &key1, const sCameraKey &key2)
{
	double length[2];
	for (const enumViewPoint viewPoint : {viewPointTarget, viewPointBehind})
	{
		const sViewVelocity difference =
			ViewDifference(ViewFromKey(key1, viewPoint), ViewFromKey(key2, viewPoint));
		length[viewPoint == viewPointTarget ? 0 : 1] = sqrt(Dot(difference, difference));
	}
	return length[1] < 0.9 * length[0] ? viewPointBehind : viewPointTarget;
}

// Speed at a key: the average of the speeds on both sides of it, where the shorter side counts
// more. It is limited like in the monotone interpolation of Fritsch and Carlson, because the speed
// of a short segment would move the control point of a long one far behind the keys.
sViewVelocity SpeedAtKey(const sViewVelocity &speedBefore, double timeBefore,
	const sViewVelocity &speedAfter, double timeAfter)
{
	const double weightBefore = timeAfter / (timeBefore + timeAfter);
	sViewVelocity speed = Combine(speedBefore, weightBefore, speedAfter, 1.0 - weightBefore);

	double limit = 0.0;
	for (const sViewVelocity *side : {&speedBefore, &speedAfter})
	{
		const double sideSquare = Dot(*side, *side);
		if (!(sideSquare > 0.0)) return {}; // the camera stands still on this side

		// no movement away from the neighbour
		const double projection = Dot(speed, *side) / sideSquare;
		if (projection < 0.0) speed = Combine(speed, 1.0, *side, -projection);

		const double sideLimit = 3.0 * sqrt(sideSquare);
		limit = (side == &speedBefore) ? sideLimit : std::min(limit, sideLimit);
	}
	const double length = sqrt(Dot(speed, speed));
	return length > limit ? Combine(speed, limit / length, {}, 0.0) : speed;
}

// The same movement, but the shift of the camera instead of the shift of the point of the view
sViewVelocity CameraSpeed(const sViewVelocity &speed, const sRotation &rotation,
	const CVector3 &rotationSpeed, enumViewPoint viewPoint)
{
	const CVector3 fromCamera = Rotate(rotation, forward) * speed.zoom
															+ Rotate(rotation, rotationSpeed.Cross(forward));
	return {speed.shift - fromCamera * (targetScale * int(viewPoint)), speed.zoom};
}

// Control point of the curve next to the key. "duration" is negative for the point before the key.
void ControlPoint(const sCameraKey *previous, const sCameraKey &key, const sCameraKey *next,
	double duration, sView *view, sRotation *rotation)
{
	*rotation = RotationFromCamera(key);

	const double timeBefore = previous ? key.time - previous->time : 0.0;
	const double timeAfter = next ? next->time - key.time : 0.0;
	const enumViewPoint pointBefore = previous ? ChooseViewPoint(*previous, key) : viewPointTarget;
	const enumViewPoint pointAfter = next ? ChooseViewPoint(key, *next) : viewPointTarget;
	const enumViewPoint viewPoint = duration < 0.0 ? pointBefore : pointAfter;

	sViewVelocity viewBefore, viewAfter, rotationBefore, rotationAfter;
	if (previous)
	{
		// speed = difference / time, but the difference is calculated in the opposite direction
		viewBefore =
			Combine(ViewDifference(ViewFromKey(key, pointBefore), ViewFromKey(*previous, pointBefore)),
				-1.0 / timeBefore, {}, 0.0);
		rotationBefore.shift =
			RotationDifference(*rotation, RotationFromCamera(*previous)) * (-1.0 / timeBefore);
	}
	if (next)
	{
		viewAfter = Combine(ViewDifference(ViewFromKey(key, pointAfter), ViewFromKey(*next, pointAfter)),
			1.0 / timeAfter, {}, 0.0);
		rotationAfter.shift =
			RotationDifference(*rotation, RotationFromCamera(*next)) * (1.0 / timeAfter);
	}

	sViewVelocity viewSpeed = previous ? viewBefore : viewAfter;
	sViewVelocity rotationSpeed = previous ? rotationBefore : rotationAfter;
	if (previous && next)
	{
		rotationSpeed = SpeedAtKey(rotationBefore, timeBefore, rotationAfter, timeAfter);
		if (pointBefore == pointAfter)
		{
			viewSpeed = SpeedAtKey(viewBefore, timeBefore, viewAfter, timeAfter);
		}
		else
		{
			// Only the camera moves steadily from one kind of path to the other. It doesn't have to stop
			// where the zoom changes its direction, so both are limited separately.
			const sViewVelocity before =
				CameraSpeed(viewBefore, *rotation, rotationBefore.shift, pointBefore);
			const sViewVelocity after =
				CameraSpeed(viewAfter, *rotation, rotationAfter.shift, pointAfter);
			viewSpeed.shift =
				SpeedAtKey({before.shift, 0.0}, timeBefore, {after.shift, 0.0}, timeAfter).shift;
			viewSpeed.zoom =
				SpeedAtKey({CVector3(), before.zoom}, timeBefore, {CVector3(), after.zoom}, timeAfter).zoom;
			// back from the camera to the point of this path
			viewSpeed = CameraSpeed(
				viewSpeed, *rotation, rotationSpeed.shift, viewPoint == viewPointTarget ? viewPointBehind
																																								: viewPointTarget);
		}
	}

	*view = MoveView(ViewFromKey(key, viewPoint), Combine(viewSpeed, duration / 3.0, {}, 0.0));
	*rotation = Turn(*rotation, rotationSpeed.shift * (duration / 3.0));
}

} // namespace

bool HasOpticalFlowView(const sCameraKey &key)
{
	return ViewFromKey(key, viewPointTarget).size > 0.0;
}

sCameraKey InterpolateCameraOpticalFlow(const sCameraKey *before, const sCameraKey &k1,
	const sCameraKey &k2, const sCameraKey *after, double time)
{
	const double duration = k2.time - k1.time;
	if (duration <= 0.0 || time <= k1.time) return k1;
	if (time >= k2.time) return k2;

	if (!HasOpticalFlowView(k1) || !HasOpticalFlowView(k2)) return k1;
	// the path is also defined without the neighbours
	if (before && (!HasOpticalFlowView(*before) || before->time >= k1.time)) before = nullptr;
	if (after && (!HasOpticalFlowView(*after) || after->time <= k2.time)) after = nullptr;

	const double factor = (time - k1.time) / duration;

	sView view1, view2;
	sRotation rotation1, rotation2;
	ControlPoint(before, k1, &k2, duration, &view1, &rotation1);
	ControlPoint(&k1, k2, after, -duration, &view2, &rotation2);

	const enumViewPoint viewPoint = ChooseViewPoint(k1, k2);
	const sView view = BezierCurve(
		ViewFromKey(k1, viewPoint), view1, view2, ViewFromKey(k2, viewPoint), factor);
	const sRotation rotation =
		BezierCurve(RotationFromCamera(k1), rotation1, rotation2, RotationFromCamera(k2), factor);

	sCameraKey result;
	result.time = time;
	const CVector3 position = view.position * (1.0 / targetScale);
	const CVector3 toTarget = Rotate(rotation, forward) * view.size;
	result.camera = position - toTarget * viewPoint;
	result.target = viewPoint == viewPointTarget ? position : result.camera + toTarget;
	result.top = Rotate(rotation, CVector3(0.0, 0.0, 1.0));
	return result;
}
