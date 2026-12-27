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
 * Wedge Crystal - the quaquaversal tiling of John Conway and Charles Radin as a crystal with gaps
 * A prism with the edges 1, sqrt(3) and 1 is divided into eight prisms with half the size. In two
 * of them the long edge is turned by 120 degrees, two others are turned by 90 degrees around
 * another axis. After some steps the pieces point in very many directions. Gaps between the pieces
 * of every step show the structure.
 * The distance is safe: the largest distance to the five planes of a convex prism is never larger
 * than the distance to the prism. The search opens the nearest prism first and leaves out each one
 * that is farther away than the best piece found so far.
 * Idea: the quaquaversal tiling by J. H. Conway and C. Radin (1998), see also J. Sugarman (2022).
 * Made here: the gaps that change with the depth, the colors and the distance.
 * @reference
 * https://doi.org/10.1007/s002220050221
 * https://arxiv.org/abs/2202.09505
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalWedgeCrystal::cFractalWedgeCrystal() : cAbstractFractal()
{
	nameInComboBox = "Wedge Crystal";
	internalName = "wedge_crystal";
	internalID = fractal::wedgeCrystal;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalWedgeCrystal::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	int depth = fractal->transformCommon.int3;
	if (depth < 0) depth = 0;
	if (depth > 6) depth = 6;
	double gap = fractal->transformCommon.offsetp05;
	double gapScale = fractal->transformCommon.scale05;

	double sx[8]; // position relative to the open prism of each level, whose short edges are 1
	double sy[8];
	double sz[8];
	double bound[56]; // distances to the eight parts of each open prism
	int way[8];
	int bestWay[8];
	double gaps[8];
	double sizes[8];
	gaps[0] = gap;
	sizes[0] = 1.0;
	int l;
	for (l = 1; l < 8; l++)
	{
		gaps[l] = gaps[l - 1] * gapScale;
		sizes[l] = sizes[l - 1] * 0.5;
		bestWay[l] = 0;
	}

	// the centre of the prism is at the origin
	sx[0] = z.x + 0.35;
	sy[0] = z.y + 0.6;
	sz[0] = z.z + 0.5;
	double start = max(-sx[0], -sy[0]);
	start = max(start, fabs(sz[0] - 0.5) - 0.5);
	start = max(start, 0.8660254038 * (sx[0] - 1.0) + 0.5 * sy[0]) + gap;

	double best = 1.0e20;
	if (depth == 0 || start > 0.2)
	{
		best = start;
	}
	else
	{
		l = 0;
		bool open = true; // the parts of the prism of level l have to be calculated
		double hull = start;
		while (l >= 0)
		{
			if (open)
			{
				for (int n = 0; n < 8; n++)
				{
					double ax;
					double by;
					double cz;
					if (n < 2)
					{
						double u = sx[l] - 0.75;
						double v = sy[l] - 0.4330127019;
						ax = 0.5 * u - 0.8660254038 * v;
						by = -0.8660254038 * u - 0.5 * v;
						cz = sz[l];
						if (n == 1) ax = -ax;
					}
					else if (n < 4)
					{
						ax = sx[l];
						by = sy[l] - 0.8660254038;
						cz = sz[l];
						if (n == 3) by = -by;
					}
					else if (n == 4)
					{
						ax = sx[l] - 0.5;
						by = sy[l];
						cz = sz[l] - 0.5;
					}
					else if (n == 5)
					{
						ax = sx[l];
						by = sy[l] - 0.8660254038;
						cz = sz[l] - 0.5;
					}
					else if (n == 6)
					{
						ax = sz[l] - 0.5;
						by = sy[l];
						cz = sx[l];
					}
					else
					{
						ax = 1.0 - sz[l];
						by = 0.8660254038 - sy[l];
						cz = sx[l];
					}
					// planes of the part, its short edges are 0.5
					double d = max(-ax, -by);
					d = max(d, fabs(cz - 0.25) - 0.25);
					d = max(d, 0.8660254038 * (ax - 0.5) + 0.5 * by);
					d = max(d * sizes[l] + gaps[l + 1], hull);
					if (l + 1 == depth)
					{
						if (d < best)
						{
							best = d;
							way[l] = n;
							for (int k = 0; k <= l; k++)
								bestWay[k] = way[k];
						}
						d = 1.0e20;
					}
					bound[8 * l + n] = d;
				}
				open = false;
			}

			// the nearest part that isn't finished
			int next = -1;
			double nearest = best;
			if (l + 1 < depth)
			{
				for (int n = 0; n < 8; n++)
				{
					if (bound[8 * l + n] < nearest)
					{
						nearest = bound[8 * l + n];
						next = n;
					}
				}
			}
			if (next < 0)
			{
				l--;
				continue;
			}

			bound[8 * l + next] = 1.0e20;
			way[l] = next;
			hull = nearest;
			double x = sx[l];
			double y = sy[l];
			double zz = sz[l];
			double nx;
			double ny;
			double nz;
			if (next < 2)
			{
				double u = x - 0.75;
				double v = y - 0.4330127019;
				nx = 0.5 * u - 0.8660254038 * v;
				ny = -0.8660254038 * u - 0.5 * v;
				nz = zz;
				if (next == 1) nx = -nx;
			}
			else if (next < 4)
			{
				nx = x;
				ny = y - 0.8660254038;
				nz = zz;
				if (next == 3) ny = -ny;
			}
			else if (next == 4)
			{
				nx = x - 0.5;
				ny = y;
				nz = zz - 0.5;
			}
			else if (next == 5)
			{
				nx = x;
				ny = y - 0.8660254038;
				nz = zz - 0.5;
			}
			else if (next == 6)
			{
				nx = zz - 0.5;
				ny = y;
				nz = x;
			}
			else
			{
				nx = 1.0 - zz;
				ny = 0.8660254038 - y;
				nz = x;
			}
			l++;
			sx[l] = 2.0 * nx;
			sy[l] = 2.0 * ny;
			sz[l] = 2.0 * nz;
			open = true;
		}
	}

	// color: direction of the axis of the nearest piece
	if (depth > 0 && start <= 0.2)
	{
		double ax = 0.0;
		double ay = 0.0;
		double az = 1.0;
		for (l = depth - 1; l >= 0; l--)
		{
			int n = bestWay[l];
			double tx = ax;
			double ty = ay;
			if (n < 2)
			{
				if (n == 1) tx = -tx;
				ax = 0.5 * tx - 0.8660254038 * ty;
				ay = -0.8660254038 * tx - 0.5 * ty;
			}
			else if (n == 3)
			{
				ay = -ty;
			}
			else if (n == 6)
			{
				ax = az;
				az = tx;
			}
			else if (n == 7)
			{
				ax = az;
				ay = -ty;
				az = -tx;
			}
		}
		aux.color = 1.0 + 4.0 * fabs(ax) + 8.0 * fabs(ay);
	}

	aux.dist = min(aux.dist, best / aux.DE);

	// one evaluation is enough: the point is moved behind the bailout radius
	z.x = 1000.0;
	z.y = 0.0;
	z.z = 0.0;
}
