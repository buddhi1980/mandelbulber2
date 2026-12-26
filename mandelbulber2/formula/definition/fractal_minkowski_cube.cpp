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

	// faces of the cube: the nearest one becomes a square with size 1 in the plane z = 0
	if (aux.i == 0 && fractal->transformCommon.functionEnabledx)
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
	if (aux.i == 0 && fractal->transformCommon.functionEnabledFalse) z.z = -z.z;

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

	// distances to the four kinds of squares, z.y >= 0
	double dy = z.y - 0.5;
	if (dy < 0.0) dy = 0.0;

	// bottom of the notch
	double dx = z.x - 0.5;
	if (dx < 0.0) dx = 0.0;
	double dz = z.z + 1.0;
	double distBottom = dx * dx + dy * dy + dz * dz;

	// wall of the notch
	dx = z.x - 0.5;
	dz = fabs(z.z + 0.5) - 0.5;
	if (dz < 0.0) dz = 0.0;
	double distWall = dx * dx + dy * dy + dz * dz;

	// square next to the notch
	dx = fabs(z.x - 1.0) - 0.5;
	if (dx < 0.0) dx = 0.0;
	double distSide = dx * dx + dy * dy + z.z * z.z;

	// square at the corner
	dy = fabs(z.y - 1.0) - 0.5;
	if (dy < 0.0) dy = 0.0;
	double distCorner = dx * dx + dy * dy + z.z * z.z;

	// the nearest square is the one to divide in the next iteration
	double dist = distBottom;
	if (distWall < dist) dist = distWall;
	if (distSide < dist) dist = distSide;
	if (distCorner < dist) dist = distCorner;

	if (dist == distBottom)
	{
		z.z += 1.0;
		col = fractal->foldColor.difs0000.x;
	}
	else if (dist == distWall)
	{
		temp = z.x;
		z.x = z.z + 0.5;
		z.z = 0.5 - temp;
		col = fractal->foldColor.difs0000.y;
	}
	else if (dist == distSide)
	{
		z.x -= 1.0;
		col = fractal->foldColor.difs0000.z;
	}
	else
	{
		z.x -= 1.0;
		z.y -= 1.0;
		col = fractal->foldColor.difs0000.w;
	}

	// rotation
	if (fractal->transformCommon.functionEnabledRFalse
			&& aux.i >= fractal->transformCommon.startIterationsR
			&& aux.i < fractal->transformCommon.stopIterationsR)
	{
		z = fractal->transformCommon.rotationMatrix.RotateVector(z);
	}

	aux.dist = (sqrt(dist) - fractal->transformCommon.offset0) / aux.DE;

	if (fractal->foldColor.auxColorEnabledFalse && aux.i >= fractal->foldColor.startIterationsA
			&& aux.i < fractal->foldColor.stopIterationsA)
	{
		aux.color += col;
	}
}
