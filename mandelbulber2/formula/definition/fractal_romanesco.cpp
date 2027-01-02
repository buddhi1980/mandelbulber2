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
 * Romanesco - a cone with buds in golden angle order, like in a plant. Every bud is the same cone
 * with buds again, smaller and with its axis outward. One more bud stands upright on the tip. All
 * centers of the buds are on a cone too. In the coordinates radius and height this is a line, so
 * the distance from the bounding spheres of the buds is convex along the line. The search starts
 * at the minimum and goes in both directions until everything is farther away than a bud which was
 * already found. The radius of the bounding sphere is exact for this reason too: it is the largest
 * for the buds at the tip or at the rim.
 * The distance is never larger than the real one, because the distance from the planes of a cone
 * isn't either.
 * Idea: the plant. Spiral order after H. Vogel (1979). Cones on cones were rendered before by
 * Aleksandar Rodic (2009).
 * Made here: the size law of the buds, the search and the distance.
 * @reference
 * https://doi.org/10.1016/0025-5564(79)90080-4
 * https://akirodic.com/renderman/matrix.html
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalRomanesco::cFractalRomanesco() : cAbstractFractal()
{
	nameInComboBox = "Romanesco";
	internalName = "romanesco";
	internalID = fractal::romanesco;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalRomanesco::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	int depth = min(max(fractal->transformCommon.int3, 0), 6);
	double budSize = min(max(fractal->transformCommon.scale1, 0.01), 3.0);
	double buds = min(max(70.0 * fractal->transformCommon.scaleA1, 1.0), 2000.0);
	// golden angle in turns
	double turn = 0.381966011250105 + fractal->transformCommon.angle0 / 360.0;
	double cosTurn = cos(2.0 * M_PI * (turn - floor(turn + 0.5)));
	double sinTurn = sin(2.0 * M_PI * (turn - floor(turn + 0.5)));

	// t is 0 at the tip and 1 at the rim. Bud: radius rim * t, height tip * (1 - t), size size0 +
	// size1 * t
	double rim = 0.7544;
	double tip = 1.15;
	double size0 = 0.055 * budSize;
	double size1 = 0.23 * budSize;
	double cosTilt = 0.5570225467662173; // the axis of a bud leans outward by 0.98 radians
	double sinTilt = 0.8304973704919705;
	double crownSize = min(0.3 * budSize, 0.6); // the bud on the tip
	double crownHeight = tip * (1.0 - crownSize);

	// bounding sphere with the center (0, 0, middle)
	double middle = 0.144;
	double bound = 1.107; // for the cone alone
	double a = tip - middle + size0 * middle * cosTilt;
	double b = size0 * middle * sinTilt;
	bound = max(bound, sqrt(a * a + b * b) / (1.0 - size0));
	a = (size0 + size1) * middle * cosTilt - middle;
	b = rim + (size0 + size1) * middle * sinTilt;
	bound = max(bound, sqrt(a * a + b * b) / (1.0 - size0 - size1));

	bound = max(bound, (crownHeight - middle + crownSize * middle) / (1.0 - crownSize));

	// line of the centers of the bounding spheres
	double startR = size0 * middle * sinTilt;
	double startZ = tip + size0 * middle * cosTilt;
	double lineR = rim + size1 * middle * sinTilt;
	double lineZ = size1 * middle * cosTilt - tip;
	double lineLength2 = lineR * lineR + lineZ * lineZ;
	double growth = size1 * bound; // change of the radius of the bounding sphere
	double shift = 1.0e10;
	if (lineLength2 > growth * growth)
		shift = growth / sqrt(lineLength2 * (lineLength2 - growth * growth));

	// Planes around everything: the side and the bottom of the cone, moved outward. The largest value
	// is at the tip, at the rim or at the bud on the tip.
	double slopePlane = (startR * 1.4 + (startZ - 1.15) * 0.98) / 1.708917786 + size0 * bound;
	slopePlane =
		max(slopePlane, ((startR + lineR) * 1.4 + (startZ + lineZ - 1.15) * 0.98) / 1.708917786
											+ (size0 + size1) * bound);
	slopePlane = max(
		slopePlane, (crownHeight + crownSize * middle - 1.15) * 0.98 / 1.708917786 + crownSize * bound);
	slopePlane = max(slopePlane, 0.1);
	double bottom = max((size0 + size1) * bound - startZ - lineZ - 0.05, 0.1);
	bottom = max(bottom, crownSize * bound - crownHeight - crownSize * middle - 0.05);
	bottom = max(bottom, size0 * bound - startZ - 0.05);

	// one entry for each level
	double px[7];
	double py[7];
	double pz[7];
	double rho[7];
	double size[7];
	double upX[7]; // position turned to the next bud in the direction of the rim
	double upY[7];
	double downX[7]; // the same for the direction of the tip
	double downY[7];
	int crown[7]; // 1 when the bud on the tip was checked
	int up[7];
	int down[7];
	int side[7]; // 1 when the next bud is one in the direction of the rim

	px[0] = z.x;
	py[0] = z.y;
	pz[0] = z.z + 0.45;
	size[0] = 1.0;
	double h = pz[0] - middle;
	double dist = sqrt(z.x * z.x + z.y * z.y + h * h) - bound;
	double color = 1.0;
	int level = 0;
	bool enter = true;
	if (dist > 0.2)
		level = -1;
	else
		dist = 1.0e10;

	for (int count = 0; count < 20000 && level >= 0; count++)
	{
		if (enter)
		{
			enter = false;
			double x = px[level];
			double y = py[level];
			h = pz[level];
			double r = sqrt(x * x + y * y);
			rho[level] = r;

			// the cone itself, without buds it is a little larger
			double cone = (level == depth) ? max((r * 1.25 + (h - 1.25) * 0.98) / 1.588363938, -h - 0.12)
																		 : max((r * 1.4 + (h - 1.15) * 0.98) / 1.708917786, -h - 0.05);
			cone *= size[level];
			if (cone < dist)
			{
				dist = cone;
				color = (level == depth) ? 2.0 + 4.0 * min(max(h, 0.0), 1.25) : 1.0;
			}
			if (level == depth)
			{
				level--;
				continue;
			}

			// start of the search: the nearest bounding sphere in the plane of radius and height
			double dr = r - startR;
			double dz = h - startZ;
			double t = (dr * lineR + dz * lineZ) / lineLength2;
			t += fabs(dr * lineZ - dz * lineR) * shift;
			t = min(max(t, 0.0), 1.0);
			int last = (int)ceil(buds) - 1;
			int first = min((int)(t * t * buds), last);
			up[level] = first + 1;
			down[level] = first;
			crown[level] = 0;
			double angle = first * turn;
			angle = 2.0 * M_PI * (angle - floor(angle));
			double c = cos(angle);
			double s = sin(angle);
			side[level] = 1;
			downX[level] = x * c + y * s;
			downY[level] = y * c - x * s;
			upX[level] = downX[level] * cosTurn + downY[level] * sinTurn;
			upY[level] = downY[level] * cosTurn - downX[level] * sinTurn;
		}

		double bx;
		double by;
		double bz;
		double scale;
		if (crown[level] == 0)
		{
			crown[level] = 1;
			scale = crownSize;
			bx = px[level] / scale;
			by = py[level] / scale;
			bz = (pz[level] - crownHeight) / scale;
		}
		else
		{
			// Next bud whose bounding sphere is near enough, in turn on both sides. A side is closed when
			// the rest of it is farther away, whatever the angle is.
			double limit = dist / size[level];
			double r = rho[level];
			h = pz[level];
			int found = 0;
			double t = 0.0;
			double x = 0.0;
			double y = 0.0;
			double grow = 1.0;
			while (found == 0 && (up[level] < buds || down[level] > 0))
			{
				bool upward = (side[level] == 1 && up[level] < buds) || down[level] <= 0;
				side[level] = upward ? 0 : 1;
				int bud = upward ? up[level] : down[level];
				t = sqrt(bud / buds);
				double centerR = startR + lineR * t;
				double dz = h - startZ - lineZ * t;
				double reach = max(limit + (size0 + size1 * t) * bound, 0.0);
				double free2 = reach * reach - (r - centerR) * (r - centerR) - dz * dz;
				if (upward)
				{
					x = upX[level];
					y = upY[level];
					upX[level] = x * cosTurn + y * sinTurn;
					upY[level] = y * cosTurn - x * sinTurn;
					up[level] = (free2 > 0.0) ? bud + 1 : 100000;
				}
				else
				{
					x = downX[level];
					y = downY[level];
					downX[level] = x * cosTurn - y * sinTurn;
					downY[level] = y * cosTurn + x * sinTurn;
					down[level] = (free2 > 0.0) ? bud - 1 : 0;
				}
				if (free2 > 0.0 && 2.0 * centerR * (r - x) < free2)
				{
					found = 1;
					grow = min(buds - bud, 1.0); // the last bud grows with the number of buds
				}
			}
			if (found == 0)
			{
				level--; // all other buds are farther away
				continue;
			}

			// coordinates of the bud
			scale = (size0 + size1 * t) * grow;
			x -= rim * t;
			h = pz[level] - tip * (1.0 - t);
			bx = -y / scale;
			by = (x * cosTilt - h * sinTilt) / scale;
			bz = (x * sinTilt + h * cosTilt) / scale;
		}
		scale *= size[level];
		double br = bx * bx + by * by;
		double gap = sqrt(br + (bz - middle) * (bz - middle)) - bound;
		gap = max(gap, -bz - 0.05 - bottom);
		if (gap * scale >= dist) continue;
		gap = max(gap, (sqrt(br) * 1.4 + (bz - 1.15) * 0.98) / 1.708917786 - slopePlane);
		if (gap * scale >= dist) continue;
		if (gap > 0.5)
		{
			dist = gap * scale; // far away, the bounding sphere is enough
			continue;
		}
		level++;
		px[level] = bx;
		py[level] = by;
		pz[level] = bz;
		size[level] = scale;
		enter = true;
	}

	aux.dist = dist / aux.DE;
	aux.color = color;
	z.x = 1000.0; // the shape is complete after one iteration
}
