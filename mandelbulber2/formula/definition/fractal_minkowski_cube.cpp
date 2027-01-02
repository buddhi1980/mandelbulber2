/**
 * Mandelbulber v2, a 3D fractal generator  _%}}i*<.         ______
 * Copyright (C) 2026 Mandelbulber Team   _>]|=||i=i<,      / ____/ __    __
 *                                        \><||i|=>>%)     / /   __/ /___/ /_
 * This file is part of Mandelbulber.     )<=i=]=|=i<>    / /__ /_  __/_  __/
 * The project is licensed under GPLv3,   -<>>=|><|||`    \____/ /_/   /_/
 * see also COPYING file in this folder.    ~+{i%+++
 *
 * Authors: Robert Pancoast (rpancoast77@gmail.com)
 *
 * Minkowski cube - 3D version of the Minkowski island used for fractal antennas
 * Every square face is divided into 3x3 squares, and the middle one is pushed into the solid
 * (or pulled out of it), which adds four walls. The same is repeated with all 13 squares.
 * @reference https://www.hindawi.com/journals/ijap/2014/749043/
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalMinkowskiCube::cFractalMinkowskiCube() : cAbstractFractal()
{
	nameInComboBox = "Minkowski cube";
	internalName = "minkowski_cube";
	internalID = fractal::minkowskiCube;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionDefault;
}

void cFractalMinkowskiCube::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double temp;
	double col = 0.0;

	// aux.leftOutDist is negative before the first iteration of this formula (in a hybrid it isn't
	// always iteration 0), then it is the smallest distance to the squares which were left out
	bool firstIteration = aux.leftOutDist < 0.0;

	// faces of the cube: the nearest one becomes a square with size 1 in the plane z = 0
	if (firstIteration && fractal->transformCommon.functionEnabledx)
	{
		z.x = fabs(z.x);
		z.y = fabs(z.y);
		z.z = fabs(z.z);
		if (z.x > z.z)
		{
			temp = z.x;
			z.x = z.z;
			z.z = temp;
		}
		if (z.y > z.z)
		{
			temp = z.y;
			z.y = z.z;
			z.z = temp;
		}
		z.z -= 0.5;
	}

	// direction of the first notch
	if (firstIteration && fractal->transformCommon.functionEnabledFalse) z.z = -z.z;

	z.x = fabs(z.x);
	z.y = fabs(z.y);
	if (z.y > z.x)
	{
		temp = z.x;
		z.x = z.y;
		z.y = temp;
	}
	z *= 3.0;
	aux.DE *= 3.0;

	// Squares with a common edge are mirror images of each other, including everything that grows
	// from them. So the one on the same side of the mirror plane as the point is the nearer one.
	CVector4 zs = z; // position relative to the square
	double side = z.x + z.z;
	if (side > 0.5)
	{
		zs.x -= 1.0;
		col = fractal->foldColor.difs0000.z; // square next to the notch
		if (z.y > 0.5)
		{
			zs.y -= 1.0;
			col = fractal->foldColor.difs0000.w; // square at the corner
		}
	}
	else if (side > -0.5)
	{
		zs.x = z.z + 0.5;
		zs.z = 0.5 - z.x;
		col = fractal->foldColor.difs0000.y; // wall of the notch
	}
	else
	{
		zs.z += 1.0;
		col = fractal->foldColor.difs0000.x; // bottom of the notch
	}

	double dx = fabs(zs.x) - 0.5;
	if (dx < 0.0) dx = 0.0;
	double dy = fabs(zs.y) - 0.5;
	if (dy < 0.0) dy = 0.0;
	double dist = dx * dx + dy * dy + zs.z * zs.z;
	double leftOut = -1.0; // distance to the square which is left out

	// Only here the square at the corner can also be the nearest one, and it has no common edge with
	// the other square. The one which is left out still limits the distance. Everything that grows
	// from a square is inside of a pyramid with height 0.5, so the distance to the pyramid is used.
	if (z.y > 0.5 && side <= 0.5)
	{
		double dz = zs.z;
		if (dz < 0.0) dz = -zs.z - 0.5;
		if (dz < 0.0) dz = 0.0;
		double pyramid1 = sqrt(dx * dx + dy * dy + dz * dz);
		temp = (max(fabs(zs.x), fabs(zs.y)) - zs.z - 0.5) * SQRT_1_2;
		if (temp > pyramid1) pyramid1 = temp;

		z.x -= 1.0;
		z.y -= 1.0;
		dx = fabs(z.x) - 0.5;
		if (dx < 0.0) dx = 0.0;
		dy = fabs(z.y) - 0.5;
		if (dy < 0.0) dy = 0.0;
		dz = z.z;
		if (dz < 0.0) dz = -z.z - 0.5;
		if (dz < 0.0) dz = 0.0;
		double pyramid2 = sqrt(dx * dx + dy * dy + dz * dz);
		temp = (max(fabs(z.x), fabs(z.y)) - z.z - 0.5) * SQRT_1_2;
		if (temp > pyramid2) pyramid2 = temp;

		temp = dx * dx + dy * dy + z.z * z.z;
		if (temp < dist) dist = temp;

		leftOut = pyramid1;
		if (pyramid2 < pyramid1)
		{
			zs = z;
			col = fractal->foldColor.difs0000.w;
		}
		else
		{
			leftOut = pyramid2;
		}
	}
	z = zs;

	// rotation
	if (fractal->transformCommon.functionEnabledRFalse
			&& aux.i >= fractal->transformCommon.startIterationsR
			&& aux.i < fractal->transformCommon.stopIterationsR)
	{
		z = fractal->transformCommon.rotationMatrix.RotateVector(z);
	}

	// a preceding transform with the scale 0 gives a zero derivative
	double derivative = aux.DE;
	if (derivative < 1e-20) derivative = 1e-20;

	double distance = sqrt(dist) / derivative;
	if (!firstIteration && aux.leftOutDist < distance) distance = aux.leftOutDist;
	aux.dist = distance - fractal->transformCommon.offset0 / derivative;

	if (firstIteration) aux.leftOutDist = 1e20;
	leftOut /= derivative;
	if (leftOut >= 0.0 && leftOut < aux.leftOutDist) aux.leftOutDist = leftOut;

	if (fractal->foldColor.auxColorEnabledFalse && aux.i >= fractal->foldColor.startIterationsA
			&& aux.i < fractal->foldColor.stopIterationsA)
	{
		aux.color += col;
	}
}
