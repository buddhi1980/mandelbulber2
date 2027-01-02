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
 * Radius Memory Bulb - Mandelbulb whose new radius also depends on the radius of the iteration
 * before
 * mix = (1 - memory) * r + memory * (radius of the iteration before)
 * radius = r * mix ^ (power - 1), both angles * power, then + C
 * memory = 0 is the ordinary Mandelbulb.
 * Above 1 the change of the radius counts more than the radius itself, and buds become spikes.
 * mix is never below 0: when the radius grows too fast, the point goes back to C.
 * The first iteration has no radius before and uses its own.
 * aux.temp1000 keeps the radius and aux.DE0 the derivative of the radius of the iteration before.
 * aux.pseudoKleinianDE is the stretch in all directions, relative to aux.DE.
 * aux.DE0 is 0 at the start and at least 1 after the first iteration.
 * In a hybrid, formulas which also use these variables change this memory.
 * Idea: the Mandelbulb by Daniel White and Paul Nylander, and the memory by R. Alonso-Sanz, A
 * glimpse of the Mandelbulb with memory (2016), equations 9 and 15.
 * Made here: the memory acts on all factors of the radius but one, and can go above 1, where the
 * buds become spikes.
 * Related: Mandelbulb.
 * @reference
 * https://doi.org/10.25088/ComplexSystems.25.2.109
 */

#include "all_fractal_definitions.h"

#include "src/fractal.h"

cFractalRadiusMemoryBulb::cFractalRadiusMemoryBulb() : cAbstractFractal()
{
	nameInComboBox = "Radius Memory Bulb";
	internalName = "radius_memory_bulb";
	internalID = fractal::radiusMemoryBulb;
	DEType = analyticDEType;
	DEFunctionType = logarithmicDEFunction;
	cpixelAddition = cpixelEnabledByDefault;
	defaultBailout = 10.0;
	DEAnalyticFunction = analyticFunctionLogarithmic;
	coloringFunction = coloringFunctionDefault;
}

void cFractalRadiusMemoryBulb::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double rr = z.x * z.x + z.y * z.y + z.z * z.z;
	double r = sqrt(rr);
	double power = fractal->transformCommon.pwr4;
	double memory = fractal->transformCommon.scale015;

	double oldR = aux.temp1000;
	double oldDE = aux.DE0;
	if (oldDE <= 0.0) memory = 0.0; // first iteration
	aux.temp1000 = r;
	aux.DE0 = aux.DE;

	double newX = 0.0;
	double newY = 0.0;
	double newZ = 0.0;
	double mix1 = (1.0 - memory) * r + memory * oldR;
	double mixPower = 0.0; // mix ^ (power - 1)
	double slope = 0.0;		 // r * (derivative of mix ^ (power - 1))
	if (r > 1.0e-15 && mix1 > 1.0e-15)
	{
		double longitude = power * atan2(z.y, z.x);
		double latitude = power * asin(max(-1.0, min(1.0, z.z / r)));
		double cosLatitude = cos(latitude);
		newX = cosLatitude * cos(longitude);
		newY = cosLatitude * sin(longitude);
		newZ = sin(latitude);
		mixPower = pow(mix1, power - 1.0);
		slope = (power - 1.0) * mixPower * r / mix1;
	}

	// Largest change of the new radius (radial) and of the new point (total). The new radius depends
	// only on the last two radii, so it changes less than the point turns. As in the Mandelbulb, the
	// larger stretch along the longitude near the poles is not included, so it is not a proof.
	double oldTotal = aux.DE * max(1.0, aux.pseudoKleinianDE);
	double along = fabs(mixPower + slope * (1.0 - memory));
	double across = power * mixPower;
	double before = slope * memory * oldDE;
	double turn = across * oldTotal;
	double radial = min(along * aux.DE + before, 1.0e30);
	double total = min(max(along, across) * oldTotal + before, sqrt(radial * radial + turn * turn));
	total = min(max(radial, total), 1.0e30);

	// Adding C turns the direction of the radius, so a part of the total stretch becomes radial.
	// aux.const_c is not C in Julia mode, therefore at least 1.5.
	double newR = mixPower * r;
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

	z.x = newX * mixPower * r;
	z.y = newY * mixPower * r;
	z.z = newZ * mixPower * r;
}
