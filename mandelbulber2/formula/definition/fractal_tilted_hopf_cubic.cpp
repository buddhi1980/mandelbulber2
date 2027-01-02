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
 * Tilted Hopf Cubic - power formula with four numbers, seen as the two planes a = (x, y) and
 * b = (z, w)
 * r = length of (x, y, z, w), t = atan2(|b|, |a|)
 * new a: length r ^ n * cos(n * t), angle n * angle of a
 * new b: length r ^ n * sin(n * t), angle n * angle of b
 * then + C with C = (x, y * cos(tilt), z, y * sin(tilt)) of the point.
 * The tilt turns the 3D slice through the 4D shape. n is odd: for even n the stretch has no limit.
 * Idea: P. Nylander, 4D Hopfbrot Set (2009), and O. Knill (2023).
 * Made here: our tilted slice through y and w, and the stretch in the distance estimate.
 * Related: Mandelbulb.
 * @reference
 * http://www.bugman123.com/Hypercomplex/index.html
 * https://arxiv.org/abs/2305.17848
 */

#include "all_fractal_definitions.h"

#include "src/fractal.h"

cFractalTiltedHopfCubic::cFractalTiltedHopfCubic() : cAbstractFractal()
{
	nameInComboBox = "Tilted Hopf Cubic";
	internalName = "tilted_hopf_cubic";
	internalID = fractal::tiltedHopfCubic;
	DEType = analyticDEType;
	DEFunctionType = logarithmicDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 10.0;
	DEAnalyticFunction = analyticFunctionLogarithmic;
	coloringFunction = coloringFunctionDefault;
}

void cFractalTiltedHopfCubic::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	// the first iteration starts at the tilted point C
	double tiltCos = cos(fractal->transformCommon.angle45 * M_PI_180);
	double tiltSin = sin(fractal->transformCommon.angle45 * M_PI_180);
	if (aux.i == 0)
	{
		z.w = z.y * tiltSin;
		z.y = z.y * tiltCos;
	}

	double n = 2.0 * floor(0.5 * fractal->transformCommon.int3) + 1.0; // odd number
	double lengthA = sqrt(z.x * z.x + z.y * z.y);
	double lengthB = sqrt(z.z * z.z + z.w * z.w);
	double r = sqrt(lengthA * lengthA + lengthB * lengthB);
	double t = atan2(lengthB, lengthA);
	double cosN = cos(n * t);
	double sinN = sin(n * t);
	double angleA = n * atan2(z.y, z.x);
	double angleB = n * atan2(z.w, z.z);
	double rPower = (r > 1.0e-15) ? pow(r, n - 1.0) : 0.0;

	// Exact stretch of the step: n along r and t, and n * |new length| / |old length| along the
	// two angles. For odd n the quotient is never larger than n.
	double stretch = 1.0;
	if (lengthA > 1.0e-6 * r)
		stretch = max(stretch, fabs(cosN) * r / lengthA);
	else
		stretch = n;
	if (lengthB > 1.0e-6 * r)
		stretch = max(stretch, fabs(sinN) * r / lengthB);
	else
		stretch = n;
	stretch = min(stretch, n);

	// Far away from the shape 0.5 * r * log(r) / DE is larger than the real distance. The first
	// iteration makes DE larger there, like the limit for 2D Julia sets (Koebe 1/4 theorem).
	if (aux.i == 0 && r > 1.5) aux.DE *= max(1.0, log(r) / (1.0 - 1.0 / (r * r)));
	aux.DE = aux.DE * rPower * n * stretch + 1.0;
	rPower *= r;
	z.x = rPower * cosN * cos(angleA);
	z.y = rPower * cosN * sin(angleA);
	z.z = rPower * sinN * cos(angleB);
	z.w = rPower * sinN * sin(angleB);

	// C of the point, tilted
	CVector4 c = aux.const_c;
	z.x += c.x;
	z.y += c.y * tiltCos;
	z.z += c.z;
	z.w += c.y * tiltSin;
}
