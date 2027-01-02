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
 * Chebyshev Chambers - a cube with cavities between the zeros of Chebyshev polynomials
 * The solid is T(x) + T(y) + T(z) + 1 <= aperture with the Chebyshev polynomial
 * T(x) = cos(degree * acos(x)), beyond 1 it is cosh(degree * acosh(x)). T grows quickly there, so
 * the solid ends by itself close to the cube from -1 to 1. A cut at 1 would leave flat discs. The
 * cells get smaller towards the edges of the cube. The aperture opens or closes the passages. Even
 * degrees give the polynomial, all values between them give a continuous change (the shape is
 * symmetric, so |x| is used).
 * The distance is safe: the sum can't fall faster than by sqrt(3) * slope * d, and not faster than
 * by |gradient| * d + second * d^2 / 2. The values slope and second are the largest first and
 * second derivatives of T from 0 to the side of a box around the solid, both are reached at the
 * side.
 * Idea: surfaces by S. V. Chmutov (1982), see O. Labs, and A. Dimca and G. Sticlaru (2012).
 * Made here: the solid on one side of the surface, the control for the degree and the distance
 * estimate.
 * Related: Menger Chebyshev, which uses the same polynomials in another way.
 * @reference
 * https://oliverlabs.net/data/phdthesis_oliver_labs.pdf
 * https://doi.org/10.1002/mana.201100326
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalChebyshevChambers::cFractalChebyshevChambers() : cAbstractFractal()
{
	nameInComboBox = "Chebyshev Chambers";
	internalName = "chebyshev_chambers";
	internalID = fractal::chebyshevChambers;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalChebyshevChambers::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double degree = max(fractal->transformCommon.scale8, 2.0);
	double degree2 = degree * degree;

	// Box around the solid. T is at most 1 + aperture in the solid. The box is a bit larger, so that
	// its sides don't show on the surface.
	double top = 2.0 + max(fractal->transformCommon.offsetp05, 0.0);
	double sideAngle = acosh(top) / degree;
	double side = cosh(sideAngle);

	// Distance to the box. The nearest point of the box is also nearer to all points of the solid,
	// and both distances are the sides of a triangle with at least a right angle.
	CVector4 p = fabs(z);
	double ox = max(p.x - side, 0.0);
	double oy = max(p.y - side, 0.0);
	double oz = max(p.z - side, 0.0);
	double outside = ox * ox + oy * oy + oz * oz;
	double dist = sqrt(outside);
	double color = 8.0 * z.Length();

	if (dist < 0.3)
	{
		double pos[3];
		pos[0] = min(p.x, side);
		pos[1] = min(p.y, side);
		pos[2] = min(p.z, side);
		double sum = 1.0 - fractal->transformCommon.offsetp05;
		double gradient2 = 0.0;
		for (int n = 0; n < 3; n++)
		{
			double root = sqrt(fabs((1.0 - pos[n]) * (1.0 + pos[n])));
			double slope = degree2;
			if (pos[n] < 1.0)
			{
				double angle = degree * acos(pos[n]);
				sum += cos(angle);
				if (root * degree > 0.001) slope = degree * sin(angle) / root;
			}
			else
			{
				double angle = degree * acosh(pos[n]);
				sum += cosh(angle);
				if (root * degree > 0.001) slope = degree * sinh(angle) / root;
			}
			gradient2 += slope * slope;
		}

		double inside = 0.0;
		if (sum > 0.0)
		{
			double sideRoot = sinh(sideAngle);
			double maxSlope = degree * sqrt(top * top - 1.0) / sideRoot;
			double second = (degree2 * top - side * maxSlope) / (sideRoot * sideRoot);
			inside = 2.0 * sum / (sqrt(gradient2) + sqrt(gradient2 + 2.0 * second * sum));
			inside = max(inside, sum / (1.7320508075688772 * maxSlope));
		}
		dist = sqrt(outside + inside * inside);
	}

	// a preceding transform can have changed the scale
	dist /= aux.DE;
	if (dist < aux.dist)
	{
		aux.dist = dist;
		aux.color += color;
	}

	// The shape is complete after one iteration, so leave the loop.
	z.x = 1e16;
}
