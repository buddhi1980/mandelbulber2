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
 * Horned Sphere - a thick ring is open at the top. Each of its two ends splits into two horns,
 * which form an open ring again. The two rings are linked, but they don't touch. In the opening of
 * each ring the same picture repeats smaller, without an end. A horn is an arc whose radius
 * decreases, first slowly and then faster. The nearest point of the arc without this change is
 * known. The change makes the distance smaller, at most by the factor sqrt(1 -
 * pi^2 * m^2 * a / (4 * r)): m is the largest change of the radius per length, a the radius of the
 * arc and r the distance of the point from its axis. This follows from sin(x / 2) >= x / pi. So
 * the distance is never larger than the real one. A smaller copy is left out if the sphere around
 * it is farther away than a horn which was already found.
 * Idea: J. W. Alexander, An example of a simply connected surface bounding a region which is not
 * simply connected (1924).
 * Made here: the shape of the horns and the distance estimate.
 * @reference
 * https://doi.org/10.1073/pnas.10.1.8
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalHornedSphere::cFractalHornedSphere() : cAbstractFractal()
{
	nameInComboBox = "Horned Sphere";
	internalName = "horned_sphere";
	internalID = fractal::hornedSphere;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalHornedSphere::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	int depth = min(fractal->transformCommon.int6, 12);
	double thickness = max(fractal->transformCommon.scale1, 0.001);
	double opening = min(max(fractal->transformCommon.offset05, 0.05), 1.5); // half angle

	// the thick ring with the radius 1, open at the top
	double firstSize = 0.62; // half of the first opening
	double arc = M_PI - asin(firstSize);
	double start = 0.34 * thickness;
	double end = 0.13 * thickness;
	double rho = sqrt(z.x * z.x + z.z * z.z);
	double angle = 0.0;
	if (rho > 0.0) angle = atan2(fabs(z.x), -z.z);
	double over = max(angle - arc, 0.0); // angle behind the end of the arc
	double chord = sin(0.5 * over);
	double axis = sqrt((rho - 1.0) * (rho - 1.0) + 4.0 * rho * chord * chord + z.y * z.y);
	double slope = 2.0 * (start - end) / arc; // largest change of the radius per length
	double loss = 1.0;
	if (rho > 0.0) loss = min(2.4674011 * slope * slope / rho, 1.0);
	double part = min(angle / arc, 1.0);
	double dist = axis * sqrt(1.0 - loss) - start + (start - end) * part * part;
	dist = max(dist, axis - start - 0.1); // better in the middle of the ring
	double color = 1.0;

	// Inside of a copy its half opening is 1: the rings have the radius 2/3 and their centers are at
	// x = -1/3 and x = 1/3
	double ring = 2.0 / 3.0;
	double scale = ring * sin(opening); // size of the next copy
	double shift = ring * cos(opening) - 0.5 * ring;
	arc = M_PI - opening;
	start = 0.17 * thickness;
	end = min(0.2 * scale * thickness, start);
	slope = 2.0 * (start - end) / (arc * ring);
	double bound = 1.0 + start; // sphere around a copy

	// copies which still have to be searched
	double px[14];
	double py[14];
	double pz[14];
	double size[14];
	double gap[14];
	int level[14];
	int waiting = 0;
	if (depth > 0)
	{
		px[0] = z.x / firstSize;
		py[0] = (z.z - sqrt(1.0 - firstSize * firstSize)) / firstSize;
		pz[0] = z.y / firstSize;
		size[0] = firstSize;
		gap[0] = -1.0e10;
		level[0] = 1;
		waiting = 1;
	}

	for (int count = 0; count < 10000 && waiting > 0; count++)
	{
		waiting--;
		if (gap[waiting] >= dist) continue;
		double x = px[waiting];
		double y = py[waiting];
		double h = pz[waiting];
		double copySize = size[waiting];
		int copyLevel = level[waiting];

		// the nearer copy has to be the last one in the list
		double side =
			(y * y + (x - shift) * (x - shift) + h * h < y * y + (x + shift) * (x + shift) + h * h)
				? 1.0
				: -1.0;
		for (int n = 0; n < 2; n++)
		{
			// one open ring: rx points to its beginning, the plane contains rx and ry
			double rx = side * x - 0.5 * ring;
			double ry = (side < 0.0) ? y : h;
			double rh = (side < 0.0) ? h : y;
			rho = sqrt(rx * rx + ry * ry);
			angle = 0.0;
			if (rho > 0.0) angle = atan2(fabs(ry), rx);
			over = max(angle - arc, 0.0);
			chord = sin(0.5 * over);
			axis = sqrt((rho - ring) * (rho - ring) + 4.0 * rho * ring * chord * chord + rh * rh);
			loss = 1.0;
			if (rho > 0.0) loss = min(2.4674011 * slope * slope * ring / rho, 1.0);
			part = min(angle / arc, 1.0);
			double horn = axis * sqrt(1.0 - loss) - start + (start - end) * part * part;
			horn = max(horn, axis - start - 0.1 * ring);
			horn *= copySize;
			if (horn < dist)
			{
				dist = horn;
				color = 1.0 + 2.0 * copyLevel;
			}

			// the smaller copy in its opening
			if (copyLevel < depth)
			{
				double newX = ry / scale;
				double newY = (x + side * shift) / scale;
				double newH = rh / scale;
				double newGap = sqrt(newX * newX + newY * newY + newH * newH) - bound;
				newGap *= copySize * scale;
				if (newGap < dist)
				{
					px[waiting] = newX;
					py[waiting] = newY;
					pz[waiting] = newH;
					size[waiting] = copySize * scale;
					gap[waiting] = newGap;
					level[waiting] = copyLevel + 1;
					waiting++;
				}
			}
			side = -side;
		}
	}

	aux.dist = dist / aux.DE;
	aux.color = color;
	z.x = 1000.0; // the shape is complete after one iteration
}
