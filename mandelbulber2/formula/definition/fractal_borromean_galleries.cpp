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
 * Borromean Galleries - three linked rings, with smaller copies inside
 * Each ring is a stadium: two half circles and two straight lines. No two of the rings are linked,
 * but the three together cannot be separated.
 * The distance is exact: the center line of a stadium is the outline at the distance 1 from a line
 * segment, so the distance to it is known, and the tube has a constant radius.
 * Idea: the Borromean rings, in this form in C. Gunn and J. M. Sullivan, The Borromean rings: a
 * video about the new IMU logo (2008).
 * Made here: the controls for size and rotation from set to set.
 * Related: T>DIFS Torus, which adds one ring in each iteration.
 * @reference
 * https://archive.bridgesmathart.org/2008/bridges2008-63.html
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalBorromeanGalleries::cFractalBorromeanGalleries() : cAbstractFractal()
{
	nameInComboBox = "Borromean Galleries";
	internalName = "borromean_galleries";
	internalID = fractal::borromeanGalleries;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalBorromeanGalleries::FormulaCode(
	CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double lineLength = fractal->transformCommon.offset05; // half of the straight part
	double radius = fractal->transformCommon.offset01;		 // radius of the tubes
	double ratio = fabs(fractal->transformCommon.scale3);	 // size of a level, compared with the next
	if (ratio < 1.0) ratio = 1.0;

	// the number of levels is a real number: with a fraction the tubes of the last level are thin
	double levels = min(max(fractal->transformCommon.scale4, 0.0), 6.0);
	double size = 1.0;
	double best = 1e20;

	CVector4 p = z;
	for (int i = 0; i < 6; i++)
	{
		if (levels <= i) break;
		double tube = radius * min(levels - i, 1.0);
		double level = i;

		for (int j = 0; j < 3; j++)
		{
			double dx = max(fabs(p.x) - lineLength, 0.0);
			double ring = sqrt(dx * dx + p.y * p.y) - 1.0;
			double dist = (sqrt(ring * ring + p.z * p.z) - tube) * size;
			if (dist < best)
			{
				best = dist;
				aux.color = 1.5 + 8.0 * j + 2.0 * level;
			}
			// the next ring: the axes change places
			double temp = p.x;
			p.x = p.y;
			p.y = p.z;
			p.z = temp;
		}

		// the next level is smaller and can be rotated
		if (fractal->transformCommon.functionEnabledRFalse)
			p = fractal->transformCommon.rotationMatrix.RotateVector(p);
		p *= ratio;
		size /= ratio;
	}

	aux.dist = best / aux.DE;

	// a large z ends the iteration, so that the shape is calculated only once
	z = CVector4(1e10, 0.0, 0.0, 0.0);
}
