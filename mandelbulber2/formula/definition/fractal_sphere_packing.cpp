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
 * Sphere Packing, also called Apollonian packing - four equal spheres touch each other inside of a
 * sphere with the radius 1. The gaps are filled again and again with spheres which touch four
 * others. Every new sphere is the mirror image of an old one, by an inversion which keeps the four
 * spheres which it touches. Spheres are written as center / radius and 1 / radius. In this form
 * the inversion is only a sum. The spheres are searched like a tree, the nearest gap first. All
 * spheres behind one inversion are inside of its mirror sphere, which is known too. A gap is left
 * out if its mirror sphere is farther away than a sphere which was already found, so near the
 * shape the distance is exact. Far away it is the distance to a bounding sphere, which is never
 * larger.
 * Idea: R. Lachlan (1886), D. W. Boyd, The osculatory packing of a three dimensional sphere
 * (1973), and R. L. Graham and others.
 * Made here: the settings for size and depth, and the distance with a search and simple bounds far
 * away.
 * @reference
 * https://doi.org/10.1098/rstl.1886.0016
 * https://doi.org/10.4153/CJM-1973-030-5
 * https://arxiv.org/abs/math/0010324
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalSpherePacking::cFractalSpherePacking() : cAbstractFractal()
{
	nameInComboBox = "Sphere Packing";
	internalName = "sphere_packing";
	internalID = fractal::spherePacking;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalSpherePacking::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double size = min(max(fractal->transformCommon.scale1, 0.0), 1.0);
	double maxBend = 1.0 / max(fractal->transformCommon.offsetp01, 0.0001);
	int depth = min(fractal->transformCommon.int8X, 16);

	// center / radius and 1 / radius of the five spheres around the current gap. The first one is the
	// sphere around everything, its inside is outside.
	double sx[5];
	double sy[5];
	double sz[5];
	double bend[5];
	double r4 = sqrt(6.0) - 2.0; // radius of the four equal spheres
	double pos = (1.0 / r4 - 1.0) * sqrt(1.0 / 3.0);
	for (int n = 0; n < 5; n++)
	{
		sx[n] = (n == 1 || n == 2) ? pos : -pos;
		sy[n] = (n == 1 || n == 3) ? pos : -pos;
		sz[n] = (n == 1 || n == 4) ? pos : -pos;
		bend[n] = 1.0 / r4;
	}
	sx[0] = 0.0;
	sy[0] = 0.0;
	sz[0] = 0.0;
	bend[0] = -1.0;

	double dist = sqrt(z.x * z.x + z.y * z.y + z.z * z.z) - 1.0; // from the sphere around everything
	double foundRadius = r4;
	int level = 0;
	if (dist > 0.1)
	{
		level = -1;
	}
	else
	{
		dist = 1.0e10;
		for (int n = 1; n < 5; n++)
		{
			double x = z.x - sx[n] * r4;
			double y = z.y - sy[n] * r4;
			double h = z.z - sz[n] * r4;
			dist = min(dist, sqrt(x * x + y * y + h * h) - size * r4);
		}
	}

	double gap[85];	 // distance from the mirror spheres of the gaps, 5 for each level
	double oldX[17]; // sphere which was replaced to reach a level
	double oldY[17];
	double oldZ[17];
	double oldBend[17];
	int replaced[17];
	replaced[0] = -1;
	bool enter = true;

	for (int count = 0; count < 20000 && level >= 0; count++)
	{
		if (enter)
		{
			// new spheres of this level
			enter = false;
			double sumX = sx[0] + sx[1] + sx[2] + sx[3] + sx[4];
			double sumY = sy[0] + sy[1] + sy[2] + sy[3] + sy[4];
			double sumZ = sz[0] + sz[1] + sz[2] + sz[3] + sz[4];
			double sumBend = bend[0] + bend[1] + bend[2] + bend[3] + bend[4];
			for (int n = 0; n < 5; n++)
			{
				int index = level * 5 + n;
				gap[index] = 1.0e20;
				if (level >= depth || n == replaced[level]) continue;
				// the order a, b, a gives the same sphere as b, a, b
				if (level > 1 && n == replaced[level - 1] && n > replaced[level]) continue;
				double newBend = sumBend - 2.0 * bend[n];
				if (newBend > maxBend) continue;

				double radius = 1.0 / newBend;
				double x = z.x - (sumX - 2.0 * sx[n]) * radius;
				double y = z.y - (sumY - 2.0 * sy[n]) * radius;
				double h = z.z - (sumZ - 2.0 * sz[n]) * radius;
				double newDist = sqrt(x * x + y * y + h * h) - size * radius;
				if (newDist < dist)
				{
					dist = newDist;
					foundRadius = radius;
				}

				// the mirror sphere is the difference of both spheres
				radius = 1.0 / (newBend - bend[n]);
				x = z.x - (sumX - 3.0 * sx[n]) * radius;
				y = z.y - (sumY - 3.0 * sy[n]) * radius;
				h = z.z - (sumZ - 3.0 * sz[n]) * radius;
				gap[index] = sqrt(x * x + y * y + h * h) - 2.0 * sqrt(3.0) * radius;
			}
		}

		// nearest gap which was not searched yet
		int next = -1;
		double nextGap = dist;
		for (int n = 0; n < 5; n++)
		{
			if (gap[level * 5 + n] < nextGap)
			{
				nextGap = gap[level * 5 + n];
				next = n;
			}
		}

		if (next >= 0)
		{
			gap[level * 5 + next] = 1.0e20;
			level++;
			replaced[level] = next;
			oldX[level] = sx[next];
			oldY[level] = sy[next];
			oldZ[level] = sz[next];
			oldBend[level] = bend[next];
			sx[next] = sx[0] + sx[1] + sx[2] + sx[3] + sx[4] - 2.0 * sx[next];
			sy[next] = sy[0] + sy[1] + sy[2] + sy[3] + sy[4] - 2.0 * sy[next];
			sz[next] = sz[0] + sz[1] + sz[2] + sz[3] + sz[4] - 2.0 * sz[next];
			bend[next] = bend[0] + bend[1] + bend[2] + bend[3] + bend[4] - 2.0 * bend[next];
			enter = true;
		}
		else
		{
			// nothing near is left, back to the level before
			if (level > 0)
			{
				int n = replaced[level];
				sx[n] = oldX[level];
				sy[n] = oldY[level];
				sz[n] = oldZ[level];
				bend[n] = oldBend[level];
			}
			level--;
		}
	}

	aux.dist = dist / aux.DE;
	aux.color = 1.0 + 2.0 * log(r4 / foundRadius); // from the size of the sphere
	z.x = 1000.0;																	 // the shape is complete after one iteration
}
