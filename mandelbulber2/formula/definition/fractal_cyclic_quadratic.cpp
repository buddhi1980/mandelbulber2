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
 * Cyclic Quadratic - quadratic formula which treats x, y and z in the same way, in a circle
 * x = x^2 + 2 * x * z + Cx
 * y = y^2 + 2 * x * y + Cy
 * z = z^2 + 2 * y * z + Cz
 * The sum of the three numbers follows s = s^2 + Cx + Cy + Cz, the 2D Mandelbrot set on its real
 * axis.
 * Idea: C. Aten, A rock-paper-scissors Mandelbrot set (2026). The quadratic map goes back to M. T.
 * Menzel, P. R. Stein and S. M. Ulam, Quadratic transformations (1959).
 * Made here: the version for Mandelbulber with its distance estimate.
 * @reference
 * https://arxiv.org/abs/2608.19424
 */

#include "all_fractal_definitions.h"

#include "src/fractal.h"

cFractalCyclicQuadratic::cFractalCyclicQuadratic() : cAbstractFractal()
{
	nameInComboBox = "Cyclic Quadratic";
	internalName = "cyclic_quadratic";
	internalID = fractal::cyclicQuadratic;
	DEType = analyticDEType;
	DEFunctionType = logarithmicDEFunction;
	cpixelAddition = cpixelEnabledByDefault;
	defaultBailout = 10.0;
	DEAnalyticFunction = analyticFunctionLogarithmic;
	coloringFunction = coloringFunctionDefault;
}

void cFractalCyclicQuadratic::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	// Upper limit for the stretch of one step: the largest singular value of the derivative is not
	// larger than the square root of (largest sum of a row * largest sum of a column).
	double ax = fabs(z.x);
	double ay = fabs(z.y);
	double az = fabs(z.z);
	double xz = fabs(z.x + z.z);
	double xy = fabs(z.x + z.y);
	double yz = fabs(z.y + z.z);
	double row = max(max(xz + ax, xy + ay), yz + az);
	double column = max(max(xz + ay, xy + az), yz + ax);
	double r = sqrt(z.x * z.x + z.y * z.y + z.z * z.z);
	// Far away from the shape 0.5 * r * log(r) / DE is larger than the real distance. The first
	// iteration makes DE larger there, like the limit for 2D Julia sets (Koebe 1/4 theorem).
	if (aux.i == 0 && r > 1.5) aux.DE *= max(1.0, log(r) / (1.0 - 1.0 / (r * r)));
	aux.DE = aux.DE * 2.0 * sqrt(row * column) + 1.0;

	double newX = z.x * (z.x + 2.0 * z.z);
	double newY = z.y * (z.y + 2.0 * z.x);
	double newZ = z.z * (z.z + 2.0 * z.y);
	z.x = newX;
	z.y = newY;
	z.z = newZ;
}
