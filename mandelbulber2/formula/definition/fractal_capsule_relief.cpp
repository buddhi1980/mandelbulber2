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
 * Capsule Relief - a capsule with fractal ridges on one side, the other side stays smooth
 * The direction from the centre is mapped by the fourth power of a quaternion again and again. The
 * height at each of these directions depends on the height at the next one, so ridges carry
 * smaller ridges. Every direction has one height, so there are no caves and no loose parts.
 * The distance is safe: log(height) can't change faster than L per radian, and L is calculated
 * from the settings. The slope of a capsule is never more than halfLength, the map of the
 * directions stretches by 4, the mask by 1.5. So the gap to the surface along the radius, divided
 * by sqrt(1 + L^2), is never more than the real distance. The factor is larger for a stronger
 * relief.
 * Idea: A. L. Schor and T. Kim, A shape modulus for fractal geometry generation (2023), building
 * on the quaternion fractals by A. Norton (1982).
 * Made here: the rule that builds the height on a capsule from the last step back to the first,
 * the grain direction and the smooth side.
 * @reference
 * https://doi.org/10.1111/cgf.14905
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalCapsuleRelief::cFractalCapsuleRelief() : cAbstractFractal()
{
	nameInComboBox = "Capsule Relief";
	internalName = "capsule_relief";
	internalID = fractal::capsuleRelief;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalCapsuleRelief::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double halfLength = max(fractal->transformCommon.minR2p25, 0.0);
	double strength = 0.25 * max(fractal->transformCommon.scale1, 0.0);
	double detail = max(fractal->transformCommon.scale025, 0.0);
	int levels = min(max(fractal->transformCommon.int3, 1), 8);

	// distance to the capsule without relief, which is always inside of the shape
	double dx = max(fabs(z.x) - halfLength, 0.0);
	double plain = sqrt(dx * dx + z.y * z.y + z.z * z.z) - 1.0;

	// limits of the height and of its slope, from the smallest detail to the largest
	double top = log(1.0 + halfLength); // logarithm of the largest radius
	double slope = halfLength;
	for (int n = 1; n < levels - 1; n++)
	{
		slope = halfLength + 4.0 * detail * slope;
		top = log(1.0 + halfLength + detail * top);
	}
	double height = 0.0;
	if (levels > 1)
	{
		height = strength * top;
		slope = halfLength + 4.0 * strength * slope;
		if (!fractal->transformCommon.functionEnabledFalse) slope += 1.5 * height;
	}

	double dist = plain - height;
	double color = 0.0;

	if (plain > 0.0 && dist < 0.3)
	{
		double r = z.Length();
		double ux = z.x / r;
		double uy = z.y / r;
		double uz = z.z / r;

		// relief only on the side with positive y
		double mask = 1.0;
		if (!fractal->transformCommon.functionEnabledFalse)
		{
			mask = max(uy, 0.0);
			mask = mask * mask * (3.0 - 2.0 * mask);
		}

		double angle = fractal->transformCommon.angle0 * M_PI_180;
		double cosA = cos(angle);
		double sinA = sin(angle);
		double axis[8];
		axis[0] = fabs(ux);
		for (int n = 1; n < levels; n++)
		{
			// (ux, uy, uz, 0) ^ 4 is two times the square of a quaternion
			for (int k = 0; k < 2; k++)
			{
				double real = ux * ux - uy * uy - uz * uz;
				uy = 2.0 * ux * uy;
				uz = 2.0 * ux * uz;
				ux = real;
			}
			double temp = ux;
			ux = uy;
			uy = cosA * uz - sinA * temp;
			uz = sinA * uz + cosA * temp;
			double norm = 1.0 / sqrt(ux * ux + uy * uy + uz * uz);
			ux *= norm;
			uy *= norm;
			uz *= norm;
			axis[n] = fabs(ux);
		}

		// from the smallest detail to the largest: a capsule with a radius from the level before
		double surface = 1.0;
		for (int n = levels - 1; n >= 0; n--)
		{
			double size = 1.0;
			if (n > 0)
				size += detail * log(surface);
			else
				size += strength * mask * log(surface);
			double t = axis[n];
			double side = sqrt(max(1.0 - t * t, 0.0));
			if (size * t <= halfLength * side)
				surface = size / side;
			else
				surface =
					halfLength * t + sqrt(max(size * size - halfLength * halfLength * side * side, 0.0));
			if (n == 0 && height > 0.0) color = 10.0 * (size - 1.0) / height;
		}
		// Near the surface only the scaled gap is used: the distance to the capsule around everything
		// isn't scaled, so it would show as flat spots on the highest ridges.
		dist = max(dist - 0.1, (r - surface) / sqrt(1.0 + slope * slope));
	}
	dist = max(dist, 0.0);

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
