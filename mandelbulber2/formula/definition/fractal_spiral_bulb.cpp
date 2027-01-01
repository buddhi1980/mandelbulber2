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
 * Spiral Bulb - Mandelbulb whose angles also turn with the logarithm of the radius, so the arms
 * wind up
 * radius = r ^ power, longitude = power * longitude + k * ln(r),
 * latitude = power * latitude + m * ln(r), then + C
 * k = 0 and m = 0 is the ordinary Mandelbulb.
 * aux.pseudoKleinianDE is the stretch in all directions, relative to aux.DE.
 * Idea: the Mandelbulb by Daniel White and Paul Nylander. Relatives are the complex powers by
 * David Makin (2009) and the logarithmic twist in A. Fletcher and J. Pratscher (2019).
 * Made here: separate twists for longitude and latitude, while the length stays r^n.
 * Related: Mandelbulb.
 * @reference
 * http://web.archive.org/web/2016/http://www.fractalforums.com/index.php?action=gallery;sa=view;id=1144
 * https://arxiv.org/abs/1908.11320
 */

#include "all_fractal_definitions.h"

#include "src/fractal.h"

cFractalSpiralBulb::cFractalSpiralBulb() : cAbstractFractal()
{
	nameInComboBox = "Spiral Bulb";
	internalName = "spiral_bulb";
	internalID = fractal::spiralBulb;
	DEType = analyticDEType;
	DEFunctionType = logarithmicDEFunction;
	cpixelAddition = cpixelEnabledByDefault;
	defaultBailout = 10.0;
	DEAnalyticFunction = analyticFunctionLogarithmic;
	coloringFunction = coloringFunctionDefault;
}

void cFractalSpiralBulb::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double rr = z.x * z.x + z.y * z.y + z.z * z.z;
	double r = sqrt(rr);
	double power = fractal->transformCommon.scale4;
	double k = fractal->transformCommon.scale5;
	double m = fractal->transformCommon.offset0;

	double newX = 0.0;
	double newY = 0.0;
	double newZ = 0.0;
	double rPower = 0.0;
	if (r > 1.0e-15)
	{
		double logR = log(r);
		double longitude = power * atan2(z.y, z.x) + k * logR;
		double latitude = power * asin(max(-1.0, min(1.0, z.z / r))) + m * logR;
		double cosLatitude = cos(latitude);
		newX = cosLatitude * cos(longitude);
		newY = cosLatitude * sin(longitude);
		newZ = sin(latitude);
		rPower = pow(r, power - 1.0);
	}

	// Largest change of the new radius (radial) and of the new point (total). The new radius does not
	// depend on the turn with ln(r), which is a shear with the given largest stretch. As in the
	// Mandelbulb, the larger stretch along the longitude near the poles is not included, so it is
	// not a proof.
	double shear = sqrt(k * k + m * m);
	double stretch = 0.5 * (shear + sqrt(shear * shear + 4.0 * power * power));
	double oldTotal = aux.DE * max(1.0, aux.pseudoKleinianDE);
	double turn = rPower * (power * oldTotal + shear * aux.DE);
	double radial = min(power * rPower * aux.DE, 1.0e30);
	double total = min(rPower * stretch * oldTotal, sqrt(radial * radial + turn * turn));
	total = min(max(radial, total), 1.0e30);

	// Adding C turns the direction of the radius, so a part of the total stretch becomes radial.
	// aux.const_c is not C in Julia mode, therefore at least 1.5.
	double newR = rPower * r;
	double sinC = 1.0;
	if (newR > 1.0e-15) sinC = min(1.0, max(1.5, aux.const_c.Length()) / newR);
	double part = 1.0;
	if (total > 1.0e-15) part = radial / total;
	double cosC = sqrt(1.0 - sinC * sinC);
	part =
		cosC * cosC * part * part + 2.0 * sinC * cosC * sqrt(max(0.0, 1.0 - part * part)) + sinC * sinC;
	radial = total * sqrt(min(1.0, part));

	// Far away from the shape 0.5 * r * log(r) / DE is larger than the real distance. The first
	// iteration makes DE larger there, like the limit for 2D Julia sets (Koebe 1/4 theorem).
	double farScale = 1.0;
	if (aux.i == 0 && r > 1.5) farScale = max(1.0, log(r) / (1.0 - 1.0 / (r * r)));
	aux.DE = radial * farScale + 1.0;
	aux.pseudoKleinianDE = (total * farScale + 1.0) / aux.DE;
	rPower *= r;
	z.x = newX * rPower;
	z.y = newY * rPower;
	z.z = newZ * rPower;
}
